// Network time: NTP over the house Wi-Fi, the display's time source (README, "Network
// time"). The radio is on only while a sync runs: connect, ask the NTP server, set the clock at the
// next second boundary, radio off. The tubes stay lit: nothing here touches the controllers.
//
// Each sync first measures the clock against NTP. Over 12 h or more since the clock was last set by
// NTP, that is the RTC's drift, kept as a history of the last DRIFT_N measurements (NVS). Running
// statistics of every measurement since the last NTP:DRIFt:CLEar are kept beside it, so what rolls
// off the history still counts: they give the control limits (DriftStats).
// SPDX-License-Identifier: MIT
#pragma once

#include <math.h>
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
    NR_ABORTED,        // mode change, NTP:ABORt
};
// Whether the last good sync added a drift measurement, and if not, why.
enum Measure : uint8_t {
    M_NONE = 0,  // no good sync since boot
    M_ADDED,
    M_SHORT,     // the clock was set less than DRIFT_MIN_INTERVAL_S before
    M_NOT_NTP,   // the clock was last set by hand (good to a second) or the source is unknown
    M_NO_RTC,    // the time ran on millis() alone
    M_UNSET,     // the clock had no time
};
const char *phaseName(Phase p);
const char *resultName(Result r);
const char *measureName(Measure m);

struct Info {
    Phase phase;
    Result lastResult;
    uint32_t lastSyncUtc; // last good sync (saved), 0 = never
    int32_t lastDeltaMs;  // clock minus NTP at the last sync; INT32_MIN if the clock was unset
    int8_t rssi;          // dBm at the last connect; INT8_MIN if none
    uint8_t measure;      // Measure: what the last good sync did with its difference
    uint8_t baseSrc;      // tk::Source of the set it was measured against
    uint32_t baseAgeS;    // and how long before; 0 if unknown
};

// One drift measurement: the clock minus NTP (deltaMs) at utc, intervalS after the clock was last
// set by NTP, with the RTC's temperature then. Positive: the RTC runs fast.
struct Drift {
    uint32_t utc;
    int32_t deltaMs;
    uint32_t intervalS;
    int16_t tempC100; // RTC temperature x 100; INT16_MIN if unknown
};
// One per pixel column of the Clock mode's drift chart (256 px across): about 8.5 months of daily
// syncs, then the oldest rolls off. 16 bytes each, a 4 kB blob in NVS (DIAG:NVS? shows the room).
constexpr int DRIFT_N = 256;
constexpr uint32_t DRIFT_MIN_INTERVAL_S = 12 * 3600UL;
inline float ppm(const Drift &d) { return d.intervalS ? d.deltaMs * 1000.0f / d.intervalS : 0; }
inline float secondsPerDay(const Drift &d) { return d.intervalS ? d.deltaMs * 86.4f / d.intervalS : 0; }

// Every measurement since sinceUtc, in ppm, as running sums (Welford for the mean and spread; the
// moving range for the limits). Saved with the history; cleared with it.
struct DriftStats {
    uint32_t n;
    uint32_t sinceUtc; // the first counted; 0 if none
    float mean;
    float m2;          // sum of squared deviations from the mean
    float mrSum;       // sum of |x[i] - x[i-1]|, n - 1 terms
    float last;        // the newest, for the next moving range
};
inline float stdDev(const DriftStats &s) { return s.n > 1 ? sqrtf(s.m2 / (s.n - 1)) : 0; }

// Individuals (XmR) chart limits: the mean +- 2.66 x the mean moving range (2.66 = 3 / d2, d2 =
// 1.128 for ranges of two). The moving range follows point-to-point scatter and not a slow trend
// such as the crystal's ageing, which would widen limits taken from the standard deviation.
// Drawn from DRIFT_LIMITS_MIN measurements; a usual rule asks 20-25 before the limits are trusted.
constexpr uint32_t DRIFT_LIMITS_MIN = 5;
struct DriftLimits {
    bool valid;
    float center, lcl, ucl, mrBar;
};
inline DriftLimits limits(const DriftStats &s)
{
    if (s.n < DRIFT_LIMITS_MIN) {
        return {false, s.mean, 0, 0, 0};
    }
    float mr = s.mrSum / (s.n - 1);
    return {true, s.mean, s.mean - 2.66f * mr, s.mean + 2.66f * mr, mr};
}

void begin();
void poll();
bool configured(); // an SSID is saved
bool start();      // false: running, no credentials or too little RAM (lastResult says which)
void abort();      // a sync already setting the clock finishes
bool busy();       // a sync runs (the radio is on, or the clock is about to be set)
Info info();
// The history in place, newest first, n set to its count; valid until the next poll() (the main
// loop's), which is the only writer. Read in place: DRIFT_N copies would not fit the loop's stack.
const Drift *drift(int &n);
DriftStats driftStats();
void clearDrift();  // the history and the statistics (NVS too)
bool driftSaved();  // the last write of the history to NVS succeeded (true before any)

} // namespace netsync
