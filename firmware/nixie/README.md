# Nixie controller firmware

RP2040-Zero firmware for the Nixie controller board in the finished display. It owns the board's
timing and hardware state: the HV module's 12 V switch and the HV monitor, the HV5622 driver chain
and dimming, and the encoder. The ESP32 decides what is
shown and sends frames over I2C ([architecture](../../docs/architecture.md#ownership)).
**Version 0.2 (2026-12-02): running in the assembled display** with display firmware 0.7, on
I2C protocol 2. WWVB removed: the ES100 driver, `WWVB_START` / `WWVB_CANCEL`, the console's
`wwvb` commands and the WWVB fields of status (56 bytes down to 38). The user dropped WWVB after it
never received in the enclosure ([hardware.md](../../docs/hardware.md#time-sources)). `WWVB_EN`
stays driven low, so a receiver plugged into the landing stays in shutdown. Flash it together with
the display: each accepts only its own protocol version.

**Version 0.1: running on board 1** (USB console checks, 2026-11-28). Since the same day the ESP32
drives it over I2C at 0x21 in the assembled display ([display firmware](../display/README.md) v0.2,
then v0.3): frames, HV, dimming, the encoder and fault clearing, with no bus errors
([Gate 5 notes](../../characterization/nixie/2026-11-19_assembly_log.md#stage-3--into-the-enclosure-harnesses-encoder-rtc-and-wwvb)).
The board bring-up tool is separate:
[`firmware/nixie-bringup/`](../nixie-bringup/README.md).

Toolchain: arduino-pico on PlatformIO, pinned to the same platform commit as the other RP2040
firmware ([development.md](../../docs/development.md#toolchains)).

> [!WARNING]
> High voltage (~170 V). Read the [README safety section](../../README.md#safety-read-this-first).

Every parameter is in [`src/board.h`](src/board.h) with its source.

## Build and flash

```
pio run -d firmware/nixie
```

Hold BOOT while plugging USB (or send `local` then `bootsel` on the console), then copy
`.pio/build/rp2040zero/firmware.uf2` to the RPI-RP2 drive. The I2C contract is
[i2c_protocol.md](../../docs/i2c_protocol.md#nixie-controller); the definitions shared with the ESP32
are in [`firmware/common/nixie_protocol.h`](../common/nixie_protocol.h).

## Behaviour

* **Dark by default.** At reset the board's pull-downs hold `NIX12_EN` and `DRV_BL` low. The
  firmware latches a blank frame with a chain check before `BL` can be released. If the check fails
  (no 12 V logic rail yet), `BL` stays low and the check is retried every second.
* **HV:** `HV_ON` closes the module's 12 V switch. It has no timer: the master's traffic keeps it
  on, and **5 s without I2C traffic** switches it off and blanks the tubes (master loss).
* **HV trip filter:** NIX_HV is read every 1 ms. **Three readings in a row above 200 V** open the
  switch and latch `hv_over`. The bring-up firmware tripped on one reading; that gave false trips
  on USB-traffic glitches and with a scope ground on board GND (Gate 4). +12V_SW below 10.8 V from
  200 ms after `HV_ON` latches `sw12_low`.
* **Frames:** one `FRAME` write is shifted, checked against the DATA OUT readback and latched in
  one go. A readback mismatch blanks the tubes, switches HV off and latches `chain`.
* **Dimming:** PWM on `BL` at 500 Hz, duty 0 (blanked) or 8-255 (bring-up decision). Values 1-7
  are rejected.
* **Encoder:** sampled every 500 µs with the full Gray-code table, and counted at the rest state.
  The switch is debounced over 10 ms. Status carries the cumulative count and wrapping press and
  release counts. One count per detent (4 transitions), clockwise up: measured on board 1.

## USB console

115200 baud, one command per line. The console sends the same frames as the I2C master, through
the same checks. `local` takes ownership from I2C, so I2C writes other than `PING` get
`not_owner` and master loss is suspended; `remote` hands ownership back.

| Command | Does |
|---|---|
| `status` | The status block, decoded |
| `local` / `remote` | Take or release ownership |
| `on` / `off` | `HV_ON` / `HV_OFF` |
| `show <6 of 0-9 or ->` `[points hex]` | `FRAME`, tube 1 first; points bit 2(t-1) left, 2(t-1)+1 right |
| `bl <0 or 8-255>` | `BRIGHTNESS` |
| `clear` | `CLEAR_FAULT` |
| `inject <n>` | Bench hook: the next n HV readings read 250 V (tests the trip filter) |
| `bootsel` | Reboot to the USB bootloader (HV off only) |
