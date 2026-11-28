// The application: one path from every input (encoder, touch, SCPI) to what is displayed (plan §6).
//
// PRESET: the app owns the tubes. It runs one Mode, keeps the Nixie HV on and the dekatron lit
// (never clearing a latched fault by itself), sends the Mode's frame and dekatron moves, and runs
// the nightly WWVB window and the dekatron EXERCISE when due.
// REMOTE: the host owns the tubes over SCPI (NIX:*, DEK:*); the app only draws the TFT and keeps
// polling, which feeds both controllers' master-loss timers. Choosing a mode on the panel takes
// the display back to PRESET.
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

#include "nixie_client.h"

namespace app {

enum Preset : uint8_t { P_CLOCK = 0, P_COLLATZ, P_PRIMES, P_KAPREKAR, P_PI, P_COUNT };

void begin();
void loop();

bool remote();
void setRemote(bool on);   // DISP:MODE REMOTE / PRESET (saved)
Preset preset();
void setPreset(Preset p);  // also takes the display to PRESET (saved)
const char *presetName(Preset p);
bool presetByName(const char *s, Preset &p);

void setBrightness(uint8_t duty); // 8-255, saved and sent

// For the modes. All are dropped quietly when the app does not own the tubes or the tube is not
// ready, so a mode never needs to know about faults, windows or ownership.
void show(const nixc::Frame &f);
bool dekReady();           // lit, position known, not exercising
void dekStep(int16_t n);   // MOVE_RELATIVE
void dekMoveTo(uint8_t k); // MOVE_TO k, forward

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

// Clears a latched fault on either controller (menu "Clear faults", NIX:CLE / DEK:CLE in PRESET).
// A deliberate operator action: the app never does it by itself.
void clearFaults();

} // namespace app
