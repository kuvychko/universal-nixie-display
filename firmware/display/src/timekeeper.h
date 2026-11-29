// Wall-clock time, owned by the ESP32 (architecture.md, "Time"). The DS3231 holds UTC across
// power-off; its seconds register is polled every 20 ms, and the change marks the second edge.
// Between edges, and while the RTC is paused or absent, the time runs on millis(). Until something
// sets it (RTC with OSF clear, SYST:TIME/DATE, or WWVB) the time is unknown: utc() returns 0,
// never a guessed date.
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

#include "rtc_ds3231.h"

namespace tk {

void begin();
void poll();
void setPaused(bool on); // no main-bus traffic (WWVB reception window)

bool valid();
uint32_t utc();          // unix seconds, 0 if unknown
uint32_t edgeMs();       // millis() at the start of the current second
// Unix milliseconds at millis() == ms, on the current base; false if the time is unknown.
bool unixMsAt(uint32_t ms, int64_t &unixMs);
bool rtcPresent();
bool rtcOsf();           // the RTC's time is not trusted
float rtcTempC();
uint8_t rtcControl();    // 0x0E and 0x0F as last read
uint8_t rtcStatus();

bool setUtc(uint32_t t); // now; writes the RTC when present. False if the RTC write failed
// Set t at the moment millis() reaches atMs (WWVB: the next second boundary).
void setUtcAt(uint32_t t, uint32_t atMs);
bool pendingSet();

int32_t localOffsetS(uint32_t utc); // standard offset plus DST (settings)
bool dstActive(uint32_t utc);
uint32_t local(uint32_t utc);       // utc + localOffsetS
void formatUtc(char *buf, uint32_t t); // "2026-11-28T16:49:21Z" or "-"; 24 bytes

} // namespace tk
