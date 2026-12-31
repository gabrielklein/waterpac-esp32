# WaterPAC radio protocol and field values

This reference describes what WaterPAC decodes from **Atlantic HP 270 CH** traffic. The field names come from observations and comparisons with the remote. Other models may assign different meanings to the same bytes.

[Jump to the annotated hex dumps](#annotated-hex-dumps) · [Operating hours](#operating-hours)

## Reading a Diagnostics dump

WaterPAC listens at 868.26 MHz using 2-FSK at 9,600 symbols per second. The receiver reads Manchester pairs most significant bit first. A pair of `01` means zero and `10` means one. Diagnostics shows the decoded bytes, so no additional Manchester decoding is needed.

The remote normally polls about every ten minutes while idle. During discovery, WaterPAC matches a reply to a request when the two IDs appear in reverse order within 500 ms. The latest dumps may come from different exchanges. Check their ages before comparing them.

Open **Remote frames** or **Boiler frames** in Diagnostics to inspect the last 60 complete requests or replies accepted by the selected pair and frame-length profile. This RAM log clears on restart. A rejected reply appears with its decoder error and, when available, the hexadecimal byte offset. It does not update temperatures, equipment, operating hours or MQTT readings. In raw mode the decoder status describes whether a frame could be decoded, even though measurements are disabled.

`GET /api/v1/remote-frames` and `GET /api/v1/boiler-frames` return newest-first rows of `[age_seconds, reason, offset, hex]`. An empty reason indicates successful decoding. Offset `-1` means no individual byte was identified. In `GET /api/v1/values?hex=1`, `boiler_age` refers to the latest dump when present, while `age` refers to the last valid measurement. Check `replies` before using the measurement age. The cumulative `remote_rejected` and `rejected` counts are separate from Manchester and framing errors.

**Offsets start at zero.** Each pair of hex digits is one byte. Offsets and lengths below are decimal. Byte values are hexadecimal unless marked otherwise. Let `N` be the total number of decoded bytes.

| Offset | Value | Meaning |
| --- | --- | --- |
| 0–1 | `46 4C` | ASCII `FL` |
| 2 | `15`, `29` or `2D` | Add 3 to get 24, 44 or 48 bytes respectively |
| 3–4 | `00 60` | Fixed bytes checked by WaterPAC |
| 5–6 | Two bytes | Presumed remote ID in requests, heater ID in replies |
| 7 | `07` or `08` | Remote request or heater reply respectively |
| 8 | `46` in requests | Replies start their first tagged record here |
| N−4 to N−3 | Two bytes | Presumed heater ID in requests, remote ID in replies |
| N−2 | Varies | XOR checksum of offsets 3 through N−3 inclusive |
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

The byte after tag `45` is a bitmask. In the examples below the tag starts at offset 8. A 44-byte reply captured on 31 December placed `6F` at offset 8 and `45` at offset 24. Test each mask independently. A reply immediately after a command may still show the preceding equipment state.

| Mask | Meaning when set |
| --- | --- |
| `01` | Compressor running |
| `02` | Possible high fan speed, unconfirmed |
| `04` | Electric heater active |
| `08` | Fan running |
| `10` | External boiler request |

For example, `09` combines `01` and `08` (compressor and fan). With the electric heater also active, the value becomes `0D`. The MQTT equipment topic reports these masks as decimal integers, 9 and 13 respectively.

### Temperature fields

Starting at offset 8, read four bytes at a time until the final four-byte trailer. Each record has the form `tag A B F`. Identify sensors by tag because their order in the frame can differ from the display order.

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

## Annotated hex dumps

These three exchanges come from a two-minute recording of an Atlantic HP 270 CH during an operating-hours check. The remote requested **Eco at 52 °C**. The tank warmed from **42.2 to 42.3 °C** while the compressor and fan were running.

The first column in each dump is the decimal byte offset. The remaining columns are hex bytes. The examples use replacement IDs (`11 22` for the remote and `33 44` for the heater) and recalculated checksums. All other bytes match the recording.

### Exchange 1 — 12:59:26

🎛️ **Remote → Heater** (24 bytes)

```text
00  46 4C 15 00 60 11 22 07 46 48 34 00 70 01 00 00
16  74 00 00 00 33 44 1C 77
```

🌡️ **Heater → Remote** (48 bytes, 89 ms between frame starts)

```text
00  46 4C 2D 00 60 33 44 08 45 09 00 02 6F 01 26 02
16  61 00 61 00 64 00 0C 00 65 02 4B 02 76 02 00 00
32  73 7F 7C 03 7E 30 00 00 77 01 6F 00 11 22 3E 77
```

### Exchange 2 — 12:59:44

🎛️ **Remote → Heater** (24 bytes)

```text
00  46 4C 15 00 60 11 22 07 46 48 34 00 70 02 00 00
16  74 00 00 00 33 44 1F 77
```

🌡️ **Heater → Remote** (48 bytes, 89 ms between frame starts)

```text
00  46 4C 2D 00 60 33 44 08 45 09 00 02 6F 01 27 02
16  61 00 61 00 64 00 0C 00 65 02 4B 02 76 02 00 00
32  73 7F 7C 03 7E 30 00 00 77 01 6F 00 11 22 3F 77
```

### Exchange 3 — 13:00:09

🎛️ **Remote → Heater** (24 bytes)

```text
00  46 4C 15 00 60 11 22 07 46 48 34 00 70 03 00 00
16  74 00 00 00 33 44 1E 77
```

🌡️ **Heater → Remote** (48 bytes, 90 ms between frame starts)

```text
00  46 4C 2D 00 60 33 44 08 45 09 00 02 6F 01 27 02
16  61 00 61 00 64 00 0C 00 65 02 4B 02 76 02 00 00
32  73 7F 7C 03 7E 30 00 00 77 01 6F 00 11 22 3F 77
```

### Frame breakdown

Both tables use **exchange 2**. The same offset can mean different things in each direction. For example, byte 9 carries the requested mode in the request and the equipment flags in the reply.

#### 🎛️ Remote request

| Offset | Hex | Meaning |
| --- | --- | --- |
| 00–01 | `46 4C` | FL header |
| 02 | `15` | Length excluding the first three bytes |
| 03–04 | `00 60` | Fixed header |
| 05–06 | `11 22` | Remote ID |
| 07–08 | `07 46` | Request marker |
| 09 | `48` | Eco mode |
| 10 | `34` | Target of 52 °C |
| 11 | `00` | Unknown |
| 12–15 | `70 02 00 00` | Byte 13 is the apparent sequence number, here 2 |
| 16–19 | `74 00 00 00` | No service test selected |
| 20–21 | `33 44` | Heater ID |
| 22 | `1F` | XOR checksum |
| 23 | `77` | End marker |

#### 🌡️ Heater reply

| Offset | Hex | Meaning |
| --- | --- | --- |
| 00–01 | `46 4C` | FL header |
| 02 | `2D` | Length excluding the first three bytes |
| 03–04 | `00 60` | Fixed header |
| 05–06 | `33 44` | Heater ID |
| 07 | `08` | Reply marker |
| 08 | `45` | Equipment record tag, shown first in this example |
| 09 | `09` | Compressor and fan on, electric heater and external request off |
| 10–11 | `00 02` | Unknown |
| 12–15 | `6F 01 27 02` | T03 · Tank water, 42.3 °C |
| 16–19 | `61 00 61 00` | T01 · Inlet air, 9.7 °C |
| 20–23 | `64 00 0C 00` | T02 · Lower evaporator, 1.2 °C |
| 24–27 | `65 02 4B 02` | T05 · Compressor outlet, 71.5 °C |
| 28–31 | `76 02 00 00` | Counter record · Selector 02, value 0, purpose unknown |
| 32–35 | `73 7F 7C 03` | T04 · Upper evaporator, −0.4 °C |
| 36–39 | `7E 30 00 00` | **Unknown** · Tag `7E` |
| 40–43 | `77 01 6F 00` | **Unknown** · Tag `77` (distinct from the end marker) |
| 44–45 | `11 22` | Remote ID |
| 46 | `3F` | XOR checksum |
| 47 | `77` | End marker |

### What changed across the three exchanges?

Only request byte 13 (`01 → 02 → 03`), reply byte 14 (`26 → 27 → 27`) and their checksums changed. Replies 2 and 3 were identical. To check a frame, XOR all bytes starting at offset 3 through the checksum itself. The result should be zero. Exclude the final `77`.

## Operating hours

During the three exchanges above, the reported readings were cumulative hours for the electric heater (ELEC) and heat pump (HP). The table shows two **candidate encodings** for each reading. The last column applies the sensor packing scheme to the integer hour count without temperature scaling.

| Counter | Displayed hours | 16-bit big-endian | Sensor-style packing |
| --- | --- | --- | --- |
| ELEC | 438 | `01 B6` | `01 36 02` |
| HP | 9,121 | `23 A1` | `23 21 02` |

Neither candidate appeared in the six frames above. Those replies all carry `76 02 00 00`. Earlier recordings suggest a third encoding that matches both operating-hour readings.

### Tag 76 across recordings

**Selector `00` reports cumulative heat pump operating hours on the tested HP 270 CH.** On 27 December at 13:12:45 CET, the heater returned the predicted bytes `76 00 47 22` at offsets 28–31. The remote displayed 9,122 h. The 48-byte reply passed the XOR check and had no Manchester errors.

The record appears to carry **one counter at a time**. For a record `76 selector high low`, interpreting the last two bytes as seven-bit groups gives `high × 128 + low`. This differs from the temperature encoding.

| Date | Record | Calculation in decimal | Interpretation |
| --- | --- | --- | --- |
| 25 Dec 2026 | `76 00 47 18` | 71 × 128 + 24 = 9,112 | Matches the HP reading |
| 25–26 Dec | `76 01 03 36` | 3 × 128 + 54 = 438 | Matches the ELEC reading |
| 26 Dec | `76 00 47 1D` | 71 × 128 + 29 = 9,117 | Inferred HP increase of 5 h |
| 27 Dec | `76 00 47 22` | 71 × 128 + 34 = 9,122 | Verified against the HP display |
| 25–27 Dec | `76 02 00 00` | 0 | Unknown selector, observed during both idle and active heating |

The earlier 9,121 h reading would encode as `76 00 47 21`, but the three exchanges above carried selector `02`. The later 9,122 h capture verifies the HP interpretation independently. Selector `01` matches the 438 h electric heater reading. A second distinct ELEC reading would help confirm it.

Track each selector separately. When a different selector arrives, keep the previous HP reading and its timestamp. A zero for selector `02` does not reset the HP total. WaterPAC shows the last observed totals on the web dashboard and publishes [operating hours over MQTT](MQTT.md#operating-hours).

### Other observations

- Tag `7E` stayed at `7E 30 00 00` in all sampled replies.
- The record at offset 40 in 48-byte replies changed from `77 01 7A 00` on 26 December to `77 01 6F 00` on 27 December. The 44-byte replies lack this record. Its units and meaning remain unknown.
- Bytes 10–11 were `00 02` when the compressor flag in byte 9 was set and `00 00` otherwise. This correlation does not establish their function.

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
