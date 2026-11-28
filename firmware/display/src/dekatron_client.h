// Dekatron controller at 0x20 (contract: docs/i2c_protocol.md, definitions:
// firmware/common/dekatron_protocol.h), on the shared controller client (controller_client.h).
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

#include "controller_client.h"
#include "dekatron_protocol.h"

namespace dekc {

using ctl::R_BUS;
using ctl::R_TIMEOUT;
using ctl::Stats;

ctl::Client &client();
void poll();                            // call from loop()
void setPolling(bool on);               // off: a bench test of master loss
bool polling();

bool readStatus(dek::Status *s);        // fresh read, validated
bool lastStatus(dek::Status *s);        // the latest good read; false if none yet
int command(uint8_t op, const uint8_t *payload = nullptr, uint8_t len = 0); // dek::Error, R_BUS or R_TIMEOUT
int raw(const uint8_t *frame, uint8_t n); // any bytes, confirmed the same way (error tests)
Stats stats();
inline const char *resultName(int r) { return ctl::resultName(r); }

} // namespace dekc
