// TFT renderer: runs the display firmware's own modes on the PC and records the touchscreen.
//
// Each scenario selects a mode, sets its speed, scripts knob turns and touches at given times, and
// runs the mode's tick() in simulated time as the app does (app.cpp: enterMode, then clearArea and
// draw, then tick every pass). The screen is sampled every frame interval into
// out/<slug>.rgb (unique frames, 320 x 240 RGB) and out/<slug>.json (each frame's duration, and
// what the Nixies and the dekatron would show at that moment). make_media.py turns those into a
// GIF and a poster PNG.
//
//   render [out_dir] [slug ...]     (default out_dir: out; default: every scenario)
// SPDX-License-Identifier: MIT
#include <string>
#include <vector>

#include "host.h"

#include "modes.h"
#include "settings.h"
#include "timekeeper.h"
#include "ui.h"

namespace {

struct Action {
    uint32_t atMs;
    enum Kind { ENC, TOUCH } kind;
    int a, b; // ENC: detents; TOUCH: x, y
};

struct Scenario {
    const char *slug;
    Mode &(*mode)();
    int speed;               // -1: the mode's default
    std::vector<Action> actions;
    uint32_t warmMs;         // run before recording starts
    uint32_t lengthMs;       // recorded
    uint32_t frameMs;        // one frame per this many ms
    uint32_t posterMs;       // the poster frame, from the start of the recording
    const char *seedAs = nullptr; // seed the random source as this scenario does (default: its own slug)
};
// Action times count from the mode's start (warm-up included), so a view can be set up before the
// recording begins.

Action enc(uint32_t at, int d) { return {at, Action::ENC, d, 0}; }
Action touch(uint32_t at, int x, int y) { return {at, Action::TOUCH, x, y}; }

// A sweep of the knob: one detent every stepMs from at, n detents in all (sign = direction).
void sweep(std::vector<Action> &v, uint32_t at, int n, uint32_t stepMs)
{
    for (int i = 0; i < abs(n); i++) {
        v.push_back(enc(at + i * stepMs, n > 0 ? 1 : -1));
    }
}

std::vector<Scenario> scenarios()
{
    const int MID = ui::AREA_Y + ui::AREA_H / 2;
    std::vector<Scenario> s;
    s.push_back({"clock", clockMode, -1, {}, 300, 10000, 100, 9500});
    if (getenv("RENDER_FAKE_NTP")) { // layout check only (host.cpp, netsync): not for the site
        s.push_back({"clock-drift", clockMode, -1, {touch(1000, ui::W / 2, MID)}, 300, 3000, 100, 2500});
    }
    // x4: 50 ms a step, 27 reaches 1 in 111 steps (5.6 s).
    s.push_back({"collatz", collatzMode, 4, {}, 0, 8000, 80, 7000});
    // 20 counts/s, after 40 s.
    s.push_back({"primes", primesMode, 4, {}, 40000, 10000, 100, 9900});
    s.push_back({"kaprekar", kaprekarMode, 3, {}, 0, 15000, 66, 14000});
    s.push_back({"kaprekar-all", kaprekarMode, 3, {touch(0, 160, MID)}, 0, 1500, 500, 1000});
    {
        // Every-number view, base 5, then back to the steps view: a base-5 journey into its cycle.
        std::vector<Action> a = {touch(0, 160, MID), enc(50, -5), touch(100, 160, MID)};
        s.push_back({"kaprekar-base5", kaprekarMode, 3, a, 200, 18000, 66, 17000});
    }
    // 1000 points/s.
    s.push_back({"monte-carlo-pi", piMode, 3, {}, 0, 10000, 100, 9900});
    {
        // r from 2.80 to 3.90 in steps of 0.01, ten a second.
        std::vector<Action> a = {enc(0, -77)};
        sweep(a, 1000, 110, 100);
        s.push_back({"logistic-map", logisticMode, -1, a, 0, 13000, 100, 12500});
    }
    {
        std::vector<Action> a = {touch(0, 160, MID), enc(10, -77)};
        sweep(a, 1000, 110, 100);
        s.push_back({"logistic-bifurcation", logisticMode, -1, a, 0, 13000, 100, 12500});
    }
    // 50 digits/s.
    s.push_back({"digits-pi", digitsPiMode, 5, {}, 0, 10000, 100, 9900});
    s.push_back({"digits-e", digitsEMode, 5, {}, 0, 10000, 100, 9900});
    s.push_back({"pendulum", pendulumMode, -1, {}, 0, 6000, 66, 5000});
    // Start angle 170 degrees (default 120).
    s.push_back({"double-pendulum", doublePendulumMode, -1, {enc(0, 50)}, 0, 10000, 66, 9000});
    s.push_back({"bases-stars", basesMode, -1, {}, 0, 20000, 100, 19500});
    // Pascal's triangle mod 5: the panel on the right switches to it.
    s.push_back({"bases-pascal", basesMode, -1, {enc(0, -5), touch(10, 250, MID)}, 0, 5000, 100, 4900});
    // The long walk up a chain of uneven edges (problem 2): five pivots, at x1.
    s.push_back({"simplex", simplexMode, -1, {enc(0, 1)}, 0, 12000, 80, 10500});
    // The degenerate corner (problem 3): three lines meet at (8, 3); the third pivot does not move.
    s.push_back({"simplex-degenerate", simplexMode, -1, {enc(0, 2)}, 0, 11000, 80, 5300});
    // The Klee-Minty cube (problem 4), at x2: all eight corners, the view turning before each pivot.
    s.push_back({"simplex-klee-minty", simplexMode, 3, {enc(0, 3)}, 0, 10500, 66, 9600});
    // One landscape and start (the seeded random source) in three regimes: good at x2, the quench
    // at x1/4 so it can be seen, too hot at x2.
    s.push_back({"anneal", annealMode, 3, {}, 0, 7500, 80, 7000});
    s.push_back({"anneal-quench", annealMode, 0, {enc(0, -1)}, 0, 6500, 80, 6200, "anneal"});
    s.push_back({"anneal-hot", annealMode, 3, {enc(0, 2)}, 0, 7500, 80, 7000, "anneal"});
    // 50 cities at x2: 2-opt done in about 1 s, LK in about 10 s; then 200 cities at x4.
    s.push_back({"tsp", tspMode, 3, {}, 0, 7500, 80, 7000});
    s.push_back({"tsp-200", tspMode, 4, {enc(0, 4)}, 0, 7500, 80, 7000});
    s.push_back({"tsp-500", tspMode, 5, {enc(0, 7)}, 0, 16000, 100, 15500});
    return s;
}

const char *const BAR_LABELS[5] = {"-", "<", "Menu", ">", "+"}; // as app.cpp

void drawBar(Mode &m)
{
    // As app.cpp drawBar() on the assembled display: both controllers lit and well, the RTC good, a
    // WWVB receiver present that has never synced (dim), not REMOTE.
    // NTP hidden: no network set (RENDER_FAKE_NTP: synced; RENDER_FAKE_REM: REMOTE too, the fullest bar).
    ui::Indicator ind[6] = {{"NIX", ui::C_OK},
                            {"DEK", ui::C_OK},
                            {"RTC", ui::C_OK},
                            {"WWVB", ui::C_DIM},
                            {"NTP", getenv("RENDER_FAKE_NTP") ? ui::C_OK : (uint16_t)0},
                            {"REM", getenv("RENDER_FAKE_REM") ? ui::C_ACCENT : (uint16_t)0}};
    char clock[24] = "--:--:--";
    uint32_t u = tk::utc();
    if (u) {
        civil::Time c = civil::fromUnix(tk::local(u));
        snprintf(clock, sizeof(clock), "%02u:%02u:%02u", c.hour, c.minute, c.second);
    }
    ui::bar(getenv("RENDER_FAKE_REM") ? "Remote" : m.title(), clock, ind, 6);
}

void jsonString(FILE *f, const char *s)
{
    fputc('"', f);
    for (; *s; s++) {
        if (*s == '"' || *s == '\\') {
            fputc('\\', f);
        }
        fputc(*s, f);
    }
    fputc('"', f);
}

void run(const Scenario &sc, const std::string &outDir)
{
    const uint32_t PASS_MS = 5; // one app loop pass
    auto &scr = host::screen();
    scr.fillScreen(ui::C_BG);
    host::seed(0x5EED0000ull + std::hash<std::string>{}(sc.seedAs ? sc.seedAs : sc.slug));
    host::setRtc(civil::toUnix(2026, 11, 28, 19, 10, 0));
    tk::begin();

    Mode &m = sc.mode();
    m.enter();
    if (sc.speed >= 0) {
        m.setSpeed(sc.speed);
    }
    ui::buttons(BAR_LABELS, 5);
    bool needDraw = true;

    std::string base = outDir + "/" + sc.slug;
    FILE *rgb = fopen((base + ".rgb").c_str(), "wb");
    FILE *js = fopen((base + ".json").c_str(), "w");
    if (!rgb || !js) {
        fprintf(stderr, "cannot write %s.*\n", base.c_str());
        exit(1);
    }
    std::vector<uint8_t> cur(ui::W * ui::H * 3), last;
    struct Out {
        uint32_t durMs;
        std::string nixie, dek;
        uint32_t atMs;
    };
    std::vector<Out> frames;
    size_t next = 0;
    uint32_t t0 = millis();
    uint32_t end = sc.warmMs + sc.lengthMs;
    uint32_t nextFrame = sc.warmMs;
    for (uint32_t t = 0; t <= end; t = millis() - t0) {
        // Actions are timed from the mode's start; the recording starts after the warm-up.
        while (next < sc.actions.size() && t >= sc.actions[next].atMs) {
            const Action &a = sc.actions[next++];
            if (getenv("RENDER_DEBUG")) {
                fprintf(stderr, "t=%u action at %u: %s %d,%d\n", t, a.atMs, a.kind == Action::ENC ? "enc" : "touch", a.a, a.b);
            }
            if (a.kind == Action::ENC) {
                m.onEncoder(a.a);
            } else {
                m.onTouch((int16_t)a.a, (int16_t)a.b);
            }
        }
        tk::poll();
        if (needDraw) {
            needDraw = false;
            ui::clearArea();
            m.draw();
        }
        m.tick();
        if (t >= nextFrame) {
            nextFrame += sc.frameMs;
            drawBar(m);
            uint8_t *p = cur.data();
            for (int y = 0; y < ui::H; y++) {
                for (int x = 0; x < ui::W; x++) {
                    auto c = scr.readPixelRGB(x, y);
                    *p++ = c.R8();
                    *p++ = c.G8();
                    *p++ = c.B8();
                }
            }
            const auto &tu = host::tubes();
            if (!frames.empty() && cur == last && frames.back().nixie == tu.nixie && frames.back().dek == tu.dekatron) {
                frames.back().durMs += sc.frameMs;
            } else {
                fwrite(cur.data(), 1, cur.size(), rgb);
                frames.push_back({sc.frameMs, tu.nixie, tu.dekatron, t - sc.warmMs});
                last = cur;
            }
        }
        host::advanceMs(PASS_MS);
    }
    m.leave();
    fclose(rgb);

    // The poster: the frame on screen at posterMs.
    size_t poster = 0;
    for (size_t i = 0; i < frames.size(); i++) {
        if (frames[i].atMs <= sc.posterMs) {
            poster = i;
        }
    }
    fprintf(js, "{\n  \"slug\": ");
    jsonString(js, sc.slug);
    fprintf(js, ",\n  \"title\": ");
    jsonString(js, m.title());
    fprintf(js, ",\n  \"width\": %d,\n  \"height\": %d,\n  \"poster\": %zu,\n  \"frames\": [\n", ui::W, ui::H, poster);
    for (size_t i = 0; i < frames.size(); i++) {
        fprintf(js, "    {\"at_ms\": %u, \"duration_ms\": %u, \"nixie\": ", frames[i].atMs, frames[i].durMs);
        jsonString(js, frames[i].nixie.c_str());
        fprintf(js, ", \"dekatron\": ");
        jsonString(js, frames[i].dek.c_str());
        fprintf(js, "}%s\n", i + 1 < frames.size() ? "," : "");
    }
    fprintf(js, "  ]\n}\n");
    fclose(js);
    printf("%-22s %4zu frames  poster %zu: nixies \"%s\", dekatron %s\n", sc.slug, frames.size(), poster,
           frames[poster].nixie.c_str(), frames[poster].dek.c_str());
}

} // namespace

