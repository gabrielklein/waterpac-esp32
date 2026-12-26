# WaterPAC

Monitor an Atlantic heat-pump water heater with an ESP32 and an 868 MHz CC1101. WaterPAC listens to exchanges between the heater and its remote, shows tank temperature on the built-in display and publishes readings to an optional MQTT broker.

**[Build and setup guide](index.md)** · [Hardware photos](index.md#hardware-photos) · [MQTT reference in French](MQTT.md) · [ESP32 pinout](Hardware/Pinout-Tenstar.svg) · [CC1101 pinout](Hardware/Pinout-CC1101.svg)

[![WaterPAC display showing 44.7 °C tank temperature and four inactive equipment indicators](docs/photos/waterpac-display.jpg)](docs/photos/waterpac-display.jpg)

## What you can see

- Tank temperature, five sensor readings and the age of the last reply
- Heat pump, fan, electric heater and external demand indicators
- Remote commands and heater replies in a shared history, with hex dumps for diagnostics
- A local web interface in English, French, Italian and German
- Optional MQTT publishing with TLS and Home Assistant discovery

## Web interface

These screenshots show the English interface with simulated readings and example device IDs. Select an image to see it at full size.

| Dashboard | MQTT settings |
| --- | --- |
| [![Dashboard showing 52 °C tank water and an Auto target of 55 °C](docs/screenshots/dashboard.png)](docs/screenshots/dashboard.png) | [![MQTT settings with TLS and Home Assistant discovery enabled](docs/screenshots/mqtt.png)](docs/screenshots/mqtt.png) |

**Diagnostics history** shows remote commands alongside heater replies.

![History showing the remote setpoint, tank temperature and active equipment](docs/screenshots/history.png)

## Compatibility

Developed using an Atlantic HP 270 CH and a Tenstar T-Display ESP32 with 16 MB flash. The public firmware is **receive-only**. It starts in Raw mode on a fresh board. Decoding is available for recognized 44-byte and 48-byte replies.

Other models may use different frequencies, formats or sensor assignments. Compare readings with the remote before relying on them. If reporting a new model, include its reference, the reply length and which readings you verified. Redact device IDs and network details.

## Development

Build with PlatformIO using `pio run -e tenstar`. Run offline tests with `bash tests/check.sh` using Python 3 and a C++11 compiler. To check the embedded pages, install Node.js and Playwright, then run the following after building.

```sh
npm install --no-save --package-lock=false playwright
npx playwright install chromium
TEST_PACKED=1 node tests/web.cjs
```

Browser tests simulate device responses, including the restricted controls interface. They never communicate with a heater.

## License

WaterPAC is released under the [MIT License](LICENSE).

This independent project is unaffiliated with Atlantic.
