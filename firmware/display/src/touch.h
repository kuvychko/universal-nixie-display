// XPT2046 resistive touch, bit-banged on its own pins (pins.h), as nanovolt-divider: the only free
// SPI host is the microSD card's, whose SCK is also I2C SCL.
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

namespace touch {

void begin();
bool pressed();                         // PENIRQ low
bool readRaw(int16_t &x, int16_t &y);   // median raw 12-bit readings; false if not firmly pressed
bool read(int16_t &sx, int16_t &sy);    // screen coordinates (320 x 240) via the calibration

} // namespace touch
