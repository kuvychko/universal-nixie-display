// ES100 WWVB receiver (EverSet data sheet v0.97). Register map p. 15; Control 0 values pp. 16-17;
// IRQ Status p. 17 (reading it releases IRQ-); Status 0 p. 18; Next DST Hour p. 22; multi-byte reads
// auto-increment the register address (p. 23). One-minute frame: on CYCLE COMPLETE the ES100 retries
// by itself until EN goes low (p. 9). Tracking: a single attempt (p. 10).
// SPDX-License-Identifier: MIT

#include "es100.h"

#include <Arduino.h>
#include <Wire.h>

#include "board.h"

using namespace nix;

static const uint8_t REG_CONTROL0 = 0x00;
static const uint8_t REG_IRQ_STATUS = 0x02;
static const uint8_t REG_STATUS0 = 0x03;
static const uint8_t REG_DEVICE_ID = 0x0D;
static const uint8_t IRQ_RX_COMPLETE = 1 << 0;
static const uint8_t IRQ_CYCLE_COMPLETE = 1 << 2;

enum Phase : uint8_t { PH_IDLE, PH_WAKING, PH_WAITING };

static bool present;
static Phase phase = PH_IDLE;
static uint8_t control0;
static bool tracking;
static uint32_t enAtMs;
static volatile bool irqSeen;
static volatile uint32_t irqAtMs;
static Es100Result result;

static void onIrq()
{
    irqAtMs = millis();
    irqSeen = true;
}

static uint8_t bcd(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }

static bool readRegs(uint8_t reg, uint8_t *buf, uint8_t n)
{
    Wire.beginTransmission(ES100_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(true) != 0) {
        return false;
    }
    if (Wire.requestFrom(ES100_ADDR, n) != n) {
        return false;
    }
    for (uint8_t i = 0; i < n; i++) {
        buf[i] = Wire.read();
    }
    return true;
}

static bool writeReg(uint8_t reg, uint8_t v)
{
    Wire.beginTransmission(ES100_ADDR);
    Wire.write(reg);
    Wire.write(v);
    return Wire.endTransmission(true) == 0;
}

static void finish(uint8_t state)
{
    digitalWrite(pin::WWVB_EN, LOW);
    phase = PH_IDLE;
    result.state = state;
}

bool es100Probe(void (*feed)())
{
    pinMode(pin::WWVB_IRQ, INPUT); // R307 pull-up on the board
    Wire.setSDA(pin::WWVB_SDA);
    Wire.setSCL(pin::WWVB_SCL);
    Wire.setClock(ES100_I2C_HZ);
    Wire.begin();
    digitalWrite(pin::WWVB_EN, HIGH);
    uint32_t t0 = millis();
    while (millis() - t0 < ES100_WAKE_MS) {
        feed();
    }
    uint8_t id = 0;
    present = readRegs(REG_DEVICE_ID, &id, 1) && id == ES100_ID;
    digitalWrite(pin::WWVB_EN, LOW);
    attachInterrupt(digitalPinToInterrupt(pin::WWVB_IRQ), onIrq, FALLING);
    return present;
}

bool es100Present() { return present; }

void es100Start(uint8_t mode, uint8_t antenna)
{
    tracking = mode == WM_TRACKING;
    // p. 17: 0x01 both antennas starting with 1, 0x03 antenna 2 only, 0x05 antenna 1 only,
    // 0x13 tracking on antenna 2, 0x15 tracking on antenna 1.
    if (tracking) {
        control0 = antenna == 2 ? 0x13 : 0x15;
    } else {
        control0 = antenna == 2 ? 0x03 : antenna == 1 ? 0x05 : 0x01;
    }
    uint16_t receptions = result.receptions;
    result = {};
    result.receptions = receptions;
    result.state = WS_RECEIVING;
    irqSeen = false;
    digitalWrite(pin::WWVB_EN, HIGH);
    enAtMs = millis();
    phase = PH_WAKING;
}

void es100Cancel()
{
    if (phase != PH_IDLE) {
        finish(WS_CANCELLED);
    }
}

bool es100Busy() { return phase != PH_IDLE; }

void es100Poll()
{
    if (phase == PH_WAKING) {
        if (millis() - enAtMs < ES100_WAKE_MS) {
            return;
        }
        irqSeen = false;
        if (!writeReg(REG_CONTROL0, control0)) {
            finish(WS_BUS_ERROR);
            return;
        }
        phase = PH_WAITING;
        return;
    }
    if (phase != PH_WAITING || !irqSeen) {
        return;
    }
    noInterrupts();
    uint32_t at = irqAtMs;
    irqSeen = false;
    interrupts();

    uint8_t irq = 0;
    if (!readRegs(REG_IRQ_STATUS, &irq, 1)) { // releases IRQ- (p. 17)
        finish(WS_BUS_ERROR);
        return;
    }
    if (irq & IRQ_RX_COMPLETE) {
        uint8_t r[10]; // 0x03 Status 0 ... 0x0C Next DST Hour
        if (!readRegs(REG_STATUS0, r, sizeof r)) {
            finish(WS_BUS_ERROR);
            return;
        }
        result.status0 = r[0];
        result.year = bcd(r[1]);
        result.month = bcd(r[2]);
        result.day = bcd(r[3]);
        result.hour = bcd(r[4]);
        result.minute = bcd(r[5]);
        result.second = bcd(r[6]);
        result.dstMonth = bcd(r[7]);
        result.dstDay = bcd(r[8]);
        result.dstHourRaw = r[9];
        result.irqMs = at;
        if (r[0] & ES_RX_OK) {
            result.receptions++;
            finish(WS_RECEIVED);
        } else {
            finish(WS_FAILED);
        }
    } else if (irq & IRQ_CYCLE_COMPLETE) {
        result.attempts++;
        if (tracking) {
            uint8_t s0 = 0;
            readRegs(REG_STATUS0, &s0, 1);
            result.status0 = s0;
            finish(WS_FAILED);
        }
        // One-minute frame: the ES100 has started the next attempt by itself.
    }
}

const Es100Result &es100Result() { return result; }
