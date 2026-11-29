// SPDX-License-Identifier: MIT
#include "rtc_ds3231.h"

#include <Arduino.h>
#include <Wire.h>

namespace civil {

namespace {
// Days from 1970-01-01 (H. Hinnant's days_from_civil).
int32_t daysFromCivil(int y, int m, int d)
{
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int32_t)doe - 719468;
}

int daysInMonth(int y, int m)
{
    static const uint8_t n[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    return m == 2 && leap ? 29 : n[m - 1];
}
} // namespace

uint32_t toUnix(int y, int mo, int d, int h, int mi, int s)
{
    return (uint32_t)daysFromCivil(y, mo, d) * 86400u + h * 3600u + mi * 60u + s;
}

Time fromUnix(uint32_t t)
{
    int32_t z = t / 86400;
    uint32_t sod = t % 86400;
    Time c;
    c.weekday = (uint8_t)((z + 4) % 7); // 1970-01-01 was a Thursday
    z += 719468;
    const int era = z / 146097;
    const unsigned doe = (unsigned)(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    c.day = doy - (153 * mp + 2) / 5 + 1;
    c.month = mp < 10 ? mp + 3 : mp - 9;
    c.year = (int)yoe + era * 400 + (c.month <= 2);
    c.hour = sod / 3600;
    c.minute = sod / 60 % 60;
    c.second = sod % 60;
    return c;
}

bool valid(int y, int mo, int d, int h, int mi, int s)
{
    return y >= 2000 && y <= 2099 && mo >= 1 && mo <= 12 && d >= 1 && d <= daysInMonth(y, mo) && h >= 0 &&
           h <= 23 && mi >= 0 && mi <= 59 && s >= 0 && s <= 59;
}

} // namespace civil

namespace rtc {

namespace {

uint8_t bcd2bin(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
uint8_t bin2bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

bool readRegs(uint8_t reg, uint8_t *buf, uint8_t n)
{
    Wire.beginTransmission(ADDRESS);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) {
        return false;
    }
    if (Wire.requestFrom(ADDRESS, n) != n) {
        while (Wire.available()) {
            Wire.read();
        }
        return false;
    }
    for (uint8_t i = 0; i < n; i++) {
        buf[i] = Wire.read();
    }
    return true;
}

} // namespace

bool read(Reading &out)
{
    uint8_t r[19];
    if (!readRegs(0x00, r, sizeof r)) {
        return false;
    }
    int year = 2000 + bcd2bin(r[6]) + ((r[5] & 0x80) ? 100 : 0);
    int mo = bcd2bin(r[5] & 0x1F), d = bcd2bin(r[4] & 0x3F);
    int h = bcd2bin(r[2] & 0x3F), mi = bcd2bin(r[1] & 0x7F), s = bcd2bin(r[0] & 0x7F);
    out.osf = (r[15] & 0x80) != 0;
    if (!civil::valid(year, mo, d, h, mi, s)) {
        out.osf = true; // registers hold no real date: treat as unset
        out.utc = 0;
    } else {
        out.utc = civil::toUnix(year, mo, d, h, mi, s);
    }
    out.second = s;
    out.tempC = ((int16_t)((r[17] << 8) | r[18]) >> 6) * 0.25f;
    out.control = r[14];
    out.status = r[15];
    return true;
}

static const uint8_t CTL_BBSQW = 1 << 6, CTL_INTCN = 1 << 2, ST_EN32KHZ = 1 << 3;

bool isQuiet(const Reading &r)
{
    return !(r.status & ST_EN32KHZ) && (r.control & CTL_INTCN) && !(r.control & CTL_BBSQW);
}

bool quiet(const Reading &r)
{
    Wire.beginTransmission(ADDRESS);
    Wire.write(0x0E);
    Wire.write((r.control | CTL_INTCN) & ~CTL_BBSQW);
    // Writing 1 to OSF, A2F or A1F leaves them as they are: only EN32kHz changes.
    Wire.write(r.status & ~ST_EN32KHZ);
    return Wire.endTransmission(true) == 0;
}

bool readSecond(uint8_t &sec)
{
    uint8_t r;
    if (!readRegs(0x00, &r, 1)) {
        return false;
    }
    sec = bcd2bin(r & 0x7F);
    return true;
}

bool write(uint32_t utc)
{
    civil::Time c = civil::fromUnix(utc);
    Wire.beginTransmission(ADDRESS);
    Wire.write(0x00);
    Wire.write(bin2bcd(c.second));
    Wire.write(bin2bcd(c.minute));
    Wire.write(bin2bcd(c.hour)); // bit 6 clear: 24 h
    Wire.write(c.weekday + 1);   // 1-7, 1 = Sunday (the bring-up firmware's convention)
    Wire.write(bin2bcd(c.day));
    Wire.write(bin2bcd(c.month));
    Wire.write(bin2bcd(c.year - 2000));
    if (Wire.endTransmission(true) != 0) {
        return false;
    }
    uint8_t st;
    if (!readRegs(0x0F, &st, 1)) {
        return false;
    }
    Wire.beginTransmission(ADDRESS);
    Wire.write(0x0F);
    Wire.write(st & 0x7F); // clear OSF
    return Wire.endTransmission(true) == 0;
}

} // namespace rtc
