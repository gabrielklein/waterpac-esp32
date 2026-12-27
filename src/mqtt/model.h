#pragma once
#include "../telemetry.h"
#include <stdint.h>
#include <string.h>

namespace boilerMqtt {
struct Config {
  uint32_t version = 1;
  uint16_t port = 1883;
  uint8_t enabled = 0, tls = 0, state = 1, text = 1, raw = 1, individual = 0,
          discovery = 0;
  char host[129]{}, root[97]{}, user[65]{}, password[129]{}, ca[3073]{};
  char ntp[129] = "pool.ntp.org";
};
inline bool hostname(const char *s) {
  if (!*s)
    return false;
  for (; *s; ++s)
    if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') ||
          (*s >= '0' && *s <= '9') || *s == '.' || *s == '-'))
      return false;
  return true;
}
inline bool valid(const Config &c) {
  if (c.version != 1 || !c.port || c.enabled > 1 || c.tls > 1 || c.state > 1 ||
      c.text > 1 || c.raw > 1 || c.individual > 1 || c.discovery > 1 ||
      c.host[128] || c.root[96] || c.user[64] || c.password[128] ||
      c.ca[3072] || c.ntp[128])
    return false;
  if (((c.enabled || *c.host) && !hostname(c.host)) ||
      ((c.tls || *c.ntp) && !hostname(c.ntp)) || (c.discovery && !c.state) ||
      (*c.password && !*c.user))
    return false;
  if (!*c.root || c.root[strlen(c.root) - 1] == '/')
    return false;
  for (const auto *p = c.root; *p; p++)
    if (*p < 33 || *p > 126 || strchr("+#\"\\", *p))
      return false;
  return !*c.ca || (strstr(c.ca, "-----BEGIN CERTIFICATE-----") &&
                    strstr(c.ca, "-----END CERTIFICATE-----"));
}
inline bool changedBroker(const Config &a, const Config &b) {
  return strcmp(a.host, b.host) || a.port != b.port || a.tls != b.tls;
}

struct Sample {
  Command command;
  Measurement reading;
  OperatingHours hours;
  uint8_t bytes[48]{};
  unsigned length = 0;
};
inline void jsonState(const Sample &s, uint64_t now, char (&out)[900]) {
  const auto &m = s.reading;
  char hours[128];
  describeHours(hours, s.hours, now);
  char meta[460], temps[84] = "null", age[16] = "null";
  describe(meta, sizeof meta, s.command, m, now);
  if (m.measured) {
    snprintf(temps, sizeof temps, "[%.1f,%.1f,%.1f,%.1f,%.1f]",
             m.temps[0] / 10., m.temps[1] / 10., m.temps[2] / 10.,
             m.temps[3] / 10., m.temps[4] / 10.);
    snprintf(age, sizeof age, "%u", unsigned((now - m.measured) / 1000));
  }
  snprintf(out, sizeof out,
           R"({"source":"CC1101","uptime_s":%u,"age":%s,"values":%s,%s%s})",
           unsigned(now / 1000), age, temps, meta, hours);
}
struct Entity {
  const char *key, *name, *expression;
  int mask;
};
static const Entity entities[] = {
    {"t01", "Inlet air", "values[0]", 0},
    {"t02", "Lower evaporator", "values[1]", 0},
    {"t03", "Tank water", "values[2]", 0},
    {"t04", "Upper evaporator", "values[3]", 0},
    {"t05", "Compressor outlet", "values[4]", 0},
    {"mode", "Mode", "command.mode", 0},
    {"target", "Setpoint", "command.target", 0},
    {"compressor", "Compressor", "equipment.compressor", Compressor},
    {"fan", "Fan", "equipment.fan", Fan},
    {"electric", "Electric heater", "equipment.electric", Electric},
    {"external", "Boiler request", "equipment.external", External}};
inline bool discoveryPayload(char (&out)[900], const Entity &e, const char *id,
                             const char *root) {
  bool command = !strncmp(e.expression, "command.", 8);
  const char *units =
      e.mask ? ",\"payload_on\":\"True\",\"payload_off\":\"False\""
      : !strcmp(e.key, "mode")
          ? ""
          : ",\"device_class\":\"temperature\",\"unit_of_measurement\":\"°C\"";
  int n = snprintf(
      out, sizeof out,
      R"({"name":"%s","unique_id":"%s_%s","device":{"identifiers":["%s"],"name":"Atlantic Boiler"},"state_topic":"%s/state","availability_topic":"%s/availability","expire_after":%u,"value_template":"{{ value_json.%s if not value_json.%s else none }}"%s})",
      e.name, id, e.key, id, root, root, unsigned(maxReadingAgeSeconds), e.expression,
      command ? "command_stale" : "stale", units);
  return n > 0 && size_t(n) < sizeof out;
}
template <class Emit>
void outputs(const Config &cfg, const Sample &s, uint64_t now, bool live,
             Emit emit) {
  if (!live)
    return;
  char buf[900];
  if (cfg.state) {
    jsonState(s, now, buf);
    emit("state", buf);
  }
  if (cfg.raw && s.length) {
    char frame[97];
    encodeHex(s.bytes, s.length, frame);
    emit("raw", frame);
  }
  bool cmd = fresh(s.command.received, now);
  bool reply = fresh(s.reading.measured, now);
  if (cmd && cfg.text) {
    if (s.command.name()[0] != '?')
      emit("mode", s.command.name());
    if (s.command.knownTarget()) {
      snprintf(buf, sizeof buf, "%u", s.command.target);
      emit("target", buf);
    }
  }
  if (!reply)
    return;
  if (cfg.text) {
    snprintf(buf, sizeof buf, "%.1f", s.reading.temps[2] / 10.);
    emit("water", buf);
    snprintf(buf, sizeof buf, "%u", s.reading.state);
    emit("equipment", buf);
    // Only the counter updated by this fresh heater reply belongs on its topic.
    if (s.length == 44 || s.length == 48) {
      auto publishHours = [&](const char *key, const HourCounter &counter) {
        if (counter.received != s.reading.measured) return;
        snprintf(buf, sizeof buf, "%u", unsigned(counter.hours));
        emit(key, buf);
      };
      publishHours("hp_hours", s.hours.hp);
      publishHours("electric_hours", s.hours.electric);
    }
  }
  if (cfg.individual) {
    for (int i = 0; i < 5; i++) {
      snprintf(buf, sizeof buf, "%.1f", s.reading.temps[i] / 10.);
      emit(entities[i].key, buf);
    }
    for (const auto &e : entities)
      if (e.mask)
        emit(e.key, (s.reading.state & e.mask) ? "ON" : "OFF");
  }
}
} // namespace boilerMqtt
