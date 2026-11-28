// HV5622 driver chain, ported from the bring-up firmware (shiftFrame, showFrame, blankFrame).
// SPDX-License-Identifier: MIT

#include "driver.h"

#include <Arduino.h>

#include "board.h"

static uint32_t shifted[CHIPS]; // last frame shifted in: what the next readback must return

// Shift a 96-bit frame (out[c] bit n-1 = U20(1+c) HVOUTn), read the previous one back from DATA
// OUT into back[], and pulse LE if latch. DATA changes with the rising CLK edge; the HV5622 samples
// it on the falling edge. DATA OUT is read just before each falling edge, when it holds bit 32 of
// the last chip: the oldest bit of the previous frame (HV5622 DS20005854A, Table 3-2).
static void shiftFrame(const uint32_t out[CHIPS], uint32_t back[CHIPS], bool latch)
{
    const uint32_t mask = (1u << pin::CLK) | (1u << pin::DATA);
    for (int c = 0; c < CHIPS; c++) {
        back[c] = 0;
    }
    for (int c = CHIPS - 1; c >= 0; c--) {
        for (int n = 32; n >= 1; n--) {
            uint32_t bit = (out[c] >> (n - 1)) & 1u;
            gpio_put_masked(mask, (1u << pin::CLK) | (bit << pin::DATA));
            busy_wait_us_32(HALF_US);
            if (gpio_get(pin::DOUT)) {
                back[c] |= 1u << (n - 1);
            }
            gpio_put(pin::CLK, 0);
            busy_wait_us_32(HALF_US);
        }
    }
    gpio_put(pin::DATA, 0);
    if (latch) {
        gpio_put(pin::LE, 1);
        busy_wait_us_32(HALF_US);
        gpio_put(pin::LE, 0);
        busy_wait_us_32(HALF_US);
    }
}

static bool frameEq(const uint32_t a[CHIPS], const uint32_t b[CHIPS])
{
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
}

static void setElement(uint32_t f[CHIPS], int tube, int el)
{
    int chip = (tube - 1) / 2;
    f[chip] |= 1u << (((tube - 1) % 2 == 0 ? MAP_A : MAP_B)[el] - 1);
}

void driverBegin()
{
    // LE idles low (latches hold), CLK and DATA low; BL low (blanked) until a chain check passes.
    digitalWrite(pin::BL, LOW);
    pinMode(pin::BL, OUTPUT);
    digitalWrite(pin::LE, LOW);
    pinMode(pin::LE, OUTPUT);
    digitalWrite(pin::CLK, LOW);
    pinMode(pin::CLK, OUTPUT);
    digitalWrite(pin::DATA, LOW);
    pinMode(pin::DATA, OUTPUT);
    pinMode(pin::DOUT, INPUT);
}

bool driverBlank()
{
    static const uint32_t pattern[CHIPS] = {0xA5C3F00Fu, 0x5A3C0FF0u, 0x0F1E2D3Cu};
    static const uint32_t zero[CHIPS] = {0, 0, 0};
    uint32_t back[CHIPS];
    shiftFrame(pattern, back, false);
    shiftFrame(zero, back, true);
    memcpy(shifted, zero, sizeof shifted);
    return frameEq(back, pattern);
}

bool driverShow(const uint8_t digit[nix::TUBES], uint16_t points)
{
    uint32_t f[CHIPS] = {0, 0, 0};
    for (int t = 1; t <= nix::TUBES; t++) {
        if (digit[t - 1] <= 9) {
            setElement(f, t, digit[t - 1]);
        }
        if (points & nix::pointLeft(t)) {
            setElement(f, t, 10);
        }
        if (points & nix::pointRight(t)) {
            setElement(f, t, 11);
        }
    }
    uint32_t back[CHIPS];
    shiftFrame(f, back, true);
    bool ok = frameEq(back, shifted);
    memcpy(shifted, f, sizeof shifted);
    return ok;
}

void driverBrightness(uint8_t duty)
{
    if (duty == 0 || duty == 255) {
        pinMode(pin::BL, OUTPUT); // takes the pin back from the PWM slice
        digitalWrite(pin::BL, duty ? HIGH : LOW);
    } else {
        analogWriteFreq(PWM_HZ);
        analogWriteRange(255);
        analogWrite(pin::BL, duty);
    }
}
