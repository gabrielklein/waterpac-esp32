#pragma once
#include <stdint.h>

// Raw 9600 symbols/s. A Manchester pair 10 encodes 1, 01 encodes 0.
struct DecodeStatus {
  const char *reason = "";
  int offset = -1;
  bool fail(const char *why, int pos = -1) {
    reason = why;
    offset = pos;
    return false;
  }
};

struct FL {
  uint32_t window = 0;
  uint8_t data[48] = {};
  unsigned n = 0, bits = 0, length = 0;
  unsigned invalid = 0;
  void reset() { window = n = bits = length = 0; }
  bool push(uint8_t byte) {
    for (int i = 7; i >= 0; --i) {
      window = (window << 1) | ((byte >> i) & 1);
      if (!n) {
        if (window == 0x656965a5UL) {
          n = 2;
          data[0] = 0x46;
          data[1] = 0x4c;
        }
        continue;
      }
      if (++bits & 1)
        continue;
      unsigned pair = window & 3;
      if (pair != 1 && pair != 2) {
        ++invalid;
        reset();
        continue;
      }
      data[n] = (data[n] << 1) | (pair == 2);
      if (bits != 16)
        continue;
      bits = 0;
      if (++n == 3) {
        length = data[2] + 3;
        if (length != 24 && length != 44 && length != 48) {
          ++invalid;
          reset();
          continue;
        }
      }
      if (n == length) {
        if (data[n - 1] == 0x77)
          return true;
        ++invalid;
        reset();
      }
    }
    return false;
  }
  bool temperatures(int16_t *out) const {
    DecodeStatus status;
    return temperatures(out, status);
  }
  bool temperatures(int16_t *out, DecodeStatus &status) const {
    if (length != 44 && length != 48)
      return false;
    const uint8_t ids[] = {0x61, 0x64, 0x6f, 0x73, 0x65};
    unsigned found = 0;
    for (unsigned i = 8; i < length - 4; i += 4) {
      for (int j = 0; j < 5; ++j) {
        if (data[i] != ids[j])
          continue;
        unsigned a = data[i + 1], b = data[i + 2], f = data[i + 3];
        if (found & (1 << j)) return status.fail("Duplicate sensor", i);
        if (a > 127 || b > 127)
          return status.fail("Invalid sensor byte", i + (a > 127 ? 1 : 2));
        if (f > 3) return status.fail("Unknown sensor flags", i + 3);
        out[j] = int16_t((a << 8) | b | ((f & 1) << 15) | ((f & 2) << 6));
        found |= 1 << j;
      }
    }
    return found == 31 || status.fail("Missing sensor");
  }
};
