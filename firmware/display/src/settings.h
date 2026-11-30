// Persistent display settings (NVS namespace "und").
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

namespace settings {

struct TouchCal {
    bool valid;
    bool swapXY;            // raw X channel runs along the screen's Y axis
    int16_t x0, x1, y0, y1; // raw readings at screen x = 0 / 319 and y = 0 / 239
};

enum DstRule : uint8_t { DSTR_NONE = 0, DSTR_US = 1 }; // DST_NONE is taken by newlib <sys/time.h>

struct Settings {
    int16_t tzMin;      // standard-time offset from UTC, minutes (-720..+840)
    uint8_t dst;        // DstRule
    uint8_t brightness; // Nixie duty, 8-255
    uint8_t tftBright;  // TFT backlight while awake, 8-255
    uint8_t preset;     // app::Preset at boot
    bool remote;        // boot in DISP:MODE REMOTE (the app leaves the tubes alone)
    bool wwvbNightly;   // run the nightly WWVB window
    uint16_t wwvbMin;   // window start, local minutes after midnight
    uint16_t wwvbEndMin; // window end: reception is retried until a good frame or this time
    uint16_t exerciseMin; // dekatron EXERCISE, local minutes after midnight (when due)
    uint32_t lastSyncUtc; // last good WWVB sync, 0 = never
    uint8_t sleepMin;   // tubes dark after this long without knob or touch input; 0 = never
    bool nightOn;       // tubes dark through the night hours
    uint16_t nightStartMin, nightEndMin; // local minutes after midnight
    uint8_t speed[16];  // per app::Preset: the mode's speed index; 0xFF = its default
    TouchCal touch;
    // Network time (netsync.h). The password is kept in NVS in the clear, never reported back.
    char wifiSsid[33];  // "" = no network sync
    char wifiPass[65];
    bool ntpOn;         // the daily sync
    uint16_t ntpMin;    // daily sync time, local minutes after midnight
    char ntpServer[48];
    uint32_t lastNtpUtc; // last good NTP sync, 0 = never
    // The last time the clock was set, and by what (tk::Source): the base of the drift measurement.
    uint32_t timeSetUtc;
    uint8_t timeSetSrc;
};

void begin();
Settings &get();
bool save();
uint32_t bootCount();

} // namespace settings
