#pragma once
#include "boiler.h"
#include <stdint.h>
#include <string.h>

namespace ecoTest {
// Receive-only build. No captured requests or heater presets are included.
static constexpr uint8_t request[24] = {};
constexpr unsigned preamble = 48, packetSize = preamble + 2 * sizeof request;
using Frame = uint8_t[sizeof request];
struct Preset {
  const char *key;
  Frame frame;
};
static constexpr Preset presets[] = {{"", {}}};
constexpr unsigned presetCount = 0;
constexpr uint8_t refreshId = presetCount;
constexpr uint8_t usbEcoId = refreshId + 1;
inline const char *actionKey(unsigned id) {
  if (id == refreshId)
    return "REFRESH";
  if (id == usbEcoId)
    return "eco50";
  return id < presetCount ? presets[id].key : "";
}
inline int findAction(const char *key) {
  if (!strcmp(key, "refresh"))
    return refreshId;
  for (unsigned i = 0; i < presetCount; ++i)
    if (!strcmp(key, presets[i].key))
      return i;
  return -1;
}
inline void encode(uint8_t (&packet)[packetSize], const Frame &frame) {
  memset(packet, 0x99, preamble);
  unsigned offset = preamble;
  for (uint8_t b : frame) {
    uint16_t pairs = 0;
    for (int bit = 7; bit >= 0; --bit)
      pairs = (pairs << 2) | ((b >> bit) & 1 ? 2 : 1);
    packet[offset++] = pairs >> 8;
    packet[offset++] = pairs;
  }
}

// Only the latest normal exchange, never an unanswered request or a test.
struct Refresh {
  Frame frame{};
  uint64_t received = 0;
  bool paired = false;
  void observe(const FL &f, bool reply, uint64_t now) {
    if (reply && received && !paired && now >= received &&
        now - received <= 500) {
      paired = true;
      return;
    }
    received = 0;
    paired = false;
    Command c;
    if (!c.update(f, now))
      return;
    const auto *b = f.data;
    if (c.selector || c.level || b[11] || b[14] || b[15] || b[18] ||
        b[13] < 1 || b[13] > 5)
      return;
    if (!(c.mode == 0x30 && (c.knownTarget() || c.target == 0x0c)) &&
        !(c.mode == 0x48 && c.knownTarget()))
      return;
    memcpy(frame, b, sizeof frame);
    received = now;
  }
  bool ready(uint64_t now) const { return paired && fresh(received, now); }
};

struct QuietWindow {
  unsigned consecutive = 0, busy = 0;
  bool sample(bool carrier) {
    if (carrier) {
      ++busy;
      consecutive = 0;
    } else
      ++consecutive;
    return consecutive >= 5;
  }
};

enum class Action { Ignore, Armed, Denied, Send, Cancelled };
struct Gate {
  bool refresh = false;
  uint64_t until = 0, next = 0;
  Action input(const char *line, uint64_t now) {
    if (!strcmp(line, "CANCEL")) {
      until = 0;
      return Action::Cancelled;
    }
    if (!strcmp(line, "ARM ECO50") || !strcmp(line, "ARM REFRESH")) {
      refresh = !strcmp(line, "ARM REFRESH");
      if (now < next)
        return Action::Denied;
      until = now + 15000;
      return Action::Armed;
    }
    if (!strcmp(line, "SEND ECO50") || !strcmp(line, "REFRESH")) {
      bool ok =
          until > now && now >= next && refresh == !strcmp(line, "REFRESH");
      until = 0;
      if (!ok)
        return Action::Denied;
      next = now + 60000;
      return Action::Send;
    }
    until = 0;
    return Action::Ignore;
  }
};

// A USB line must match exactly. Never execute the prefix of truncated input.
struct Line {
  char text[12]{};
  unsigned length = 0;
  bool discard = false;
  bool push(char c) {
    if (c == '\r' || c == '\n') {
      bool ready = !discard && length;
      text[length] = 0;
      length = 0;
      discard = false;
      return ready;
    }
    if (c < 32 || c > 126 || length >= sizeof text - 1)
      discard = true;
    else if (!discard)
      text[length++] = c;
    return false;
  }
};

enum class Result { Busy, Fault, Timeout, Sent };
// All register access runs on the existing radio loop. The packet engine is
// limited to exactly 96 bytes, even if the software stalls during transmission.
template <class Radio> Result transmit(Radio &radio, const Frame &frame) {
  uint8_t packet[packetSize];
  encode(packet, frame);
  if (!radio.clear())
    return Result::Busy;
  if (!radio.prepare())
    return Result::Fault;
  constexpr unsigned first = 56;
  if (!radio.write(packet, first) || !radio.start())
    return Result::Fault;
  const uint32_t start = radio.clockMs();
  bool filled = false;
  while (uint32_t(radio.clockMs() - start) < 115) {
    int n = radio.queued();
    if (n < 0 || n > 64)
      return Result::Fault;
    if (!filled && n <= 20) {
      if (!n || !radio.write(packet + first, packetSize - first))
        return Result::Fault;
      filled = true;
    } else if (filled && !n && radio.idle())
      return Result::Sent;
    radio.wait();
  }
  return Result::Timeout;
}
template <class Radio> Result run(Radio &radio, const Frame &frame = request) {
  Result result = transmit(radio, frame);
  if (result != Result::Busy && !radio.restore())
    return Result::Fault;
  return result;
}
} // namespace ecoTest
