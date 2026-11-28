// Pins, scaling and timing parameters for the Nixie controller. Sources: docs/hardware.md (Nixie
// board electrical design, RP2040-Zero pin assignment, Dimming, Time sources, Encoder), the board 1
// bring-up (characterization/nixie/2026-11-19_assembly_log.md) and the data sheets cited below.
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

namespace pin {
static const uint8_t NIX12_EN = 0;   // Q102 base -> Q101 gate; R104 holds it off in reset
static const uint8_t SPARE = 1;      // NIX_SPARE from the dekatron board, pull-down; read only
static const uint8_t SDA = 2;        // I2C1 target, main bus
static const uint8_t SCL = 3;
static const uint8_t WWVB_SDA = 4;   // I2C0 master, ES100 only (the carrier's 10k pull-ups)
static const uint8_t WWVB_SCL = 5;
static const uint8_t WWVB_EN = 6;    // R308 10k pull-down: ES100 in shutdown in reset
static const uint8_t WWVB_IRQ = 7;   // R307 10k pull-up, active low
static const uint8_t BL = 8;         // DRV_BL via U302; R301 / R310 pull-downs: dark in reset
static const uint8_t LE = 9;         // DRV_LE: high loads the latches
static const uint8_t CLK = 10;       // DRV_CLK: the HV5622 shifts on the falling edge
static const uint8_t DATA = 11;      // DRV_DATA
static const uint8_t DOUT = 12;      // U203 DATA OUT through R314 / R315
static const uint8_t ENC_A = 13;     // PEC11R filter: 10k pull-up, 10k series, 0.01 uF
static const uint8_t ENC_B = 14;
static const uint8_t ENC_SW = 15;    // low = pressed
static const uint8_t LED = 16;       // module WS2812
static const uint8_t HV_SENSE = 26;  // NIX_HV_SENSE: 1M / 10k
static const uint8_t SW12_SENSE = 27; // NIX12_SENSE: +12V_SW through 100k / 12k
} // namespace pin

static const float ADC_VREF = 3.3f;
static const float HV_SCALE = 1010.0f / 10.0f; // R105 1M over R106 10k
static const float SW12_SCALE = 112.0f / 12.0f;

// HV cut-off: NIX12_EN dropped above 200 V (user, 2026-11-06; HV5622 outputs 220 V maximum).
// Readings every HV_SAMPLE_MS; a trip needs HV_TRIP_COUNT in a row. The bring-up firmware tripped
// on one reading, and Gate 4 saw single-reading peaks of about +8 V during USB traffic and false
// trips with a scope ground on board GND (assembly log, 2026-11-28). Three readings, 3 ms: proposed
// 2026-11-28, to confirm on the bench with an injected reading.
static const float HV_TRIP_V = 200.0f;
static const uint32_t HV_SAMPLE_MS = 1;
static const uint8_t HV_TRIP_COUNT = 3;

// Switched 12 V check: the soft start delays the rail by 34-57 ms and ramps it in 5.5-7.3 ms
// (simulation, hardware.md), so it is checked from 200 ms after NIX12_EN. 10.8 V is 12 V - 10 %.
static const uint32_t SW12_SETTLE_MS = 200;
static const float SW12_MIN = 10.8f;

// Dimming (decided at bring-up, hardware.md "Dimming", 2026-11-28): 500 Hz, duty 8-255.
static const uint32_t PWM_HZ = 500;

// Driver chain: U201 -> U202 -> U203, 96 bits; 2 us half period, 250 kHz (bring-up: clean, read
// back with no mismatch over 1153 frames).
static const uint32_t HALF_US = 2;
static const int CHIPS = 3;

// HV_MAP (tools/gen_nixie_schematics.py, table in hardware.md): HVOUT number per element, the same
// on every chip. Index 0-9 = digits K0-K9, 10 = left point, 11 = right point. Side a = the chip's
// left tube (odd tube number), b = its right tube.
static const uint8_t MAP_A[12] = {12, 7, 8, 10, 11, 13, 14, 16, 17, 15, 6, 9};
static const uint8_t MAP_B[12] = {28, 23, 20, 18, 19, 21, 22, 24, 25, 27, 26, 29};

// Encoder (PEC11R, hardware.md "Encoder"): sampled every ENC_SAMPLE_US by a timer. Bounce is
// <= 2.0 ms at 15 RPM; the full Gray-code table rejects bounce between adjacent states. The switch
// is debounced over ENC_SW_DEBOUNCE_MS. Transitions per detent depend on the ordering code, which is
// _open_: 4 for 24 pulses / 24 detents, 2 for 12 pulses / 24 detents. 4 until checked on the bench.
static const uint32_t ENC_SAMPLE_US = 500;
static const uint8_t ENC_TRANSITIONS_PER_DETENT = 4;
static const int8_t ENC_DIRECTION = 1; // +1 or -1 so clockwise counts up: _open_, checked on the bench
static const uint32_t ENC_SW_DEBOUNCE_MS = 10;

// ES100 (data sheet v0.97): address 0x32 (p. 23), device ID register 0x0D = 0x10; wake-up 1.0 ms
// typ. after EN rises (p. 6, no maximum given), so 100 ms is allowed, as in the bring-up probe.
static const uint8_t ES100_ADDR = 0x32;
static const uint8_t ES100_ID = 0x10;
static const uint32_t ES100_WAKE_MS = 100;
static const uint32_t ES100_I2C_HZ = 100000; // R305 / R306 not fitted, carrier 10k only

// Master loss (as the dekatron, user 2026-11-12): no I2C traffic for this long with HV on -> off.
static const uint32_t MASTER_LOSS_MS = 5000;
static const uint32_t WDT_MS = 500;

static const uint16_t FIRMWARE_VERSION = 0x0001; // 0.1
