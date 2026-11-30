# TFT renderer

Renders the display's touchscreen on a PC, so the companion site can show each mode moving
without filming it. It runs the display firmware's **own** mode code, unchanged:
`firmware/display/src/modes/*.cpp`, with the real `timekeeper.cpp`, `rtc_ds3231.cpp` and
`settings.cpp`. It draws through the same LovyanGFX 1.2.30 and fonts as the firmware, into an
off-screen sprite instead of the panel. The output is a GIF and a poster PNG for each scenario,
in `website/assets/demos/`.

Only the screen is rendered. The Nixies and the dekatron are not drawn; `make_media.py` prints
what they would show at the poster frame, for captions. The renders are not recordings of the
instrument, and the site says so wherever they appear.

## Use

```
pio pkg install -d firmware/display      # once, if the firmware has never been built: fetches LovyanGFX
bash tools/tft_render/build.sh           # g++ (MinGW-w64 on Windows); the library is built once
tools/tft_render/build/render tools/tft_render/build/out
uv run python tools/tft_render/make_media.py tools/tft_render/build/out website/assets/demos
```

Name scenarios after the output folder to run only those, for example
`render build/out collatz pendulum`. Set `RENDER_DEBUG=1` to log each scripted input.

## How it works

* **Scenarios** are listed in `render.cpp`: the mode, its speed, knob turns and touches at given
  times, a warm-up, the length of the clip and its frame interval, and the poster time. Each one
  runs in its own process, from the state the display boots in. The modes are singletons that
  keep their state between entries, as on the display.
* **Time is simulated.** The loop runs a pass every 5 ms of simulated time, as the app does
  (`app.cpp`: `enter()`, then `clearArea()` and `draw()`, then `tick()` on every pass). The
  results are therefore the same on every run. A seeded generator stands in for `esp_random()`
  (Monte Carlo π, Annealing, Travelling salesman), seeded from the scenario's name, or from another scenario's
  (`seedAs`) so that two clips share a random landscape (`anneal` and `anneal-quench`).
* **Host stand-ins** (`host.cpp`, `shim/`):
  * `ui::` draws into the sprite. `text()`, `clearArea()`, `bar()` and `buttons()` are copies of
    `ui.cpp`. The status bar shows what the assembled display shows: NIX, DEK and RTC green, and
    WWVB dim (a receiver, never synced).
  * `netsync::` reports no network set, as on the display until `SYST:WIFI`. For a layout check
    only, `RENDER_FAKE_NTP=1` makes up a synced network and a drift history, shows `NTP` in the
    bar and adds a `clock-drift` scenario (the drift view); `RENDER_FAKE_REM=1` adds `REM` too, the
    fullest bar. Those numbers are invented: never publish media rendered with them.
  * `app::` records the Nixie frame and the last dekatron command instead of sending them.
  * A DS3231 answers on `Wire`, so the firmware's RTC driver and timekeeper run unchanged. Its
    time starts at 2026-11-28 19:10:00 UTC, and the time zone is the firmware default (UTC).
  * `settings.cpp` reads an empty NVS, so every setting is the firmware's default.
  * LovyanGFX is compiled for its SDL platform against a stub `SDL2/SDL.h`. No window is opened,
    and the SDL panel is left out of the build.
* `make_media.py` (Pillow) writes each clip as a looped GIF at 320 × 240, adaptive palette,
  holding the last frame for 2 s. It reports each GIF's size against a 1.5 MB budget. The site
  scales the images 2× with `image-rendering: pixelated`.

When a mode's drawing changes in the firmware, rebuild and rerun this tool to refresh the media.
