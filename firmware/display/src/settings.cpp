// SPDX-License-Identifier: MIT
#include <string.h>
#include "settings.h"

#include <Preferences.h>

namespace settings {

namespace {

constexpr const char *NVS_NS = "und";
// The touch calibration maps into screen coordinates, so it belongs to one display rotation. The
// key names the rotation: a calibration taken at another rotation is ignored (as nanovolt-divider).
constexpr const char *TOUCH_KEY = "touch_r3";

// Defaults. Times and the brightness are proposals, not measurements: README, "Settings".
Settings g = {
    0,       // tzMin: UTC until SYST:TZ
    DSTR_NONE,
    255,     // full brightness (bring-up ran the tubes at duty 255)
    255,     // tftBright: full (user, 2026-11-30)
    0,       // preset: clock
    false,   // remote
    true,    // wwvbNightly
    1 * 60,  // 01:00 local to
    4 * 60,  // 04:00 local: the night's quietest hours (user, 2026-11-28)
    4 * 60 + 30, // 04:30 local: after the WWVB window
    0,
    0,       // sleepMin: never, until chosen
    true,    // nightOn
    22 * 60, // 22:00 to
    5 * 60,  // 05:00 local: the user's night (2026-11-28)
    {},      // speed: set in begin()
    {false, false, 0, 0, 0, 0},
    "",      // wifiSsid: no network sync until SYST:WIFI
    "",
    true,    // ntpOn
    4 * 60 + 15, // 04:15 local: after the WWVB window and before the EXERCISE (proposal)
    "pool.ntp.org",
    0,
    0,
    0,       // timeSetSrc: tk::SRC_NONE
};
uint32_t g_bootCount = 0;

} // namespace

void begin()
{
    Preferences p;
    p.begin(NVS_NS, false); // read-write: creates the namespace on first boot
    g.tzMin = p.getShort("tz_min", g.tzMin);
    g.dst = p.getUChar("dst", g.dst);
    g.brightness = p.getUChar("bright", g.brightness);
    g.tftBright = p.getUChar("tft_bright", g.tftBright);
    g.preset = p.getUChar("preset", g.preset);
    g.remote = p.getBool("remote", g.remote);
    g.wwvbNightly = p.getBool("wwvb_on", g.wwvbNightly);
    g.wwvbMin = p.getUShort("wwvb_min", g.wwvbMin);
    g.wwvbEndMin = p.getUShort("wwvb_end", g.wwvbEndMin);
    g.exerciseMin = p.getUShort("exer_min", g.exerciseMin);
    g.lastSyncUtc = p.getULong("sync_utc", 0);
    g.sleepMin = p.getUChar("sleep_min", g.sleepMin);
    g.nightOn = p.getBool("night_on", g.nightOn);
    g.nightStartMin = p.getUShort("night_start", g.nightStartMin);
    g.nightEndMin = p.getUShort("night_end", g.nightEndMin);
    memset(g.speed, 0xFF, sizeof(g.speed));
    if (p.isKey("speeds") && p.getBytesLength("speeds") == sizeof(g.speed)) {
        p.getBytes("speeds", g.speed, sizeof(g.speed));
    }
    if (p.isKey(TOUCH_KEY) && p.getBytesLength(TOUCH_KEY) == sizeof(TouchCal)) {
        p.getBytes(TOUCH_KEY, &g.touch, sizeof(TouchCal));
    }
    p.getString("wifi_ssid", g.wifiSsid, sizeof(g.wifiSsid));
    p.getString("wifi_pass", g.wifiPass, sizeof(g.wifiPass));
    g.ntpOn = p.getBool("ntp_on", g.ntpOn);
    g.ntpMin = p.getUShort("ntp_min", g.ntpMin);
    p.getString("ntp_server", g.ntpServer, sizeof(g.ntpServer));
    g.lastNtpUtc = p.getULong("ntp_utc", 0);
    g.timeSetUtc = p.getULong("set_utc", 0);
    g.timeSetSrc = p.getUChar("set_src", 0);
    g_bootCount = p.getULong("boot_n", 0) + 1;
    p.putULong("boot_n", g_bootCount);
    p.end();
}

Settings &get() { return g; }
uint32_t bootCount() { return g_bootCount; }

bool save()
{
    Preferences p;
    if (!p.begin(NVS_NS, false)) {
        return false;
    }
    // put* returns the bytes written, also when the value is unchanged.
    bool ok = p.putShort("tz_min", g.tzMin) > 0;
    ok &= p.putUChar("dst", g.dst) > 0;
    ok &= p.putUChar("bright", g.brightness) > 0;
    ok &= p.putUChar("tft_bright", g.tftBright) > 0;
    ok &= p.putUChar("preset", g.preset) > 0;
    ok &= p.putBool("remote", g.remote) > 0;
    ok &= p.putBool("wwvb_on", g.wwvbNightly) > 0;
    ok &= p.putUShort("wwvb_min", g.wwvbMin) > 0;
    ok &= p.putUShort("wwvb_end", g.wwvbEndMin) > 0;
    ok &= p.putUShort("exer_min", g.exerciseMin) > 0;
    ok &= p.putULong("sync_utc", g.lastSyncUtc) > 0;
    ok &= p.putUChar("sleep_min", g.sleepMin) > 0;
    ok &= p.putBool("night_on", g.nightOn) > 0;
    ok &= p.putUShort("night_start", g.nightStartMin) > 0;
    ok &= p.putUShort("night_end", g.nightEndMin) > 0;
    ok &= p.putBytes("speeds", g.speed, sizeof(g.speed)) == sizeof(g.speed);
    ok &= p.putBytes(TOUCH_KEY, &g.touch, sizeof(TouchCal)) == sizeof(TouchCal);
    // putString returns the length written: 0 for an empty string as for a failure.
    ok &= p.putString("wifi_ssid", g.wifiSsid) == strlen(g.wifiSsid);
    ok &= p.putString("wifi_pass", g.wifiPass) == strlen(g.wifiPass);
    ok &= p.putBool("ntp_on", g.ntpOn) > 0;
    ok &= p.putUShort("ntp_min", g.ntpMin) > 0;
    ok &= p.putString("ntp_server", g.ntpServer) == strlen(g.ntpServer);
    ok &= p.putULong("ntp_utc", g.lastNtpUtc) > 0;
    ok &= p.putULong("set_utc", g.timeSetUtc) > 0;
    ok &= p.putUChar("set_src", g.timeSetSrc) > 0;
    p.end();
    return ok;
}

} // namespace settings
