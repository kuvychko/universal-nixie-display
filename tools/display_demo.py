#!/usr/bin/env python3
"""
Demo reel for filming the assembled display, driven over the ESP32's USB SCPI port
(docs/host_interface.md, firmware/display/README.md). Two cuts, each with a voice-over sheet:

    uv run --group bench python tools/display_demo.py --script highlight     # the narration sheet
    uv run --group bench python tools/display_demo.py highlight              # ~1 min reel
    uv run --group bench python tools/display_demo.py walkthrough            # ~4.5 min, every mode
    uv run --group bench python tools/display_demo.py walkthrough --scenes anneal,tsp --countdown 3
    uv run --group bench python tools/display_demo.py walkthrough --list

Scenes start on a fixed schedule from the moment the countdown ends (not one after another as
the serial link allows), so the timecodes on the narration sheet match the footage, and the log
printed during the take gives the same timecodes for the edit.

Before the take the script turns off sleep and night hours and sets the brightness you give.
Afterwards, including on Ctrl+C or an error, it puts back every setting it changed: sleep, night
hours, both brightnesses, each mode's speed, PRESET/REMOTE and the mode. Restoring the speeds
steps through the modes once, after the take.

The modes keep their knob-set state (Collatz start, logistic r, simplex problem, ...) in RAM
until reboot, and several move on by themselves after their result. For takes that match the
narration, power-cycle the display, let the dekatron strike in the clock, then run the script.
Opening the port does not reset the ESP32 (DTR and RTS held off; checked 2026-12-11, v0.8).

Narration is sized at about 2.3 words/s; --script flags a line that will not fit its scene.
Lines marked "cue" are optional on-camera actions (touch, knob) for whoever is free to make them;
the narration never depends on them.

SPDX-License-Identifier: MIT
"""

import argparse
import math
import random
import sys
import time
from dataclasses import dataclass, field

import serial
from serial.tools import list_ports

CH340_VID = 0x1A86
WORDS_PER_S = 2.3
STREAM_HZ = 20  # remote dekatron/Nixie updates; frames go to the controllers over I2C
EYE_TOP = 9     # cathode near 12 o'clock as mounted (tools/dekatron_showcase.py)
TWO_POINTS = 0x88  # right points of tubes 2 and 4: the clock's separators


@dataclass
class Scene:
    name: str
    secs: float
    vo: str
    mode: str | None = None  # DISP:PRES keyword; None: a remote scene (method on Demo)
    speed: int | None = None  # DISP:SPEed index; None: leave the mode's own
    cue: str = ""
    run: str = ""  # Demo method for remote scenes
    notes: list = field(default_factory=list)


# ---------------------------------------------------------------- the cuts
# Facts in the narration come from the mode headers in firmware/display/src/modes/. Speeds:
# multiplier modes 0-5 = x1/4, x1/2, x1, x2, x4, x8; PI 0-4 = 10, 50, 200, 1000, 5000 points/s;
# PRIMES 0-4 = 1, 2, 5, 10, 20 counts/s; DIGPI/DIGE 0-6 = 1, 2, 5, 10, 20, 50, 100 digits/s.

HIGHLIGHT = [
    Scene("clock", 7, "Six Nixie tubes, a dekatron and a touchscreen. It keeps time, and it does "
          "mathematics.", mode="CLOCK"),
    # 27 takes 111 steps: 5.6 s at x4 (200 ms a step at x1), then two turns of the dekatron
    Scene("collatz", 9, "Collatz: halve it if even, triple and add one if odd. Twenty-seven climbs "
          "to 9,232, then falls to one.", mode="COLLATZ", speed=4),
    Scene("pi", 7, "Random points estimate pi. The dekatron's eye closes as the error shrinks.",
          mode="PI", speed=3),
    Scene("digits", 4, "Or compute it, digit by digit.", mode="DIGPI", speed=6),
    Scene("logistic", 6, "The logistic map, at the edge of chaos.", mode="LOGISTIC"),
    # 120 degrees: the ghost is an arm length away after ~10 s of simulated time (PC model of the
    # firmware's integrator, 2026-12-11); at x2 that is ~5 s into the scene
    Scene("double pendulum", 9, "A double pendulum, and a ghost started a hundred-thousandth of a "
          "radian away. Watch them part.", mode="DPENDULUM", speed=3),
    # 50 cities at x4: 2-opt done in well under a second, Lin-Kernighan in a few
    Scene("salesman", 11, "The travelling salesman: two-opt against Lin-Kernighan. Same cities, "
          "same budget.", mode="TSP", speed=4),
    Scene("remote", 6, "And over USB, it's a display for anything you connect.", run="remote_short"),
    Scene("end", 3, "", mode="CLOCK"),
]

