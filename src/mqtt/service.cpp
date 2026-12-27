#include "service.h"
#include "../network.h"
#include "model.h"
#include <atomic>
#include <mbedtls/x509_crt.h>
#include <memory>
#include <mqtt_client.h>

// Arduino shadows the ESP-IDF header with its own similarly named bundle.
extern "C" esp_err_t esp_crt_bundle_attach(void *conf);

namespace boilerMqtt {
namespace {
Config saved, active;
char id[24], will[120];
QueueHandle_t frames;
SemaphoreHandle_t lock;
std::atomic<bool> ready{false}, linked{false}, announce{false};
std::atomic<unsigned> revision{1}, accepted{0}, dropped{0};
std::atomic<const char *> status{"Disabled"}, failure{""};
esp_mqtt_client_handle_t client;
bool running = false;

esp_err_t event(esp_mqtt_event_handle_t ev) {
  switch (ev->event_id) {
  case MQTT_EVENT_CONNECTED:
    failure = "";
    linked = true;
    announce = true;
    status = "Connected";
    break;
  case MQTT_EVENT_DISCONNECTED:
    linked = false;
    status = "Reconnecting";
    break;
  case MQTT_EVENT_ERROR:
    failure = ev->error_handle && ev->error_handle->error_type ==
                                      MQTT_ERROR_TYPE_CONNECTION_REFUSED
                  ? "Broker refused connection"
                  : "Network or TLS error";
    break;
  default:
    break;
  }
  return ESP_OK;
}
bool send(const char *topic, const char *body, bool retain = false) {
  if (!linked || !client)
    return false;
  if (esp_mqtt_client_publish(client, topic, body, 0, 0, retain) < 0) {
    failure = "Publish failed";
    return false;
  }
  ++accepted;
  return true;
}
void publish(const char *suffix, const char *body) {
  char topic[128];
  snprintf(topic, sizeof topic, "%s/%s", active.root, suffix);
  send(topic, body);
}
void stop() {
  if (!client)
    return;
  if (linked)
    send(will, "offline", true);
  esp_mqtt_client_destroy(client);
  client = nullptr;
  linked = false;
  announce = false;
}
bool start() {
  snprintf(will, sizeof will, "%s/availability", active.root);
  esp_mqtt_client_config_t cfg{};
  cfg.host = active.host;
  cfg.port = active.port;
  cfg.client_id = id;
  cfg.username = *active.user ? active.user : nullptr;
  cfg.password = *active.password ? active.password : nullptr;
  cfg.transport =
      active.tls ? MQTT_TRANSPORT_OVER_SSL : MQTT_TRANSPORT_OVER_TCP;
  if (active.tls) {
    cfg.skip_cert_common_name_check = false;
    if (*active.ca)
      cfg.cert_pem = active.ca;
    else
      cfg.crt_bundle_attach = esp_crt_bundle_attach;
  }
  cfg.lwt_topic = will;
  cfg.lwt_msg = "offline";
  cfg.lwt_retain = 1;
  cfg.lwt_qos = 1;
  cfg.keepalive = 30;
  cfg.network_timeout_ms = 3500;
  cfg.reconnect_timeout_ms = 10000;
  cfg.task_prio = 2;
  cfg.task_stack = 6144;
  cfg.buffer_size = 2048;
  cfg.event_handle = event;
  status = "Connecting";
  client = esp_mqtt_client_init(&cfg);
  if (client && esp_mqtt_client_start(client) == ESP_OK)
    return true;
  stop();
  status = "Reconnecting";
  failure = "Client start failed";
  return false;
}
void announceBroker() {
  send(will, "online", true);
  if (!active.discovery)
    return;
  for (const auto &e : entities) {
    char path[128], body[900];
    snprintf(path, sizeof path, "homeassistant/%s/%s/%s/config",
             e.mask ? "binary_sensor" : "sensor", id, e.key);
    if (discoveryPayload(body, e, id, active.root))
      send(path, body, true);
  }
}
void worker(void *) {
  unsigned applied = 0;
  uint64_t next = 0;
  bool sync = false;
  Sample sample;
  for (;;) {
    bool received =
        xQueueReceive(frames, &sample, pdMS_TO_TICKS(200)) == pdTRUE;
    if (applied != revision.load()) {
      stop();
      xSemaphoreTake(lock, portMAX_DELAY);
      active = saved;
      applied = revision.load();
      xSemaphoreGive(lock);
      next = 0;
      failure = "";
      sync = false;
    }
    if (!active.enabled) {
      status = "Disabled";
      continue;
    }
    if (!ready) {
      stop();
      status = "Waiting for Wi-Fi";
      continue;
    }
    if (active.tls && time(nullptr) < 1704067200) {
      if (!sync) {
        configTime(0, 0, active.ntp);
        sync = true;
      }
      status = "Waiting for time";
      continue;
    }
    if (!client && nowMs() >= next) {
      if (!start())
        next = nowMs() + 15000;
    }
    if (!linked)
      continue;
    bool opened = announce.exchange(false);
    if (opened)
      announceBroker();
    // Connection announcements must not make cached readings appear new.
    if (received)
      outputs(active, sample, nowMs(), received, publish);
  }
}
template <size_t N>
bool field(WebServer &http, const char *name, char (&dst)[N],
           bool secret = false) {
  String value = http.arg(name);
  if (value.length() >= N || value.length() != strlen(value.c_str()))
    return false;
  if (secret && !value.length())
    return true;
  memset(dst, 0, N);
  value.toCharArray(dst, N);
  return true;
}
bool certificate(const char *pem) {
  if (!*pem)
    return true;
  mbedtls_x509_crt crt;
  mbedtls_x509_crt_init(&crt);
  int rc = mbedtls_x509_crt_parse(
      &crt, reinterpret_cast<const unsigned char *>(pem), strlen(pem) + 1);
  mbedtls_x509_crt_free(&crt);
  return rc == 0;
}
bool parse(WebServer &http, Config &c) {
  String port = http.arg("port");
  if (!port.length() || port.length() > 5)
    return false;
  for (unsigned i = 0; i < port.length(); ++i)
    if (!isdigit(port[i]))
      return false;
  if (port.toInt() < 1 || port.toInt() > 65535)
    return false;
  c.port = port.toInt();
  c.enabled = http.hasArg("enabled");
  c.tls = http.hasArg("tls");
  c.state = http.hasArg("state");
  c.raw = http.hasArg("raw");
  c.individual = http.hasArg("individual");
  c.text = http.hasArg("text");
  c.discovery = http.hasArg("discovery");
  if (!field(http, "host", c.host) || !field(http, "root", c.root) ||
      !field(http, "ntp", c.ntp))
    return false;
  if (!*c.root)
    snprintf(c.root, sizeof c.root, "boiler/%s", id);
  if (http.hasArg("clearLogin")) {
    memset(c.user, 0, sizeof c.user);
    memset(c.password, 0, sizeof c.password);
  } else {
    // Do not forward stored secrets to a different destination or downgrade
    // TLS.
    if (changedBroker(saved, c) &&
        ((*saved.user && !http.arg("user").length()) ||
         (*saved.password && !http.arg("password").length())))
      return false;
    if (!field(http, "user", c.user, true) ||
        !field(http, "password", c.password, true))
      return false;
  }
  if (http.hasArg("clearCA"))
    memset(c.ca, 0, sizeof c.ca);
  else if (!field(http, "ca", c.ca, true))
    return false;
  return valid(c) && certificate(c.ca);
}
} // namespace
void settings(WebServer &http, Preferences &prefs, bool post) {
  if (!running)
    return http.send(503, "application/json", "{}");
  if (post) {
    std::unique_ptr<Config> c(new (std::nothrow) Config(saved));
    if (!c)
      return http.send(503, "application/json", "{}");
    if (http.clientContentLength() > 14000 || !parse(http, *c))
      return http.send(400, "application/json", "{}");
    if (!memcmp(&saved, c.get(), sizeof saved))
      return http.send(200, "application/json", "{}");
    if (prefs.putBytes("mqtt", c.get(), sizeof(Config)) != sizeof(Config))
      return http.send(500, "application/json", "{}");
    xSemaphoreTake(lock, portMAX_DELAY);
    saved = *c;
    ++revision;
    xSemaphoreGive(lock);
    return http.send(200, "application/json", "{}");
  }
  // Only validated printable hostnames and prefixes enter this JSON.
  char out[1100];
  snprintf(
      out, sizeof out,
      R"({"enabled":%u,"host":"%s","port":%u,"root":"%s","tls":%u,"ntp":"%s","state":%u,"text":%u,"raw":%u,"individual":%u,"discovery":%u,"login":%d,"privateCA":%d,"status":"%s","error":"%s","accepted":%u,"dropped":%u})",
      saved.enabled, saved.host, saved.port, saved.root, saved.tls, saved.ntp,
      saved.state, saved.text, saved.raw, saved.individual, saved.discovery,
      !!*saved.user, !!*saved.ca, status.load(), failure.load(),
      accepted.load(), dropped.load());
  http.send(200, "application/json", out);
}
void begin(Preferences &prefs) {
  snprintf(id, sizeof id, "boiler-%012llx",
           (unsigned long long)ESP.getEfuseMac());
  // Before worker startup the active buffer doubles as NVS staging space.
  if (prefs.isKey("mqtt") &&
      prefs.getBytes("mqtt", &active, sizeof active) == sizeof active &&
      valid(active)) {
    saved = active;
  } else {
    snprintf(saved.root, sizeof saved.root, "boiler/%s", id);
  }
  lock = xSemaphoreCreateMutex();
  if (lock && frames)
    running = xTaskCreatePinnedToCore(worker, "boiler-mqtt", 8192, nullptr, 1,
                                      nullptr, 0) == pdPASS;
}
void initQueue() { frames = xQueueCreate(8, sizeof(Sample)); }
void station(bool connected) { ready = connected; }
void capture(const Command &c, const Measurement &m, const OperatingHours &hours,
             const uint8_t *b, unsigned len) {
  if (!frames || len > 48)
    return;
  Sample s;
  s.command = c;
  s.reading = m;
  s.hours = hours;
  s.length = len;
  memcpy(s.bytes, b, len);
  if (xQueueSend(frames, &s, 0) != pdTRUE)
    ++dropped;
}
} // namespace boilerMqtt
