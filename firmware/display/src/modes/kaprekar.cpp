// Kaprekar's routine (plan §7.5): a four-digit number, not all digits equal, goes to (digits in
// descending order) - (ascending), keeping leading zeroes, until it reaches 6174 or repeats. Tubes
// 1-4 show the number, tube 6 the iteration; the dekatron is a gauge that fills by one seventh
// per iteration (7 is the most any start needs) and spins at 6174; the TFT lists
// the iterations. The encoder sets the start value.
// SPDX-License-Identifier: MIT
#include <string.h>

#include "../app.h"
#include "../modes.h"
#include "../ui.h"

namespace {

constexpr uint32_t STEP_MS = 1000;
constexpr uint32_t HOLD_MS = 4000;
constexpr int MAX_ITER = 10; // 6174 is reached within 7; more means a cycle (never for 4 digits)
constexpr int LINE_H = 18;

bool repdigit(int n) { return n % 1111 == 0; }

void digitsOf(int n, int d[4])
{
    for (int i = 3; i >= 0; i--) {
        d[i] = n % 10;
        n /= 10;
    }
}

class KaprekarMode : public Mode {
public:
    const char *title() const override { return "Kaprekar"; }

    void enter() override { start(n0_); }

    void draw() override
    {
        char b[48];
        snprintf(b, sizeof(b), "start %04d (turn to change)", n0_);
        ui::text(b, 8, ui::AREA_Y + 6, ui::C_DIM, ui::C_BG, &fonts::Font2, top_left);
        for (int i = 0; i < iter_; i++) {
            line(i);
        }
        footer();
    }

    void tick() override
    {
        app::dekGauge(iter_ * 10.0f / 7);
        uint32_t now = millis();
        if ((int32_t)(now - nextMs_) < 0) {
            return;
        }
        nextMs_ = now + STEP_MS;
        if (finished_) {
            if (now - endMs_ >= HOLD_MS) {
                do {
                    n0_ = (n0_ + 1) % 10000;
                } while (repdigit(n0_));
                start(n0_);
                ui::clearArea();
                draw();
            }
            return;
        }
        int d[4];
        digitsOf(cur_, d);
        int a[4];
        memcpy(a, d, sizeof(a));
        for (int i = 1; i < 4; i++) { // ascending
            for (int j = i; j > 0 && a[j - 1] > a[j]; j--) {
                int t = a[j];
                a[j] = a[j - 1];
                a[j - 1] = t;
            }
        }
        int asc = a[0] * 1000 + a[1] * 100 + a[2] * 10 + a[3];
        int desc = a[3] * 1000 + a[2] * 100 + a[1] * 10 + a[0];
        int nxt = desc - asc;
        desc_[iter_] = desc;
        asc_[iter_] = asc;
        res_[iter_] = nxt;
        bool repeat = false;
        for (int i = 0; i < iter_; i++) {
            repeat |= res_[i] == nxt;
        }
        line(iter_);
        iter_++;
        cur_ = nxt;
        showCur();
        if (nxt == 6174) {
            app::dekSpin(100, 1500, 3000, 1);
        }
        if (nxt == 6174 || repeat || iter_ >= MAX_ITER) {
            finished_ = true;
            cycle_ = nxt != 6174;
            endMs_ = now;
            footer();
        }
    }

    void onEncoder(int d) override
    {
        int n = n0_;
        int step = d > 0 ? 1 : -1;
        for (int i = 0; i != d; i += step) {
            do {
                n = (n + step + 10000) % 10000;
            } while (repdigit(n));
        }
        start(n);
        ui::clearArea();
        draw();
    }

private:
    void start(int n0)
    {
        n0_ = n0;
        cur_ = n0;
        iter_ = 0;
        finished_ = n0 == 6174;
        cycle_ = false;
        endMs_ = millis();
        nextMs_ = millis() + STEP_MS;
        showCur();
    }

    void showCur()
    {
        nixc::Frame f = nixc::blankFrame();
        int d[4];
        digitsOf(cur_, d);
        for (int i = 0; i < 4; i++) {
            f.digit[i] = d[i];
        }
        f.digit[5] = iter_ % 10;
        app::show(f);
    }

    void line(int i)
    {
        char b[48];
        snprintf(b, sizeof(b), "%d. %04d-%04d=%04d", i + 1, desc_[i], asc_[i], res_[i]);
        int col = i < 5 ? 0 : 1, row = i % 5;
        ui::text(b, 12 + col * 156, ui::AREA_Y + 30 + row * LINE_H, res_[i] == 6174 ? ui::C_NIXIE : ui::C_TEXT,
                 ui::C_BG, &fonts::Font2, top_left);
    }

    void footer()
    {
        if (!finished_) {
            return;
        }
        char b[48];
        if (cycle_) {
            snprintf(b, sizeof(b), "cycle after %d iterations", iter_);
        } else {
            snprintf(b, sizeof(b), "6174 in %d iteration%s", iter_, iter_ == 1 ? "" : "s");
        }
        ui::text(b, ui::W / 2, ui::AREA_Y + ui::AREA_H - 22, cycle_ ? ui::C_WARN : ui::C_OK, ui::C_BG,
                 &fonts::Font4, middle_center);
    }

    int n0_ = 3524, cur_ = 3524, iter_ = 0;
    int desc_[MAX_ITER] = {}, asc_[MAX_ITER] = {}, res_[MAX_ITER] = {};
    bool finished_ = false, cycle_ = false;
    uint32_t nextMs_ = 0, endMs_ = 0;
};

} // namespace

Mode &kaprekarMode()
{
    static KaprekarMode m;
    return m;
}
