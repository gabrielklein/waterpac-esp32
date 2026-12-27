# MQTT for WaterPAC

MQTT is disabled by default. WaterPAC publishes readings and status updates. It does not accept heater commands over MQTT.

## Configuration

1. With **Full** web access, open **Settings → MQTT** and enable MQTT. These settings become available after Wi-Fi setup.
2. Enter the broker's DNS name or IPv4 address without a scheme, path or credentials. The default port is 1883, or 8883 with TLS. You can specify a custom port.
3. Choose a topic prefix such as `/sensors/boiler`. Leave it blank to restore the board-specific default, `boiler/boiler-<12 hex digits>`. WaterPAC preserves a leading slash. Use up to 96 bytes of printable ASCII. Avoid spaces, trailing slashes, wildcards, double quotes and backslashes.
4. If required, enter a username (up to 64 bytes) and password (up to 128 bytes). Blank fields preserve existing credentials. Select the clear option to remove them. When changing the host, port or TLS setting, reenter the credentials or clear them.
5. For TLS, choose a reachable time server. The default is `pool.ntp.org`. WaterPAC waits for a valid clock before verifying the broker hostname and certificate. Use the built-in ESP-IDF trust store or supply a private CA certificate in PEM format (up to 3,072 bytes). Clear the custom certificate to restore the built-in trust store. Never enter a private key.
6. Select the outputs and click **Save MQTT**. WaterPAC saves the configuration in NVS and applies it through the MQTT task. General web settings have a separate save button. MQTT continues running if you restrict or disable web access.

## Security and status

Use a trusted local network. The settings page uses plain HTTP without a login. TLS protects the MQTT connection only. The firmware stores settings locally without encryption. GET responses omit the username, password and certificate contents.

With Full access, you can check connection status, the last error, messages accepted by the MQTT client since startup and frames dropped from its eight-frame queue. Acceptance by the client does not guarantee delivery to the broker. The drop counter covers only this queue.

## Topics

WaterPAC appends each suffix to the prefix with a slash. For example, `/sensors/boiler/water` reports the T03 tank temperature in degrees Celsius.

| Output | Default when MQTT is enabled | Topics and payloads |
| --- | --- | --- |
| Availability | Always on | Retained `availability` with `online` or `offline`. The broker uses the MQTT Last Will to publish `offline` on unexpected disconnects. |
| JSON state | On | `state` includes five temperatures, the remote command, equipment status and data freshness. |
| Summary | On | `mode` (Auto, Eco or Boost), `target` (°C), `water` (°C) and `equipment` (decimal bitmask). |
| Operating hours | Yes, with summary topics | `hp_hours` and `electric_hours` in whole hours |
| Raw FL frames | On | `raw` contains a recognized request or reply in hexadecimal. |
| Individual readings | Off | `t01` through `t05` in °C and `compressor`, `fan`, `electric`, `external` as ON or OFF. |
| Home Assistant discovery | Off | Seven sensors and four binary sensors. Requires JSON state. Retained configuration topics use `homeassistant/<type>/<device_id>/<key>/config`, where the type is `sensor` or `binary_sensor`. |

## Operating hours

With **Summary topics** enabled and the prefix `boiler`, subscribe to `boiler/hp_hours` and `boiler/electric_hours`. Each payload is an integer in hours. Only a valid heater reply carrying selector `00` publishes `hp_hours`, and only selector `01` publishes `electric_hours`. Remote commands and selector `02` publish neither. The 720-second freshness limit applies at publication time. It does not expire messages at the broker or trigger a repeat publication.

The JSON state and `/api/v1/values` include both last-known totals as `hp_hours` and `electric_hours`. Their independent ages, `hp_hours_age` and `electric_hours_age`, are in seconds. A missing value and its age are `null` until observed. The cache is in RAM and clears on reboot or a pairing change.

The heater can report one selector for several hours. These cumulative totals have no 12-minute expiry. Check their ages separately from the equipment status. The heat pump counter is verified on the HP 270 CH. The [electric heater mapping](PROTOCOL.md#tag-76-across-recordings) is provisional.

## Timing and freshness

WaterPAC publishes measurements at QoS 0 without retention when it receives a recognized frame. On connection it announces availability and, if enabled, discovery. It does not replay cached readings after a disconnect. Disabling discovery leaves previous retained announcements on the broker. Home Assistant entities expire after 720 seconds without an update.

For temperatures, commands and equipment, text outputs omit missing values and readings older than 720 seconds. JSON preserves the last known data. The `values` array runs from T01 to T05. Both `age` and `command.age` report seconds at publication time and stay unchanged until another frame arrives.

Check `stale` and `command_stale` independently. The first reply after a command may still describe the previous equipment state. The possible high-speed fan bit remains unconfirmed and has no dedicated entity.

## Offline checks

Follow the [development instructions](README.md#development) to install the browser test dependencies.

```sh
python3 tests/test_mqtt.py
node tests/web.cjs
pio run -e tenstar
```

These checks cover payload formats, output combinations, simulated settings and compilation. Verifying persistence, broker connectivity, TLS and Home Assistant discovery requires a live installation.
