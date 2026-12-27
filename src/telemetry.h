#pragma once
#include "boiler.h"
#include <stdio.h>

inline void describe(char *out, size_t size, const Command &c,
                     const Measurement &m, uint64_t now) {
  char command[230] = "null", state[180] = "null", target[8] = "null";
  if (c.received) {
    if (c.knownTarget())
      snprintf(target, sizeof target, "%u", c.target);
    snprintf(
        command, sizeof command,
        R"({"mode":"%s","code":%u,"target":%s,"raw_target":%u,"age":%u,"test":"%s","setting":"%s","selector":%u,"level":%u})",
        c.name(), c.mode, target, c.target, unsigned((now - c.received) / 1000),
        c.test(), c.setting(), c.selector, c.level);
  }
  if (m.measured) {
    auto flag = [&](int mask) { return m.state & mask ? "true" : "false"; };
    snprintf(
        state, sizeof state,
        R"({"raw":%u,"compressor":%s,"fan":%s,"electric":%s,"external":%s,"possible_high_speed":%s})",
        m.state, flag(Compressor), flag(Fan), flag(Electric), flag(External),
        flag(PossibleHighSpeed));
  }
  snprintf(out, size,
           R"("command":%s,"equipment":%s,"stale":%s,"command_stale":%s)",
           command, state, fresh(m.measured, now) ? "false" : "true",
           fresh(c.received, now) ? "false" : "true");
}

inline void describeHours(char (&out)[128], const OperatingHours &hours,
                          uint64_t now) {
  auto format = [now](char (&part)[64], const char *key, const HourCounter &c) {
    if (c.received)
      snprintf(part, sizeof part, R"(,"%s_hours":%u,"%s_hours_age":%u)", key,
               unsigned(c.hours), key, unsigned((now - c.received) / 1000));
    else
      snprintf(part, sizeof part, R"(,"%s_hours":null,"%s_hours_age":null)", key, key);
  };
  char hp[64], electric[64];
  format(hp, "hp", hours.hp);
  format(electric, "electric", hours.electric);
  snprintf(out, sizeof out, "%s%s", hp, electric);
}

inline void describeDumps(char (&out)[200], const FrameDumps &d) {
  char request[49], response[97];
  encodeHex(d.remote, d.remote[0] ? sizeof d.remote : 0, request);
  encodeHex(d.boiler, d.boilerLength, response);
  snprintf(out, sizeof out, R"(,"remote_hex":"%s","boiler_hex":"%s")", request,
           response);
}

template <class T> struct HistoryRing {
  static constexpr unsigned limit = 60;
  T samples[limit];
  unsigned count = 0, head = 0;
  void append(const T &m) {
    samples[head] = m;
    head = (head + 1) % limit;
    if (count < limit)
      ++count;
  }
  const T &recent(unsigned i) const {
    return samples[(head + limit - 1 - i) % limit];
  }
};

struct History : HistoryRing<Measurement> {
  HistoryRing<Command> commands;
  // Merge before rounding ages: a reply often follows a command by only 100 ms.
  bool nextCommand(unsigned cmd, unsigned response) const {
    return cmd < commands.count &&
           (response >= count ||
            commands.recent(cmd).received > recent(response).measured);
  }
};
