#include "network.h"
#include "firmware.h"
#include "../web/language.h"
#include "../web/pages.h"
#include "access/control.hpp"
#include "eco_test.h"
#include "eco_usb.h"
#include "http_server.h"
#include "packed_web.h"
#include "mqtt/service.h"
#include "telemetry.h"
#include <DNSServer.h>
#include <Preferences.h>
#include <WiFi.h>

namespace {
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
Reading latest{};
// Written once before either task starts. A profile change restarts both tasks.
waterpac::Selection selected{0,waterpac::Raw};
waterpac::Discovery discovery;
constexpr bool originalUnit = false;
History history;
struct FrameRecord {
  uint64_t received;
  DecodeStatus status;
  uint8_t bytes[48]{};
  unsigned length;
  FrameRecord(uint64_t time = 0, DecodeStatus result = {}, const uint8_t *data = nullptr,
              unsigned size = 0)
      : received(time), status(result), length(size <= sizeof bytes ? size : 0) {
    if (length) memcpy(bytes, data, length);
  }
};
HistoryRing<FrameRecord> boilerFrames, remoteFrames;
Network screen = {"Wi-Fi ...", true};
BoilerServer http;
DNSServer dns;
Preferences prefs;
accessPolicy::Grant grant;
accessPolicy::Button button;
struct Credentials {
  char ssid[33], password[64];
} wifi{};
char ap[24], token[33];
bool setupMode, rotate;
uint8_t policy;
enum Phase { Idle, Connecting, Success, Timeout, StorageError };
Phase phase = Idle;
uint64_t deadline, retryAt;
unsigned backoff = 2;

void reply(int code, const String &s) {
  http.send(code, "application/json", s);
}
bool acceptsGzip() {
  String enc = http.header("Accept-Encoding");
  enc.toLowerCase();
  // Fall back to identity for explicit quality parameters.
  int start = 0;
  while (start < int(enc.length())) {
    int end = enc.indexOf(',', start);
    if (end < 0) end = enc.length();
    String item = enc.substring(start, end);
    item.trim();
    if (item == "gzip") return true;
    start = end + 1;
  }
  return false;
}
void compressed(const packed::Asset &asset, const char *type) {
  http.sendHeader("Content-Encoding", "gzip");
  http.send_P(200, type, reinterpret_cast<const char *>(asset.data), asset.size);
}
void page(const char *body, const packed::Asset &asset) {
  http.sendHeader("Vary", "Accept-Encoding");
  if (acceptsGzip()) {
    // Called only after the same access checks as the uncached page.
    http.sendHeader("ETag", asset.etag);
    if (http.header("If-None-Match") == asset.etag)
      return http.send(304);
    return compressed(asset, "text/html; charset=utf-8");
  }
  http.send(200, "text/html; charset=utf-8", String(pageHead) + body);
}
void deny() { reply(403, "{}"); }
// Keep results across a lost HTTP response. The ESP32 shares one radio
// between the captive AP and the station scanning other channels.
uint64_t scanAt = 0, cacheUntil = 0;
String scanCache;
void scan() {
  if (phase == Connecting || phase == Success)
    return reply(409, "{}");
  if (cacheUntil > nowMs() && scanCache.length())
    return reply(200, scanCache);
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED || scanAt) {
    // Let the HTTP response leave on the AP channel first.
    if (!scanAt)
      scanAt = nowMs() + 300;
    return reply(200, R"({"state":"scanning"})");
  }
  if (n == WIFI_SCAN_RUNNING)
    return reply(200, R"({"state":"scanning"})");
  if (n < 0)
    return reply(503, "{}");
  String out = R"({"state":"ready","networks":[)";
  for (int i = 0; i < n && i < 24; i++) {
    String name = WiFi.SSID(i);
    name.replace("\\", "\\\\");
    name.replace("\"", "\\\"");
    for (unsigned j = 0; j < name.length(); j++)
      if ((unsigned char)name[j] < 32)
        name[j] = ' ';
    if (i)
      out += ',';
    out += "{\"ssid\":\"" + name + "\",\"rssi\":" + String(WiFi.RSSI(i)) +
           ",\"secure\":" +
           (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "false" : "true") + "}";
  }
  WiFi.scanDelete();
  scanCache = out + "]}";
  cacheUntil = nowMs() + 30000;
  reply(200, scanCache);
}
void connectWifi() {
  WiFi.disconnect();
  WiFi.begin(wifi.ssid, wifi.password);
}
void portal(const String &path, bool post) {
  if (!post && path == "/setup")
    return http.send_P(200, "text/html; charset=utf-8", setup_page);
  if (!post && path == "/setup/scan")
    return scan();
  if (!post && path == "/setup/token")
    return reply(200, String("{\"token\":\"") + token + "\"}");
  if (!post && path == "/setup/status") {
    const char *states[] = {"idle", "connecting", "success", "timeout",
                            "storage_error"};
    return reply(200, String("{\"state\":\"") + states[phase] + "\",\"ip\":\"" +
                          WiFi.localIP().toString() + "\"}");
  }
  if (post && path == "/setup/wifi") {
    if (phase == Connecting || phase == Success ||
        WiFi.scanComplete() == WIFI_SCAN_RUNNING)
      return reply(409, "{}");
    String name = http.arg("ssid"), pass = http.arg("password");
    if (!http.hasArg("password") || !name.length() || name.length() > 32 ||
        pass.length() > 63 || (pass.length() && pass.length() < 8) ||
        strlen(name.c_str()) != name.length() ||
        strlen(pass.c_str()) != pass.length())
      return reply(400, "{}");
    scanAt = 0;
    cacheUntil = 0;
    WiFi.scanDelete();
    wifi = {};
    name.toCharArray(wifi.ssid, sizeof wifi.ssid);
    pass.toCharArray(wifi.password, sizeof wifi.password);
    reply(202, "{}");
    phase = Connecting;
    deadline = nowMs() + 30000;
    connectWifi();
    return;
  }
  http.sendHeader("Location", "http://192.168.4.1/setup");
  http.send(302);
}
void resetWifi() {
  if (prefs.isKey("wifi") && !prefs.remove("wifi"))
    return;
  delay(250);
  ESP.restart();
}
void sendHistory() {
  // Static snapshot belongs to the HTTP task. Never format data under the lock.
  static History snapshot;
  portENTER_CRITICAL(&mux);
  snapshot = history;
  portEXIT_CRITICAL(&mux);
  const auto now = nowMs();
  String json;
  if (!json.reserve(4800))
    return reply(503, "{}");
  json += '[';
  const bool events = http.arg("events") == "1";
  unsigned cmd = 0, response = 0;
  for (unsigned i = 0; i < History::limit; ++i) {
    char line[112];
    const char *comma = i ? "," : "";
    if (events && snapshot.nextCommand(cmd, response)) {
      const auto &c = snapshot.commands.recent(cmd++);
      snprintf(line, sizeof line, R"(%s[%u,"remote","%s",%u,%u,"%s","%s",%u,%u])",
               comma, unsigned((now - c.received) / 1000), c.name(), c.target,
               c.knownTarget(), c.test(), c.setting(), c.mode, c.lastAutoTarget);
    } else if (response < snapshot.count) {
      const auto &m = snapshot.recent(response++);
      snprintf(line, sizeof line, "%s[%u,%s%u,%.1f,%.1f,%.1f,%.1f,%.1f]", comma,
               unsigned((now - m.measured) / 1000), events ? "\"boiler\"," : "",
               m.state, m.temps[0] / 10., m.temps[1] / 10., m.temps[2] / 10.,
               m.temps[3] / 10., m.temps[4] / 10.);
    } else
      break;
    json += line;
  }
  json += ']';
  reply(200, json);
}
void sendFrames(const HistoryRing<FrameRecord> &frames) {
  String result = "[";
  if (!result.reserve(12000)) return reply(503, "{}");
  const auto now = nowMs();
  unsigned head, count;
  portENTER_CRITICAL(&mux);
  head = frames.head;
  count = frames.count;
  portEXIT_CRITICAL(&mux);
  for (unsigned i = 0; i < count; ++i) {
    portENTER_CRITICAL(&mux);
    auto frame = frames.samples[(head + History::limit - 1 - i) % History::limit];
    portEXIT_CRITICAL(&mux);
    if (frame.received > now) continue;
    char hex[97], line[196];
    encodeHex(frame.bytes, frame.length, hex);
    snprintf(line, sizeof line, R"(%s[%u,"%s",%d,"%s"])", result.length() > 1 ? "," : "",
             unsigned((now - frame.received) / 1000), frame.status.reason,
             frame.status.offset, hex);
    result += line;
  }
  result += ']';
  reply(200, result);
}
void values() {
  Reading r;
  portENTER_CRITICAL(&mux);
  r = latest;
  portEXIT_CRITICAL(&mux);
  char temps[80] = "null", buf[1800], hours[128], extra[460], dumps[200]{}, identity[420]{};
  if (http.arg("hex") == "1") {
    describeDumps(dumps, r.dumps);
    snprintf(identity, sizeof identity,
             R"(,"hostname":"%s","mac":"%s","ip":"%s","boiler_age":%u,"rejected":%u,"reject_reason":"%s","reject_offset":%d,"remote_age":%u,"remote_rejected":%u,"remote_reason":"%s","remote_offset":%d)", ap,
             WiFi.macAddress().c_str(), WiFi.localIP().toString().c_str(),
             unsigned((nowMs() - r.dumps.boilerReceived) / 1000), r.dumps.rejected,
             r.dumps.status.reason, r.dumps.status.offset,
             unsigned((nowMs() - r.dumps.remoteReceived) / 1000), r.dumps.remoteRejected,
             r.dumps.remoteStatus.reason, r.dumps.remoteStatus.offset);
  }
  const auto now = nowMs();
  describeHours(hours, r.hours, now);
  describe(extra, sizeof extra, r.command, r, now);
  if (r.replies)
    snprintf(temps, sizeof temps, "[%.1f,%.1f,%.1f,%.1f,%.1f]",
             r.temps[0] / 10., r.temps[1] / 10., r.temps[2] / 10.,
             r.temps[3] / 10., r.temps[4] / 10.);
  snprintf(
      buf, sizeof buf,
      R"({"frames":%u,"replies":%u,"online":%s,"age":%u,"values":%s,"bursts":%u,"invalid":%u,"overflow":%u,"faults":%u,"access":"%s","readOnly":%d,"remaining":%u,"rssi":%d,%s%s%s%s})",
      r.frames, r.replies, r.online ? "true" : "false",
      unsigned((now - r.measured) / 1000), temps, r.bursts, r.invalid,
      r.overflow, r.faults,
      accessPolicy::name(grant.effective(policy, nowMs())),
      !selected.maySend(), grant.remaining(nowMs()), int(WiFi.RSSI()), extra, hours, dumps, identity);
  reply(200, buf);
}
ecoTest::Gate gate, webGate;
String ticket;
uint64_t lastAttempt = 0, armedFrame = 0;
uint8_t lastAction = 0, armedAction = 0;
void dispatchTest(uint64_t now, uint8_t action) {
  gate.until = webGate.until = 0;
  gate.next = webGate.next = now + 60000;
  ticket = "";
  lastAttempt = now;
  lastAction = action;
  requestRadioTest(uint32_t(now), action);
}
void controls(bool post) {
  Reading r;
  portENTER_CRITICAL(&mux);
  r = latest;
  portEXIT_CRITICAL(&mux);
  uint64_t now = nowMs();
  if(post && !selected.maySend())return deny();
  bool eco = selected.maySend() && r.online && fresh(r.measured, now);
  bool refresh = eco && refreshAvailable() && fresh(r.command.received, now);
  if (!post) {
    char buf[768];
    String options;
    for (const auto &preset : ecoTest::presets) {
      if (options.length())
        options += ',';
      options += '"';
      options += preset.key;
      options += '"';
    }
    snprintf(
        buf, sizeof buf,
        R"({"token":"%s","readOnly":%d,"eco":%d,"refresh":%d,"online":%d,"mode":"%s","target":%u,"known":%d,"off":%d,"previous":%u,"cmdAge":%d,"tank":%.1f,"tankAge":%d,"wait":%u,"last":"%s","age":%u,"state":%u,"ms":%u,"options":[%s]})",
        token, !selected.maySend(), eco, refresh, r.online, r.command.name(), r.command.target,
        r.command.knownTarget(),
        r.command.mode == 0x30 && r.command.target == 0x0c &&
            !r.command.selector,
        r.command.lastAutoTarget,
        r.command.received ? int((now - r.command.received) / 1000) : -1,
        r.temps[2] / 10., r.measured ? int((now - r.measured) / 1000) : -1,
        gate.next > now ? unsigned((gate.next - now + 999) / 1000) : 0u,
        lastAttempt ? ecoTest::actionKey(lastAction) : "",
        unsigned((now - lastAttempt) / 1000), unsigned(radioResult()),
        replyMillis(), options.c_str());
    return reply(200, buf);
  }
  String action = http.arg("action"), phase = http.arg("phase");
  int id = ecoTest::findAction(action.c_str());
  bool useRemote = id == ecoTest::refreshId;
  if (id < 0 || action.length() != strlen(action.c_str()))
    return reply(400, "{}");
  if (phase == "arm") {
    if (!(useRemote ? refresh : eco) ||
        webGate.input(useRemote ? "ARM REFRESH" : "ARM ECO50", now) !=
            ecoTest::Action::Armed)
      return reply(409, "{}");
    ticket = String(esp_random(), HEX) + String(esp_random(), HEX);
    armedFrame = r.command.received;
    armedAction = id;
    return reply(200, String("{\"ticket\":\"") + ticket + "\"}");
  }
  if (!ticket.length() || http.arg("ticket") != ticket)
    return deny();
  ticket = "";
  if (phase == "cancel") {
    webGate.input("CANCEL", now);
    return reply(200, "{}");
  }
  if (phase != "send" || id != armedAction || !(useRemote ? refresh : eco) ||
      (useRemote && armedFrame != r.command.received) ||
      webGate.input(useRemote ? "REFRESH" : "SEND ECO50", now) !=
          ecoTest::Action::Send)
    return reply(409, "{}");
  dispatchTest(now, id);
  return reply(202, "{}");
}
void radioSettings(bool post) {
  waterpac::Discovery snapshot;
  portENTER_CRITICAL(&mux);
  snapshot = discovery;
  portEXIT_CRITICAL(&mux);
  const auto now = nowMs();
  if (!post) {
    char header[144];
    snprintf(header, sizeof header,
             R"({"selected":"%08X","profile":%u,"control":%d,"devices":[)",
             unsigned(selected.ids), unsigned(selected.profile), originalUnit);
    String result(header);
    bool first = true;
    for (const auto &item : snapshot.list) {
      if (!fresh(item.seen, now))
        continue;
      char line[108];
      snprintf(line, sizeof line, R"(%s["%08X",%u,%u,%u,%d])", first ? "" : ",",
               unsigned(item.ids), item.length, item.exchanges,
               unsigned((now - item.seen) / 1000), item.decoded);
      result += line;
      first = false;
    }
    return reply(200, result + "]}");
  }
  String key = http.arg("ids"), profile = http.arg("profile");
  if (key.length() != 8 || profile.length() != 1 || profile[0] < '0' ||
      profile[0] > '3')
    return reply(400, "{}");
  uint32_t ids = 0;
  for (int i = 0; i < 8; ++i) {
    char c = key[i];
    if (c >= '0' && c <= '9')
      ids = ids * 16 + (c - '0');
    else if (c >= 'A' && c <= 'F')
      ids = ids * 16 + (c - 'A' + 10);
    else
      return reply(400, "{}");
  }
  waterpac::Selection next{ids, waterpac::Profile(profile[0] - '0')};
  if(!waterpac::canSelect(next,selected,originalUnit,snapshot,now))
    return reply(409,"{}");
  if (next.encode() == selected.encode())
    return reply(200, "{}");
  if (prefs.putULong64("radioPair", next.encode()) != sizeof(uint64_t))
    return reply(500, "{}");
  reply(200, "{\"restart\":true}");
  delay(250);
  ESP.restart();
}
FirmwareUpload firmware;

