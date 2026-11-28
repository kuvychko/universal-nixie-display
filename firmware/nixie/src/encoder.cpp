// PEC11R decode: the full Gray-code transition table, sampled every ENC_SAMPLE_US. Contact bounce
// toggles between adjacent states and cancels out in the accumulator; a detent is counted only when
// the contacts come back to a rest state. With the pull-ups the rest state is A = B = 1 (and also
// A = B = 0 when there are 2 transitions per detent).
// SPDX-License-Identifier: MIT

#include "encoder.h"

#include <Arduino.h>

#include "board.h"

static repeating_timer_t timer;
static volatile int16_t count;
static volatile uint8_t presses;
static volatile uint8_t releases;
static volatile uint8_t held;

static uint8_t lastAB;
static int8_t acc;
static uint8_t swRaw;
static uint32_t swSinceMs;

// [old AB << 2 | new AB]: +1 one way, -1 the other, 0 no change or an invalid jump (both changed).
static const int8_t STEP[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

static bool onTimer(repeating_timer_t *)
{
    uint8_t ab = (gpio_get(pin::ENC_A) ? 2 : 0) | (gpio_get(pin::ENC_B) ? 1 : 0);
    if (ab != lastAB) {
        acc += STEP[(lastAB << 2) | ab];
        lastAB = ab;
        bool rest = ab == 3 || (ENC_TRANSITIONS_PER_DETENT == 2 && ab == 0);
        const int8_t half = ENC_TRANSITIONS_PER_DETENT / 2;
        if (rest) {
            if (acc >= half) {
                count = count + ENC_DIRECTION;
            } else if (acc <= -half) {
                count = count - ENC_DIRECTION;
            }
            acc = 0;
        }
    }

    uint8_t sw = gpio_get(pin::ENC_SW) ? 0 : 1; // low = pressed
    uint32_t now = millis();
    if (sw != swRaw) {
        swRaw = sw;
        swSinceMs = now;
    } else if (sw != held && now - swSinceMs >= ENC_SW_DEBOUNCE_MS) {
        held = sw;
        if (sw) {
            presses = presses + 1;
        } else {
            releases = releases + 1;
        }
    }
    return true;
}

void encoderBegin()
{
    // The board has the pull-ups and the RC filter: no RP2040 pulls (as the bring-up firmware).
    pinMode(pin::ENC_A, INPUT);
    pinMode(pin::ENC_B, INPUT);
    pinMode(pin::ENC_SW, INPUT);
    lastAB = (gpio_get(pin::ENC_A) ? 2 : 0) | (gpio_get(pin::ENC_B) ? 1 : 0);
    swRaw = held = gpio_get(pin::ENC_SW) ? 0 : 1;
    swSinceMs = millis();
    add_repeating_timer_us(-(int64_t)ENC_SAMPLE_US, onTimer, nullptr, &timer);
}

EncoderState encoderRead()
{
    noInterrupts();
    EncoderState s = {count, presses, releases, held};
    interrupts();
    return s;
}
