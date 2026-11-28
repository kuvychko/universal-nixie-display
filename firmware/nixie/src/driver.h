// HV5622 driver chain and the blanking PWM. Frames are checked against the DATA OUT readback.
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

#include "nixie_protocol.h"

void driverBegin();

// Blank frame with a chain check (a test pattern shifted, then the blank frame latched; its
// readback must return the pattern). False with the 12 V logic rail absent or a broken chain.
bool driverBlank();

// Shift and latch digits / points; false on a readback mismatch (the tubes are then blanked).
bool driverShow(const uint8_t digit[nix::TUBES], uint16_t points);

// 0 = blanked, 255 = on, between = PWM at PWM_HZ.
void driverBrightness(uint8_t duty);
