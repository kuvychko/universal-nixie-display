# Host interface

SCPI-style ASCII commands over the display board's USB serial port, following the
nanovolt-divider's approach. Full SCPI and USBTMC are out of scope for Rev A.
**Draft — spellings are proposals (plan §6).** What the firmware implements, with exact
parameters: [firmware/display/README.md](../firmware/display/README.md#host-interface-scpi).

## Framing

_Open:_ baud rate, line terminator, maximum line length, response timeout, number formatting,
behaviour on host open (the CH340 resets the ESP32 on open in the divider). On this board, opened
with DTR and RTS held off (pyserial, Windows 11), the ESP32 did not reset: no boot output and the
running mode kept (2026-12-11, display v0.8; `tools/display_demo.py` opens it this way). Opening
with the default DTR/RTS is untested.
The boot counter and uptime are queryable so a host can detect reboots and restore its display.

## Commands

| Command | Intent |
|---|---|
| `*IDN?` | Instrument identity and firmware version |
| `SYST:ERR?` | Retrieve queued error |
| `DISP:MODE PRESET` / `DISP:MODE REMOTE` | Explicit ownership of the display. In PRESET the display runs its own modes, and `NIX:`/`DEK:` output commands are refused (-221). Saved across power-off (display v0.2) |
| `DISP:PRES CLOCK\|COLLATZ\|PRIMES\|KAPREKAR\|PI\|LOGISTIC\|DIGPI\|DIGE\|PENDULUM\|DPENDULUM\|BASES\|SIMPLEX\|ANNEAL\|TSP` | Run a built-in mode; also selects PRESET (display v0.2; PENDULUM to BASES v0.3; SIMPLEX and ANNEAL v0.4; TSP v0.5) |
| `DISP:SPEed i` / `DISP:SPEed?` | The current mode's speed setting, saved per mode; `index,count,label` (display v0.3) |
| `DISP:SLEep` / `DISP:WAKE` / `SYST:SLEep 0\|5\|15\|30\|60` | Tubes dark now, wake, or after that many idle minutes (display v0.3) |
| `DISP:BRIG 8-255` | TFT backlight while awake, saved; the Nixies have their own `NIX:BRIG` (display v0.5) |
| `SYST:NIGHt h,m,h,m\|ON\|OFF` | Night hours: tubes dark from the first local time to the second (display v0.3) |
| `DISP:VALUE 12.3456` | Format a numeric value into available digits |
| `DISP:TEXT "FREQUENCY"` | TFT label |
| `DISP:UNIT "Hz"` | TFT units |
| `NIX:RAW "012345"` | Exact digits, including leading zeroes (display v0.2: `-` or space dark, optional points mask) |
| `NIX:HV ON\|OFF`, `NIX:BRIG 8-255`, `NIX:CLE`, `NIX:STAT?` | Nixie HV, dimming, fault clear, status (display v0.2) |
| `SYST:TIME h,m,s` / `SYST:DATE y,m,d` / `SYST:TZ min[,US\|NONE]` | UTC time and date, written to the RTC; local offset and DST rule (display v0.2) |
| `RTC?` | RTC time, oscillator-stop flag, temperature (display v0.2) |
| `SYST:WIFI "ssid"[,"password"]\|OFF` | The house network for NTP, saved; the query never returns the password (display v0.6) |
| `NTP:SYNC` / `NTP:ABOR` / `NTP:STAT?` / `NTP:TIME h,m\|OFF` / `NTP:SERV "host"` / `NTP:DRIF?` / `NTP:DRIF:STAT?` / `NTP:DRIF:CLE` | Network time sync now, cancel, result, daily sync time, server, the RTC drift history (display v0.6), its statistics and control limits, clear them (v0.8); the history 256 deep, `NTP:DRIF? max` (v0.9) |
| `DIAG:HEAP?` | Internal RAM free, largest block, least free since boot (display v0.6) |
| `DIAG:NVS?` | Room in the settings partition, and whether the drift history saved (display v0.9) |
| `DEK:HOME` / `DEK:HOME?` | Request homing / query status |
| `DEK:POS 4` | Move to a main-cathode position |
| `DEK:ROT 2` | Rotate at a specified rate; units fixed by protocol |
| `DEK:LIGHT` / `DEK:DARK` | Strike and home / HV off |
| `DEK:STEP -3` | Queue relative steps (event-driven demos) |
| `DEK:STOP` | Stop at a cathode, clear queue and effect |
| `DEK:EFF SWING,4,2,1.5` | Run a local animation (`SWING`, `BOUNCE`, `SPIN`) with its parameters |
| `DEK:WEDGE 2.3,5.7` / `DEK:EYE 4,1.5` / `DEK:GAUGE 6.5` | Lit wedge between bookends, centred wedge (magic eye) or gauge, in cathodes; within the validated step limits |
| `DEK:STAT?` | Power state, position, fault, counters |

## Display rules

* Signs and engineering units go on the TFT; IN-14 has no minus sign.
* Overflow is an error, never silently wrapped.
* Stale remote data is marked on the TFT; hold-vs-blank behaviour: _open_.
