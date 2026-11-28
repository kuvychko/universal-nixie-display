// Clock: local HH MM SS on the six tubes, the separators (right points of tubes 2 and 4) lit for
// the first half of each second, and the dekatron stepping once a second to the units of the
// seconds (a seconds sweep, one turn every 10 s). Without a known time the tubes blink 000000.
// SPDX-License-Identifier: MIT
#include "../app.h"
#include "../modes.h"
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
    }

    void draw() override
    {
        lastUtc_ = 0;
        unsetDrawn_ = false;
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
            drawTime(u, c, first);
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
            ui::text("or wait for a WWVB reception", ui::W / 2, ui::AREA_Y + 145, ui::C_DIM, ui::C_BG,
                     &fonts::Font2, middle_center);
        }
    }

    void drawTime(uint32_t u, const civil::Time &c, bool full)
    {
        auto &g = ui::gfx();
        if (full) {
            ui::clearArea();
        }
        char b[64];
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
            app::WwvbInfo w = app::wwvbInfo();
            char t[24] = "never";
            if (w.lastSyncUtc) {
                civil::Time s = civil::fromUnix(tk::local(w.lastSyncUtc));
                snprintf(t, sizeof(t), "%04d-%02u-%02u %02u:%02u", s.year, s.month, s.day, s.hour, s.minute);
            }
            snprintf(b, sizeof(b), "   WWVB last sync: %s   ", t);
            ui::text(b, ui::W / 2, ui::AREA_Y + 145, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
            const settings::Settings &st = settings::get();
            if (tk::rtcPresent()) {
                snprintf(b, sizeof(b), "   RTC %.2f C   window %02u:%02u%s   ", tk::rtcTempC(), st.wwvbMin / 60,
                         st.wwvbMin % 60, st.wwvbNightly ? "" : " (off)");
            } else {
                snprintf(b, sizeof(b), "   no RTC: time kept in RAM only   ");
            }
            ui::text(b, ui::W / 2, ui::AREA_Y + 168, ui::C_DIM, ui::C_BG, &fonts::Font2, middle_center);
        }
    }

    uint32_t lastUtc_ = 0;
    bool unsetDrawn_ = false;
};

} // namespace

Mode &clockMode()
{
    static ClockMode m;
    return m;
}
