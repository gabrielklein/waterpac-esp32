#pragma once
#include "radio_profiles.h"
#include <string.h>

template <size_t N>
inline void encodeHex(const uint8_t *data, unsigned length, char (&out)[N]) {
  static const char digits[] = "0123456789ABCDEF";
  unsigned n = 0;
  for (unsigned i = 0; i < length && n + 2 < N; ++i) {
    out[n++] = digits[data[i] >> 4];
    out[n++] = digits[data[i] & 15];
  }
  out[n] = 0;
}

// Retain the complete FL bytes, including fields we do not yet interpret.
struct FrameDumps {
  uint8_t remote[24]{}, boiler[48]{};
  uint64_t remoteReceived = 0;
  DecodeStatus remoteStatus;
  unsigned remoteRejected = 0;
  unsigned boilerLength = 0;
  uint64_t boilerReceived = 0;
  DecodeStatus status;
  unsigned rejected = 0;
  void store(const FL &f, uint64_t now = 0, DecodeStatus result = {}) {
    if (f.length == sizeof remote) {
      memcpy(remote, f.data, f.length);
      remoteReceived = now;
      remoteStatus = result;
      if (*result.reason) ++remoteRejected;
    } else if (f.length == 44 || f.length == 48) {
      memcpy(boiler, f.data, f.length);
      boilerLength = f.length;
      boilerReceived = now;
      status = result;
      if (*status.reason) ++rejected;
    }
  }
};

// At rest, the remote polls every ten minutes. Allow two minutes of jitter.
// Match the age in whole seconds shown by the UI.
constexpr uint64_t maxReadingAgeSeconds = 12 * 60;
inline bool fresh(uint64_t stamp, uint64_t now) {
  return stamp && now >= stamp && (now - stamp) / 1000 <= maxReadingAgeSeconds;
}

// The original installation is the default for standalone decoders.
struct Command {
  uint8_t lastAutoTarget = 0;
  uint64_t received = 0;
  uint8_t mode = 0, target = 0, selector = 0, level = 0;
  const char *name() const {
    switch (mode) {
    case 0x30:
      return "Auto";
    case 0x38:
      return "Boost";
    case 0x48:
      return "Eco";
    default:
      return "?";
    }
  }
  // Some older captures carry 0x0c here, with no known setpoint.
  static bool validTarget(uint8_t mode, uint8_t target) {
    return (mode == 0x30 && target >= 50 && target <= 62) ||
           (mode == 0x48 && target >= 40 && target <= 55) ||
           (mode == 0x38 && target == 62);
  }
  bool knownTarget() const { return validTarget(mode, target); }
  const char *test() const {
    switch (selector) {
    case 0:
      return "-";
    case 1:
      return "P1";
    case 2:
      return "P2";
    case 3:
      return "P3";
    case 5:
      return "P4";
    default:
      return "?";
    }
  }
  const char *setting() const {
    if (!selector || selector == 4 || selector > 5)
      return "?";
    if (!level)
      return "OFF";
    if (level == 100)
      return selector == 2 ? "HI" : "ON";
    return selector == 2 && level == 50 ? "LO" : "?";
  }
  bool update(const FL &f, uint64_t now, uint32_t ids = waterpac::original) {
    DecodeStatus status;
    return decode(f, now, ids, status);
  }
  bool decode(const FL &f, uint64_t now, uint32_t ids, DecodeStatus &status) {
    status = {};
    const auto *b = f.data;
    if (f.length != 24) return status.fail("Unexpected length", 2);
    if (!ids || waterpac::pairId(f) != ids) return status.fail("Unknown pair");
    if (b[7] != 7 || b[8] != 0x46)
      return status.fail("Unexpected header", b[7] != 7 ? 7 : 8);
    if (b[12] != 0x70 || b[16] != 0x74)
      return status.fail("Unexpected command field", b[12] != 0x70 ? 12 : 16);
    received = now;
    mode = b[9];
    target = b[10];
    selector = b[17];
    level = b[19];
    if (mode == 0x30 && knownTarget() && !selector)
      lastAutoTarget = target;
    return true;
  }
};

struct HourCounter {
  uint64_t received = 0;
  uint16_t hours = 0;
};

struct OperatingHours {
  HourCounter hp, electric;

  // Called only for decoded replies from the selected pair. One selector per
  // frame. A missing or unknown selector must not clear a previous total.
  void observe(const FL &f, uint64_t now) {
    if (f.length != 44 && f.length != 48)
      return;
    const auto *b = f.data;
    uint8_t check = 0;
    for (unsigned i = 3; i < f.length - 1; ++i)
      check ^= b[i];
    if (check)
      return;
    const uint8_t *record = nullptr;
    for (unsigned i = 8; i < f.length - 4; i += 4) {
      if (b[i] != 0x76)
        continue;
      if (record)
        return;
      record = b + i;
    }
    if (!record || record[1] > 1 || record[2] > 127 || record[3] > 127)
      return;
    HourCounter &counter = record[1] == 0 ? hp : electric;
    counter.hours = (record[2] << 7) | record[3];
    counter.received = now;
  }
};

enum Equipment {
  Compressor = 1,
  PossibleHighSpeed = 2,
  Electric = 4,
  Fan = 8,
  External = 16
};
struct Measurement {
  uint64_t measured = 0;
  int16_t temps[5] = {};
  uint8_t state = 0;
  bool update(const FL &f, uint64_t now, uint32_t ids = waterpac::original) {
    DecodeStatus status;
    return decode(f, now, ids, status);
  }
  bool decode(const FL &f, uint64_t now, uint32_t ids, DecodeStatus &status) {
    status = {};
    const auto *b = f.data;
    int16_t next[5];
    if (f.length != 44 && f.length != 48) return status.fail("Unexpected length", 2);
    if (!ids || waterpac::pairId(f) != ids) return status.fail("Unknown pair");
    if (b[7] != 8) return status.fail("Unexpected header", 7);
    unsigned equipment = 0;
    for (unsigned i = 8; i < f.length - 4; i += 4) {
      if (b[i] != 0x45) continue;
      if (equipment) return status.fail("Duplicate equipment record", i);
      equipment = i;
    }
    if (!equipment) return status.fail("Missing equipment record");
    if (!f.temperatures(next, status)) return false;
    memcpy(temps, next, sizeof next);
    state = b[equipment + 1];
    measured = now;
    return true;
  }
};