WALKTHROUGH = [
    Scene("clock", 14, "This is the Universal Nixie Display: six IN-14 Nixie tubes, an A101 dekatron, "
          "and a touchscreen. As a clock, the dekatron's glow steps once a second, one turn every "
          "ten.", mode="CLOCK", cue="touch the screen at ~8 s: the RTC drift chart"),
    Scene("primes", 15, "Primes. It counts up, keeping the latest prime on the tubes. The dekatron "
          "measures the gap since the last one, and spins on a twin prime. The screen draws an Ulam "
          "spiral.", mode="PRIMES", speed=4),
    Scene("collatz", 17, "Collatz: halve it if even, triple and add one if odd. Starting from "
          "twenty-seven, it climbs to 9,232 before it falls to one, a hundred and eleven steps. "
          "Nobody has proved that every start gets there.", mode="COLLATZ", speed=3),
    Scene("kaprekar", 18, "Kaprekar's routine. Sort the digits high to low, then low to high, and "
          "subtract. In base ten, almost every four-digit start reaches 6174 within seven steps, and "
          "6174 gives itself back.", mode="KAPREKAR", speed=3),
    Scene("bases", 16, "Bases. One seventh in base ten repeats one, four, two, eight, five, seven, "
          "a star on a circle of ten points. Whether a fraction ends or repeats depends on the "
          "base.", mode="BASES", cue="touch the right-hand panel near the end: Pascal's triangle"),
    Scene("monte carlo", 15, "Monte Carlo. Throw random points at a square. The fraction inside the "
          "quarter circle is pi over four, and the dekatron's eye closes as the estimate "
          "converges.", mode="PI", speed=2),
    Scene("digits of pi", 12, "Or compute pi exactly, ten thousand digits, with a spigot algorithm "
          "in integer arithmetic. The screen checks how evenly the digits fall.", mode="DIGPI",
          speed=4),
    Scene("digits of e", 8, "And the same for e, one digit at a time.", mode="DIGE", speed=4),
    Scene("logistic", 16, "The logistic map: one line of arithmetic, x goes to r x times one minus "
          "x. Near r of three point five seven, the period doubling turns into chaos.",
          mode="LOGISTIC", cue="touch the screen at ~8 s: the bifurcation diagram"),
    Scene("pendulum", 14, "A simple pendulum. The dekatron's glow swings with it, and the screen "
          "draws its phase portrait, angle against angular velocity.", mode="PENDULUM",
          cue="turn the knob: a longer pendulum, a longer period"),
    Scene("double pendulum", 22, "Add a second arm and it becomes chaotic. A ghost pendulum, in "
          "blue, starts a hundred-thousandth of a radian away. For a while they move together. "
          "Then the difference grows, and they go their separate ways.", mode="DPENDULUM", speed=2),
    Scene("simplex", 18, "The simplex method. Linear programming walks the corners of the feasible "
          "region, each pivot sliding along an edge to a better corner, until no edge improves.",
          mode="SIMPLEX", speed=2),
    Scene("annealing", 22, "Simulated annealing. A walker on a random landscape takes every step "
          "downhill, and some uphill, fewer as the temperature falls. Cool it slowly enough and it "
          "finds the deepest well. The tubes show temperature and energy.", mode="ANNEAL",
          speed=2),
    Scene("salesman", 20, "The travelling salesman. The same fifty cities, solved twice with the "
          "same budget of work: two-opt on the left, Lin-Kernighan on the right. Lin-Kernighan "
          "takes longer, and ends closer to the best tour.", mode="TSP", speed=3),
    Scene("remote", 25, "Everything can also be driven from a computer over USB, with SCPI "
          "commands. A magic eye, a gauge, or any digits. Here the script hands the time back to "
          "the clock.", run="remote_long"),
    Scene("end", 8, "The Universal Nixie Display. Open hardware and open firmware.", mode="CLOCK"),
]

