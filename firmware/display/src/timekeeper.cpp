// SPDX-License-Identifier: MIT
#include "timekeeper.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "settings.h"

namespace tk {

namespace {

constexpr uint32_t SECOND_POLL_MS = 20;  // edge found within 20 ms
constexpr uint32_t RETRY_MS = 5000;      // an absent RTC is probed again this often
constexpr int FAILS_TO_ABSENT = 3;

bool g_valid = false;
uint32_t g_base = 0;     // unix seconds at g_baseMs
uint32_t g_baseMs = 0;
bool g_present = false;
bool g_osf = true;
float g_temp = NAN;
uint8_t g_ctl = 0, g_stat = 0;
bool g_paused = false;
int g_fails = 0;
uint8_t g_lastSec = 0xFF;
uint32_t g_nextPollMs = 0;
bool g_pending = false;
uint32_t g_pendingUtc = 0, g_pendingMs = 0;
Source g_pendingSrc = SRC_NONE;

void adoptReading(const rtc::Reading &r)
{
    g_present = true;
    g_fails = 0;
    g_osf = r.osf;
    g_temp = r.tempC;
    g_lastSec = r.second;
    g_ctl = r.control;
    g_stat = r.status;
    if (!rtc::isQuiet(r)) {
        rtc::quiet(r); // checked on every full read: the next one shows the result
    }
    if (!r.osf) {
        g_base = r.utc;
        g_baseMs = millis();
        g_valid = true;
    }
}

void fullRead()
{
    rtc::Reading r;
    if (rtc::read(r)) {
        adoptReading(r);
    } else if (++g_fails >= FAILS_TO_ABSENT) {
        g_present = false;
    }
}

} // namespace

void begin()
{
    fullRead();
    g_nextPollMs = millis();
}

void poll()
{
    if (g_pending && (int32_t)(millis() - g_pendingMs) >= 0) {
        g_pending = false;
        setUtc(g_pendingUtc, g_pendingSrc);
    }
    if (g_paused || (int32_t)(millis() - g_nextPollMs) < 0) {
        return;
    }
    if (!g_present) {
        g_nextPollMs = millis() + RETRY_MS;
        fullRead();
        return;
    }
    g_nextPollMs = millis() + SECOND_POLL_MS;
    uint8_t s;
    if (!rtc::readSecond(s)) {
        if (++g_fails >= FAILS_TO_ABSENT) {
            g_present = false;
        }
        return;
    }
    g_fails = 0;
    if (s != g_lastSec) {
        fullRead(); // the edge: take the whole time, OSF and temperature
    }
}

void setPaused(bool on) { g_paused = on; }

bool valid() { return g_valid; }
uint32_t utc() { return g_valid ? g_base + (millis() - g_baseMs) / 1000 : 0; }
uint32_t edgeMs() { return g_baseMs + (millis() - g_baseMs) / 1000 * 1000; }
bool unixMsAt(uint32_t ms, int64_t &unixMs)
{
    if (!g_valid) {
        return false;
    }
    unixMs = (int64_t)g_base * 1000 + (int32_t)(ms - g_baseMs);
    return true;
}

bool rtcPresent() { return g_present; }
bool rtcOsf() { return g_osf; }
float rtcTempC() { return g_temp; }
uint8_t rtcControl() { return g_ctl; }
uint8_t rtcStatus() { return g_stat; }

const char *sourceName(uint8_t src)
{
    static const char *const N[] = {"none", "manual", "wwvb", "ntp"};
    return src < 4 ? N[src] : "?";
}

bool setUtc(uint32_t t, Source src)
{
    g_base = t;
    g_baseMs = millis();
    g_valid = true;
    settings::Settings &st = settings::get();
    st.timeSetUtc = t;
    st.timeSetSrc = src;
    settings::save();
    if (!g_present) {
        return true; // RAM only until power-off
    }
    bool ok = rtc::write(t);
    if (ok) {
        g_osf = false;
        g_lastSec = civil::fromUnix(t).second;
    }
    return ok;
}

void setUtcAt(uint32_t t, uint32_t atMs, Source src)
{
    g_pendingUtc = t;
    g_pendingMs = atMs;
    g_pendingSrc = src;
    g_pending = true;
}

bool pendingSet() { return g_pending; }

bool dstActive(uint32_t t)
{
    const settings::Settings &s = settings::get();
    if (s.dst != settings::DSTR_US || !t) {
        return false;
    }
    // US rule (15 U.S.C. 260a): from 02:00 local standard time on the second Sunday of March to
    // 02:00 local daylight time (01:00 standard) on the first Sunday of November.
    uint32_t std = t + s.tzMin * 60;
    int y = civil::fromUnix(std).year;
    int marWd = civil::fromUnix(civil::toUnix(y, 3, 1, 0, 0, 0)).weekday;
    int novWd = civil::fromUnix(civil::toUnix(y, 11, 1, 0, 0, 0)).weekday;
    uint32_t start = civil::toUnix(y, 3, 1 + (7 - marWd) % 7 + 7, 2, 0, 0);
    uint32_t end = civil::toUnix(y, 11, 1 + (7 - novWd) % 7, 1, 0, 0);
    return std >= start && std < end;
}

int32_t localOffsetS(uint32_t t) { return settings::get().tzMin * 60 + (dstActive(t) ? 3600 : 0); }
uint32_t local(uint32_t t) { return t + localOffsetS(t); }

void formatUtc(char *buf, uint32_t t)
{
    if (!t) {
        snprintf(buf, 24, "-");
        return;
    }
    civil::Time c = civil::fromUnix(t);
    char b[48]; // the fields always fit 20 characters; the compiler cannot see that
    snprintf(b, sizeof(b), "%04d-%02u-%02uT%02u:%02u:%02uZ", c.year, c.month, c.day, c.hour, c.minute, c.second);
    strlcpy(buf, b, 24);
}

} // namespace tk
