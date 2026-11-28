# Display firmware

ESP32 firmware for the ESP32-2432S028R display board ("CYD"), the instrument's sole I2C master. It
decides what is displayed; the controllers own timing and hardware state
([architecture](../../docs/architecture.md#ownership)).

**Version 0.2: running in the assembled display (2026-11-28): clock, both controllers, RTC,
menu and fault clearing checked; WWVB reception and the demos on the tubes not yet.** New since 0.1:
* the TFT and touch;
* the Nixie controller client and the DS3231 time;
* WWVB sync through the Nixie controller;
* the app layer, with the clock and four mathematical demos (plan §7.5);
* the SCPI commands for all of these.

Version 0.1's I2C path (the dekatron client) is unchanged in behaviour, now on a client shared
with the Nixie controller.

> [!WARNING]
> **At boot it lights the tubes.** In PRESET (the default) the app switches the Nixie HV on and
> lights the dekatron as soon as both controllers answer. For bench work where that is unwanted,
> send `DISP:MODE REMOTE` once; it is saved and holds across power-off.

## Build and flash

```
pio run -d firmware/display
pio run -d firmware/display -t upload --upload-port COMx
```

The platform is pinned to `espressif32@7.1.3` (Arduino core 2.0.17), and LovyanGFX to 1.2.30, as in
nanovolt-divider. Core logging is compiled out, because it would land in the SCPI response stream.
The firmware's own unsolicited lines start with `# `.

## I2C

* The bus is SDA = IO27 and SCL = IO18, on the module's SPI connector, at 100 kHz. The pull-ups are
  on the dekatron board and the RTC module ([i2c_protocol.md](../../docs/i2c_protocol.md)).
* IO18 is also the microSD clock. The card is held deselected, with its command line idle.
* **The controller client** ([`src/controller_client.h`](src/controller_client.h)) serves both
  controllers: the dekatron at 0x20 and the Nixie board at 0x21. Their framing and the first
  12 status bytes are the same.
  * **Every write is confirmed.** The client reads the 12-byte status header, writes the frame,
    and polls the header until `cmd_seq` moves on (up to 50 ms). The command's result is then
    `last_error`. A confirmed write costs about 4 ms of bus time.
  * **Bus failures are reported separately.** A missing ACK, a short read, or a status block from
    another module is `bus`. A write that never shows in `cmd_seq` is `timeout`.
  * **Status is read every 100 ms** from each controller. That keeps both master-loss timers fed
    (5 s) and gives the app the encoder count.
* **The RTC** (DS3231 at 0x68): its seconds register is read every 20 ms, and the change marks the
  second edge; the full time, the oscillator-stop flag (OSF) and the temperature are read at each
  edge. The RTC holds UTC.

## The app

Every input (encoder, touch, SCPI) goes through one path ([`src/app.h`](src/app.h)).

* **PRESET** (the default): the app owns the tubes.
  * It runs one mode. It switches the Nixie HV on, keeps the brightness, and lights the dekatron.
  * It never clears a latched fault by itself. A fault shows as a red indicator in the status bar
    and in `NIX:STAT?` or `DEK:STAT?`. To clear it, choose **Clear faults** in the menu (selected,
    it names the latched faults), or send `NIX:CLE` / `DEK:CLE`; in PRESET both clear whichever
    controller has a fault. The app then brings the tubes back, and a fault still present latches
    again.
  * A refused `HV_ON` is retried every 3 s. A dark dekatron is lit again every 15 s, up to 5 tries
    per mode change.
  * Frames go out only when they change, at most 25 per second.
* **REMOTE:** the host owns the tubes over SCPI. The app only draws the TFT (the latched Nixie frame,
  the dekatron state) and keeps polling.
* **Screen:** a status bar, the mode's area, and five tabs.
  * Status bar indicators: `NIX`, `DEK`, `RTC`, `WWVB` and `REM`. Green is good, amber is off or
    not trusted, red is a fault or no contact.
  * Touch a tab to change mode. This also takes the display back to PRESET.
* **Encoder** (on the Nixie board, read from its status):
  * Push opens the menu: the five modes, Brightness, Sync WWVB now, Clear faults, Close. While it
    is open the mode keeps running on the tubes, but its drawing is held; it repaints on close.
  * Turn moves through it; push picks.
  * On Brightness, push then turn adjusts the duty in steps of 8 (8-255), and push again saves it.
  * With the menu closed, turning goes to the mode.
  * One count per detent, clockwise up (Nixie firmware, measured on board 1).

### Modes

| Mode | Nixies | Dekatron | TFT | Encoder / touch |
|---|---|---|---|---|
| Clock | Local `HHMMSS`; right points of tubes 2 and 4 lit for the first half of each second | Steps to the units of the seconds once a second (one turn per 10 s) | Time, date, UTC offset and DST, last WWVB sync, RTC temperature | — |
| Collatz | n, right-aligned | +1 on 3n+1, −1 on n/2 | The trajectory, scaled to its length and peak | Turn: start value (restarts) |
| Primes | Count, 5 per second by default | One step on each prime | Ulam spiral, primes lit; count, primes found, last prime | Turn: rate 1-20 per second |
| Kaprekar | Tubes 1-4 the number with leading zeroes, tube 6 the iteration | One step per iteration | The iterations, then "6174 in k iterations" | Turn: start value (repdigits skipped) |
| Monte Carlo π | The estimate as `3.14159` (right point of tube 1) | Random walk, ±1 every 0.5 s | Points in the unit square, quarter circle; points, estimate, error | Turn: 10-5000 points/s; touch the plot: restart |

* **Overflow is never wrapped (plan §6).** A Collatz value over 999999 blanks the tubes, flags it
  on the TFT, and moves on to the next start value. The prime count stops at 999999 and says so.
* **Time not set** (no RTC with OSF clear, and no SYST:TIME/DATE or WWVB since boot): the clock
  blinks `000000`, and the TFT says how to set it.

### Clock and windows

* **Local time** = UTC + the standard offset (`SYST:TZ`), plus one hour under the US rule when
  chosen. The US rule runs from 02:00 local standard time on the second Sunday of March to 02:00
  local daylight time on the first Sunday of November (15 U.S.C. 260a).
* **The WWVB window:**
  1. The window opens at the nightly time (`WWVB:WIND`), on `WWVB:SYNC`, or from the menu. It also
     opens once, 30 s after boot, when the time is unknown and a receiver is present.
  2. The app switches the Nixie HV off and sends the dekatron `DARK`. It waits until both report off, then
     sends `WWVB_START`, a one-minute frame with both antennas.
  3. While receiving, it polls the Nixie board every 2 s and the dekatron every 5 s, and leaves the
     RTC alone.
  4. On `received`, it takes the UTC time at the IRQ- edge plus the controller's elapsed
     milliseconds, and writes it to the RTC at the next second boundary. `WWVB:STAT?` reports how
     far the clock was off.
  5. The window gives up after 10 min (about four attempts of 134 s, data sheet p. 6) and cancels
     the reception. An encoder push or a touch also cancels it.
  6. Then PRESET brings the tubes back.
* **Dekatron EXERCISE:** the clock's 1 step/s counts as slow running, so the controller raises
  `exercise_due`. When it is due, the app sends `EXERCISE` (20 min at 200 steps/s) at the nightly
  exercise time. Mode moves are held while it runs.

### Settings

They are kept in NVS (namespace `und`) and survive power-off and reflashing.
* **Saved:** the mode, PRESET/REMOTE, brightness, time zone and DST rule, the WWVB window, the time
  of the last good sync, and the touch calibration.
* **Proposed defaults, not measurements:**
  * WWVB window at 04:00 local: night reception, clear of the 01:00-03:00 DST changeover;
  * EXERCISE at 04:30;
  * brightness 255;
  * UTC with no DST until `SYST:TZ`.
* **The window limits are proposals too** (10 min, polling every 2 s and 5 s). They are confirmed
  by the first receptions in the enclosure.
* **Open:** whether the TFT backlight or the remaining bus traffic disturbs reception.

### Touch and orientation

The screen runs at rotation 3, landscape turned 180 degrees from the module's usual way, as it
sits on the front plate (user, 2026-11-28). Touch uses nanovolt-divider's default mapping for the
same rotation. To calibrate, hold the screen at power-up or send `DIAG:TOUC:CAL`, then tap the three
crosses. `DIAG:TOUC?` reports the raw and mapped coordinates.

## Host interface (SCPI)

USB serial at 115200 baud, one program message per line. The parser is nanovolt-divider's:
* `;` separates commands, and a leading `:` is optional.
* Headers work in long or short form, in any case.
* Errors go to the queue (`SYST:ERR?`), never to the response stream.

The spellings follow the drafts in [host_interface.md](../../docs/host_interface.md). Values out of
range are sent on to the controller, which rejects them (`range`); nothing is clamped. Only a number
that cannot fit its field at all is refused locally (-222). **Output commands** (`NIX:` and `DEK:`
except `PING`, `CLEar` and the queries, and `DIAG:DEK:RAW?`) need `DISP:MODE REMOTE`. In PRESET they get
-221, `Settings conflict;display in PRESET mode`.

| Command | Does |
|---|---|
| `*IDN?` | `UND,Universal Nixie Display,<MAC>,<version>` |
| `SYST:ERR?` | Next queued error. Controller results come back as `-200,"Execution error;dekatron <error>"` (or `nixie`); a bus failure as `-240,"Hardware error;dekatron I2C"` or `...;dekatron no confirmation"` |
| `DISP:MODE PRES\|REM`, `DISP:MODE?` | Ownership of the tubes; saved |
| `DISP:PRES CLOC\|COLL\|PRIM\|KAPR\|PI`, `DISP:PRES?` | Run a mode; also selects PRESET; saved |
| `SYST:TIME h,m,s`, `SYST:TIME?` | UTC time of day, written to the RTC (the date is kept; 2000-01-01 if none is known) |
| `SYST:DATE y,m,d`, `SYST:DATE?` | UTC date, 2000-2099 (the time of day is kept) |
| `SYST:TZ min[,US\|NONE]`, `SYST:TZ?` | Standard offset from UTC in minutes (-720 to 840), and the DST rule |
| `RTC?` | `<UTC ISO 8601 or ->,<osf 0/1>,<temp °C>,<present 0/1>` |
| `WWVB:SYNC` | Open a reception window now (also in REMOTE: it switches both tubes off) |
| `WWVB:ABOR` | Cancel the window |
| `WWVB:STAT?` | `<phase>,<last result>,<last sync UTC>,<clock minus WWVB in ms, or ->,<failed attempts>` |
| `WWVB:WIND h,m` / `WWVB:WIND OFF`, `WWVB:WIND?` | Nightly window start, local time |
| `NIX:HV ON\|OFF` | `HV_ON` / `HV_OFF` |
| `NIX:RAW "012345"[,points]` | `FRAME`, tube 1 first; `-` or a space is dark; points as a number (`0x` for hex), bit 2(t-1) left and 2(t-1)+1 right point of tube t |
| `NIX:BRIG d`, `NIX:BRIG?` | REMOTE: `BRIGHTNESS` (0 or 8-255, judged by the controller). PRESET: the saved brightness, 8-255 |
| `NIX:CLE`, `NIX:PING` | `CLEAR_FAULT`, `PING`. In PRESET, `NIX:CLE` and `DEK:CLE` clear both controllers (as the menu) |
| `NIX:STAT?` | The decoded status block as `key=value` fields, named as on the controller's console |
| `DEK:LIGHt`, `DEK:DARK`, `DEK:HOME`, `DEK:STOP`, `DEK:CLEar`, `DEK:EXERcise`, `DEK:PING` | As the ops |
| `DEK:POSition k[,SHORt\|FWD\|REV]` | `MOVE_TO` |
| `DEK:STEP n` | `MOVE_RELATIVE` |
| `DEK:ROTate r` | `ROTATE`, in steps/s with decimals |
| `DEK:MOTion rate,accel` | `SET_MOTION` |
| `DEK:EFFect SWING,centre,amp,period_s` / `BOUNCE,a,b,rate` / `SPIN,start,end,accel,turns` | Local animations |
| `DEK:WEDGe a,b[,rate]` / `DEK:EYE centre,half_width[,rate]` / `DEK:GAUGe v` | In cathodes, 0.01 resolution. The rate defaults to 2000 steps/s |
| `DEK:IDXcheck open_ms,limit_ms` | `SET_INDEX_CHECK` |
| `DEK:STATus?` | The decoded status block as `key=value` fields, named as on the controller's console |
| `DIAG:I2C?` | Bus counters since boot, `dek_*` then `nix_*` |
| `DIAG:DEK:RAW? "hex"` | Sends any frame and returns the controller's verdict, e.g. `bad_len` (error-path tests) |
| `DIAG:DEK:POLL ON\|OFF` | Stops the dekatron status polling, to test master loss |
| `DIAG:TOUC:CAL`, `DIAG:TOUC?` | Touch calibration; `0` or `1,raw_x,raw_y,x,y` |
