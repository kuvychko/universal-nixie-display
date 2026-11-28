// ES100 WWVB receiver on the private I2C0 bus (data sheet v0.97). Polled from loop(); the IRQ- edge
// is timestamped in an interrupt.
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

#include "nixie_protocol.h"

struct Es100Result {
    uint8_t state;     // nix::WwvbState
    uint8_t status0;   // Status 0 as read
    uint8_t attempts;  // CYCLE COMPLETE count in this reception
    uint8_t year, month, day, hour, minute, second; // binary, UTC
    uint8_t dstMonth, dstDay, dstHourRaw;
    uint32_t irqMs;    // millis() at the IRQ- falling edge
    uint16_t receptions;
};

// Probes for the device ID with EN high for ES100_WAKE_MS, then EN low. feed() is called while it
// waits (watchdog, HV guard).
bool es100Probe(void (*feed)());
bool es100Present();

// Starts a reception: EN high now, Control 0 written after the wake-up. mode nix::WwvbMode,
// antenna 0 both, 1 or 2. The caller has checked the ranges and that HV is off.
void es100Start(uint8_t mode, uint8_t antenna);
void es100Cancel();
bool es100Busy();
void es100Poll();
const Es100Result &es100Result();
