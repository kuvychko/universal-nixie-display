// DS3231 RTC (ZS-042 module) on the main bus at 0x68 (measured on board 1, 2026-11-28). It holds
// UTC, 24 h. Register use as the bring-up firmware's rtc / rtcset (firmware/nixie-bringup): time
// 0x00-0x06 in BCD, control 0x0E, status 0x0F with OSF in bit 7, temperature 0x11-0x12.
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

namespace rtc {

static const uint8_t ADDRESS = 0x68;

struct Reading {
    uint32_t utc; // unix seconds
    uint8_t second;
    bool osf;     // oscillator stopped since the flag was last cleared: the time is not trusted
    float tempC;
};

bool read(Reading &r);           // full read: time, OSF and temperature
bool readSecond(uint8_t &sec);   // the seconds register only (edge detection)
bool write(uint32_t utc);        // sets the time and clears OSF

} // namespace rtc

// Civil-date helpers (proleptic Gregorian, UTC).
namespace civil {

struct Time {
    int year;
    uint8_t month, day, hour, minute, second, weekday; // weekday 0 = Sunday
};

uint32_t toUnix(int y, int mo, int d, int h, int mi, int s);
Time fromUnix(uint32_t t);
bool valid(int y, int mo, int d, int h, int mi, int s); // 2000-2099, real calendar dates

} // namespace civil
