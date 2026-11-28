// SPDX-License-Identifier: MIT
#include "nixie_client.h"

#include <string.h>

namespace nixc {

namespace {
nix::Status g_last;
ctl::Client g_client(nix::I2C_ADDRESS, nix::PROTOCOL_VERSION, nix::MODULE_ID, sizeof(nix::Status), &g_last);
} // namespace

bool Frame::operator==(const Frame &o) const
{
    return memcmp(digit, o.digit, sizeof(digit)) == 0 && points == o.points;
}

Frame blankFrame()
{
    Frame f;
    memset(f.digit, nix::DIGIT_DARK, sizeof(f.digit));
    f.points = 0;
    return f;
}

bool numberFrame(uint32_t v, Frame &f)
{
    if (v > 999999) {
        return false;
    }
    Frame g = blankFrame();
    for (int t = nix::TUBES - 1; t >= 0; t--) {
        g.digit[t] = v % 10;
        v /= 10;
        if (v == 0) {
            break;
        }
    }
    g.points = f.points;
    f = g;
    return true;
}

bool textFrame(const char *s, Frame &f)
{
    if (strlen(s) != nix::TUBES) {
        return false;
    }
    Frame g = blankFrame();
    for (int t = 0; t < nix::TUBES; t++) {
        if (s[t] >= '0' && s[t] <= '9') {
            g.digit[t] = s[t] - '0';
        } else if (s[t] != '-' && s[t] != ' ') {
            return false;
        }
    }
    f = g;
    return true;
}

ctl::Client &client() { return g_client; }
void poll() { g_client.poll(); }

bool readStatus(nix::Status *s)
{
    if (!g_client.read()) {
        return false;
    }
    *s = g_last;
    return true;
}

bool lastStatus(nix::Status *s)
{
    if (g_client.have()) {
        *s = g_last;
    }
    return g_client.have();
}

int command(uint8_t op, const uint8_t *payload, uint8_t len) { return g_client.command(op, payload, len); }

int frame(const Frame &f)
{
    uint8_t d[8];
    memcpy(d, f.digit, 6);
    d[6] = f.points & 0xFF;
    d[7] = f.points >> 8;
    return command(nix::OP_FRAME, d, 8);
}

int brightness(uint8_t duty) { return command(nix::OP_BRIGHTNESS, &duty, 1); }

int wwvbStart(uint8_t mode, uint8_t antenna)
{
    uint8_t d[2] = {mode, antenna};
    return command(nix::OP_WWVB_START, d, 2);
}

Stats stats() { return g_client.stats(); }

} // namespace nixc
