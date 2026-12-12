// SPDX-License-Identifier: MIT
#include "netsync.h"

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_sntp.h>
#include <math.h>
#include <string.h>
#include <sys/time.h>

#include "settings.h"
#include "timekeeper.h"

namespace netsync {

namespace {

// Proposals, to be confirmed by the first syncs on the display (README, "Network time").
constexpr uint32_t CONNECT_LIMIT_MS = 20000;
// lwIP's SNTP sends its first request 0-5 s after it starts and asks again after 15 s without an
// answer (SNTP_STARTUP_DELAY_FUNC, SNTP_RETRY_TIMEOUT in lwIP's sntp_opts.h): room for one retry.
constexpr uint32_t ASK_LIMIT_MS = 40000;
// Internal RAM the Wi-Fi stack needs before it is started; DIAG:HEAP? measures it on the board.
constexpr size_t MIN_FREE_HEAP = 60 * 1024;
constexpr size_t MIN_FREE_BLOCK = 16 * 1024;
constexpr uint32_t PLAUSIBLE_UTC = 1735689600UL; // 2025-01-01: an earlier answer is not believed
constexpr const char *HOSTNAME = "nixie-display";
constexpr const char *NVS_NS = "und"; // settings.cpp's namespace
constexpr const char *DRIFT_KEY = "ntp_drift";
constexpr const char *STATS_KEY = "ntp_dstat";

Phase g_phase = N_IDLE;
Result g_result = NR_NONE;
uint32_t g_phaseMs = 0;
int32_t g_deltaMs = INT32_MIN;
int8_t g_rssi = INT8_MIN;
char g_server[sizeof(settings::Settings::ntpServer)]; // lwIP keeps the pointer while it runs

Drift g_drift[DRIFT_N]; // newest first
int g_driftN = 0;
bool g_driftSaved = true;
DriftStats g_stats = {};
bool g_newDriftValid = false;
Drift g_newDrift;
Measure g_measure = M_NONE, g_newMeasure = M_NONE;
uint8_t g_baseSrc = 0, g_newBaseSrc = 0;
uint32_t g_baseAgeS = 0, g_newBaseAgeS = 0;

void radioOff()
{
    if (sntp_enabled()) {
        sntp_stop();
    }
    WiFi.disconnect(true); // also switches the station off, which frees the Wi-Fi stack
    WiFi.mode(WIFI_OFF);
}

void finish(Result r)
{
    radioOff();
    g_phase = N_IDLE;
    g_result = r;
}

void saveDrift()
{
    Preferences p;
    g_driftSaved = false;
    if (p.begin(NVS_NS, false)) {
        if (g_driftN) {
            size_t len = sizeof(Drift) * g_driftN;
            g_driftSaved = p.putBytes(DRIFT_KEY, g_drift, len) == len &&
                           p.putBytes(STATS_KEY, &g_stats, sizeof(g_stats)) == sizeof(g_stats);
        } else {
            p.remove(DRIFT_KEY);
            p.remove(STATS_KEY);
            g_driftSaved = true;
        }
        p.end();
    }
}

void addStat(float x, uint32_t utc)
{
    DriftStats &s = g_stats;
    if (!s.n) {
        s.sinceUtc = utc;
    } else {
        s.mrSum += fabsf(x - s.last);
    }
    s.n++;
    float d = x - s.mean;
    s.mean += d / s.n;
    s.m2 += d * (x - s.mean);
    s.last = x;
}

void startAsking()
{
    g_rssi = (int8_t)WiFi.RSSI();
    strlcpy(g_server, settings::get().ntpServer, sizeof(g_server));
    if (sntp_enabled()) {
        sntp_stop();
    }
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, g_server);
    sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
    sntp_init();
    g_phase = N_ASKING;
    g_phaseMs = millis();
}

// The answer has set the ESP32's system clock (SNTP_SYNC_MODE_IMMED). Measure our clock against it
// and set ours at the next second boundary.
void take()
{
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    uint32_t nowMs = millis();
    if ((uint32_t)tv.tv_sec < PLAUSIBLE_UTC) {
        finish(NR_NO_REPLY);
        return;
    }
    uint32_t next = (uint32_t)tv.tv_sec + 1;
    uint32_t atMs = nowMs + (1000 - (uint32_t)tv.tv_usec / 1000);
    int64_t mine;
    g_deltaMs = INT32_MIN;
    if (tk::unixMsAt(atMs, mine)) {
        int64_t d = mine - (int64_t)next * 1000;
        if (d > INT32_MIN && d <= INT32_MAX) {
            g_deltaMs = (int32_t)d;
        }
    }
    // Drift: only against a set by NTP (a hand-set time is good to a second; a WWVB set, up to 0.6,
    // is not counted either), over long enough for the 20 ms edge polling to matter little, and with
    // the RTC carrying the time.
    const settings::Settings &st = settings::get();
    g_newBaseSrc = st.timeSetSrc;
    g_newBaseAgeS = st.timeSetUtc && next > st.timeSetUtc ? next - st.timeSetUtc : 0;
    if (g_deltaMs == INT32_MIN) {
        g_newMeasure = M_UNSET;
    } else if (!tk::rtcPresent()) {
        g_newMeasure = M_NO_RTC;
    } else if (st.timeSetSrc != tk::SRC_NTP || !g_newBaseAgeS) {
        g_newMeasure = M_NOT_NTP;
    } else if (g_newBaseAgeS < DRIFT_MIN_INTERVAL_S) {
        g_newMeasure = M_SHORT;
    } else {
        g_newMeasure = M_ADDED;
    }
    g_newDriftValid = g_newMeasure == M_ADDED;
    if (g_newDriftValid) {
        float t = tk::rtcTempC();
        g_newDrift = {next, g_deltaMs, next - st.timeSetUtc, isnan(t) ? (int16_t)INT16_MIN : (int16_t)lroundf(t * 100)};
    }
    tk::setUtcAt(next, atMs, tk::SRC_NTP);
    radioOff(); // the rest is local
    g_phase = N_SETTING;
    g_phaseMs = millis();
}

void complete()
{
    settings::get().lastNtpUtc = tk::utc();
    settings::save();
    if (g_newDriftValid) {
        memmove(g_drift + 1, g_drift, sizeof(Drift) * (DRIFT_N - 1));
        g_drift[0] = g_newDrift;
        if (g_driftN < DRIFT_N) {
            g_driftN++;
        }
        addStat(ppm(g_newDrift), g_newDrift.utc);
        saveDrift();
    }
    g_measure = g_newMeasure;
    g_baseSrc = g_newBaseSrc;
    g_baseAgeS = g_newBaseAgeS;
    g_newDriftValid = false;
    g_phase = N_IDLE;
    g_result = NR_OK;
}

} // namespace

