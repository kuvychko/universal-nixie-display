// Nixie controller at 0x21 (contract: docs/i2c_protocol.md#nixie-controller, definitions:
// firmware/common/nixie_protocol.h), on the shared controller client (controller_client.h).
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

#include "controller_client.h"
#include "nixie_protocol.h"

namespace nixc {

using ctl::R_BUS;
using ctl::R_TIMEOUT;
using ctl::Stats;

struct Frame {
    uint8_t digit[nix::TUBES]; // tube 1 first, 0-9 or nix::DIGIT_DARK
    uint16_t points;
    bool operator==(const Frame &o) const;
    bool operator!=(const Frame &o) const { return !(*this == o); }
};

Frame blankFrame();
// Right-aligned decimal, no leading zeroes; false (frame untouched) if it needs more than six digits.
bool numberFrame(uint32_t v, Frame &f);
// "012345", '-' or ' ' dark; false on any other character or a length other than 6.
bool textFrame(const char *s, Frame &f);

ctl::Client &client();
void poll();
bool readStatus(nix::Status *s);
bool lastStatus(nix::Status *s);
int command(uint8_t op, const uint8_t *payload = nullptr, uint8_t len = 0);
int frame(const Frame &f);
int brightness(uint8_t duty);
int wwvbStart(uint8_t mode, uint8_t antenna);
Stats stats();

} // namespace nixc
