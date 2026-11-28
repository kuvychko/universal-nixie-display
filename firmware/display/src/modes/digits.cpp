// Digits of pi and e, from spigot algorithms (pi: Rabinowitz and Wagon 1995, with the predigit and
// held-nines buffer; e: the classic mixed-radix spigot). Each digit goes onto the tubes, which
// scroll with the newest on the right (the point after the leading 3 or 2 while it is in view),
// and the dekatron moves the shortest way to that digit's cathode. The knob sets the rate; the TFT
// shows how often each digit has come up and the last 40. After 1000 digits it holds, then starts
// over.
// SPDX-License-Identifier: MIT
#include "../app.h"
#include "../modes.h"
#include "../ui.h"

namespace {

constexpr int DIGITS = 1000;
constexpr int PI_LEN = (DIGITS + 10) * 10 / 3 + 1; // terms, with 10 guard digits
constexpr int E_LEN = 460;                          // 460! > 10^1020
constexpr uint8_t RATES[] = {1, 2, 5, 10};          // digits/s
constexpr int NRATES = sizeof(RATES);
constexpr uint32_t HOLD_MS = 10000;
constexpr int TAIL = 40;

uint16_t g_terms[PI_LEN]; // shared: only one digits mode runs at a time, and enter() restarts it

constexpr int HX = 24, HY = ui::AREA_Y + 34, HW = 28, HH = 100; // histogram

class DigitsMode : public Mode {
public:
    explicit DigitsMode(bool pi) : pi_(pi) {}

    const char *title() const override { return pi_ ? "Digits of pi" : "Digits of e"; }

    void enter() override
    {
        n_ = 0;
        qHead_ = qTail_ = 0;
        predigit_ = 0;
        nines_ = 0;
        j_ = 0;
        scaleOf_ = 0;
        prevBar_ = -1;
        done_ = false;
        for (int i = 0; i < 10; i++) {
            count_[i] = 0;
        }
        if (pi_) {
            for (int i = 0; i < PI_LEN; i++) {
                g_terms[i] = 2;
            }
        } else {
            for (int i = 0; i < E_LEN; i++) {
                g_terms[i] = 1;
            }
            push(2); // e = 2 + sum 1/k!, k >= 2: the spigot gives the digits after the 2
        }
        nextMs_ = millis();
        show();
    }

    void draw() override
    {
        ui::text(pi_ ? "pi = 3.14159..." : "e = 2.71828...", 8, ui::AREA_Y + 4, ui::C_DIM, ui::C_BG, &fonts::Font2,
                 top_left);
        auto &g = ui::gfx();
        g.drawFastHLine(HX - 4, HY + HH, 10 * HW + 4, ui::C_DIM);
        for (int d = 0; d < 10; d++) {
            char b[4];
            snprintf(b, sizeof(b), "%d", d);
            ui::text(b, HX + d * HW + HW / 2, HY + HH + 3, ui::C_DIM, ui::C_BG, &fonts::Font2, top_center);
            bar(d);
        }
        tail();
        status();
    }

    void tick() override
    {
        uint32_t now = millis();
        if ((int32_t)(now - nextMs_) < 0) {
            return;
        }
        nextMs_ = now + 1000 / RATES[rate_];
        if (done_) {
            if (now - doneMs_ >= HOLD_MS) {
                enter();
                ui::clearArea();
                draw();
            }
            return;
        }
        int d = next();
        if (d < 0) {
            return;
        }
        last_[n_ % TAIL] = d;
        n_++;
        count_[d]++;
        app::dekMoveTo(d, 0);
        show();
        bar(d);
        tail();
        if (n_ >= DIGITS) {
            done_ = true;
            doneMs_ = now;
        }
        status();
    }

    void onEncoder(int d) override
    {
        int r = rate_ + d;
        rate_ = r < 0 ? 0 : r >= NRATES ? NRATES - 1 : r;
        status();
    }

private:
    void push(uint8_t d)
    {
        q_[qHead_] = d;
        qHead_ = (qHead_ + 1) % sizeof(q_);
    }

    // The next digit, or -1 if the spigot has none to give yet.
    int next()
    {
        while (qHead_ == qTail_) {
            if (!(pi_ ? spigotPi() : spigotE())) {
                return -1;
            }
        }
        uint8_t d = q_[qTail_];
        qTail_ = (qTail_ + 1) % sizeof(q_);
        return d;
    }

