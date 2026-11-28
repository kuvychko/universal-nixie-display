# Internal I2C protocol

Versioned command/status contracts between the ESP32 (sole master) and the controllers.
**Draft — addresses and byte layouts must be assigned here before independent firmware work.**

## Bus

* 3.3 V logic, 100 kHz initially, short internal wiring.
* Pull-ups: 4.7 kΩ on SDA and SCL to 3V3 on the dekatron board, in parallel with the ZS-042's own
  4.7 kΩ pair when the RTC is fitted (kept, user 2026-11-19): ≈ 2.35 kΩ
  ([hardware.md](hardware.md#time-sources)).
* Connector pinout by signal name, keyed, with ground; no HV on the connector.
* Third-party devices: the DS3231 RTC (ZS-042 module) at **0x68** (measured on Nixie board 1,
  2026-11-28). The ES100 WWVB receiver (0x32) is **not** on this bus: its data sheet asks for a
  dedicated one, so the Nixie controller runs it privately. Both are optional modules.

## Rules common to all controllers

* Every controller reports a protocol version and module identity.
* Explicit payload lengths, bounded buffers, documented valid ranges; out-of-range requests are
  rejected with an error code, never clamped silently.
* Commands are brief and nonblocking: long operations (e.g. HOME) start work and return; completion
  is observed by polling status.
* No tube sequences run inside I2C interrupt callbacks.
* Status includes boot counter/uptime so the master can detect a controller reset.

## Dekatron controller

Address: **0x20** (7-bit; user, 2026-11-12). Behaviour behind each operation:
[firmware/dekatron/README.md](../firmware/dekatron/README.md). Definitions shared with the ESP32:
[`firmware/common/dekatron_protocol.h`](../firmware/common/dekatron_protocol.h), which is the
reference when this table and the header disagree.

**Framing (protocol version 2, draft until the ESP32 side runs against it).** A write is
`[op][len][payload…]`: `len` is the payload length in bytes and must equal the op's fixed length,
or the write is rejected (`bad_len`). An empty write is an address probe. A read returns the
status block from offset 0; the master may read fewer bytes. Multi-byte fields are little-endian.
Every processed write increments `cmd_seq` and sets `last_error` (0 when accepted), so the master
confirms each command by polling. Any I2C traffic, read or write, resets the master-loss timer.

| Op | Code | Payload | Notes |
|---|---|---|---|
| `PING` | 0x01 | — | No effect beyond the master-loss timer; accepted from either owner |
| `LIGHT` | 0x02 | — | HV on, strike, home. Refused with a fault latched (`state`) or VIN outside 10.8-13.2 V (`vin`) |
| `DARK` | 0x03 | — | HV off, position invalid |
| `HOME` | 0x04 | — | Needs `LIT` |
| `MOVE_TO` | 0x05 | `k` u8 (0-9), `dir` u8 (0 shortest, 1 fwd, 2 rev) | |
| `MOVE_RELATIVE` | 0x06 | `n` i16 | Added to the step queue; beyond ±32767 rejected (`queue_full`) |
| `ROTATE` | 0x07 | `rate` i32, 0.01 steps/s, signed, ≤ ±200000 | 0 stops |
| `STOP` | 0x08 | — | Finishes the current step; clears queue and effect. Homing continues |
| `SET_MOTION` | 0x09 | `move_rate` u16 steps/s (1-2000, default 200), `accel` u16 steps/s² (0 = none) | Queue and `MOVE_TO` play-out rate; `ROTATE` ramp |
| `SWING` | 0x0A | `centre` u8, `amplitude` u8 (1-5), `period` u16 ms (100-60000) | Sinusoidal pendulum, until `STOP` |
| `BOUNCE` | 0x0B | `a` u8, `b` u8 (≠ a), `rate` u16 steps/s | Forward from a to b and back, until `STOP` |
| `SPIN` | 0x0C | `start` u16, `end` u16 steps/s, `accel` u16 steps/s², `turns` u8 (1-255) | Then back to the starting position |
| `WEDGE` | 0x0D | `a` u16, `b` u16 (bookends, 0-999 = 0.01 cathode), `rate` u16 steps/s (1-2000) | Lit sector clockwise from a to b (a = b: the whole ring), until `STOP`. Sent again while running, it updates in place |
| `GAUGE` | 0x0E | `value` u16 (0-1000 = 0-10 cathodes) | `WEDGE` 0 → value at 2000 steps/s |
| `EXERCISE` | 0x0F | — | 20 min at 200 steps/s, then back; clears the slow-running total |
| `CLEAR_FAULT` | 0x10 | — | |
| `BOOTSEL` | 0x11 | — | Reboot to the USB bootloader; refused unless dark |
| `WEDGE_CENTRED` | 0x12 | `centre` u8 (0-9), `half_width` u16 (0-500 = 0.01 cathode), `rate` u16 steps/s | Wedge symmetric about a cathode (magic eye): 0-50 lights the centre only, 500 the whole ring. Updates in place like `WEDGE` |
| `SET_INDEX_CHECK` | 0x13 | `open` u16 ms, `limit` u16 ms (limit 0 = off; open ≤ limit ≤ 60000) | Unconfirmed-count band: from `open` a short trip to K1 at a cheap moment, at `limit` regardless (defaults 5000 / 60000; firmware 0.2) |

Errors: 0 ok, 1 `bad_op`, 2 `bad_len`, 3 `range` (never clamped), 4 `state`, 5 `not_owner` (the
USB console has taken over with `local`), 6 `queue_full`, 7 `vin`. Motion ops need `LIT` and a
valid position. During a skip recovery (`flags` bit 7) motion commands are accepted and held,
and the last one runs once the re-home is done (firmware 0.2).

Status block (56 bytes; protocol 1 was the first 45):

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `protocol` | u8 | 2 |
| 1 | `module` | u8 | 0x44 (`D`) |
| 2 | `firmware` | u16 | major << 8 \| minor |
| 4 | `boot_count` | u16 | Increments every boot (flash) |
| 6 | `uptime_ms` | u32 | |
| 10 | `cmd_seq` | u8 | Processed writes, wrapping |
| 11 | `last_error` | u8 | Error of the last processed write |
| 12 | `owner` | u8 | 0 I2C, 1 USB console |
| 13 | `power` | u8 | 0 dark, 1 striking, 2 lit |
| 14 | `fault` | u8 | 0 none, 1 vin, 2 en_low, 3 hv_low, 4 strike_timeout, 5 reserved (index_timeout, retired in protocol 2); latched |
| 15 | `dark_reason` | u8 | 0 boot, 1 command, 2 fault, 3 master_loss, 4 hold_limit, 5 index_lost (not latched) |
| 16 | `flags` | u8 | bit 0 position valid, 1 busy, 2 PGOOD, 3 HV_EN, 4 master loss, 5 exercise due, 6 watchdog reset, 7 recovering |
| 17 | `position` | u8 | 0-9, 0 = K1 (index) |
| 18 | `mode` | u8 | 0 idle, 1 home, 2 queue, 3 rotate, 4 swing, 5 bounce, 6 spin, 7 wedge/gauge, 8 exercise |
| 19 | `queue` | i16 | Pending queued steps |
| 21 | `idx_expected` | u16 | K1 arrivals expected while the position was valid, wrapping |
| 23 | `idx_observed` | u16 | K1 arrivals seen while the position was valid, wrapping |
| 25 | `home_failures` | u16 | Inconsistent index patterns while homing, wrapping |
| 27 | `idx_mismatches` | u16 | Index disagreed with the count, wrapping |
| 29 | `dwell_ms` | u32 | Time on the current cathode |
| 33 | `rate_dsps` | u16 | Steps in the last 10 s (= 0.1 steps/s) |
| 35 | `slow_run_s` | u32 | Slow running since the last complete `EXERCISE` |
| 39 | `hv_dv` | u16 | HV_SENSE, 0.1 V |
| 41 | `vin_dv` | u16 | VIN_SENSE, 0.1 V |
| 43 | `rtn_dv` | u16 | RTN_SENSE, 0.1 V |
| 45 | `skips` | u16 | Recoveries that found the count off (steps lost or gained), wrapping |
| 47 | `sense_misses` | u16 | Recoveries that found the count right (the index sensing disagreed), wrapping |
| 49 | `idx_late` | u16 | Index readings late at the first sample and on time at the recheck, wrapping |
| 51 | `recovery_failures` | u16 | Times it went dark with `index_lost`, wrapping |
| 53 | `last_skip` | i8 | Count minus truth at the last skip, -4..+5; 0 = none yet |
| 54 | `trips` | u16 | Periodic index-check trips to K1, wrapping |

The recovery counters are for the master to trend: a rising `skips` or `idx_late` rate is the
early sign of a tube or index channel going out of margin. Nothing about a skip latches.
A homing timeout never fabricates a position. Since protocol 2 it is not a fault: a lit HOME that
finds no consistent index in 3 attempts goes dark with `dark_reason` index_lost, and the master may
`LIGHT` again.

## Nixie controller

Address: **0x21** (proposed with the dekatron's 0x20, 2026-11-12). Behaviour behind each
operation: [firmware/nixie/README.md](../firmware/nixie/README.md). Definitions shared with the
ESP32: [`firmware/common/nixie_protocol.h`](../firmware/common/nixie_protocol.h), which is the
reference when this table and the header disagree.

A frame holds six digit/blank values and the twelve decimal points. One `FRAME` write is shifted
and latched as a whole, so a number never shows half updated. Brightness is PWM on the HV5622
blanking line, 500 Hz, duty 8-255 (decided at bring-up, [hardware.md](hardware.md)).

The front-panel rotary encoder is on this board (decision 2026-10-06). Its RP2040 decodes the
quadrature and debounces the button; status carries a cumulative signed detent count and wrapping
press and release counts, and the ESP32 takes differences. The ESP32 owns what the encoder means.

WWVB (2026-10-26): the controller runs the ES100 on its private bus. The ESP32 asks it to start a
reception and polls status for the outcome and the received UTC time. The ESP32 sets the time; the
controller never does.

**Framing (protocol version 1, draft until the ESP32 side runs against it).** As the dekatron's:
a write is `[op][len][payload…]` with `len` equal to the op's fixed length (`bad_len` otherwise);
an empty write is an address probe; a read returns the status block from offset 0, and the master
may read fewer bytes. Multi-byte fields are little-endian. Every processed write increments
`cmd_seq` and sets `last_error`. Any I2C traffic resets the master-loss timer: **5 s** of silence
with HV on switches HV off and latches the blank frame (`off_reason` master_loss).

| Op | Code | Payload | Notes |
|---|---|---|---|
| `PING` | 0x01 | — | No effect beyond the master-loss timer |
| `HV_ON` | 0x02 | — | Closes the module's 12 V switch. Refused (`state`) with a fault latched, the driver chain not confirmed, or a WWVB reception running |
| `HV_OFF` | 0x03 | — | |
| `FRAME` | 0x04 | `digit[6]` u8 (tube 1 first; 0-9, 0xFF dark), `points` u16 (bit 2(t-1) left point of tube t, bit 2(t-1)+1 right; bits 12-15 zero) | Shifted, checked against the readback and latched in one go. Any other digit value or a high bit set: `range` |
| `BRIGHTNESS` | 0x05 | `duty` u8: 0 (blanked) or 8-255 | 1-7 rejected (`range`): below duty 8 the digits light only partly (bring-up, 500 Hz) |
| `CLEAR_FAULT` | 0x06 | — | Also re-runs the chain check; the fault stays if it fails |
| `WWVB_START` | 0x07 | `mode` u8 (0 one-minute frame, 1 tracking), `antenna` u8 (0 both, starting with 1; 1 antenna 1 only; 2 antenna 2 only) | Refused (`state`) unless HV is off and a receiver is present. Tracking needs `antenna` 1 or 2 (`range`), and the ESP32 must send it **at second :55** of its clock: the controller raises EN on receipt and writes Control 0 after the 100 ms wake-up, well inside tracking's ±4 s (p. 10) |
| `WWVB_CANCEL` | 0x08 | — | EN low; `wwvb_state` cancelled |
| `BOOTSEL` | 0x09 | — | Reboot to the USB bootloader; refused unless HV is off |

Errors: 0 ok, 1 `bad_op`, 2 `bad_len`, 3 `range` (never clamped), 4 `state`, 5 `not_owner` (the
USB console has taken over with `local`).

Status block (56 bytes):

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `protocol` | u8 | 1 |
| 1 | `module` | u8 | 0x4E (`N`) |
| 2 | `firmware` | u16 | major << 8 \| minor |
| 4 | `boot_count` | u16 | Increments every boot (flash) |
| 6 | `uptime_ms` | u32 | |
| 10 | `cmd_seq` | u8 | Processed writes, wrapping |
| 11 | `last_error` | u8 | Error of the last processed write |
| 12 | `owner` | u8 | 0 I2C, 1 USB console |
| 13 | `hv` | u8 | 0 off, 1 on |
| 14 | `fault` | u8 | 0 none, 1 hv_over, 2 sw12_low, 3 chain; latched, HV off and tubes blanked |
| 15 | `off_reason` | u8 | 0 boot, 1 command, 2 fault, 3 master_loss (not latched) |
| 16 | `flags` | u8 | bit 0 chain confirmed, 1 NIX12_EN, 2 master loss, 3 watchdog reset, 4 receiver present, 5 reception running |
| 17 | `brightness` | u8 | Duty in force |
| 18 | `digit` | u8[6] | The latched frame, tube 1 first, 0xFF dark |
| 24 | `points` | u16 | The latched points, as in `FRAME` |
| 26 | `hv_dv` | u16 | NIX_HV_SENSE, 0.1 V (indicative: reads ≈ 2 % high on board 1) |
| 28 | `hv_peak_dv` | u16 | Highest reading since the last `HV_ON`, 0.1 V |
| 30 | `sw12_cv` | u16 | NIX12_SENSE (`+12V_SW`), 0.01 V |
| 32 | `enc_count` | i16 | Cumulative detents, clockwise positive, wrapping |
| 34 | `enc_presses` | u8 | Button presses, wrapping |
| 35 | `enc_releases` | u8 | Button releases, wrapping |
| 36 | `enc_button` | u8 | 1 held |
| 37 | `wwvb_state` | u8 | 0 idle, 1 receiving, 2 received, 3 failed (tracking attempt over), 4 cancelled, 5 bus error |
| 38 | `wwvb_status0` | u8 | ES100 Status 0 as read: RX_OK, antenna, LSW, DST, tracking (data sheet p. 18) |
| 39 | `wwvb_attempts` | u8 | Unsuccessful attempts (CYCLE COMPLETE) in this reception |
| 40 | `wwvb_year` | u8 | 0-99 (20xx), UTC; with `wwvb_month` and `wwvb_day` valid only for a one-minute frame |
| 41 | `wwvb_month` | u8 | 1-12 |
| 42 | `wwvb_day` | u8 | 1-31 |
| 43 | `wwvb_hour` | u8 | 0-23, UTC |
| 44 | `wwvb_minute` | u8 | 0-59 |
| 45 | `wwvb_second` | u8 | The second that began at the IRQ- falling edge (p. 9), the only field a tracking reception sets (p. 10) |
| 46 | `wwvb_dst_month` | u8 | Next DST transition: month, binary |
| 47 | `wwvb_dst_day` | u8 | Day, binary |
| 48 | `wwvb_dst_hour` | u8 | Register 0x0C as read: DSTSpecial in bits 7-4, the BCD UTC hour in bits 3-0 (p. 22) |
| 49 | `wwvb_irq_ms` | u32 | `uptime_ms` at the IRQ- falling edge: the master times the second from `uptime_ms - wwvb_irq_ms` |
| 53 | `wwvb_receptions` | u16 | Successful receptions since boot, wrapping |
| 55 | `reserved` | u8 | 0 |

ES100 handling (data sheet v0.97): EN high, wait for the wake-up, write Control 0 (0x01, 0x03 or
0x05 for a one-minute frame; 0x13 or 0x15 for tracking, pp. 16-17), then wait for IRQ- and read
IRQ Status (0x02). RX_COMPLETE: read 0x03-0x0C in one multi-byte read, EN low, `received`.
CYCLE COMPLETE: for a one-minute frame, count the attempt and keep waiting (the ES100 restarts on
its own, p. 9); for tracking, EN low, `failed`. The IRQ- edge is the second boundary within
±100 ms (p. 6). A frame takes ≈ 134 s and a tracking reception ≈ 24.5 s (p. 6). Master loss does
**not** cancel a reception: the ESP32 pauses bus traffic during a reception window by design
([hardware.md](hardware.md#time-sources)), and HV is already off. A one-minute frame retries
until it succeeds or the ESP32 sends `WWVB_CANCEL`.
