# WaterPAC

**Tested and working with the Atlantic HP 270 CH** heat-pump water heater using a Tenstar T-Display ESP32 and an 868 MHz CC1101.

WaterPAC listens to exchanges between the heater and its remote, shows tank temperature on the built-in display and publishes readings to an optional MQTT broker.

**[Build and setup guide](index.md)** · [Hardware photos](index.md#hardware-photos) · [Radio protocol](PROTOCOL.md) · [MQTT reference](MQTT.md) · [ESP32 pinout](Hardware/Pinout-Tenstar.svg) · [CC1101 pinout](Hardware/Pinout-CC1101.svg)

<p align="center">
  <a href="docs/photos/remote-and-waterpac.jpg"><img src="docs/photos/remote-and-waterpac.jpg" width="23%" alt="Atlantic remote set to 50 °C beside the WaterPAC receiver"></a>
  <a href="docs/photos/waterpac-display.jpg"><img src="docs/photos/waterpac-display.jpg" width="73%" alt="WaterPAC display showing 44.7 °C tank temperature and four inactive equipment indicators"></a>
</p>

## What you can see

- Tank temperature, five sensor readings and the age of the last reply
- Heat pump, fan, electric heater and external demand indicators
- [Heat pump and electric heater operating hours](MQTT.md#operating-hours) on the web dashboard and MQTT, with separate reading ages
- Remote commands and heater replies in a shared history, with hex dumps for diagnostics
- A local web interface in English, French, Italian and German
- Optional MQTT publishing with TLS and Home Assistant discovery

## Web interface

After the initial USB flash, install [firmware updates over Wi-Fi](index.md#firmware-updates-over-wi-fi) from Settings.

These screenshots show the English interface with simulated readings and example device IDs. Select an image to see it at full size.

| Dashboard | MQTT settings |
| --- | --- |
| [![Dashboard showing 52 °C tank water and an Auto target of 55 °C](docs/screenshots/dashboard.png)](docs/screenshots/dashboard.png) | [![MQTT settings with TLS and Home Assistant discovery enabled](docs/screenshots/mqtt.png)](docs/screenshots/mqtt.png) |

**Diagnostics history** shows remote commands alongside heater replies. Open **Remote frames** or **Boiler frames** for the last 60 hex dumps in each direction, including [rejection reasons and byte offsets](PROTOCOL.md#reading-a-diagnostics-dump).

![History showing the remote setpoint, tank temperature and active equipment](docs/screenshots/history.png)

## Compatibility

The tested setup uses a Tenstar T-Display ESP32 with 16 MB flash. The public firmware is **receive-only**. It starts in Raw mode on a fresh board. Decoding is available for recognized 44-byte and 48-byte replies.

Other models may use different frequencies, formats or sensor assignments. Compare readings with the remote before relying on them.

## Radio protocol and field values

The remote sends a 24-byte request. The heater replies with 44 or 48 bytes. **The request carries the setpoint. The reply carries the measured tank temperature and equipment state.** For example, a request for 55 °C can be followed by a reply reporting 52.0 °C with the compressor and fan running.

Use the [FL protocol reference](PROTOCOL.md) to read the hex dumps in Diagnostics. It covers frame layout, modes, service tests, equipment flags and all five temperature fields.

## Feedback

Feedback is welcome! [Open a GitHub issue](https://github.com/gabrielklein/waterpac-esp32/issues) to report a bug, suggest a correction or share results from another heater. Please include the model, reply length and readings you checked against the remote. Reports of incompatible models are useful too.

Before posting a screenshot or hex dump, [remove device identifiers](PROTOCOL.md#sharing-an-example) and network details.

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