CUTS = {"highlight": HIGHLIGHT, "walkthrough": WALKTHROUGH}


def tc(t):
    return f"{int(t // 60)}:{t % 60:04.1f}"


def schedule(scenes):
    t, out = 0.0, []
    for s in scenes:
        out.append((t, s))
        t += s.secs
    return out, t


def print_script(cut, scenes):
    plan, total = schedule(scenes)
    print(f"# Narration: {cut}, {tc(total)}\n")
    print(f"Paced at {WORDS_PER_S} words/s. Timecodes from the end of the countdown.\n")
    for t, s in plan:
        words = len(s.vo.split())
        need = words / WORDS_PER_S
        flag = "" if need <= s.secs else f"  **LONG: {need:.1f} s of words**"
        print(f"**{tc(t)} - {tc(t + s.secs)}  {s.name}** ({words} words, {need:.1f}/{s.secs:g} s){flag}  ")
        print(s.vo or "_(no narration)_")
        if s.cue:
            print(f"\n_cue (optional): {s.cue}_")
        print()


# ---------------------------------------------------------------- the link


def find_port():
    ports = [p.device for p in list_ports.comports() if p.vid == CH340_VID]
    if len(ports) != 1:
        sys.exit(f"expected one CH340 serial port, found {ports or 'none'}; use --port")
    return ports[0]


class Link:
    def __init__(self, port):
        self.ser = serial.Serial()
        self.ser.port, self.ser.baudrate, self.ser.timeout = port, 115200, 1.0
        self.ser.dtr = self.ser.rts = False  # the CYD's auto-reset wiring: keep the ESP32 running
        self.ser.open()

    def w(self, cmd):
        self.ser.write((cmd + "\n").encode())

    def q(self, cmd):
        self.ser.reset_input_buffer()
        self.w(cmd)
        line = self.ser.readline().decode(errors="replace").strip()
        if not line:
            raise RuntimeError(f"no reply to {cmd!r}")
        return line

    def errors(self):
        out = []
        for _ in range(10):
            e = self.q("SYST:ERR?")
            if e.startswith("0,"):
                break
            out.append(e)
        return out

    def dek(self):
        return dict(f.split("=", 1) for f in self.q("DEK:STAT?").split() if "=" in f)


# ---------------------------------------------------------------- the take


