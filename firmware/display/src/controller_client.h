// I2C client for one RP2040 controller (contracts: docs/i2c_protocol.md). Both controllers share
// the framing: a write is [op][len][payload], a read returns the status block from offset 0, and
// the first 12 bytes are the same in both (protocol, module, firmware, boot_count, uptime_ms,
// cmd_seq, last_error). The ESP32 is the sole master; everything runs from loop().
//
// Every write is confirmed: the client reads the status header before and after, and the result is
// the controller's last_error once cmd_seq has moved on. The header is 12 bytes, so a confirmed
// write costs about 4 ms at 100 kHz rather than three full status reads. poll() reads the whole
// status on a fixed period, which also feeds the controller's master-loss timer.
// SPDX-License-Identifier: MIT
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ctl {

// Results beyond the controllers' Error codes (0-7), for the bus itself.
static const int R_BUS = -1;     // no ACK, short read, or a status block from another module
static const int R_TIMEOUT = -2; // written, but cmd_seq did not move within CONFIRM_MS

struct Stats {
    uint32_t reads, read_errors;   // status reads, and those that failed
    uint32_t writes, write_errors; // command writes, and those not ACKed
    uint32_t bad_status;           // read fine, but protocol/module wrong
    uint32_t confirm_timeouts;
};

void busBegin(); // the main bus (IO27 / IO18, 100 kHz), with the microSD card held deselected

class Client {
public:
    Client(uint8_t address, uint8_t protocol, uint8_t module, size_t statusSize, void *last);

    void poll();                    // call from loop(): a full status read every period
    void setPeriod(uint32_t ms) { period_ = ms; }
    void setPolling(bool on) { polling_ = on; }
    bool polling() const { return polling_; }

    bool read();                    // fresh full read into the last-status buffer
    bool have() const { return have_; }
    bool fresh(uint32_t maxAgeMs) const; // a good read within maxAgeMs
    int command(uint8_t op, const uint8_t *payload, uint8_t len);
    int raw(const uint8_t *frame, uint8_t n);
    Stats stats() const { return stats_; }

private:
    bool readBytes(uint8_t *buf, size_t n);
    int writeConfirmed(const uint8_t *frame, uint8_t n);

    uint8_t address_, protocol_, module_;
    size_t size_;
    uint8_t *last_;
    bool have_ = false;
    bool polling_ = true;
    uint32_t period_ = 100;
    uint32_t nextPollMs_ = 0;
    uint32_t lastOkMs_ = 0;
    Stats stats_ = {};
};

// Error names shared by both controllers (dek::Error and nix::Error agree on 0-5).
const char *resultName(int r);

} // namespace ctl