int main(int argc, char **argv)
{
    std::string outDir = argc > 1 ? argv[1] : "out";
    std::vector<std::string> want(argv + (argc > 2 ? 2 : argc), argv + argc);
    if (want.size() != 1) {
        // The modes are singletons that keep their state from one entry to the next, as on the
        // display. So each scenario runs in a fresh process, from the state the display boots in.
        int failed = 0;
        for (const Scenario &sc : scenarios()) {
            bool pick = want.empty();
            for (const auto &w : want) {
                pick |= w == sc.slug;
            }
            if (pick) {
                std::string self = argv[0];
                std::string cmd = "\"" + self + "\" \"" + outDir + "\" " + sc.slug;
#ifdef _WIN32
                // cmd.exe: backslashes in the program path, and the whole line quoted once more
                // (cmd strips the outer pair).
                for (char &c : self) {
                    c = c == '/' ? '\\' : c;
                }
                cmd = "\"\"" + self + "\" \"" + outDir + "\" " + sc.slug + "\"";
#endif
                failed |= system(cmd.c_str()) != 0;
            }
        }
        return failed;
    }
    host::begin();
    settings::begin(); // the firmware's defaults (an empty NVS)
    for (const Scenario &sc : scenarios()) {
        if (sc.slug == want[0]) {
            run(sc, outDir);
            return 0;
        }
    }
    fprintf(stderr, "no scenario %s\n", want[0].c_str());
    return 1;
}