const char *phaseName(Phase p)
{
    static const char *const N[] = {"idle", "connecting", "asking", "setting"};
    return p <= N_SETTING ? N[p] : "?";
}

const char *resultName(Result r)
{
    static const char *const N[] = {"none", "ok", "no_credentials", "no_wifi", "no_reply", "low_heap", "radio", "aborted"};
    return r <= NR_ABORTED ? N[r] : "?";
}

const char *measureName(Measure m)
{
    static const char *const N[] = {"none", "added", "short", "not_ntp", "no_rtc", "unset"};
    return m <= M_UNSET ? N[m] : "?";
}

void begin()
{
    Preferences p;
    if (p.begin(NVS_NS, true)) {
        size_t n = p.isKey(DRIFT_KEY) ? p.getBytesLength(DRIFT_KEY) : 0;
        if (n && n % sizeof(Drift) == 0 && n <= sizeof(g_drift)) {
            p.getBytes(DRIFT_KEY, g_drift, n);
            g_driftN = n / sizeof(Drift);
        }
        bool seed = g_driftN && !(p.isKey(STATS_KEY) && p.getBytesLength(STATS_KEY) == sizeof(g_stats));
        if (!seed && g_driftN) {
            p.getBytes(STATS_KEY, &g_stats, sizeof(g_stats));
        }
        p.end();
        if (seed) { // a history from 0.6/0.7, kept before the statistics were
            for (int i = g_driftN - 1; i >= 0; i--) {
                addStat(ppm(g_drift[i]), g_drift[i].utc);
            }
            saveDrift();
        }
    }
}

void poll()
{
    uint32_t now = millis();
    switch (g_phase) {
    case N_CONNECTING:
        if (WiFi.status() == WL_CONNECTED) {
            startAsking();
        } else if (now - g_phaseMs >= CONNECT_LIMIT_MS) {
            finish(NR_NO_WIFI);
        }
        break;
    case N_ASKING:
        if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
            take();
        } else if (now - g_phaseMs >= ASK_LIMIT_MS) {
            finish(NR_NO_REPLY);
        }
        break;
    case N_SETTING:
        if (!tk::pendingSet()) {
            complete();
        }
        break;
    default:
        break;
    }
}

bool configured() { return settings::get().wifiSsid[0] != 0; }

bool start()
{
    if (g_phase != N_IDLE) {
        return false;
    }
    const settings::Settings &st = settings::get();
    if (!configured()) {
        g_result = NR_NO_CREDENTIALS;
        return false;
    }
    if (heap_caps_get_free_size(MALLOC_CAP_INTERNAL) < MIN_FREE_HEAP ||
        heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) < MIN_FREE_BLOCK) {
        g_result = NR_LOW_HEAP;
        return false;
    }
    WiFi.persistent(false); // the credentials live in our settings, not in the Wi-Fi driver's NVS
    WiFi.setAutoReconnect(false);
    WiFi.setHostname(HOSTNAME);
    if (!WiFi.mode(WIFI_STA)) {
        radioOff();
        g_result = NR_RADIO;
        return false;
    }
    WiFi.begin(st.wifiSsid, st.wifiPass);
    g_phase = N_CONNECTING;
    g_phaseMs = millis();
    g_rssi = INT8_MIN;
    return true;
}

void abort()
{
    if (g_phase == N_CONNECTING || g_phase == N_ASKING) {
        finish(NR_ABORTED);
    }
}

bool busy() { return g_phase != N_IDLE; }

Info info()
{
    return {g_phase, g_result, settings::get().lastNtpUtc, g_deltaMs, g_rssi, g_measure, g_baseSrc, g_baseAgeS};
}

const Drift *drift(int &n)
{
    n = g_driftN;
    return g_drift;
}

bool driftSaved() { return g_driftSaved; }

DriftStats driftStats() { return g_stats; }

void clearDrift()
{
    g_driftN = 0;
    g_stats = {};
    saveDrift();
}

} // namespace netsync
