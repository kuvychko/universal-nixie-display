// Clock: local HH MM SS on the six tubes, the separators (right points of tubes 2 and 4) lit for
// the first half of each second, and the dekatron stepping once a second to the units of the
// seconds (a seconds sweep, one turn every 10 s). Without a known time the tubes blink 000000.
// A touch swaps the TFT between the time and the RTC's drift as measured by NTP (netsync.h).
// SPDX-License-Identifier: MIT
#include <math.h>

#include "../app.h"
#include "../modes.h"
#include "../netsync.h"
#include "../settings.h"
#include "../timekeeper.h"
#include "../ui.h"

namespace {

class ClockMode : public Mode {
public:
    const char *title() const override { return "Clock"; }

    void enter() override
    {
        lastUtc_ = 0;
        unsetDrawn_ = false;
        driftView_ = false;
    }

    void draw() override
    {
        lastUtc_ = 0;
        unsetDrawn_ = false;
        driftKey_ = 0xFFFFFFFF;
    }

    void onTouch(int16_t x, int16_t y) override
    {
        (void)x;
        if (y >= ui::AREA_Y && y < ui::AREA_Y + ui::AREA_H) {
            driftView_ = !driftView_;
            ui::clearArea();
            draw();
        }
    }

    void tick() override
    {
        uint32_t u = tk::utc();
        if (!u) {
            tickUnset();
            return;
        }
        if (unsetDrawn_) {
            unsetDrawn_ = false;
            ui::clearArea();
        }
        uint32_t sub = millis() - tk::edgeMs();
        civil::Time c = civil::fromUnix(tk::local(u));
        nixc::Frame f;
        f.digit[0] = c.hour / 10;
        f.digit[1] = c.hour % 10;
        f.digit[2] = c.minute / 10;
        f.digit[3] = c.minute % 10;
        f.digit[4] = c.second / 10;
        f.digit[5] = c.second % 10;
        f.points = sub < 500 ? (nix::pointRight(2) | nix::pointRight(4)) : 0;
        app::show(f);
        if (u != lastUtc_) {
            bool first = lastUtc_ == 0;
            lastUtc_ = u;
            app::dekMoveTo(c.second % 10);
            if (driftView_) {
                drawDrift();
            } else {
                drawTime(u, c, first);
            }
        }
    }

private:
    void tickUnset()
    {
        bool on = (millis() / 500) % 2 == 0;
        nixc::Frame f = nixc::blankFrame();
        if (on) {
            for (int i = 0; i < nix::TUBES; i++) {
                f.digit[i] = 0;
            }
        }
        app::show(f);
        lastUtc_ = 0;
        if (!unsetDrawn_) {
            unsetDrawn_ = true;
            ui::clearArea();
            ui::text("Time not set", ui::W / 2, ui::AREA_Y + 60, ui::C_WARN, ui::C_BG, &fonts::Font4, middle_center);
            ui::text(tk::rtcPresent() ? "RTC oscillator stopped (OSF)" : "no RTC answering at 0x68", ui::W / 2,
                     ui::AREA_Y + 95, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
            ui::text("set it: SYST:DATE y,m,d ; SYST:TIME h,m,s (UTC)", ui::W / 2, ui::AREA_Y + 125, ui::C_DIM,
                     ui::C_BG, &fonts::Font2, middle_center);
            ui::text(netsync::configured() ? "or wait for the network sync" : "or set a network: SYST:WIFI",
                     ui::W / 2, ui::AREA_Y + 145, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
        }
    }

    void drawTime(uint32_t u, const civil::Time &c, bool full)
    {
        auto &g = ui::gfx();
        if (full) {
            ui::clearArea();
        }
        char b[96]; // the lines fit 64; the compiler cannot see that
        snprintf(b, sizeof(b), "%02u:%02u:%02u", c.hour, c.minute, c.second);
        g.setFont(&fonts::Font7);
        g.setTextColor(ui::C_NIXIE, ui::C_BG);
        g.setTextDatum(middle_center);
        g.setTextPadding(300);
        g.drawString(b, ui::W / 2, ui::AREA_Y + 45);
        g.setTextPadding(0);

        static const char *wd[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
        snprintf(b, sizeof(b), "   %s %04d-%02u-%02u   ", wd[c.weekday], c.year, c.month, c.day);
        ui::text(b, ui::W / 2, ui::AREA_Y + 92, ui::C_TEXT, ui::C_BG, &fonts::Font4, middle_center);

        int32_t off = tk::localOffsetS(u) / 60;
        snprintf(b, sizeof(b), "   UTC%c%02ld:%02ld%s   ", off < 0 ? '-' : '+', (long)abs(off) / 60,
                 (long)abs(off) % 60, tk::dstActive(u) ? " (DST)" : "");
        ui::text(b, ui::W / 2, ui::AREA_Y + 118, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);

        if (full || c.second == 0) {
            const settings::Settings &st = settings::get();
            char tn[24];
            if (netsync::configured()) {
                syncTime(tn, sizeof(tn), netsync::info().lastSyncUtc);
                snprintf(b, sizeof(b), "   last NTP sync: %s   ", tn);
            } else {
                snprintf(b, sizeof(b), "   no network set: SYST:WIFI   ");
            }
            ui::text(b, ui::W / 2, ui::AREA_Y + 140, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
            int nd;
            const netsync::Drift *d = netsync::drift(nd);
            if (!tk::rtcPresent()) {
                snprintf(b, sizeof(b), "   no RTC: time kept in RAM only   ");
            } else if (nd) {
                snprintf(b, sizeof(b), "   RTC %.2f C, drift %+.2f s/day (%+.1f ppm)   ", tk::rtcTempC(),
                         netsync::secondsPerDay(d[0]), netsync::ppm(d[0]));
            } else {
                snprintf(b, sizeof(b), "   RTC %.2f C   ", tk::rtcTempC());
            }
            ui::text(b, ui::W / 2, ui::AREA_Y + 160, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
            if (!netsync::configured()) {
                snprintf(b, sizeof(b), "   touch: drift   ");
            } else if (st.ntpOn) {
                snprintf(b, sizeof(b), "   daily sync %02u:%02u   touch: drift   ", st.ntpMin / 60, st.ntpMin % 60);
            } else {
                snprintf(b, sizeof(b), "   daily sync off   touch: drift   ");
            }
            ui::text(b, ui::W / 2, ui::AREA_Y + 180, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
        }
    }

    static void syncTime(char *b, size_t n, uint32_t utc)
    {
        if (!utc) {
            snprintf(b, n, "never");
            return;
        }
        civil::Time s = civil::fromUnix(tk::local(utc));
        snprintf(b, n, "%02u-%02u %02u:%02u", s.month, s.day, s.hour, s.minute);
    }

    // Why the last good sync added no drift measurement; false if it added one or there was none.
    static bool measureNote(char *b, size_t len, const netsync::Info &i)
    {
        switch (i.measure) {
        case netsync::M_SHORT:
            snprintf(b, len, "last sync not counted: set %.1f h before", i.baseAgeS / 3600.0f);
            return true;
        case netsync::M_NOT_NTP:
            snprintf(b, len, "last sync not counted: set %s before",
                     i.baseSrc == tk::SRC_MANUAL ? "by hand" : i.baseSrc == tk::SRC_WWVB ? "by WWVB" : "not by NTP");
            return true;
        case netsync::M_NO_RTC:
            snprintf(b, len, "last sync not counted: no RTC");
            return true;
        case netsync::M_UNSET:
            snprintf(b, len, "last sync not counted: the time was unset");
            return true;
        default:
            return false;
        }
    }

    // A dashed horizontal line.
    static void dashH(int x, int y, int w, uint16_t col)
    {
        auto &g = ui::gfx();
        for (int i = 0; i < w; i += 6) {
            g.drawFastHLine(x + i, y, i + 3 <= w ? 3 : w - i, col);
        }
    }

    // The drift history as a scatter against time: the last DRIFT_N measurements in ppm (up: the RTC
    // runs fast), the newest in neon orange. Both axes fit the data: at least a week across, at least
    // 0.5 ppm high; across, the span grows with the history until it is full (one point per pixel
    // column, daily), then rolls with it. The markers shrink as the points crowd. From DRIFT_LIMITS_MIN measurements on, the mean (solid) and the XmR control limits
    // (dashed) of every measurement since the last clear (netsync.h), and points outside them in red.
    // Redrawn when a sync changes something.
    void drawDrift()
    {
        int n;
        const netsync::Drift *d = netsync::drift(n);
        netsync::DriftStats st = netsync::driftStats();
        netsync::Info inf = netsync::info();
        uint32_t key = (n ? d[0].utc : 0) ^ ((uint32_t)n << 24) ^ (st.n << 12) ^ ((uint32_t)inf.measure << 29) ^
                       inf.lastSyncUtc;
        if (key == driftKey_) {
            return;
        }
        driftKey_ = key;
        ui::clearArea();
        auto &g = ui::gfx();
        char b[72];
        bool noted = measureNote(b, sizeof(b), inf);
        if (!n) {
            ui::text("RTC drift against NTP", ui::W / 2, ui::AREA_Y + 12, ui::C_TEXT, ui::C_BG, &fonts::Font2,
                     middle_center);
            static const char *const L[] = {"Nothing measured yet.",
                                            "",
                                            "Each network sync compares the clock with",
                                            "NTP before setting it. Over 12 h or more",
                                            "since the last NTP sync, that is",
                                            "how far the RTC drifted. The first comes",
                                            "a day after the first NTP sync."};
            for (int i = 0; i < (int)(sizeof(L) / sizeof(L[0])); i++) {
                ui::text(L[i], ui::W / 2, ui::AREA_Y + 44 + i * 17, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
            }
            if (!netsync::configured()) {
                ui::text("No network set: SYST:WIFI", ui::W / 2, ui::AREA_Y + 172, ui::C_WARN, ui::C_BG, &fonts::Font2,
                         middle_center);
            } else if (noted) {
                ui::text(b, ui::W / 2, ui::AREA_Y + 172, ui::C_WARN, ui::C_BG, &fonts::Font2, middle_center);
            }
            return;
        }
        ui::text("RTC drift against NTP, ppm", ui::W / 2, ui::AREA_Y + 9, ui::C_TEXT, ui::C_BG, &fonts::Font2,
                 middle_center);
        netsync::DriftLimits lim = netsync::limits(st);

        // y: the points and the limits, in steps of 1, 2 or 5 x 10^k, four or five of them.
        float lo = netsync::ppm(d[0]), hi = lo;
        for (int i = 1; i < n; i++) {
            lo = fminf(lo, netsync::ppm(d[i]));
            hi = fmaxf(hi, netsync::ppm(d[i]));
        }
        if (lim.valid) {
            lo = fminf(lo, lim.lcl);
            hi = fmaxf(hi, lim.ucl);
        }
        if (hi - lo < 0.5f) {
            float m = (hi + lo) / 2;
            lo = m - 0.25f;
            hi = m + 0.25f;
        }
        float step = 1000;
        for (float k : {0.1f, 0.2f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 50.0f, 100.0f, 200.0f, 500.0f}) {
            if ((hi - lo) / k <= 4) {
                step = k;
                break;
            }
        }
        float y0 = floorf(lo / step - 0.25f) * step, y1 = ceilf(hi / step + 0.25f) * step; // a margin
        int dec = step < 0.95f ? 1 : 0;

        // x: from a week (or the oldest, if longer ago) before the newest, to the newest.
        uint32_t t1 = d[0].utc, span = t1 - d[n - 1].utc;
        span = span < 7 * 86400UL ? 7 * 86400UL : span;
        uint32_t t0 = t1 - span;

        constexpr int PX = 40, PY = ui::AREA_Y + 20, PW = ui::W - PX - 8, PH = 108, IN = 8;
        auto xOf = [&](uint32_t t) { return PX + IN + (int)((float)(t - t0) / span * (PW - 2 * IN)); };
        auto yOf = [&](float v) { return PY + PH - 1 - (int)lroundf((v - y0) / (y1 - y0) * (PH - 1)); };

        g.setFont(&fonts::Font0);
        g.setTextColor(ui::C_DIM, ui::C_BG);
        g.setTextDatum(middle_right);
        for (float v = y0; v <= y1 + step / 2; v += step) {
            int y = yOf(v);
            g.drawFastHLine(PX, y, PW, fabsf(v) < step / 2 ? ui::C_DIM : ui::C_GRID);
            if (fabsf(v) < step / 2) {
                snprintf(b, sizeof(b), "0");
            } else {
                snprintf(b, sizeof(b), "%+.*f", dec, v);
            }
            g.drawString(b, PX - 4, y);
        }
        // Time. While a week spans 22 px or more (up to about 80 days across): a tick at each local
        // midnight, while they stay 4 px apart, and the day of the month under every kth. Beyond, days
        // of the month a fortnight apart no longer say which month: a tick at the first of each month
        // and its name under every kth.
        int32_t off = tk::localOffsetS(t1);
        float perDay = 86400.0f / span * (PW - 2 * IN);
        g.setTextDatum(top_center);
        auto tick = [&](uint32_t t, const char *label) {
            int x = xOf(t);
            g.drawFastVLine(x, PY + PH - (label ? 5 : 3), label ? 5 : 3, ui::C_DIM);
            if (label) {
                g.drawString(label, x, PY + PH + 3);
            }
        };
        if (7 * perDay >= 22) {
            int every = 7;
            for (int k : {1, 2, 5, 7}) {
                if (k * perDay >= 22) {
                    every = k;
                    break;
                }
            }
            uint32_t mid = ((t0 + off) / 86400 + 1) * 86400 - off;
            for (uint32_t t = mid; t <= t1; t += 86400) {
                bool label = (int)((t + off) / 86400) % every == 0;
                if (label) {
                    snprintf(b, sizeof(b), "%u", civil::fromUnix(t + off).day);
                    tick(t, b);
                } else if (perDay >= 4) {
                    tick(t, nullptr);
                }
            }
        } else {
            static const char *const MON[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                                "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
            int every = 12;
            for (int k : {1, 2, 3, 6, 12}) {
                if (k * 30.4f * perDay >= 26) {
                    every = k;
                    break;
                }
            }
            civil::Time c = civil::fromUnix(t0 + off);
            for (int y = c.year, m = c.month;;) { // from the first month start after t0
                if (++m > 12) {
                    m = 1, y++;
                }
                uint32_t t = civil::toUnix(y, m, 1, 0, 0, 0) - off;
                if (t > t1) {
                    break;
                }
                tick(t, (m - 1) % every == 0 ? MON[m - 1] : nullptr);
            }
        }
        g.drawRect(PX, PY, PW, PH, ui::C_GRID);
        if (lim.valid) {
            g.drawFastHLine(PX + 1, yOf(lim.center), PW - 2, ui::C_DIM);
            dashH(PX + 1, yOf(lim.ucl), PW - 2, ui::C_WARN);
            dashH(PX + 1, yOf(lim.lcl), PW - 2, ui::C_WARN);
        }
        // Markers: radius 3 while the points are 9 px or more apart on average, 2 from 4 px, then 1
        // (a full history, a pixel apart, is a band whose spread is the scatter). Those inside the
        // limits first, then those outside in red and never under radius 2, so a crowd never hides
        // one, then the newest.
        float gap = n > 1 ? (float)(d[0].utc - d[n - 1].utc) / span * (PW - 2 * IN) / (n - 1) : 99;
        int r = gap >= 9 ? 3 : gap >= 4 ? 2 : 1;
        auto outside = [&](float v) { return lim.valid && (v > lim.ucl || v < lim.lcl); };
        for (int pass = 0; pass < 2; pass++) {
            for (int i = n - 1; i >= 1; i--) {
                float v = netsync::ppm(d[i]);
                if (outside(v) == (pass == 1)) {
                    g.fillCircle(xOf(d[i].utc), yOf(v), pass && r < 2 ? 2 : r, pass ? ui::C_BAD : ui::C_ACCENT);
                }
            }
        }
        float v0 = netsync::ppm(d[0]);
        g.fillCircle(xOf(d[0].utc), yOf(v0), r + 1, outside(v0) ? ui::C_BAD : ui::C_NIXIE);

        const netsync::Drift &l = d[0];
        char temp[16] = "";
        if (l.tempC100 != INT16_MIN) {
            snprintf(temp, sizeof(temp), ", %.1f C", l.tempC100 / 100.0f);
        }
        snprintf(b, sizeof(b), "last: %+.2f ppm = %+.2f s/day in %.0f h%s", netsync::ppm(l), netsync::secondsPerDay(l),
                 l.intervalS / 3600.0f, temp);
        ui::text(b, ui::W / 2, ui::AREA_Y + 150, ui::C_NIXIE, ui::C_BG, &fonts::Font2, middle_center);
        char since[16];
        civil::Time s = civil::fromUnix(tk::local(st.sinceUtc));
        snprintf(since, sizeof(since), "%02u-%02u", s.month, s.day);
        if (lim.valid) {
            snprintf(b, sizeof(b), "%lu from %s: mean %+.2f, lim %+.2f..%+.2f", (unsigned long)st.n, since,
                     lim.center, lim.lcl, lim.ucl);
        } else {
            snprintf(b, sizeof(b), "%lu from %s: mean %+.2f, limits from %lu", (unsigned long)st.n, since, st.mean,
                     (unsigned long)netsync::DRIFT_LIMITS_MIN);
        }
        ui::text(b, ui::W / 2, ui::AREA_Y + 167, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
        if (noted) {
            measureNote(b, sizeof(b), inf);
            ui::text(b, ui::W / 2, ui::AREA_Y + 184, ui::C_WARN, ui::C_BG, &fonts::Font2, middle_center);
        }
    }

    uint32_t lastUtc_ = 0;
    bool unsetDrawn_ = false;
    bool driftView_ = false;
    uint32_t driftKey_ = 0xFFFFFFFF; // the history last drawn
};

} // namespace

Mode &clockMode()
{
    static ClockMode m;
    return m;
}
