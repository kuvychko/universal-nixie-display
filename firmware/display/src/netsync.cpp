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

Phase g_phase = N_IDLE;
Result g_result = NR_NONE;
uint32_t g_phaseMs = 0;
int32_t g_deltaMs = INT32_MIN;
int8_t g_rssi = INT8_MIN;
char g_server[sizeof(settings::Settings::ntpServer)]; // lwIP keeps the pointer while it runs

Drift g_drift[DRIFT_N]; // newest first
int g_driftN = 0;
bool g_newDriftValid = false;
Drift g_newDrift;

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
    if (p.begin(NVS_NS, false)) {
        p.putBytes(DRIFT_KEY, g_drift, sizeof(Drift) * g_driftN);
        p.end();
    }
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
// and set ours at the next second boundary, as takeResult() does for WWVB.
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
    // Drift: only against a set by NTP or WWVB (a hand-set time is good to a second), over long
    // enough for the 20 ms edge polling to matter little, and with the RTC carrying the time.
    const settings::Settings &st = settings::get();
    g_newDriftValid = g_deltaMs != INT32_MIN && tk::rtcPresent() &&
                      (st.timeSetSrc == tk::SRC_NTP || st.timeSetSrc == tk::SRC_WWVB) && st.timeSetUtc &&
                      next > st.timeSetUtc && next - st.timeSetUtc >= DRIFT_MIN_INTERVAL_S;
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
        saveDrift();
    }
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

void begin()
{
    Preferences p;
    if (p.begin(NVS_NS, true)) {
        size_t n = p.isKey(DRIFT_KEY) ? p.getBytesLength(DRIFT_KEY) : 0;
        if (n && n % sizeof(Drift) == 0 && n <= sizeof(g_drift)) {
            p.getBytes(DRIFT_KEY, g_drift, n);
            g_driftN = n / sizeof(Drift);
        }
        p.end();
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

Info info() { return {g_phase, g_result, settings::get().lastNtpUtc, g_deltaMs, g_rssi}; }

int drift(Drift *out, int max)
{
    int n = g_driftN < max ? g_driftN : max;
    memcpy(out, g_drift, sizeof(Drift) * n);
    return n;
}

} // namespace netsync
