// PEC11R rotary encoder and push switch, sampled from a repeating timer.
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

void encoderBegin();

struct EncoderState {
    int16_t count;    // cumulative detents, clockwise positive (wrapping)
    uint8_t presses;  // wrapping
    uint8_t releases; // wrapping
    uint8_t held;     // 1 pressed
};

EncoderState encoderRead();
