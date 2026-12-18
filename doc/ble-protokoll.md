# `TC` advertisement format (Truma CYD), version 1

Non-connectable BLE advertisement, ~2 Hz. Read-only: nothing can be controlled via BLE. Content updates on change, at most every 0.5 s, at least every 5 s. Implementation: `lib/trumable` (plain C++, no dependencies), tests: `test/test_ble`.

| Field | Content |
|---|---|
| Flags | `0x06` |
| Manufacturer data | company ID `0xFFFF` + 18 bytes payload |
| Scan response | name `Truma CYD` |

## Payload (after company ID, little endian)

| Byte | Type | Content |
|---|---|---|
| 0–1 | ASCII | `T` `C` |
| 2 | u8 | version (1) |
| 3 | u8 | counter, increments on content change |
| 4 | bits | see below |
| 5 | bits | bit 0: 230 V present (raw) |
| 6 | i16 | room temperature, 0.1 °C, `0x8000` unknown |
| 8 | i16 | water temperature, 0.1 °C, `0x8000` unknown |
| 10 | u8 | room setpoint, 0.5 °C, `0xFF` unknown |
| 11 | u8 | boiler: 0 off, 1 eco, 2 hot, 3 boost |
| 12 | i8 | fan: −2 high, −1 eco, 0 off, 1–10 ventilation |
| 13 | u8 | supply voltage, 0.1 V, `0xFF` unknown |
| 14 | u8 | error class: 0, 1/2 warning, 10/20/30 error, 40 locked |
| 15 | u8 | error code |
| 16 | u8 | boost minutes remaining |
| 17 | u8 | operating state: 0 no TIN, 1 ready, 2 on, 3 shutting down, 4 starting, `0xFF` unknown |

Byte 4: bit 0 LIN OK (values stale if 0), 1 heating on, 2 room demand, 3 water demand, 4 error, 5 error reset running, 6 window (raw, 1 = closed), 7 antifreeze (raw, 1 = ok).

Receivers: treat as lost after 30 s without a packet. Bytes may be appended within a version; read the first 18 only.

## Example

Heating on, setpoint 21.5 °C, room 19.3 °C, water 54.7 °C, boiler hot, fan eco, 12.8 V, room demand, state on, counter 7:

```
FF FF  54 43 01 07  C7 00  C1 00  23 02  2B 02 FF 80  00 00 00 02
```
