// The application: one path from every input (encoder, touch, SCPI) to what is displayed (plan §6).
//
// PRESET: the app owns the tubes. It runs one Mode, keeps the Nixie HV on and the dekatron lit
// (never clearing a latched fault by itself), sends the Mode's frame and dekatron commands, and
// runs the nightly WWVB window and the dekatron EXERCISE when due. The daily network time sync runs
// in either state. With a sleep timeout set, both
// tubes go dark after that long without knob or touch input, and the next input wakes them.
// REMOTE: the host owns the tubes over SCPI (NIX:*, DEK:*); the app only draws the TFT and keeps
// polling, which feeds both controllers' master-loss timers. Choosing a mode on the panel takes
// the display back to PRESET.
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

#include "nixie_client.h"

namespace app {

enum Preset : uint8_t {
    P_CLOCK = 0, P_COLLATZ, P_PRIMES, P_KAPREKAR, P_PI, P_LOGISTIC, P_DIGITS_PI, P_DIGITS_E, P_PENDULUM,
    P_DOUBLE_PENDULUM, P_BASES, P_SIMPLEX, P_ANNEAL, P_TSP, P_COUNT
};

// The A101 as mounted (user, 2026-11-28): cathode 0 at about 12:30 on the ring seen from the front
// (15 degrees clockwise from the top), positions counting clockwise, 36 degrees apart. So the
// bottom of the ring is cathode (180 - 15) / 36 = 4.58, and whole-cathode effects centre on 5.
constexpr float DEK_BOTTOM = 4.58f;
constexpr uint8_t DEK_BOTTOM_CATHODE = 5;
constexpr bool DEK_CW = true; // increasing position runs clockwise
// Ring position (0-9.99 cathodes) of an angle from straight down, positive towards 3 o'clock
// (counter-clockwise, as a pendulum swinging to the right).
float ringPos(float radiansFromDown);

void begin();
void loop();

bool remote();
void setRemote(bool on);   // DISP:MODE REMOTE / PRESET (saved)
Preset preset();
void setPreset(Preset p);  // also takes the display to PRESET (saved)
const char *presetName(Preset p);
bool presetByName(const char *s, Preset &p);

void setBrightness(uint8_t duty); // 8-255, saved and sent
void setTftBrightness(uint8_t level); // TFT backlight while awake, 8-255 (saved)

// Sleep on idle (PRESET only): 0 = never, else minutes without knob or touch input.
void setSleepMinutes(uint8_t m);  // 0, 5, 15, 30 or 60 (saved)
bool asleep();
void sleepNow();
void wake();
// Night hours (PRESET only): the tubes go dark at the start and come back at the end. Woken in
// between, they go dark again after NIGHT_IDLE_MIN without input.
constexpr uint8_t NIGHT_IDLE_MIN = 5;
void setNight(bool on, uint16_t startMin, uint16_t endMin); // saved
bool night();              // inside the night hours now (and they are on)

// For the modes. All are dropped quietly when the app does not own the tubes or the tube is not
// ready, so a mode never needs to know about faults, windows, sleep or ownership.
void show(const nixc::Frame &f);

// The current mode's speed (DISP:SPEed): how many settings (0: none), the one in force, its label.
int speedCount();
int speedIndex();
void speedLabel(char *b, int n);
bool setSpeed(int i); // saved; false if out of range or the mode has none
bool dekReady();           // lit, position known, not exercising, homing or recovering
uint8_t dekMode();         // dek::Mode from the latest status, 0xFF if none
void dekStep(int16_t n);   // MOVE_RELATIVE
void dekMoveTo(uint8_t k, uint8_t dir = 1); // MOVE_TO k: 0 shortest, 1 forward, 2 reverse
// Streamed effects: sent only when the value changes, at most 20 per second, and held off while a
// spin runs (then sent again once it is over). Cathodes in 0.01 resolution.
void dekGauge(float cathodes);                       // 0-10
void dekWedge(float a, float b, uint16_t rate = 2000); // bookends 0-9.99, clockwise a to b
void dekEye(uint8_t centre, float halfWidth, uint16_t rate = 2000); // half-width 0-5
// One-shot effects.
void dekSpin(uint16_t startRate, uint16_t endRate, uint16_t accel, uint8_t turns); // skipped while spinning
bool dekSwing(uint8_t centre, uint8_t amplitude, uint16_t periodMs); // true when sent just now: t = 0 of
// centre + amplitude * sin(2 pi t / period), starting clockwise
void dekStop();

// WWVB window.
enum WwvbPhase : uint8_t { W_IDLE = 0, W_DARKENING, W_RECEIVING, W_SETTING };
struct WwvbInfo {
    WwvbPhase phase;
    uint32_t startedUtc;   // this or the last window
    uint32_t lastSyncUtc;  // last good sync (saved)
    int32_t lastDeltaMs;   // RTC minus WWVB at the last sync; INT32_MIN if the clock was unset
    uint8_t lastResult;    // nix::WwvbState of the last window, or 0xFF = timed out
    uint8_t attempts;
};
bool wwvbSync();           // start a window now; false if no receiver or one is running
void wwvbCancel();
WwvbInfo wwvbInfo();

// Network time (netsync.h). The app schedules the daily sync and refuses one during a WWVB window.
bool ntpSync();            // start a sync now; false if a WWVB window or a sync runs, no network
                           // is set, or RAM is short (netsync::info().lastResult)

// Clears a latched fault on either controller (menu "Clear faults", NIX:CLE / DEK:CLE in PRESET).
// A deliberate operator action: the app never does it by itself.
void clearFaults();

} // namespace app
