// SPDX-License-Identifier: MIT
#include "controller_client.h"

#include <Arduino.h>
#include <Wire.h>
#include <string.h>

#include "pins.h"

namespace ctl {

namespace {

// A command is applied within a controller loop pass (well under 1 ms on both), so 50 ms to
// confirm is generous.
constexpr uint32_t CONFIRM_MS = 50;
constexpr uint32_t CONFIRM_STEP_US = 1000;
constexpr size_t HEADER = 12; // up to and including last_error
constexpr size_t OFF_CMD_SEQ = 10;
constexpr size_t OFF_LAST_ERROR = 11;

} // namespace

void busBegin()
{
    // SCL is also the microSD clock: hold the card deselected with its command line idle, so the
    // I2C clock is never taken for card traffic (as nanovolt-divider).
    pinMode(pins::SD_CS, OUTPUT);
    digitalWrite(pins::SD_CS, HIGH);
    pinMode(pins::SD_MOSI, OUTPUT);
    digitalWrite(pins::SD_MOSI, HIGH);
    Wire.begin(pins::I2C_SDA, pins::I2C_SCL, 100000); // docs/i2c_protocol.md: 100 kHz to start
    Wire.setTimeOut(20);
}

Client::Client(uint8_t address, uint8_t protocol, uint8_t module, size_t statusSize, void *last)
    : address_(address), protocol_(protocol), module_(module), size_(statusSize), last_((uint8_t *)last)
{
}

bool Client::readBytes(uint8_t *buf, size_t n)
{
    stats_.reads++;
    size_t got = Wire.requestFrom(address_, n);
    if (got != n) {
        while (Wire.available()) {
            Wire.read();
        }
        stats_.read_errors++;
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        buf[i] = (uint8_t)Wire.read();
    }
    if (buf[0] != protocol_ || buf[1] != module_) {
        stats_.bad_status++;
        return false;
    }
    return true;
}

bool Client::read()
{
    uint8_t buf[64];
    if (size_ > sizeof(buf) || !readBytes(buf, size_)) {
        return false;
    }
    memcpy(last_, buf, size_);
    have_ = true;
    lastOkMs_ = millis();
    return true;
}

bool Client::fresh(uint32_t maxAgeMs) const { return have_ && millis() - lastOkMs_ <= maxAgeMs; }

void Client::poll()
{
    if (!polling_ || (int32_t)(millis() - nextPollMs_) < 0) {
        return;
    }
    nextPollMs_ = millis() + period_;
    read();
}

int Client::writeConfirmed(const uint8_t *frame, uint8_t n)
{
    uint8_t h[HEADER];
    if (!readBytes(h, HEADER)) {
        return R_BUS;
    }
    uint8_t seq0 = h[OFF_CMD_SEQ];
    stats_.writes++;
    Wire.beginTransmission(address_);
    Wire.write(frame, n);
    if (Wire.endTransmission() != 0) {
        stats_.write_errors++;
        return R_BUS;
    }
    uint32_t t0 = millis();
    while (millis() - t0 < CONFIRM_MS) {
        delayMicroseconds(CONFIRM_STEP_US);
        if (readBytes(h, HEADER) && h[OFF_CMD_SEQ] != seq0) {
            if (have_) {
                memcpy(last_ + OFF_CMD_SEQ, h + OFF_CMD_SEQ, 2);
            }
            return h[OFF_LAST_ERROR];
        }
    }
    stats_.confirm_timeouts++;
    return R_TIMEOUT;
}

int Client::command(uint8_t op, const uint8_t *payload, uint8_t len)
{
    uint8_t frame[2 + 16];
    if (len > 16) {
        return 2; // bad_len in both protocols
    }
    frame[0] = op;
    frame[1] = len;
    if (len) {
        memcpy(frame + 2, payload, len);
    }
    return writeConfirmed(frame, 2 + len);
}

int Client::raw(const uint8_t *frame, uint8_t n) { return writeConfirmed(frame, n); }

const char *resultName(int r)
{
    static const char *names[] = {"ok", "bad_op", "bad_len", "range", "state", "not_owner", "queue_full", "vin"};
    if (r == R_BUS) {
        return "bus";
    }
    if (r == R_TIMEOUT) {
        return "timeout";
    }
    return r >= 0 && r < (int)(sizeof(names) / sizeof(names[0])) ? names[r] : "?";
}

} // namespace ctl
