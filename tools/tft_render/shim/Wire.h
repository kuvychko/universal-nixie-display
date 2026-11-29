// Host stand-in for Arduino's Wire, answering as a DS3231 at 0x68 whose time runs from the
// simulated clock (host.cpp). Enough for the firmware's own RTC driver (rtc_ds3231.cpp) to run
// unchanged: register reads of the time, status and temperature, and writes of the time.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>
#include <stddef.h>

class TwoWire {
public:
    void beginTransmission(uint8_t addr);
    size_t write(uint8_t b);
    uint8_t endTransmission(bool stop = true);
    uint8_t requestFrom(uint8_t addr, uint8_t n);
    int available();
    int read();

private:
    uint8_t addr_ = 0, reg_ = 0, n_ = 0, pos_ = 0;
    uint8_t tx_[32];
    size_t txLen_ = 0;
};
extern TwoWire Wire;