    // One pass of the pi spigot: 0, 1 or several digits (a run of held nines comes out at once).
    bool spigotPi()
    {
        if (j_ >= DIGITS + 10) {
            return false;
        }
        j_++;
        uint32_t q = 0;
        for (int i = PI_LEN; i > 0; i--) {
            uint32_t x = 10u * g_terms[i - 1] + q * (uint32_t)i;
            g_terms[i - 1] = x % (2u * i - 1);
            q = x / (2u * i - 1);
        }
        g_terms[0] = q % 10;
        q /= 10;
        if (q == 9) {
            nines_++;
        } else if (q == 10) {
            push(predigit_ + 1);
            for (; nines_; nines_--) {
                push(0);
            }
            predigit_ = 0;
        } else {
            if (j_ > 1) {
                push(predigit_);
            }
            predigit_ = q;
            for (; nines_; nines_--) {
                push(9);
            }
        }
        return true;
    }

    bool spigotE()
    {
        if (j_ >= DIGITS) {
            return false;
        }
        j_++;
        uint32_t q = 0;
        for (int i = E_LEN - 1; i >= 0; i--) {
            uint32_t x = 10u * g_terms[i] + q;
            g_terms[i] = x % (i + 2u);
            q = x / (i + 2u);
        }
        push(q);
        return true;
    }

    void show()
    {
        nixc::Frame f = nixc::blankFrame();
        int k = n_ < 6 ? n_ : 6;
        for (int i = 0; i < k; i++) {
            f.digit[6 - k + i] = last_[(n_ - k + i) % TAIL];
        }
        if (n_ && n_ <= 6) {
            f.points = nix::pointRight(6 - n_ + 1); // after the leading 3 or 2
        }
        app::show(f);
    }

    void bar(int d)
    {
        auto &g = ui::gfx();
        int most = 1;
        for (int i = 0; i < 10; i++) {
            most = count_[i] > most ? count_[i] : most;
        }
        // The scale follows the commonest digit: when it grows, every bar is redrawn.
        if (most != scaleOf_) {
            scaleOf_ = most;
            for (int i = 0; i < 10; i++) {
                if (i != d) {
                    bar1(g, i);
                }
            }
        }
        if (prevBar_ >= 0 && prevBar_ != d) {
            bar1(g, prevBar_); // no longer the newest
        }
        bar1(g, d);
        prevBar_ = d;
    }

    void bar1(lgfx::LovyanGFX &g, int d)
    {
        int h = scaleOf_ ? count_[d] * HH / scaleOf_ : 0;
        int x = HX + d * HW + 3;
        g.fillRect(x, HY, HW - 6, HH - h, ui::C_BG);
        g.fillRect(x, HY + HH - h, HW - 6, h, n_ && d == last_[(n_ - 1) % TAIL] ? ui::C_NIXIE : ui::C_ACCENT);
    }

    void tail()
    {
        char b[TAIL + 1];
        int k = n_ < TAIL ? n_ : TAIL;
        for (int i = 0; i < k; i++) {
            b[i] = '0' + last_[(n_ - k + i) % TAIL];
        }
        b[k] = 0;
        auto &g = ui::gfx();
        g.fillRect(0, ui::AREA_Y + ui::AREA_H - 34, ui::W, 14, ui::C_BG);
        ui::text(b, ui::W / 2, ui::AREA_Y + ui::AREA_H - 27, ui::C_NIXIE, ui::C_BG, &fonts::Font2, middle_center);
    }

    void status()
    {
        char b[64];
        if (done_) {
            snprintf(b, sizeof(b), "  %d digits: starting over in %lu s  ", n_,
                     (unsigned long)((HOLD_MS - (millis() - doneMs_)) / 1000 + 1));
        } else {
            snprintf(b, sizeof(b), "  digit %d of %d   %u /s (turn)  ", n_, DIGITS, RATES[rate_]);
        }
        ui::text(b, ui::W / 2, ui::AREA_Y + ui::AREA_H - 8, done_ ? ui::C_OK : ui::C_TEXT, ui::C_BG, &fonts::Font2,
                 middle_center);
    }

    const bool pi_;
    int n_ = 0;
    uint8_t last_[TAIL] = {};
    int count_[10] = {};
    int scaleOf_ = 0;
    int prevBar_ = -1;
    uint8_t q_[64];
    uint8_t qHead_ = 0, qTail_ = 0;
    uint32_t predigit_ = 0;
    int nines_ = 0;
    int j_ = 0;
    int rate_ = 1;
    bool done_ = false;
    uint32_t nextMs_ = 0, doneMs_ = 0;
};

} // namespace

Mode &digitsPiMode()
{
    static DigitsMode m(true);
    return m;
}

Mode &digitsEMode()
{
    static DigitsMode m(false);
    return m;
}
