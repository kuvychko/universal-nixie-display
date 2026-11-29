// A display mode: produces a Nixie frame and dekatron moves through app::, and draws the TFT
// content area (ui::AREA_Y .. AREA_Y + AREA_H).
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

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
