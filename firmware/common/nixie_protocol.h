// Nixie controller I2C protocol: shared by the controller (RP2040) and the display (ESP32).
// Contract: docs/i2c_protocol.md (draft, not frozen). Both ends are little-endian.
// SPDX-License-Identifier: MIT
#pragma once

#include <stdint.h>

namespace nix {

static const uint8_t I2C_ADDRESS = 0x21; // proposed with the dekatron's 0x20, 2026-11-12
static const uint8_t PROTOCOL_VERSION = 1;
static const uint8_t MODULE_ID = 0x4E; // 'N'

static const int TUBES = 6;
static const uint8_t DIGIT_DARK = 0xFF;
static const uint16_t POINTS_MASK = 0x0FFF; // bit 2(t-1) = left point of tube t, 2(t-1)+1 = right
static const uint8_t BRIGHTNESS_MIN = 8;    // 0 = blanked; 1-7 rejected (bring-up, 500 Hz)

inline uint16_t pointLeft(int tube) { return (uint16_t)(1u << (2 * (tube - 1))); }
inline uint16_t pointRight(int tube) { return (uint16_t)(1u << (2 * (tube - 1) + 1)); }

// Write: [op][len][payload...], len = payload bytes, fixed per op (opLength()).
enum Op : uint8_t {
    OP_PING = 0x01,        // -
    OP_HV_ON = 0x02,       // -                    12 V switch closed
    OP_HV_OFF = 0x03,      // -
    OP_FRAME = 0x04,       // digit[6] u8 (0-9, 0xFF dark), points u16
    OP_BRIGHTNESS = 0x05,  // duty u8: 0 or 8-255
    OP_CLEAR_FAULT = 0x06, // -                    re-runs the chain check
    OP_WWVB_START = 0x07,  // mode u8 (WwvbMode), antenna u8 (0 both, 1, 2)
    OP_WWVB_CANCEL = 0x08, // -
    OP_BOOTSEL = 0x09,     // -                    reboot to the USB bootloader (HV off only)
    // USB console only:
    OP_OWNER_LOCAL = 0x80,
    OP_OWNER_REMOTE = 0x81,
};

inline int opLength(uint8_t op)
{
    switch (op) {
    case OP_PING: case OP_HV_ON: case OP_HV_OFF: case OP_CLEAR_FAULT: case OP_WWVB_CANCEL:
    case OP_BOOTSEL: case OP_OWNER_LOCAL: case OP_OWNER_REMOTE:
        return 0;
    case OP_BRIGHTNESS:
        return 1;
    case OP_WWVB_START:
        return 2;
    case OP_FRAME:
        return 8;
    default:
        return -1;
    }
}

enum Error : uint8_t {
    E_OK = 0,
    E_BAD_OP = 1,    // unknown op
    E_BAD_LEN = 2,   // frame or payload length wrong
    E_RANGE = 3,     // a value outside its documented range; never clamped
    E_STATE = 4,     // not possible now: fault latched, chain not confirmed, HV on, no receiver...
    E_NOT_OWNER = 5, // the USB console owns the controller
};

enum Fault : uint8_t {
    F_NONE = 0,
    F_HV_OVER = 1,  // NIX_HV above the trip on consecutive readings
    F_SW12_LOW = 2, // +12V_SW below 10.8 V after the soft start
    F_CHAIN = 3,    // driver readback disagreed with the frame shifted in
};

enum OffReason : uint8_t { OR_BOOT = 0, OR_COMMAND = 1, OR_FAULT = 2, OR_MASTER_LOSS = 3 };

enum Owner : uint8_t { OWN_I2C = 0, OWN_USB = 1 };

enum WwvbMode : uint8_t { WM_FRAME = 0, WM_TRACKING = 1 };

enum WwvbState : uint8_t {
    WS_IDLE = 0,
    WS_RECEIVING = 1,
    WS_RECEIVED = 2,  // the wwvb_* time fields are valid
    WS_FAILED = 3,    // tracking attempt over without RX_OK
    WS_CANCELLED = 4, // WWVB_CANCEL or master loss
    WS_BUS_ERROR = 5, // the ES100 stopped answering
};

enum Flag : uint8_t {
    FL_CHAIN_OK = 1 << 0,
    FL_NIX12_EN = 1 << 1,
    FL_MASTER_LOSS = 1 << 2,   // HV went off on master loss; clears on the next HV_ON
    FL_WATCHDOG_RESET = 1 << 3,
    FL_WWVB_PRESENT = 1 << 4,  // ES100 device ID 0x10 found at boot
    FL_WWVB_BUSY = 1 << 5,     // reception running (EN high)
};

// ES100 Status 0 bits (data sheet v0.97 p. 18), as carried in wwvb_status0.
static const uint8_t ES_RX_OK = 1 << 0;
static const uint8_t ES_ANT2 = 1 << 1;
static const uint8_t ES_LSW_SHIFT = 3; // 2 bits: 0x none, 10 negative, 11 positive leap second
static const uint8_t ES_DST_SHIFT = 5; // 2 bits: 00 off, 10 begins today, 11 on, 01 ends today
static const uint8_t ES_TRACKING = 1 << 7;

// Read: the master reads up to sizeof(Status) bytes from offset 0.
struct __attribute__((packed)) Status {
    uint8_t protocol;        // PROTOCOL_VERSION
    uint8_t module;          // MODULE_ID
    uint16_t firmware;       // major << 8 | minor
    uint16_t boot_count;     // increments every boot (flash)
    uint32_t uptime_ms;
    uint8_t cmd_seq;         // increments on every processed write, accepted or not
    uint8_t last_error;      // Error of the last processed write
    uint8_t owner;           // Owner
    uint8_t hv;              // 0 off, 1 on
    uint8_t fault;           // Fault, latched until CLEAR_FAULT
    uint8_t off_reason;      // OffReason of the last time HV went off
    uint8_t flags;           // Flag bits
    uint8_t brightness;      // duty in force
    uint8_t digit[TUBES];    // latched frame, tube 1 first, DIGIT_DARK = dark
    uint16_t points;         // latched points
    uint16_t hv_dv;          // NIX_HV_SENSE, 0.1 V (indicative)
    uint16_t hv_peak_dv;     // highest since the last HV_ON
    uint16_t sw12_cv;        // NIX12_SENSE, 0.01 V
    int16_t enc_count;       // cumulative detents, clockwise positive (wrapping)
    uint8_t enc_presses;     // wrapping
    uint8_t enc_releases;    // wrapping
    uint8_t enc_button;      // 1 held
    uint8_t wwvb_state;      // WwvbState
    uint8_t wwvb_status0;    // ES100 Status 0 as read
    uint8_t wwvb_attempts;   // unsuccessful attempts in this reception
    uint8_t wwvb_year;       // 0-99, UTC; year/month/day valid for a one-minute frame only
    uint8_t wwvb_month;
    uint8_t wwvb_day;
    uint8_t wwvb_hour;
    uint8_t wwvb_minute;
    uint8_t wwvb_second;     // the second that began at the IRQ- falling edge
    uint8_t wwvb_dst_month;  // next DST transition, binary
    uint8_t wwvb_dst_day;
    uint8_t wwvb_dst_hour;   // register 0x0C raw: DSTSpecial bits 7-4, BCD UTC hour bits 3-0
    uint32_t wwvb_irq_ms;    // uptime_ms at the IRQ- falling edge
    uint16_t wwvb_receptions; // successful receptions since boot (wrapping)
    uint8_t reserved;
};
static_assert(sizeof(Status) == 56, "Status layout changed: update docs/i2c_protocol.md");

} // namespace nix
