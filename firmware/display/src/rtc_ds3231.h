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
    uint8_t control; // 0x0E
    uint8_t status;  // 0x0F
};

bool read(Reading &r);           // full read: time, OSF and temperature
bool readSecond(uint8_t &sec);   // the seconds register only (edge detection)
bool write(uint32_t utc);        // sets the time and clears OSF
// Quiet (once for the ES100 rods, dropped 2026-12-02; kept, nothing uses them): EN32kHz (0x0F bit 3)
// cleared, so the open-drain 32K pin stops its
// 32.768 kHz square wave (2nd harmonic 65.5 kHz); INTCN (0x0E bit 2) set and BBSQW (bit 6)
// cleared, so SQW does not oscillate. Takes r's register values; OSF is left as it is.
bool quiet(const Reading &r);
bool isQuiet(const Reading &r);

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
