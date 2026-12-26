#pragma once
#include "fl.h"

namespace waterpac {
constexpr uint32_t original = 0xa1a2b1b2;
enum Profile : uint8_t { Raw, Sensors44, Sensors48, Control };
struct Selection {
  uint32_t ids;
  Profile profile;
  bool accepts(unsigned length) const {
    return ids && (length == 24 || (length == 44 && profile != Sensors48) ||
                   (length == 48 && profile != Sensors44));
  }
  bool maySend() const { return false; }
  uint64_t encode() const {
    return (uint64_t(0x575001) << 40) | (uint64_t(profile) << 32) | ids;
  }
};
inline bool validIds(uint32_t ids) {
  return (ids >> 16) && (ids & 0xffff) && (ids >> 16) != (ids & 0xffff);
}
inline Selection restore(uint64_t stored, bool /*originalUnit*/) {
  const uint32_t ids = uint32_t(stored);
  const auto profile = Profile(uint8_t(stored >> 32));
  if ((stored >> 40) != 0x575001 || !validIds(ids) || profile >= Control)
    return {0, Raw};
  return {ids, profile};
}
// Canonical ID order is defined by position in the 24-byte request.
// A reply reverses the two fields. Neither value is a serial number.
inline uint32_t pairId(const FL &f) {
  const auto n = f.length;
  const auto *b = f.data;
  if ((n != 24 && n != 44 && n != 48) || b[0] != 0x46 || b[1] != 0x4c ||
      b[2] + 3u != n || b[3] != 0 || b[4] != 0x60 || b[n - 1] != 0x77)
    return 0;
  const uint32_t a = (b[5] << 8) | b[6], z = (b[n - 4] << 8) | b[n - 3];
  const uint32_t ids = n == 24 ? (a << 16) | z : (z << 16) | a;
  return validIds(ids) ? ids : 0;
}
struct Candidate {
  uint32_t ids = 0;
  uint64_t request = 0, seen = 0;
  unsigned exchanges = 0, length = 0;
  bool decoded = false, normalRequest = false;
  uint64_t touched() const { return request > seen ? request : seen; }
};
struct Discovery {
  Candidate list[8]{};
  void observe(uint32_t ids, unsigned length, bool decoded, uint64_t now) {
    if (!ids)
      return;
    Candidate *match = nullptr, *oldest = list;
    for (auto &item : list) {
      if (item.ids == ids)
        match = &item;
      if (item.touched() < oldest->touched())
        oldest = &item;
    }
    if (length == 24) {
      if (!match) {
        match = oldest;
        *match = Candidate{};
        match->ids = ids;
      }
      match->normalRequest = decoded;
      match->request = now;
    } else if (match && match->request && now >= match->request &&
               now - match->request <= 500) {
      match->request = 0;
      match->seen = now;
      match->length = length;
      match->decoded = decoded && match->normalRequest;
      ++match->exchanges;
    }
  }
};
inline bool canSelect(Selection next, Selection current, bool originalUnit,
                      const Discovery &discovery, uint64_t now) {
  if (!restore(next.encode(), originalUnit).ids)
    return false;
  if (next.ids == original && originalUnit && next.profile == Control)
    return true;
  if (next.ids == current.ids &&
      (next.profile == Raw || next.profile == current.profile))
    return true;
  for (const auto &item : discovery.list)
    if (item.ids == next.ids && item.seen && now >= item.seen &&
        (now - item.seen) / 1000 <= 720 &&
        (next.profile == Raw || (item.decoded && next.accepts(item.length))))
      return true;
  return false;
}
} // namespace waterpac
