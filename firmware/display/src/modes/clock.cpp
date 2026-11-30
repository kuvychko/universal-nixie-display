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
            ui::text(netsync::configured() ? "or wait for a network or WWVB sync" : "or wait for a WWVB reception",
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
            char tw[24], tn[24];
            syncTime(tw, sizeof(tw), app::wwvbInfo().lastSyncUtc);
            if (netsync::configured()) {
                syncTime(tn, sizeof(tn), netsync::info().lastSyncUtc);
                snprintf(b, sizeof(b), "   last sync: WWVB %s, NTP %s   ", tw, tn);
            } else {
                snprintf(b, sizeof(b), "   WWVB last sync: %s   ", tw);
            }
            ui::text(b, ui::W / 2, ui::AREA_Y + 140, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
            netsync::Drift d;
            if (!tk::rtcPresent()) {
                snprintf(b, sizeof(b), "   no RTC: time kept in RAM only   ");
            } else if (netsync::drift(&d, 1)) {
                snprintf(b, sizeof(b), "   RTC %.2f C, drift %+.2f s/day (%+.1f ppm)   ", tk::rtcTempC(),
                         netsync::secondsPerDay(d), netsync::ppm(d));
            } else {
                snprintf(b, sizeof(b), "   RTC %.2f C   ", tk::rtcTempC());
            }
            ui::text(b, ui::W / 2, ui::AREA_Y + 160, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
            char nt[16] = "";
            if (netsync::configured() && st.ntpOn) {
                snprintf(nt, sizeof(nt), ", NTP %02u:%02u", st.ntpMin / 60, st.ntpMin % 60);
            }
            if (st.wwvbNightly) {
                snprintf(b, sizeof(b), "   window WWVB %02u:%02u%s   touch: drift   ", st.wwvbMin / 60, st.wwvbMin % 60,
                         nt);
            } else {
                snprintf(b, sizeof(b), "   window WWVB off%s   touch: drift   ", nt);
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

    // The drift history: one bar per NTP measurement, oldest on the left, newest in neon orange, in
    // ppm (up: the RTC runs fast). Redrawn when a measurement is added.
    void drawDrift()
    {
        netsync::Drift d[netsync::DRIFT_N];
        int n = netsync::drift(d, netsync::DRIFT_N);
        uint32_t key = n ? d[0].utc + n : 0;
        if (key == driftKey_) {
            return;
        }
        driftKey_ = key;
        ui::clearArea();
        auto &g = ui::gfx();
        ui::text("RTC drift against NTP", ui::W / 2, ui::AREA_Y + 12, ui::C_TEXT, ui::C_BG, &fonts::Font2,
                 middle_center);
        if (!n) {
            static const char *const L[] = {"Nothing measured yet.",
                                            "",
                                            "Each network sync compares the clock with",
                                            "NTP before setting it. Over 12 h or more",
                                            "since the last NTP or WWVB sync, that is",
                                            "how far the RTC drifted. The first comes",
                                            "a day after the first NTP sync."};
            for (int i = 0; i < (int)(sizeof(L) / sizeof(L[0])); i++) {
                ui::text(L[i], ui::W / 2, ui::AREA_Y + 44 + i * 17, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
            }
            if (!netsync::configured()) {
                ui::text("No network set: SYST:WIFI", ui::W / 2, ui::AREA_Y + 172, ui::C_WARN, ui::C_BG, &fonts::Font2,
                         middle_center);
            }
            return;
        }
        // Scale: symmetric about zero, the first of 1, 2, 5, 10 ... ppm that holds the largest.
        float big = 0, sum = 0;
        for (int i = 0; i < n; i++) {
            big = fmaxf(big, fabsf(netsync::ppm(d[i])));
            sum += netsync::ppm(d[i]);
        }
        float top = 1;
        for (float step : {1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f}) {
            top = step;
            if (big <= step) {
                break;
            }
        }
        constexpr int PX = 40, PW = ui::W - PX - 8, PY = ui::AREA_Y + 28, PH = 104;
        constexpr int ZERO = PY + PH / 2, HALF = PH / 2 - 2;
        g.drawRect(PX, PY, PW, PH, ui::C_GRID);
        g.drawFastHLine(PX, ZERO, PW, ui::C_DIM);
        char b[72];
        g.setFont(&fonts::Font0);
        g.setTextColor(ui::C_DIM, ui::C_BG);
        g.setTextDatum(middle_right);
        snprintf(b, sizeof(b), "+%g", top);
        g.drawString(b, PX - 4, PY + 4);
        g.drawString("0", PX - 4, ZERO);
        snprintf(b, sizeof(b), "-%g", top);
        g.drawString(b, PX - 4, PY + PH - 4);
        g.drawString("ppm", PX - 4, PY + PH / 4);
        const int slot = PW / netsync::DRIFT_N, bw = slot - 6;
        g.setTextDatum(top_center);
        for (int i = 0; i < n; i++) {
            const netsync::Drift &m = d[n - 1 - i]; // oldest first, the newest at the right edge
            int x = PX + (netsync::DRIFT_N - n + i) * slot + 4;
            int h = (int)lroundf(netsync::ppm(m) / top * HALF);
            uint16_t col = i == n - 1 ? ui::C_NIXIE : ui::C_ACCENT;
            if (h > 0) {
                g.fillRect(x, ZERO - h, bw, h, col);
            } else if (h < 0) {
                g.fillRect(x, ZERO + 1, bw, -h, col);
            }
            snprintf(b, sizeof(b), "%u", civil::fromUnix(tk::local(m.utc)).day);
            g.drawString(b, x + bw / 2, PY + PH + 3);
        }
        const netsync::Drift &l = d[0];
        char temp[16] = "";
        if (l.tempC100 != INT16_MIN) {
            snprintf(temp, sizeof(temp), ", %.1f C", l.tempC100 / 100.0f);
        }
        snprintf(b, sizeof(b), "last: %+.2f s/day (%+.2f ppm) in %.1f h%s", netsync::secondsPerDay(l),
                 netsync::ppm(l), l.intervalS / 3600.0f, temp);
        ui::text(b, ui::W / 2, ui::AREA_Y + 160, ui::C_NIXIE, ui::C_BG, &fonts::Font2, middle_center);
        snprintf(b, sizeof(b), "mean of %d: %+.2f ppm = %+.2f s/day", n, sum / n, sum / n * 0.0864f);
        ui::text(b, ui::W / 2, ui::AREA_Y + 178, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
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
