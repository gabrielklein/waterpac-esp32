# WaterPAC radio protocol and field values

This reference describes what WaterPAC decodes from **Atlantic HP 270 CH** traffic. The field names come from observations and comparisons with the remote. Other models may assign different meanings to the same bytes.

## Reading a Diagnostics dump

WaterPAC listens at 868.26 MHz using 2-FSK at 9,600 symbols per second. The receiver reads Manchester pairs most significant bit first. A pair of `01` means zero and `10` means one. Diagnostics shows the decoded bytes, so no additional Manchester decoding is needed.

The remote normally polls about every ten minutes while idle. During discovery, WaterPAC matches a reply to a request when the two IDs appear in reverse order within 500 ms. The latest dumps may come from different exchanges. Check their ages before comparing them.

**Offsets start at zero.** Each pair of hex digits is one byte. Offsets and lengths below are decimal. Byte values are hexadecimal unless marked otherwise. Let `N` be the total number of decoded bytes.

| Offset | Value | Meaning |
| --- | --- | --- |
| 0–1 | `46 4C` | ASCII `FL` |
| 2 | `15`, `29` or `2D` | Add 3 to get 24, 44 or 48 bytes respectively |
| 3–4 | `00 60` | Fixed bytes checked by WaterPAC |
| 5–6 | Two bytes | Presumed remote ID in requests, heater ID in replies |
| 7–8 | `07 46` or `08 45` | Remote request or heater reply respectively |
| N−4 to N−3 | Two bytes | Presumed heater ID in requests, remote ID in replies |
| N−2 | Varies | Uninterpreted by the decoder |
| N−1 | `77` | End marker |

WaterPAC reads each ID high byte first. It rejects identical IDs and zero IDs. These values identify an observed pair within the decoder. Their relationship to manufacturer serial numbers is unknown.

## Remote request

Byte 9 selects the mode. Byte 10 normally contains the target in whole degrees Celsius.

| Mode | Byte 9 | Accepted target at byte 10 | Example bytes 9–10 |
| --- | --- | --- | --- |
| Auto | `30` | 50–62 °C | `30 37` = Auto, 55 °C |
| Eco | `48` | 40–55 °C | `48 32` = Eco, 50 °C |
| Boost | `38` | 62 °C | `38 3E` = Boost, 62 °C |

**Special case** — In Auto with no service test selected, `30 0C` has appeared during scheduled off periods. WaterPAC displays this as likely disabled and leaves the target unknown in MQTT. Do not interpret it as a 12 °C setpoint. The exact scheduling mechanism remains unconfirmed.

The decoder also checks for `70` at byte 12 and `74` at byte 16. Byte 17 selects a service test and byte 19 gives its requested level.

| Remote menu | Byte 17 | Recognized byte 19 values |
| --- | --- | --- |
| No test | `00` | Ignored |
| P1 | `01` | `00` off, `64` on |
| P2 | `02` | `00` off, `32` low, `64` high |
| P3 | `03` | `00` off, `64` on |
| P4 | `05` | `00` off, `64` on |

For example, `74 02 00 32` at offsets 16–19 means P2 low. The selector for P4 is **05**. WaterPAC leaves selector 04 unknown.

## Heater reply

### Equipment flags

Byte 9 is a bitmask. Test each mask independently. A reply immediately after a command may still show the preceding equipment state.

| Mask | Meaning when set |
| --- | --- |
| `01` | Compressor running |
| `02` | Possible high fan speed, unconfirmed |
| `04` | Electric heater active |
| `08` | Fan running |
| `10` | External boiler request |

For example, `09` combines `01` and `08` (compressor and fan). With the electric heater also active, the value becomes `0D`. The MQTT equipment topic reports these masks as decimal integers, 9 and 13 respectively.

### Temperature fields

Starting at offset 12, read four bytes at a time until the final four-byte trailer. Each record has the form `tag A B F`. Identify sensors by tag because their order in the frame can differ from the display order.

| Display | Tag | WaterPAC label |
| --- | --- | --- |
| T01 | `61` | Inlet air |
| T02 | `64` | Lower evaporator |
| T03 | `6F` | Tank water |
| T04 | `73` | Upper evaporator |
| T05 | `65` | Compressor outlet |

The decoder requires exactly one record for each sensor. It skips unknown tags. For known tags, A and B must each fit in seven bits and F must be between 0 and 3. The low two bits of F restore the high bits of the two temperature bytes.

```python
def temperature_c(a, b, flags):
    high = a | ((flags & 1) << 7)
    low = b | ((flags & 2) << 6)
    return int.from_bytes(bytes([high, low]), "big", signed=True) / 10
```

| Record | Reconstructed signed value | Reading |
| --- | --- | --- |
| `6F 02 08 00` | `0x0208` = 520 | T03 = 52.0 °C |
| `65 01 4B 02` | `0x01CB` = 459 | T05 = 45.9 °C |
| `73 7F 76 03` | `0xFFF6` = −10 | T04 = −1.0 °C (illustrative example) |

Unlisted bytes have no assigned meaning in this reference. See the [Manchester and temperature decoder](src/fl.h), [pair matching](src/radio_profiles.h) and [command and equipment fields](src/boiler.h) for the implementation.

## Sharing an example

When [reporting a finding](https://github.com/gabrielklein/waterpac-esp32/issues), include only the relevant bytes where possible. For a temperature discrepancy, share the four-byte record, sensor label, remote reading and frame length.

For a full dump, replace both ID fields with placeholders. Keep the same placeholders in reverse order in the reply so readers can follow the exchange.

| Frame | ID offsets to redact |
| --- | --- |
| 24-byte request | 5–6 and 20–21 |
| 44-byte reply | 5–6 and 40–41 |
| 48-byte reply | 5–6 and 44–45 |

Remove network names, IP addresses, MAC addresses and credentials from screenshots and logs.

[Project overview](README.md) · [Setup guide](index.md) · [MQTT reference](MQTT.md)