bool validPost(const String &ip) {
  return http.method() == HTTP_POST &&
         (http.hostHeader() == ip || http.hostHeader() == ip + ":80") &&
         http.header("Origin") == "http://" + ip &&
         http.header("X-Setup-Token") == token;
}

// WebServer invokes upload callbacks before route().
void receiveFirmware() {
  auto &file = http.upload();
  switch (file.status) {
  case UPLOAD_FILE_START:
    if (firmware.attempted) return firmware.cancel();
    firmware.attempted = true;
    if (setupMode || !validPost(http.client().localIP().toString()) ||
        !grant.permits(policy, false, 2, nowMs()))
      return;
    firmware.authorized = true;
    if (file.name == "firmware" && file.filename.endsWith(".bin"))
      firmware.begin(http.header("X-OTA-Size").toInt());
    break;
  case UPLOAD_FILE_WRITE:
    if (firmware.authorized) firmware.write(file.buf, file.currentSize);
    break;
  case UPLOAD_FILE_END:
    firmware.finish();
    break;
  case UPLOAD_FILE_ABORTED:
    firmware.cancel();
    break;
  }
}

void route() {
  http.sendHeader("X-Frame-Options", "DENY");
  String path = http.uri(), ip = http.client().localIP().toString();
  bool post = http.method() == HTTP_POST;
  bool versioned =
      !post && path == "/language.js" && http.arg("v") == packed::revision;
  bool html = !post && !setupMode &&
              (path == "/" || path == "/settings" || path == "/diagnostics" ||
               path == "/controls");
  http.sendHeader("Cache-Control", versioned ? "private, max-age=31536000, immutable"
                                  : html ? "private, no-cache" : "no-store");
  if (!post && http.method() != HTTP_GET)
    return reply(405, "{}");
  if (setupMode && http.client().localIP() != WiFi.softAPIP())
    return deny();
  if (!setupMode || post || path.startsWith("/setup")) {
    if (http.hostHeader() != ip && http.hostHeader() != ip + ":80")
      return deny();
  }
  if (post && !validPost(ip))
    return deny();
  if (!post && path == "/language.js") {
    const char *type = "application/javascript; charset=utf-8";
    http.sendHeader("Vary", "Accept-Encoding");
    if (acceptsGzip()) return compressed(packed::language, type);
    return http.send_P(200, type, languageJS);
  }
  if (!post && path == "/favicon.ico")
    return http.send(204);
  if (setupMode)
    return portal(path, post);
  if (post && path == "/api/ota") {
    if (!grant.permits(policy, false, 2, nowMs())) return deny();
    if (!firmware.authorized) return deny();
    if (!firmware.install()) return reply(400, "{}");
    reply(200, "{\"restart\":true}");
    delay(500);
    ESP.restart();
    return;
  }
  if (path=="/api/radio"){
    if(!grant.permits(policy,false,2,nowMs()))return deny();
    return radioSettings(post);
  }
  if (path == "/controls" || path == "/api/controls") {
    if (!grant.permits(policy, false, 2, nowMs())) return deny();
    if (path == "/api/controls") return controls(post);
    if (post) return deny();
    if (!selected.maySend()) {
      http.sendHeader("Location", "/");
      return http.send(302, "text/plain", "");
    }
    return page(controlsPage, packed::controlsPage);
  }
  if (path == "/settings" || path == "/api/settings" || path == "/api/mqtt") {
    if (!grant.permits(policy, false, 2, nowMs()))
      return deny();
    if (path == "/api/mqtt")
      return boilerMqtt::settings(http, prefs, post);
    if (path == "/settings" && !post)
      return page(settingsPage, packed::settingsPage);
    if (path != "/api/settings")
      return deny();
    if (!post)
      return reply(200, String("{\"version\":\"") + packed::firmwareVersion +
                            "\",\"policy\":" + policy +
                            ",\"readOnly\":" + (selected.maySend() ? "0" : "1") +
                            ",\"rotate\":" + (rotate ? "true" : "false") +
                            ",\"token\":\"" + token + "\"}");
    if (http.arg("reset") == "1") {
      if (!prefs.remove("wifi"))
        return reply(500, "{}");
      reply(200, "{}");
      delay(250);
      ESP.restart();
      return;
    }
    String p = http.arg("policy");
    if (p.length() != 1 || p[0] < '0' || p[0] > '2')
      return reply(400, "{}");
    uint8_t next = p[0] - '0';
    bool rot = http.arg("rotate") == "1";
    if (!prefs.putUChar("settings", next | (rot ? 4 : 0)))
      return reply(500, "{}");
    policy = next;
    rotate = rot;
    grant = {};
    return reply(200, "{}");
  }
  if (post)
    return deny();
  if (!grant.permits(policy, false, 1, nowMs())) {
    if (path == "/")
      return http.send_P(403, "text/html; charset=utf-8", lockedPage);
    return deny();
  }
  if (path == "/api/v1/boiler-frames")
    return sendFrames(boilerFrames);
  if (path == "/api/v1/remote-frames")
    return sendFrames(remoteFrames);
  if (path == "/api/v1/history")
    return sendHistory();
  if (path == "/api/v1/values")
    return values();
  if (path == "/diagnostics")
    return page(diagnosticsPage, packed::diagnosticsPage);
  if (path == "/")
    return page(dashboard, packed::dashboard);
  reply(404, "{}");
}
void service(void *) {
  prefs.begin("boiler", false);
  boilerMqtt::begin(prefs);
  uint8_t cfg = prefs.getUChar("settings", 6);
  policy = cfg & 3;
  rotate = cfg & 4;
  setupMode = !prefs.isKey("wifi") ||
              prefs.getBytes("wifi", &wifi, sizeof wifi) != sizeof wifi ||
              !wifi.ssid[0] || wifi.ssid[32] || wifi.password[63];
  // Keep the station MAC suffix in network order for DHCP and setup.
  uint8_t mac[6]{};
  if (esp_read_mac(mac, ESP_MAC_WIFI_STA) != ESP_OK)
    Serial.println("WiFi MAC read failed");
  snprintf(ap, sizeof ap, "WaterPAC-%02X%02X%02X", mac[3], mac[4], mac[5]);
  WiFi.setHostname(ap);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  WiFi.mode(WIFI_STA);
  // USB-powered monitor. Avoid waiting for the next beacon on every request.
  if (!WiFi.setSleep(false))
    Serial.println("WiFi sleep configuration failed");
  WiFi.onEvent(
      [](WiFiEvent_t, WiFiEventInfo_t info) {
        Serial.printf("WIFI disconnected reason=%u\n",
                      info.wifi_sta_disconnected.reason);
      },
      ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.onEvent(
      [](WiFiEvent_t, WiFiEventInfo_t info) {
        Serial.printf(
            "WIFI connected ip=%s\n",
            IPAddress(info.got_ip.ip_info.ip.addr).toString().c_str());
      },
      ARDUINO_EVENT_WIFI_STA_GOT_IP);
  if (setupMode) {
    // Radio capture runs independently on the other core.
    // Hold this first list until requested, even if setup starts much later.
    WiFi.scanNetworks(false, false, false, 300);
    WiFi.mode(WIFI_AP_STA);
  }
  for (int i = 0; i < 4; i++)
    snprintf(token + 8 * i, 9, "%08x", unsigned(esp_random()));
  if (setupMode) {
    bool started = WiFi.softAP(ap);
    bool captive = started && dns.start(53, "*", WiFi.softAPIP());
    Serial.printf("SETUP ap=%s ssid=%s ip=%s dns=%s\n", started ? "OK" : "FAIL",
                  ap, WiFi.softAPIP().toString().c_str(),
                  captive ? "OK" : "FAIL");
  } else {
    connectWifi();
    retryAt = nowMs() + 30000;
  }
  const char *keys[] = {"Origin", "X-Setup-Token", "Accept-Encoding", "If-None-Match", "X-OTA-Size"};
  http.collectHeaders(keys, sizeof keys / sizeof keys[0]);
  http.on("/api/ota", HTTP_POST, route, receiveFirmware);
  // Keep all requests behind the same checks, including captive probes.
  for (const char *path :
       {"/", "/api/radio", "/controls", "/api/controls", "/diagnostics", "/settings", "/api/settings", "/api/mqtt",
        "/api/v1/values", "/api/v1/history", "/language.js", "/favicon.ico",
        "/setup", "/setup/scan", "/setup/status", "/setup/token",
        "/setup/wifi"})
    http.on(path, HTTP_ANY, route);
  http.onNotFound(route);
  http.begin();
#ifdef BOILER_S2
  pinMode(35, INPUT);
#endif
  ecoTest::Line input;

  for (;;) {
    if (setupMode)
      dns.processNextRequest();
    http.poll();
    // Parsing and dispatch are synchronous, including on dropped connections.
    if (firmware.attempted) {
      firmware.cancel();
      firmware = FirmwareUpload{};
    }
    auto now = nowMs();
    if (setupMode && scanAt && now >= scanAt) {
      scanAt = 0;
      cacheUntil = 0;
      WiFi.scanNetworks(true, false, false, 120);
    }
    bool connected = WiFi.isConnected();
    boilerMqtt::station(connected && !setupMode);
    if (setupMode && phase == Connecting) {
      if (connected) {
        if (prefs.putBytes("wifi", &wifi, sizeof wifi) == sizeof wifi) {
          phase = Success;
          deadline = now + 10000;
        } else {
          phase = StorageError;
          WiFi.disconnect();
        }
      } else if (now >= deadline) {
        phase = Timeout;
        WiFi.disconnect();
      }
    } else if (setupMode && phase == Success && now >= deadline) {
      dns.stop();
      scanCache = "";
      WiFi.mode(WIFI_STA);
      setupMode = false;
      for (int i = 0; i < 4; i++)
        snprintf(token + 8 * i, 9, "%08x", unsigned(esp_random()));
    } else if (!setupMode) {
      if (connected) {
        backoff = 2;
        retryAt = now + 2000;
      } else if (now >= retryAt) {
        connectWifi();
        retryAt = now + 15000 + backoff * 1000;
        backoff = min(60u, 2 * backoff);
      }
    }
#ifdef BOILER_S2
    auto action = button.update(!digitalRead(35), now);
    if (action == accessPolicy::Action::Grant)
      grant.activate(now);
    if (action == accessPolicy::Action::ResetWifi)
      resetWifi();
#endif
    while (Serial.available()) {
      if (!input.push(Serial.read()))
        continue;
      const auto cmd = input.text;
      const auto tick = nowMs();
      if(!selected.maySend() && (!strncmp(cmd,"ARM ",4)||!strncmp(cmd,"SEND ",5)||!strcmp(cmd,"REFRESH"))){
        Serial.println("TX denied: read-only radio profile");
        continue;
      }
      switch (gate.input(cmd, tick)) {
      case ecoTest::Action::Armed:
        Serial.println(gate.refresh
                           ? "REFRESH armed for 15 s; REFRESH or CANCEL"
                           : "ECO50 armed for 15 s; SEND ECO50 or CANCEL");
        break;
      case ecoTest::Action::Denied:
        Serial.println("TX denied: arm required, expired or cooldown");
        break;
      case ecoTest::Action::Send:
        dispatchTest(tick,
                     gate.refresh ? ecoTest::refreshId : ecoTest::usbEcoId);
        break;
      case ecoTest::Action::Cancelled:
        Serial.println("TX disarmed");
        break;
      case ecoTest::Action::Ignore:
        if (!strcmp(cmd, "FULL"))
          grant.activate(tick);
        if (!strcmp(cmd, "RESET-WIFI"))
          resetWifi();
        break;
      }
    }
    // LCD refresh is slower than HTTP. Avoid Wi-Fi driver queries per poll.
    static uint64_t nextDisplay = 0;
    if (now < nextDisplay) {
      delay(3);
      continue;
    }
    nextDisplay = now + 250;
    Network next{};
    next.rotate = rotate;
    if (setupMode)
      snprintf(next.address, sizeof next.address, "%s  192.168.4.1", ap);
    else if (connected)
      snprintf(next.address, sizeof next.address, "%s  %d dBm  %s",
               WiFi.localIP().toString().c_str(), int(WiFi.RSSI()),
               accessPolicy::name(grant.effective(policy, now)));
    else
      strcpy(next.address, "Wi-Fi ...");
    portENTER_CRITICAL(&mux);
    screen = next;
    portEXIT_CRITICAL(&mux);
    delay(3);
  }
}
} // namespace
waterpac::Selection radioSelection(){return selected;}
void discoverRadio(uint32_t ids,unsigned length,bool decoded,uint64_t now){
  if(!ids)return;
  portENTER_CRITICAL(&mux);
  discovery.observe(ids,length,decoded,now);
  portEXIT_CRITICAL(&mux);
}
void startNetwork() {
  Preferences boot;
  if(boot.begin("boiler",false)){
    if(boot.isKey("radioPair"))
      selected=waterpac::restore(boot.getULong64("radioPair",0),originalUnit);
    boot.end();
  }
  boilerMqtt::initQueue();
  xTaskCreatePinnedToCore(service, "boiler-web", 10240, nullptr, 1, nullptr, 0);
}
Network publishReading(const Reading &r) {
  portENTER_CRITICAL(&mux);
  if (r.command.received != latest.command.received && r.command.received)
    history.commands.append(r.command);
  if (r.replies != latest.replies)
    history.append(r);
  if (r.dumps.boilerReceived != latest.dumps.boilerReceived && r.dumps.boilerLength)
    boilerFrames.append({r.dumps.boilerReceived, r.dumps.status, r.dumps.boiler, r.dumps.boilerLength});
  if (r.dumps.remoteReceived != latest.dumps.remoteReceived)
    remoteFrames.append({r.dumps.remoteReceived, r.dumps.remoteStatus, r.dumps.remote, sizeof r.dumps.remote});
  latest = r;
  Network n = screen;
  portEXIT_CRITICAL(&mux);
  return n;
}
