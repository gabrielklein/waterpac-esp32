# WaterPAC setup guide

**Tested model — Atlantic HP 270 CH.** Other models have yet to be verified.

WaterPAC reads the radio traffic already exchanged by your heater and remote. The ESP32 needs USB power and a receiver. It requires no wiring to the water heater.

## 1. Connect the receiver

Use a Tenstar T-Display ESP32 with a 240 × 135 ST7789 display, 16 MB flash, a CC1101 module tuned for 868 MHz, a matching antenna and a USB data cable. Disconnect USB power while wiring. Check the pin labels on your module because connector layouts vary.

| CC1101 | Tenstar T-Display |
| --- | --- |
| VCC | 3V3 |
| GND | GND |
| SCLK | GPIO 25 |
| MISO / SO | GPIO 26 |
| MOSI / SI | GPIO 27 |
| CSn | GPIO 33 |
| GDO0 and GDO2 | Leave disconnected |

[Tenstar pinout](Hardware/Pinout-Tenstar.svg) · [CC1101 pinout](Hardware/Pinout-CC1101.svg)

### Hardware photos

Select a photo to see the wiring in more detail. Use the pin labels in the table above to identify each connection. Wire colors vary between assemblies.

| CC1101 and antenna before assembly | Wired prototype with an early display layout |
| --- | --- |
| [![868 MHz module and spring antenna](docs/photos/cc1101-868mhz.jpg)](docs/photos/cc1101-868mhz.jpg) | [![Tenstar display connected to the receiver](docs/photos/receiver-prototype.jpg)](docs/photos/receiver-prototype.jpg) |

| CC1101 connections and fitted antenna | Tenstar connections from the side |
| --- | --- |
| [![Receiver wiring](docs/photos/cc1101-wiring.jpg)](docs/photos/cc1101-wiring.jpg) | [![Display wiring](docs/photos/tenstar-wiring.jpg)](docs/photos/tenstar-wiring.jpg) |

## 2. Build and flash

Install PlatformIO, open the folder containing `platformio.ini`, connect the ESP32 over USB and run the following commands.

```sh
pio run -e tenstar
pio run -e tenstar -t upload
pio device monitor -b 115200
```

PlatformIO packages the web pages into the firmware. The serial monitor is optional.

## 3. Connect to Wi-Fi

1. Join the open `WaterPAC-XXXXXX` network shown on the display.
2. Open [the setup portal](http://192.168.4.1/setup) and select a 2.4 GHz Wi-Fi network.
3. Reconnect to your usual network and open the IP address displayed on the ESP32 in a browser.

> **Use a trusted local network.** The setup network is open and the web interface uses HTTP without a login. Keep it off the public internet. Web access defaults to Full. Switch to View after setup to restrict settings. Send `FULL` over USB at 115200 baud followed by a newline to restore full access for five minutes.

## 4. Identify your heater

Open **Settings → Radio pairing**. Wake your remote and watch the exchange count and time since the last reply. Confirm the pair that responds to your remote, especially if several devices appear. The receiver listens at 868.26 MHz for a 24-byte request followed within 500 ms by a matching reply.

| Profile | When to use it |
| --- | --- |
| Raw frames only | Start here to inspect traffic in Diagnostics. |
| Sensors, 44 bytes | Select when WaterPAC recognizes this reply length and decodes the sensors. |
| Sensors, 48 bytes | Select for a recognized 48-byte sensor reply. |

![Radio pairing with a simulated device pair and the 48-byte read-only profile selected](docs/screenshots/pairing.png)

Save the selection and allow the ESP32 to restart. This clears its in-memory history and leaves the heater's pairing unchanged. A read-only warning and a hidden Controls tab are expected.

## 5. Check the readings

Open the [dashboard](docs/screenshots/dashboard.png) and wait for the next heater reply. Compare the large temperature with T03 on the remote. The five smaller values run from T01 to T05. Green indicators mean active, red means inactive and grey indicates missing or stale data. Readings become stale after 12 minutes.

The remote shows a **50 °C setpoint** in the photo below. WaterPAC displays the **44.7 °C measured tank temperature**. The two values can differ while the heater is idle.

[![Atlantic remote alongside the connected WaterPAC receiver](docs/photos/remote-and-waterpac.jpg)](docs/photos/remote-and-waterpac.jpg)

[![Close-up of the five sensor readings and equipment indicators](docs/photos/waterpac-display.jpg)](docs/photos/waterpac-display.jpg)

If the dashboard is empty, check the [Diagnostics history](docs/screenshots/history.png) for incoming frames, then verify the selected pair and profile. Raw mode shows bytes without decoded temperatures. See the [radio protocol and field values](PROTOCOL.md) to interpret the hex dumps. A matching packet length alone cannot confirm model compatibility.

## 6. Optional MQTT publishing

Open [**Settings → MQTT**](docs/screenshots/mqtt.png), enter the broker and topic prefix, select the outputs and save. MQTT starts disabled. Use TLS when sending credentials and configure a time server for certificate validation. Enable Home Assistant discovery if desired.

With a prefix of `boiler`, subscribe to `boiler/state` for JSON, `boiler/water` for tank temperature and `boiler/availability` for connectivity. New readings depend on radio activity. See the [MQTT reference](MQTT.md) for details.

[Project overview](README.md) · [MIT License](LICENSE)

## Firmware updates over Wi-Fi

**Settings → Firmware update** shows the installed version as the build computer’s
local date in `YYYY.MM.DD` format. Builds made on the same day share a version.
The same value is available in the `version` field of `GET /api/settings`.

Flash an OTA-capable build over USB once. For later updates, build with
`pio run -e tenstar` and use the following steps on a trusted local network.

1. Open **Settings → Firmware update** with Full access. Choose
   `.pio/build/tenstar/firmware.bin` from a trusted WaterPAC build for this board.
2. Select **Install and restart** and confirm. Keep power connected through
   verification and restart. Reload the page when the device reconnects.

WaterPAC writes to the inactive application slot and checks the image before
switching boot slots. Wi-Fi, radio and MQTT settings remain in separate storage.
An interrupted transfer leaves the current slot selected. If the connection
drops during restart, check the device before retrying. Use USB for recovery
or changes to the partition layout.

Anyone who can reach Settings with Full access can install firmware remotely.
Keep WaterPAC on a trusted network. The interface uses plain HTTP and the
project check does not authenticate the firmware publisher.
