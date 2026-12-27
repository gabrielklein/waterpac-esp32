#include "../src/mqtt/model.h"
#include <cassert>
#include <map>
#include <string>
using namespace boilerMqtt;
int main() {
  Config c;
  strcpy(c.root, "/sensors/boiler");
  assert(!c.enabled && c.port == 1883 && valid(c));
  c.enabled = 1;
  assert(!valid(c));
  strcpy(c.host, "mqtt.local");
  assert(valid(c));
  Config test = c;
  for (auto bad : {"", "a/", "a+", "a#", "a b", "ab\"", "ab\\"}) {
    strcpy(test.root, bad);
    assert(!valid(test));
  }
  test = c;
  test.tls = 1;
  assert(changedBroker(test, c));
  test.ntp[0] = 0;
  assert(!valid(test));
  test = c;
  test.state = 0;
  test.discovery = 1;
  assert(!valid(test));
  test = c;
  strcpy(test.host, "mqtt://test");
  assert(!valid(test));
  test = c;
  test.port = 0;
  assert(!valid(test));
  test = c;
  strcpy(test.password, "secret");
  assert(!valid(test));
  test = c;
  memset(test.host, 'x', sizeof test.host);
  assert(!valid(test));
  Sample s;
  std::map<std::string, std::string> msgs;
  auto emit = [&](const char *k, const char *v) { msgs[k] = v; };
  outputs(c, s, 1000, false, emit);
  assert(msgs.empty());
  char empty[900];
  jsonState(s,1000,empty);
  puts(empty);
  s.command.received = 1000;
  s.command.mode = 0x38;
  s.command.target = 62;
  s.reading.measured = 1200;
  s.reading.temps[2] = 503;
  s.reading.temps[3] = -16;
  s.reading.state = 13;
  s.length = 3;
  s.bytes[0] = 0x46;
  s.bytes[1] = 0x4c;
  s.bytes[2] = 0;
  c.individual = 1;
  outputs(c, s, 1500, true, emit);
  assert(msgs["mode"] == "Boost" && msgs["target"] == "62" &&
         msgs["water"] == "50.3" && msgs["t04"] == "-1.6");
  assert(msgs["compressor"] == "ON" && msgs["fan"] == "ON" &&
         msgs["external"] == "OFF");
  assert(msgs["raw"] == "464C00");
  puts(msgs["state"].c_str());
  msgs.clear();
  assert(fresh(1000, 601000));
  assert(fresh(1000, 721000));
  assert(!fresh(1000, 722000));
  for (unsigned minute=1;minute<=15;minute++) {
    outputs(c,s,1500+minute*60000,false,emit);
    assert(msgs.empty());
  }
  c.raw = 0;
  outputs(c, s, 721000, true, emit);
  assert(msgs.count("water") && msgs.count("target"));
  msgs.clear();
  outputs(c, s, 722000, true, emit);
  assert(msgs.count("water") && !msgs.count("target"));
  assert(msgs["state"].find("\"command_stale\":true") != std::string::npos);
  assert(msgs["state"].find("\"stale\":false") != std::string::npos);
  msgs.clear();
  outputs(c, s, 722200, true, emit);
  assert(msgs.size() == 1);
  puts(msgs["state"].c_str());
  msgs.clear();
  // Check both reply lengths and alternate selectors as on the HP 270 CH.
  FL frame;
  auto replyHours = [&](unsigned len, unsigned selector, unsigned high,
                        unsigned low, uint64_t now) {
    frame.length = s.length = len;
    auto *b = frame.data;
    b[28] = 0x76;
    b[29] = selector;
    b[30] = high;
    b[31] = low;
    b[len - 2] = 0;
    for (unsigned i = 3; i < len - 2; ++i)
      b[len - 2] ^= b[i];
    s.reading.measured = now;
    s.hours.observe(frame, now);
    msgs.clear();
    outputs(c, s, now, true, emit);
  };
  auto noTotals = [&]() {
    assert(!msgs.count("hp_hours") && !msgs.count("electric_hours"));
  };
  replyHours(44, 0, 0x47, 0x18, 10000);
  assert(msgs.at("hp_hours") == "9112" && !msgs.count("electric_hours"));
  replyHours(48, 1, 3, 0x36, 12000);
  assert(msgs.at("electric_hours") == "438" && !msgs.count("hp_hours"));
  replyHours(48, 0, 0x47, 0x22, 13000);
  assert(msgs.at("hp_hours") == "9122" && !msgs.count("electric_hours"));
  msgs.clear();
  outputs(c, s, 13000 + 720000, true, emit);
  assert(msgs.at("hp_hours") == "9122" && !msgs.count("electric_hours"));
  msgs.clear();
  outputs(c, s, 13000 + 721000, true, emit);
  noTotals();
  msgs.clear();
  outputs(c, s, 13500, false, emit);
  assert(msgs.empty());
  s.length = 24;
  outputs(c, s, 13500, true, emit);
  noTotals();
  replyHours(48, 2, 0, 0, 14000);
  noTotals();
  replyHours(48, 2, 0, 0, 813000);
  noTotals();
  puts(msgs.at("state").c_str());
  frame.data[29] = 1; // Invalid XOR.
  s.hours.observe(frame, 814000);
  replyHours(48, 0, 128, 0, 815000);
  replyHours(48, 1, 0, 128, 816000);
  frame.data[32] = 0x76; // Ambiguous duplicate.
  replyHours(48, 1, 0, 0, 817000);
  assert(s.hours.hp.received == 13000 && s.hours.electric.received == 12000);
  frame.data[32] = 0;
  replyHours(48, 1, 0, 0, 818000);
  assert(msgs.at("electric_hours") == "0");
  c.text = 0;
  replyHours(48, 0, 0x47, 0x22, 819000);
  assert(!msgs.count("hp_hours"));
  msgs.clear();
  c.text = c.state = c.individual = c.raw = 0;
  outputs(c, s, 1500, true, emit);
  assert(msgs.empty());
  for (auto &e : entities) {
    char body[900];
    assert(discoveryPayload(body, e, "boiler-test", c.root));
    puts(body);
  }
}
