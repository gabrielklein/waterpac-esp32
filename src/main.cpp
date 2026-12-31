#include "water_color.h"
#include "eco_test.h"
#include "eco_usb.h"
#include "fl.h"
#include "mqtt/service.h"
#include "network.h"
#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <atomic>

constexpr int CS = 33, MISO_RF = 26;
SPIClass radio(HSPI);
TFT_eSPI lcd;
FL parser;
unsigned packets, replies, bursts, faults, overflow;
uint32_t started, lastUpdate;
Reading reading;
bool online, active;
uint8_t version;

uint8_t spi(uint8_t addr, int value = -1) {
  radio.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(CS, LOW);
  uint32_t t = micros();
  while (digitalRead(MISO_RF) && micros() - t < 1500) {
  }
  uint8_t result = 0xff;
  if (digitalRead(MISO_RF))
    ++faults;
  else {
    result = radio.transfer(addr);
    if (value >= 0)
      result = radio.transfer(value);
  }
  digitalWrite(CS, HIGH);
  radio.endTransaction();
  return result;
}
uint8_t reg(uint8_t addr) {
  return spi(addr | (addr >= 0x30 ? 0xc0 : 0x80), 0);
}
void listen() {
  spi(0x36); // IDLE
  spi(0x3a); // flush RX FIFO
  parser.reset();
  active = false;
  spi(0x34); // RX only
}
bool initRadio() {
  unsigned prev = faults;
  digitalWrite(CS, LOW);
  delayMicroseconds(10);
  digitalWrite(CS, HIGH);
  delayMicroseconds(50);
  spi(0x30);
  delay(2);
  version = reg(0x31);
  uint8_t part = reg(0x30);
  spi(0x05, 0xa6);
  bool ok =
      reg(0x05) == 0xa6 && version != 0xff && version != 0 && faults == prev;
  Serial.printf("SPI part=%02X version=%02X readback=%s faults=%u\n", part,
                version, ok ? "OK" : "FAIL", faults);
  if (!ok)
    return false;
  // 26 MHz crystal. FL preamble AA becomes repeated 99 in raw Manchester.
  const uint8_t conf[][2] = {{0x00, 0x2e},
                             {0x02, 0x2e},
                             {0x04, 0x99},
                             {0x05, 0x99},
                             {0x07, 0x00},
                             {0x08, 0x02}, // infinite packet, no whitening or
                                           // hardware CRC
                             {0x0b, 0x06},
                             {0x0d, 0x21},
                             {0x0e, 0x65},
                             {0x0f, 0x06},
                             {0x10, 0x58},
                             {0x11, 0x83},
                             {0x12, 0x03}, // 203 kHz, 9.6 kbaud, 2-FSK
                             {0x15, 0x31},
                             {0x18, 0x18},
                             {0x19, 0x16},
                             {0x1b, 0x43},
                             {0x1c, 0x40},
                             {0x1d, 0x91},
                             {0x21, 0x56},
                             {0x22, 0x10},
                             {0x23, 0xe9},
                             {0x24, 0x2a},
                             {0x25, 0x00},
                             {0x26, 0x1f}};
  for (auto &r : conf) {
    spi(r[0], r[1]);
    if (reg(r[0]) != r[1]) {
      Serial.printf("Config error %02X\n", r[0]);
      return false;
    }
  }
  listen();
  delay(4);
  return (reg(0x35) & 31) == 13;
}
// USB and Full-access HTTP requests share the same radio loop.
namespace {
std::atomic<TxState> txState{TxState::Idle};
std::atomic<bool> canRefresh{false};
std::atomic<unsigned> replyMs{0};
std::atomic<uint32_t> txDeadline{0};
std::atomic<uint8_t> txAction{0};
uint64_t lastPacket = 0, replyDeadline = 0;
uint64_t observeRemoteFrom = 0;
ecoTest::Refresh recent;
const char *lastTx = "";
struct TestRadio {
  unsigned initialFaults = faults;
  uint32_t clockMs() { return millis(); }
  void wait() { delayMicroseconds(250); }
  bool idle() { return (reg(0x35) & 31) == 1 && faults == initialFaults; }
  bool clear() {
    const auto now = nowMs();
    if (!online || active || !fresh(reading.measured, now) ||
        now - lastPacket < 500) {
      Serial.printf(
          "TX skipped: online=%d active=%d fresh=%d recentPacket=%d\n", online,
          active, fresh(reading.measured, now), now - lastPacket < 500);
      return false;
    }
    // Require a quiet receiver, including the CC1101 carrier sense flag.
    ecoTest::QuietWindow window;
    for (unsigned i = 0; i < 100; ++i) {
      const unsigned state = reg(0x35) & 31;
      const unsigned fifo = reg(0x3b);
      const unsigned status = reg(0x38);
      const bool quiet = window.sample(status & 0x40);
      if (state != 13 || fifo || faults != initialFaults ||
          (!quiet && i == 99)) {
        Serial.printf("TX skipped: samples=%u busy=%u state=%02X RXBYTES=%02X "
                      "PKTSTATUS=%02X rssiRaw=%02X SPIerrors=%u\n",
                      i + 1, window.busy, state, fifo, status, reg(0x34),
                      faults - initialFaults);
        return false;
      }
      if (quiet)
        return true;
      delayMicroseconds(500);
    }
    return false;
  }
  bool enterIdle() {
    spi(0x36);
    for (int i = 0; i < 20; i++) {
      if (idle())
        return true;
      delayMicroseconds(50);
    }
    return false;
  }
  bool set(uint8_t addr, uint8_t value) {
    spi(addr, value);
    return reg(addr) == value && faults == initialFaults;
  }
  bool prepare() {
    if (!enterIdle())
      return false;
    spi(0x3b); // SFTX
    // Fixed length, raw 2-FSK, software preamble/Manchester. Idle after TX.
    return set(0x06, ecoTest::packetSize) && set(0x08, 0) && set(0x12, 0) &&
           set(0x15, 0x41) && set(0x17, 0) && set(0x22, 0x10) &&
           set(0x3e, 0x26);
  }
  bool write(const uint8_t *bytes, unsigned count) {
    if (count > 64)
      return false;
    for (unsigned i = 0; i < count && faults == initialFaults; i++)
      spi(0x3f, bytes[i]);
    return faults == initialFaults;
  }
  int queued() {
    auto a = reg(0x3a), b = reg(0x3a);
    if (a != b)
      b = reg(0x3a);
    return faults == initialFaults ? int(b) : -1;
  }
  bool start() {
    if (queued() != 56 || faults != initialFaults)
      return false;
    spi(0x35); // The only STX in this firmware.
    return faults == initialFaults;
  }
  bool restore() {
    bool ok = enterIdle();
    if (ok) {
      spi(0x3b);
      ok = set(0x06, 0xff) && set(0x08, 0x02) && set(0x12, 0x03) &&
           set(0x15, 0x31) && set(0x17, 0x30) && set(0x3e, 0);
    }
    if (ok) {
      listen();
      for (int i = 0; i < 25; i++) {
        if ((reg(0x35) & 31) == 13 && faults == initialFaults)
          return true;
        delayMicroseconds(100);
      }
    }
    online = initRadio();
    return false;
  }
};
void pollRadioTest() {
  canRefresh.store(online && recent.ready(nowMs()));
  uint32_t deadline = txDeadline.exchange(0);
  if (deadline) {
    const unsigned action = txAction.load();
    if (!radioSelection().maySend() || action > ecoTest::usbEcoId) {
      txState = TxState::Unavailable;
      return;
    }
    const bool refresh = action == ecoTest::refreshId;
    const char *label = ecoTest::actionKey(action);
    if (int32_t(deadline - millis()) <= 0) {
      txState = TxState::Expired;
      Serial.printf("%s expired\n", label);
      return;
    }
    if (refresh && !recent.ready(nowMs())) {
      txState = TxState::Unavailable;
      Serial.println(
          "REFRESH skipped: need a normal Auto/Eco exchange within 12 min");
      return;
    }
    const auto &frame = refresh ? recent.frame
                        : action == ecoTest::usbEcoId
                            ? ecoTest::request
                            : ecoTest::presets[action].frame;
    Serial.printf("%s mode=%02X targetRaw=%02X\n", label, frame[9], frame[10]);
    TestRadio radioTest;
    auto result = ecoTest::run(radioTest, frame);
    if (result != ecoTest::Result::Busy && !refresh)
      recent = {};
    txState = result == ecoTest::Result::Busy   ? TxState::Busy
              : result == ecoTest::Result::Sent ? TxState::Waiting
                                                : TxState::Fault;
    if (result == ecoTest::Result::Sent) {
      replyDeadline = nowMs() + 500;
      observeRemoteFrom = replyDeadline - 500;
      lastTx = label;
      Serial.printf("%s TX complete; waiting for boiler\n", label);
    } else if (result != ecoTest::Result::Busy)
      Serial.printf("%s TX uncertain: %s RX=%s; no retry\n", label,
                    result == ecoTest::Result::Timeout ? "timeout"
                                                       : "radio fault",
                    online ? "OK" : "FAIL");
  }
  if (replyDeadline && nowMs() > replyDeadline) {
    txState = TxState::Timeout;
    Serial.printf("%s no boiler reply observed within 500 ms\n", lastTx);
    replyDeadline = 0;
  }
}
} // namespace
TxState radioResult() { return txState.load(); }
bool refreshAvailable() { return canRefresh.load(); }
unsigned replyMillis() { return replyMs.load(); }
void requestRadioTest(uint32_t now, uint8_t action) {
  txAction.store(action);
  uint32_t deadline = now + 250u;
  txState = TxState::Pending;
  txDeadline.store(deadline ? deadline : 1u);
}

