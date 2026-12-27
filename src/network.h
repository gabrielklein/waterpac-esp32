#pragma once
#include "boiler.h"
#include <Arduino.h>
struct Reading : Measurement {
  unsigned frames, replies, bursts, invalid, overflow, faults;
  bool online;
  Command command;
  OperatingHours hours;
  FrameDumps dumps;
};
struct Network {
  char address[45];
  bool rotate;
};
inline uint64_t nowMs() { return esp_timer_get_time() / 1000; }
void startNetwork();
Network publishReading(const Reading &reading);

waterpac::Selection radioSelection();
void discoverRadio(uint32_t ids, unsigned length, bool decoded, uint64_t now);
