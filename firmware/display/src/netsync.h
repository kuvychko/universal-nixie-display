// Network time: NTP over the house Wi-Fi, a second time source beside WWVB (README, "Network
// time"). The radio is on only while a sync runs: connect, ask the NTP server, set the clock at the
// next second boundary (as a WWVB reception does), radio off. It never runs during a WWVB window;
// opening one aborts a sync. The tubes stay lit: nothing here touches the controllers.
//
// Each sync first measures the clock against NTP. Over 12 h or more since the clock was last set by
// NTP or WWVB, that is the RTC's drift, kept as a history of the last DRIFT_N measurements (NVS).
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

namespace netsync {

enum Phase : uint8_t { N_IDLE = 0, N_CONNECTING, N_ASKING, N_SETTING };
enum Result : uint8_t {
    NR_NONE = 0,       // no sync since boot
    NR_OK,
    NR_NO_CREDENTIALS, // no SYST:WIFI
    NR_NO_WIFI,        // not connected within the limit (wrong SSID or password, out of range)
    NR_NO_REPLY,       // connected, no NTP answer within the limit
    NR_LOW_HEAP,       // not started: too little RAM for the Wi-Fi stack (a mode holds it)
    NR_RADIO,          // the Wi-Fi stack would not start
    NR_ABORTED,        // WWVB window, mode change, NTP:ABORt
};
const char *phaseName(Phase p);
const char *resultName(Result r);

struct Info {
    Phase phase;
    Result lastResult;
    uint32_t lastSyncUtc; // last good sync (saved), 0 = never
    int32_t lastDeltaMs;  // clock minus NTP at the last sync; INT32_MIN if the clock was unset
    int8_t rssi;          // dBm at the last connect; INT8_MIN if none
};

// One drift measurement: the clock minus NTP (deltaMs) at utc, intervalS after the clock was last
// set by NTP or WWVB, with the RTC's temperature then. Positive: the RTC runs fast.
struct Drift {
    uint32_t utc;
    int32_t deltaMs;
    uint32_t intervalS;
    int16_t tempC100; // RTC temperature x 100; INT16_MIN if unknown
};
constexpr int DRIFT_N = 14;
constexpr uint32_t DRIFT_MIN_INTERVAL_S = 12 * 3600UL;
inline float ppm(const Drift &d) { return d.intervalS ? d.deltaMs * 1000.0f / d.intervalS : 0; }
inline float secondsPerDay(const Drift &d) { return d.intervalS ? d.deltaMs * 86.4f / d.intervalS : 0; }

void begin();
void poll();
bool configured(); // an SSID is saved
bool start();      // false: running, no credentials or too little RAM (lastResult says which)
void abort();      // a sync already setting the clock finishes
bool busy();       // a sync runs (the radio is on, or the clock is about to be set)
Info info();
int drift(Drift *out, int max); // newest first; the count copied

} // namespace netsync