Network publish() {
  reading.frames = packets;
  reading.replies = replies;
  reading.bursts = bursts;
  reading.invalid = parser.invalid;
  reading.overflow = overflow;
  reading.faults = faults;
  reading.online = online;
  return publishReading(reading);
}
// Draw each band off-screen to prevent flashing during the 3 s updates.
// One 240 x 48 buffer is enough for the largest type on the 135 px panel.
TFT_eSprite band(&lcd);
bool buffered = false;
void displayStatus() {
  const auto net = publish();
  const int rotation = net.rotate ? 3 : 1;
  if (lcd.getRotation() != rotation)
    lcd.setRotation(rotation);
  const auto now = nowMs();
  const auto &c = reading.command;
  const bool current = online && replies && fresh(reading.measured, now);
  const uint16_t bg = 0x0842, muted = 0xAD97, accent = 0x4EFD;
  const uint16_t valueColor = current   ? waterColor(reading.temps[2])
                              : replies ? TFT_ORANGE
                                        : muted;
  char text[64];
  TFT_eSPI &canvas = buffered ? static_cast<TFT_eSPI &>(band) : lcd;
  auto beginBand = [&](int top, int height) {
    int y = buffered ? 0 : top;
    canvas.fillRect(0, y, 240, height, bg);
    canvas.setTextDatum(MC_DATUM);
    canvas.setTextColor(muted, bg);
    return y;
  };
  auto finishBand = [&](int top, int height) {
    if (buffered)
      band.pushSprite(0, top, 0, 0, 240, height);
  };

  int y = beginBand(0, 18);
  canvas.drawString(net.address, 120, y + 9,
                    canvas.textWidth(net.address, 2) > 236 ? 1 : 2);
  finishBand(0, 18);

  y = beginBand(18, 48);
  if (replies)
    snprintf(text, sizeof text, "%.1f", reading.temps[2] / 10.);
  else
    strcpy(text, "--.-");
  canvas.setTextColor(valueColor, bg);
  const char *unit = replies && !current ? "C ??" : "C";
  const int suffix = 17 + canvas.textWidth(unit, 4);
  const int font = canvas.textWidth(text, 6) + suffix <= 240 ? 6 : 4;
  const int digits = canvas.textWidth(text, font);
  const int left = (240 - digits - suffix) / 2;
  canvas.setTextDatum(TL_DATUM);
  canvas.drawString(text, left, y + (font == 6 ? 0 : 14), font);
  canvas.drawCircle(left + digits + 9, y + 13, 4, valueColor);
  canvas.drawCircle(left + digits + 9, y + 13, 3, valueColor);
  canvas.drawString(unit, left + digits + 17, y + 14, 4);
  finishBand(18, 48);

  y = beginBand(66, 20);
  for (int i = 0; i < 5; ++i) {
    if (i)
      canvas.drawFastVLine(i * 48, y + 4, 12, 0x31C7);
    if (replies)
      snprintf(text, sizeof text, "%.1f", reading.temps[i] / 10.);
    else
      strcpy(text, "--");
    canvas.setTextColor(i == 2 ? valueColor : muted, bg);
    canvas.drawString(text, 24 + i * 48, y + 10, 2);
  }
  finishBand(66, 20);

  y = beginBand(86, 30);
  const char *labels[] = {"HP", "FAN", "ELEC", "EXT"};
  const int masks[] = {Compressor, Fan, Electric, External};
  for (int i = 0; i < 4; ++i) {
    const bool on = reading.state & masks[i];
    const uint16_t color = !current ? muted : on ? 0x47EF : 0xFA69;
    const uint16_t panel = !current ? 0x2104 : on ? 0x01E3 : 0x3802;
    const int x = 60 * i;
    canvas.fillRoundRect(x + 2, y + 2, 56, 26, 6, panel);
    canvas.setTextColor(color, panel);
    snprintf(text, sizeof text, "%s %s", labels[i],
             !current ? "?"
             : on     ? "+"
                      : "-");
    canvas.drawString(text, x + 30, y + 15, 2);
  }
  finishBand(86, 30);

  y = beginBand(116, 19);
  canvas.setTextDatum(ML_DATUM);
  canvas.setTextColor(fresh(c.received, now) ? accent : muted, bg);
  if (c.knownTarget())
    snprintf(text, sizeof text, "%s %u C", c.name(), c.target);
  else if (c.mode == 0x30 && c.target == 0x0c && !c.selector)
    strcpy(text, "Auto OFF?");
  else
    snprintf(text, sizeof text, "%s", c.received ? c.name() : "--");
  canvas.drawString(text, 4, y + 9, 2);
  canvas.setTextDatum(MR_DATUM);
  canvas.setTextColor(current ? muted : TFT_ORANGE, bg);
  if (!online)
    strcpy(text, "SPI error");
  else if (!replies)
    strcpy(text, "Waiting for data");
  else if (!current)
    strcpy(text, "Stale");
  else {
    unsigned age = (now - reading.measured) / 1000;
    snprintf(text, sizeof text, "%us  RX %u/%u", age, replies, packets);
    if (canvas.textWidth(text, 2) > 139)
      snprintf(text, sizeof text, "%us  RX %u", age, replies);
  }
  canvas.drawString(text, 236, y + 9, canvas.textWidth(text, 2) > 139 ? 1 : 2);
  finishBand(116, 19);
}
void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT);
  digitalWrite(CS, HIGH);
  lcd.init();
  lcd.setRotation(3); // Landscape, rotated 180 degrees from orientation 1.
  Serial.printf("LCD rotation=%u size=%dx%d\n", lcd.getRotation(), lcd.width(),
                lcd.height());
  lcd.fillScreen(TFT_BLACK);
  buffered = band.createSprite(240, 48) != nullptr;
  pinMode(4, OUTPUT);
  digitalWrite(4, HIGH);
  radio.begin(25, MISO_RF, 27, CS);
  online = initRadio();
  startNetwork();
  displayStatus();
}
void loop() {
  if (online) {
    uint8_t count = reg(0x3b);
    if (count & 128) {
      ++overflow;
      listen();
    } else if (count > 1 && count <= 64) {
      if (!active) {
        active = true;
        started = millis();
        ++bursts;
      }
      // Leave one byte in the FIFO while the receiver is still filling it.
      for (int i = 1; i < count; i++) {
        if (!parser.push(reg(0x3f)))
          continue;
        const auto now = nowMs();
        lastPacket = now;
        const auto selected = radioSelection();
        const auto ids = waterpac::pairId(parser);
        Measurement probe;
        DecodeStatus status;
        const bool decoded = probe.decode(parser, now, ids, status);
        Command requestProbe = reading.command;
        const bool request = parser.length == 24 && requestProbe.decode(parser, now, ids, status);
        discoverRadio(ids, parser.length, decoded || request, now);
        if (!ids || ids != selected.ids || !selected.accepts(parser.length)) {
          listen();
          break;
        }
        ++packets;
        const bool rawOnly = selected.profile == waterpac::Raw;
        bool command = !rawOnly && request;
        if (command) reading.command = requestProbe;
        reading.dumps.store(parser, now, status);
        bool valid = !rawOnly && decoded;
        if (valid) {
          static_cast<Measurement &>(reading) = probe;
          reading.hours.observe(parser, now);
        }
        if (rawOnly) {
          listen();
          publish();
          break;
        }
        // A reply to our own refresh does not renew the remote command's age.
        if (!(valid && replyDeadline && now <= replyDeadline && recent.paired))
          recent.observe(parser, valid, now);
        if (valid)
          ++replies;
        unsigned len = parser.length;
        listen();
        Serial.printf("FL %lu %u ", (unsigned long)millis(), len);
        for (unsigned j = 0; j < len; j++)
          Serial.printf("%02X", parser.data[j]);
        Serial.println();
        publish();
        if (!command && !valid)
          Serial.printf("Rejected: %s at %d\n", status.reason, status.offset);
        if (command || valid) {
          boilerMqtt::capture(reading.command, reading, reading.hours, parser.data, len);
        }
        if (replyDeadline && valid && now <= replyDeadline) {
          replyMs = unsigned(500 - (replyDeadline - now));
          txState = TxState::Reply;
          Serial.printf("%s boiler reply observed after %u ms, state=%02X "
                        "(not confirmation of setpoint)\n",
                        lastTx, unsigned(500 - (replyDeadline - now)),
                        reading.state);
          replyDeadline = 0;
        }
        if (command) {
          const auto &c = reading.command;
          if (observeRemoteFrom) {
            if (fresh(observeRemoteFrom, now))
              Serial.printf("%s next remote after %llu ms ", lastTx,
                            (unsigned long long)(now - observeRemoteFrom));
            observeRemoteFrom = 0;
          }
          Serial.printf(
              "CMD mode=%s code=%02X targetRaw=%02X test=%s level=%u\n",
              c.name(), c.mode, c.target, c.test(), c.level);
        }
        if (valid)
          Serial.printf("BOILER state=%02X compressor=%d fan=%d electric=%d "
                        "external=%d\n",
                        reading.state, !!(reading.state & Compressor),
                        !!(reading.state & Fan), !!(reading.state & Electric),
                        !!(reading.state & External));
        if (valid)
          for (int k = 0; k < 5; k++)
            Serial.printf("T0%d=%.1f%s", k + 1, reading.temps[k] / 10.0,
                          k == 4 ? "\n" : " ");
        break;
      }
    }
    if (active && millis() - started > 130)
      listen();
  }
  pollRadioTest();
  if (millis() - lastUpdate >= 3000 && !active && !replyDeadline) {
    lastUpdate = millis();
    if (!online)
      online = initRadio();
    Serial.printf("STATUS ms=%lu ver=%02X state=%02X rssiRaw=%02X bursts=%u "
                  "frames=%u replies=%u invalid=%u overflow=%u faults=%u\n",
                  (unsigned long)millis(), version, reg(0x35) & 31, reg(0x34),
                  bursts, packets, replies, parser.invalid, overflow, faults);
    displayStatus();
  }
  delay(1);
}
