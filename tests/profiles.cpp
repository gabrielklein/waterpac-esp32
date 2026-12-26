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
