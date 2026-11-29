// A display mode: produces a Nixie frame and dekatron moves through app::, and draws the TFT
// content area (ui::AREA_Y .. AREA_Y + AREA_H).
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>
#include <stdio.h>

class Mode {
public:
    virtual ~Mode() {}
    virtual const char *title() const = 0; // status bar
    virtual void enter() = 0;              // restart the mode's state
    virtual void leave() {}                // another mode takes over: free what enter() took
    virtual void draw() = 0;               // repaint the whole content area from the state
    virtual void tick() = 0;               // every loop pass while active
    virtual void onEncoder(int detents) { (void)detents; }
    virtual void onTouch(int16_t x, int16_t y) { (void)x, (void)y; }

    // Speed (a long push of the knob, or a hold of the Menu button). speedCount() 0: the mode has
    // none. The default is a multiplier, x1/4 to x8, that the mode applies with speedX(); a mode
    // with its own rate overrides all four.
    static constexpr int SPEED_MULTS = 6, SPEED_X1 = 2;
    virtual int speedCount() const { return 0; }
    virtual int speedIndex() const { return speed_; }
    virtual void setSpeed(int i) { speed_ = i < 0 ? 0 : i >= SPEED_MULTS ? SPEED_MULTS - 1 : i; }
    virtual void speedLabel(int i, char *b, int n) const
    {
        static const char *const L[SPEED_MULTS] = {"x1/4", "x1/2", "x1", "x2", "x4", "x8"};
        snprintf(b, n, "%s", i >= 0 && i < SPEED_MULTS ? L[i] : "?");
    }

    // A mode that reaches an end (a result, a converged search, a finished sequence) holds it this
    // long before it starts over, in real time and at any speed, so the viewer can take it in.
    static constexpr uint32_t RESULT_HOLD_MS = 8000;

protected:
    uint32_t scaled(uint32_t ms) const { return (uint32_t)(ms / speedX()); } // a duration at this speed
    float speedX() const
    {
        static const float X[SPEED_MULTS] = {0.25f, 0.5f, 1, 2, 4, 8};
        return X[speed_];
    }
    int speed_ = SPEED_X1;
};

Mode &clockMode();
Mode &collatzMode();
Mode &primesMode();
Mode &kaprekarMode();
Mode &piMode();
Mode &logisticMode();
Mode &digitsPiMode();
Mode &digitsEMode();
Mode &pendulumMode();
Mode &doublePendulumMode();
Mode &basesMode();
Mode &simplexMode();
Mode &annealMode();
Mode &tspMode();
