#pragma once
#include <stdint.h>

// LCD palette in RGB565. The boiler reports tenths of a degree Celsius.
inline uint16_t waterColor(int16_t tenths) {
  struct Stop {
    int temperature, red, green, blue;
  };
  static constexpr Stop stops[] = {{300, 7, 32, 31},
                                   {400, 3, 57, 31},
                                   {500, 31, 58, 6},
                                   {550, 31, 34, 3},
                                   {600, 31, 10, 7}};
  if (tenths < stops[0].temperature)
    tenths = stops[0].temperature;
  const Stop *low = stops;
  for (const auto &high : stops) {
    if (high.temperature == low->temperature)
      continue;
    if (tenths <= high.temperature) {
      const int span = high.temperature - low->temperature;
      const int offset = tenths - low->temperature;
      auto mix = [=](int a, int b) {
        return (a * (span - offset) + b * offset + span / 2) / span;
      };
      return (mix(low->red, high.red) << 11) |
             (mix(low->green, high.green) << 5) | mix(low->blue, high.blue);
    }
    low = &high;
  }
  return (low->red << 11) | (low->green << 5) | low->blue;
}
