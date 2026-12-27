#pragma once
#include "../boiler.h"
#include <Preferences.h>
#include <WebServer.h>

namespace boilerMqtt {
void initQueue();
void begin(Preferences &prefs);
void station(bool ready);
void capture(const Command &command, const Measurement &reading,
             const OperatingHours &hours, const uint8_t *bytes, unsigned length);
void settings(WebServer &http, Preferences &prefs, bool post);
} // namespace boilerMqtt