class Demo:
    def __init__(self, link, seed):
        self.l = link
        self.rng = random.Random(seed)
        self.t0 = time.monotonic()
        self.saved = {}
        self.speeds = {}  # mode -> speed index before the take
        self.current = None  # the preset running now

    def stamp(self, text):
        print(f"{tc(time.monotonic() - self.t0):>7}  {text}", flush=True)

    # ---- settings
    def save(self):
        l = self.l
        self.saved = {
            "remote": l.q("DISP:MODE?"),
            "preset": l.q("DISP:PRES?"),
            "sleep": l.q("SYST:SLE?"),
            "night": l.q("SYST:NIGH?"),
            "nix": l.q("NIX:BRIG?"),
            "tft": l.q("DISP:BRIG?"),
        }

    def restore(self):
        l, s = self.l, self.saved
        if not s:
            return
        l.w("DISP:MODE PRES")
        for mode, sp in self.speeds.items():
            l.w(f"DISP:PRES {mode}")
            l.w(f"DISP:SPE {sp}")
            time.sleep(0.3)
        l.w(f"DISP:PRES {s['preset']}")
        l.w(f"NIX:BRIG {s['nix']}")
        l.w(f"DISP:BRIG {s['tft']}")
        l.w(f"SYST:SLE {s['sleep']}")
        on, *hm = s["night"].split(",")
        l.w(f"SYST:NIGH {','.join(hm)}")
        if on == "OFF":
            l.w("SYST:NIGH OFF")
        if s["remote"] == "REMOTE":
            l.w("DISP:MODE REM")
        time.sleep(0.3)
        for e in l.errors():
            print(f"restore: {e}", file=sys.stderr)

    def setup(self, nix, tft):
        l = self.l
        idn = l.q("*IDN?")
        print(idn)
        d = l.dek()
        if d.get("mode") == "exercise":
            sys.exit("the dekatron's nightly EXERCISE is running (20 min); film after it ends")
        self.save()
        l.w("SYST:SLE 0")
        l.w("SYST:NIGH OFF")
        l.w("DISP:MODE PRES")
        l.w("DISP:WAKE")
        if nix:
            l.w(f"NIX:BRIG {nix}")
        if tft:
            l.w(f"DISP:BRIG {tft}")
        # the tube must be lit and homed before the camera rolls: 5-10 s after a wake
        end = time.monotonic() + 20
        while time.monotonic() < end:
            d = l.dek()
            if d.get("power") == "lit" and d.get("valid") == "1":
                break
            time.sleep(0.5)
        else:
            sys.exit(f"dekatron not lit and homed: power={d.get('power')} fault={d.get('fault')}")
        for e in l.errors():
            print(f"setup: {e}", file=sys.stderr)

    # ---- scenes
    def preset(self, s):
        l = self.l
        l.w(f"DISP:PRES {s.mode}")
        if s.speed is not None:
            if s.mode not in self.speeds:
                idx, count, _ = l.q("DISP:SPE?").split(",", 2)
                if int(count) > 0:
                    self.speeds[s.mode] = int(idx)
            l.w(f"DISP:SPE {s.speed}")
            label = l.q("DISP:SPE?").split(",", 2)[2]
            return f" [{label}]"
        return ""

    def stream(self, until, fn):
        """Call fn(t) at STREAM_HZ until monotonic time `until`; fn sends its own commands."""
        start = time.monotonic()
        n = 0
        while time.monotonic() < until:
            fn(time.monotonic() - start)
            n += 1
            delay = start + n / STREAM_HZ - time.monotonic()
            if delay > 0:
                time.sleep(min(delay, max(0.0, until - time.monotonic())))

    def eye(self, level):
        """Magic eye 0..1, centred at the top of the ring."""
        hw = 0.5 + 4.5 * min(1.0, max(0.0, level))
        self.l.w(f"DEK:EYE {EYE_TOP},{hw:.2f}")

    def nixies(self, digits, points=0):
        self.l.w(f'NIX:RAW "{digits}",{points}')

    def enter_remote(self, nix):
        l = self.l
        l.w("DISP:MODE REM")
        l.w("NIX:HV ON")
        l.w(f"NIX:BRIG {nix or self.saved['nix']}")
        self.nixies("------")

    def vu(self, until):
        """Magic eye as a level meter, with level digits on the tubes: fast attack, slow release."""
        st = {"lvl": 0.0, "next": 0.0}
        beat = 60 / 112

        def f(t):
            if t >= st["next"]:
                st["lvl"] = max(st["lvl"], self.rng.uniform(0.55, 1.0))
                st["next"] += beat / self.rng.choice((1, 2, 2, 4))
            st["lvl"] *= 0.86
            lvl = min(1.0, st["lvl"] + self.rng.uniform(0, 0.06))
            self.eye(lvl)
            if int(t * STREAM_HZ) % 2 == 0:  # tubes at 10/s
                self.nixies(f"--{round(lvl * 100):3d}-".replace(" ", "-"))

        self.stream(until, f)

    def gauge(self, until):
        """Gauge filling smoothly from K1, the percentage on the tubes."""
        span = until - time.monotonic()

        def f(t):
            x = (1 - math.cos(math.pi * min(1.0, t / span))) / 2
            self.l.w(f"DEK:GAUG {10 * x:.2f}")
            if int(t * STREAM_HZ) % 2 == 0:
                self.nixies(f"--{round(x * 100):3d}-".replace(" ", "-"))

        self.stream(until, f)

    def cascade_to_time(self, until):
        """Every digit through every tube (a slot machine), landing tube by tube on the local time
        as it will be at `until`; the clock then takes over on the same digits."""
        span = until - time.monotonic()
        land = [span * (0.45 + 0.09 * i) for i in range(6)]

        def f(t):
            target = time.strftime("%H%M%S", time.localtime(time.time() + (until - time.monotonic())))
            shown = "".join(target[i] if t >= land[i] else str((int(t * 12) + 3 * i) % 10) for i in range(6))
            self.nixies(shown, TWO_POINTS if t >= land[-1] else 0)
            self.eye(max(0.0, 1 - t / span))

        self.stream(until, f)

    def remote_short(self, until, nix):
        self.enter_remote(nix)
        mid = time.monotonic() + (until - time.monotonic()) * 0.4
        self.vu(mid)
        self.cascade_to_time(until)

    def remote_long(self, until, nix):
        self.enter_remote(nix)
        span = until - time.monotonic()
        a = time.monotonic() + span * 0.36
        b = a + span * 0.28
        self.vu(a)
        self.gauge(b)
        self.cascade_to_time(until)

    def run(self, scenes, nix):
        plan, total = schedule(scenes)
        self.t0 = time.monotonic()
        for t, s in plan:
            due = self.t0 + t
            while time.monotonic() < due:
                time.sleep(min(0.01, due - time.monotonic()))
            until = due + s.secs
            if s.mode and s.mode == self.current and s.speed is None:
                self.stamp(f"{s.name} ({s.mode}, continuing)")
            elif s.mode:
                self.current = s.mode
                extra = self.preset(s)
                self.stamp(f"{s.name} ({s.mode}{extra})")
            else:
                self.stamp(f"{s.name} (remote)")
                getattr(self, s.run)(until, nix)
                self.l.w("DISP:PRES CLOCK")  # back to PRESET, the clock on the digits it landed on
                self.current = "CLOCK"
            if s.cue:
                self.stamp(f"  cue (optional): {s.cue}")
            errs = self.l.errors()
            for e in errs:
                self.stamp(f"  error: {e}")
        while time.monotonic() < self.t0 + total:
            time.sleep(0.01)
        self.stamp("done")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cut", choices=CUTS)
    ap.add_argument("--script", action="store_true", help="print the narration sheet and exit")
    ap.add_argument("--list", action="store_true", help="list the scenes and exit")
    ap.add_argument("--scenes", help="comma-separated scene names, in order (default: the whole cut)")
    ap.add_argument("--port")
    ap.add_argument("--countdown", type=int, default=5, help="seconds to start recording")
    ap.add_argument("--nixie", type=int, help="Nixie brightness for the take, 8-255 (default: as set)")
    ap.add_argument("--tft", type=int, help="screen brightness for the take, 8-255 (default: as set)")
    ap.add_argument("--seed", type=int, default=7, help="level-meter randomness, for repeatable takes")
    args = ap.parse_args()

    scenes = CUTS[args.cut]
    if args.scenes:
        by = {s.name: s for s in scenes}
        names = [n.strip() for n in args.scenes.split(",")]
        bad = [n for n in names if n not in by]
        if bad:
            sys.exit(f"unknown scene(s) {bad}; --list")
        scenes = [by[n] for n in names]
    if args.list:
        for t, s in schedule(scenes)[0]:
            print(f"{tc(t):>7}  {s.name:16} {s.secs:4g} s  {s.mode or 'remote'}")
        return
    if args.script:
        print_script(args.cut, scenes)
        return

    link = Link(args.port or find_port())
    demo = Demo(link, args.seed)
    try:
        demo.setup(args.nixie, args.tft)
        print(f"{args.cut}: {tc(schedule(scenes)[1])}")
        for i in range(args.countdown, 0, -1):
            print(f"rolling in {i}...", flush=True)
            time.sleep(1)
        demo.run(scenes, args.nixie)
    except KeyboardInterrupt:
        print("\nstopped", file=sys.stderr)
    finally:
        print("restoring settings...", flush=True)
        demo.restore()
        link.ser.close()


if __name__ == "__main__":
    main()
