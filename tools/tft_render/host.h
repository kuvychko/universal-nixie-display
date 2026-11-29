// The renderer's control of the host stand-ins (host.cpp).
// SPDX-License-Identifier: MIT
#pragma once

#include <Arduino.h>

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include "rtc_ds3231.h"

namespace host {

struct TubeState {
    char nixie[16];    // what the Nixies would show, tube 1 first ("009232", "3.14159")
    char dekatron[40]; // the last dekatron command ("gauge 3.97", "cathode 7")
};

void begin();
void advanceMs(uint32_t ms);
void setRtc(uint32_t utc); // the emulated DS3231's time, from now
void seed(uint64_t s);
lgfx::LGFX_Sprite &screen();
const TubeState &tubes();

} // namespace host
