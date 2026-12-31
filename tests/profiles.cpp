#include "../src/boiler.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace waterpac;
static FL parse(const char *hex) {
  FL f;
  while (*hex) {
    unsigned v;
    assert(f.length < 48 && sscanf(hex, "%2x", &v) == 1);
    f.data[f.length++] = v;
    hex += 2;
  }
  return f;
}
int main() {
  auto request = parse("464C150060A1A207464832007001000074000000B1B21877");
  auto reply = parse("464C2D0060B1B208450000006F021D0061007F006400080265012F007"
                     "600471D730070007E30000077017A00A1A24D77");
  assert(pairId(request) == original && pairId(reply) == original);
  {
    FrameDumps dumps;
    Measurement probe;
    DecodeStatus status;
    auto bad = reply;
    bad.data[15] = 4;
    assert(!probe.decode(bad, 100, original, status) && status.offset == 15);
    dumps.store(bad, 100, status);
    Command cmd;
    auto broken = request;
    broken.data[16] = 0;
    assert(!cmd.decode(broken, 101, original, status) && status.offset == 16);
    dumps.store(broken, 101, status);
    assert(dumps.remoteRejected == 1 && !cmd.received && dumps.remote[16] == 0);
    assert(cmd.decode(request, 102, original, status));
    dumps.store(request, 102, status);
    assert(!*dumps.remoteStatus.reason && dumps.remoteReceived == 102);
    assert(dumps.rejected == 1 && dumps.boilerReceived == 100);
    assert(!memcmp(dumps.boiler, bad.data, 48) && !probe.measured);
    bad = reply;
    bad.data[12] = 0;
    assert(!probe.decode(bad, 102, original, status) && !strcmp(status.reason, "Missing sensor"));
    bad.data[12] = 0x61;
    assert(!probe.decode(bad, 103, original, status) && status.offset == 16);
    bad.data[7] = 9;
    assert(!probe.decode(bad, 104, original, status) && status.offset == 7);
    assert(probe.decode(reply, 105, original, status));
    dumps.store(reply, 105, status);
    assert(dumps.rejected == 1 && !*dumps.status.reason && dumps.boilerReceived == 105);
  }
  // Captured 44-byte reply with replacement IDs and recalculated XOR.
  {
    auto reordered = parse("464C290060B1B2086F01720261000E026400250265003702450000007600473B730011027E300000A1A26977");
    Measurement sample;
    OperatingHours hours;
    assert(sample.update(reordered, 10, 0xa1a2b1b2));
    const int16_t expected[] = {142, 165, 498, 145, 183};
    assert(!memcmp(sample.temps, expected, sizeof expected) && sample.state == 0);
    hours.observe(reordered, 10);
    assert(hours.hp.hours == 9147);
    reordered.data[25] = 9;
    assert(sample.update(reordered, 11, 0xa1a2b1b2) && sample.state == 9);
    reordered.data[36] = 0x45;
    assert(!sample.update(reordered, 12, 0xa1a2b1b2));
    reordered.data[36] = reordered.data[24] = 0;
    assert(!sample.update(reordered, 13, 0xa1a2b1b2) && sample.measured == 11);
  }
  // Synthetic IDs for offline routing tests only.
  const uint32_t other = 0x11223344;
  request.data[5] = reply.data[44] = 0x11;
  request.data[6] = reply.data[45] = 0x22;
  request.data[20] = reply.data[5] = 0x33;
  request.data[21] = reply.data[6] = 0x44;
  assert(pairId(request) == other && pairId(reply) == other);
  Command c;
  Measurement m;
  assert(!c.update(request, 100) && !m.update(reply, 200));
  assert(c.update(request, 100, other) && m.update(reply, 200, other));
  assert(!c.update(request, 300, 0) && !m.update(reply, 300, 0));
  assert(c.received == 100 && m.measured == 200);
  Discovery d;
  d.observe(original, 24, false, 100);
  d.observe(other, 48, true, 200);
  assert(!d.list[0].exchanges);
  d.observe(other, 24, true, 210);
  d.observe(original, 44, true, 220);
  d.observe(other, 48, true, 310);
  assert(d.list[0].length == 44 && d.list[1].length == 48);
  assert(d.list[1].exchanges == 1 && d.list[0].exchanges == 1);
  d.observe(other, 48, true, 320);
  d.observe(other, 24, false, 400);
  d.observe(other, 48, true, 901);
  assert(d.list[1].exchanges == 1);
  assert(!restore(0, true).ids);
  Selection local{original, Control};
  assert(canSelect({other, Sensors48}, local, true, d, 950));
  assert(!canSelect({other, Sensors44}, local, true, d, 950));
  assert(!canSelect({other, Control}, local, true, d, 950));
  assert(!canSelect({other, Raw}, local, true, d, 800000));
  assert(!canSelect({original, Control}, local, false, d, 950));
  for (bool board : {false, true}) {
    for (auto id : {original, other}) {
      for (auto profile : {Raw, Sensors44, Sensors48, Control}) {
        Selection s{id, profile};
        auto r = restore(s.encode(), board);
        assert(!s.maySend() && !r.maySend());
        if (profile != Control)
          assert(r.ids == id && r.profile == profile);
        else if (!r.maySend())
          assert(!r.ids);
      }
    }
  }
  puts("Radio routing, discovery, saved profiles and control restrictions OK");
}
