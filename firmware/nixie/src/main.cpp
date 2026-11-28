// Nixie controller firmware. Spec: ../README.md; I2C contract: docs/i2c_protocol.md.
// One core: the I2C callbacks only queue commands and copy the status snapshot; loop() runs the HV
// switch and monitor, the driver chain, the ES100 and the USB console. The encoder is sampled by a
// repeating timer (encoder.cpp).
// SPDX-License-Identifier: MIT

#include <Adafruit_NeoPixel.h>
#include <Arduino.h>
#include <EEPROM.h>
#include <Wire.h>
#include <hardware/watchdog.h>
#include <pico/critical_section.h>
#include <pico/util/queue.h>

#include "board.h"
#include "driver.h"
#include "encoder.h"
#include "es100.h"
#include "nixie_protocol.h"

using namespace nix;

enum Source : uint8_t { SRC_I2C = 0, SRC_USB = 1 };

struct Command {
    uint8_t src;
    uint8_t n;        // bytes received; > sizeof(data) means too long
    uint8_t data[12];
};

static Adafruit_NeoPixel led(1, pin::LED, NEO_GRB + NEO_KHZ800);

static queue_t cmdQueue;
static critical_section_t statusLock;
static Status shared;
static volatile uint32_t lastI2cMs;

static uint16_t bootCount;
static bool watchdogReset;

// Controller state (loop() only).
static uint8_t seq;
static uint8_t lastError;
static uint8_t owner = OWN_I2C;
static bool hvOn;
static uint32_t hvOnAtMs;
static uint8_t fault = F_NONE;
static uint8_t offReason = OR_BOOT;
static bool masterLoss;
static bool chainOk;
static uint8_t brightness = 255;
static uint8_t digit[TUBES] = {DIGIT_DARK, DIGIT_DARK, DIGIT_DARK, DIGIT_DARK, DIGIT_DARK, DIGIT_DARK};
static uint16_t points;
static float hvV, hvPeakV, sw12V;
static uint8_t overCount;
static uint32_t nextSampleMs;
static uint32_t nextChainRetryMs;
static uint32_t bootselAtMs;
static uint8_t injectReadings; // console bench hook: this many HV readings forced to 250 V

static char line[80];
static size_t lineLen;

// ---- boot counter ----
struct Persist {
    uint32_t magic;
    uint16_t boots;
};
static const uint32_t PERSIST_MAGIC = 0x4E495831; // "NIX1"

static void countBoot()
{
    EEPROM.begin(256);
    Persist p;
    EEPROM.get(0, p);
    if (p.magic != PERSIST_MAGIC) {
        p = {PERSIST_MAGIC, 0};
    }
    p.boots++;
    EEPROM.put(0, p);
    EEPROM.commit();
    bootCount = p.boots;
}

// ---- measurements ----
static float adcVolts(uint8_t p, int samples)
{
    uint32_t sum = 0;
    for (int i = 0; i < samples; i++) {
        sum += analogRead(p);
    }
    return (float)sum / samples * ADC_VREF / 4095.0f;
}

// ---- outputs ----
static void applyBrightness() { driverBrightness(chainOk && fault == F_NONE ? brightness : 0); }

static void blankDigits()
{
    for (int i = 0; i < TUBES; i++) {
        digit[i] = DIGIT_DARK;
    }
    points = 0;
}

// Blank frame with the chain check; BL follows the result.
static void runBlank()
{
    blankDigits();
    chainOk = driverBlank();
    applyBrightness();
}

static void hvOff(uint8_t reason)
{
    digitalWrite(pin::NIX12_EN, LOW);
    if (hvOn) {
        offReason = reason;
    }
    hvOn = false;
}

static void trip(uint8_t why)
{
    hvOff(OR_FAULT);
    fault = why;
    driverBrightness(0);
    blankDigits();
    if (why != F_CHAIN) {
        chainOk = driverBlank();
    }
    Serial.printf("# FAULT %u hv=%.1f peak=%.1f sw12=%.2f\n", why, hvV, hvPeakV, sw12V);
}

// Every HV_SAMPLE_MS: NIX_HV and +12V_SW. HV over the trip on HV_TRIP_COUNT readings in a row
// opens the switch, whatever its state; +12V_SW low after the soft start while on is a fault too.
static void sample()
{
    uint32_t now = millis();
    if ((int32_t)(now - nextSampleMs) < 0) {
        return;
    }
    nextSampleMs = now + HV_SAMPLE_MS;
    hvV = adcVolts(pin::HV_SENSE, 4) * HV_SCALE;
    sw12V = adcVolts(pin::SW12_SENSE, 4) * SW12_SCALE;
    if (injectReadings) {
        injectReadings--;
        hvV = 250.0f;
    }
    if (hvOn && hvV > hvPeakV) {
        hvPeakV = hvV;
    }
    overCount = hvV > HV_TRIP_V ? (uint8_t)min(overCount + 1, 255) : 0;
    if (fault == F_NONE && overCount >= HV_TRIP_COUNT) {
        trip(F_HV_OVER);
    } else if (fault == F_NONE && hvOn && now - hvOnAtMs >= SW12_SETTLE_MS && sw12V < SW12_MIN) {
        trip(F_SW12_LOW);
    }
}

// ---- commands ----
static uint8_t execute(uint8_t op, const uint8_t *d)
{
    switch (op) {
    case OP_PING:
        return E_OK;
    case OP_HV_ON:
        if (fault != F_NONE || !chainOk || es100Busy()) {
            return E_STATE;
        }
        if (!hvOn) {
            hvPeakV = 0;
            hvOnAtMs = millis();
        }
        masterLoss = false;
        lastI2cMs = millis(); // the full 5 s from HV_ON, also when it came from the console
        hvOn = true;
        digitalWrite(pin::NIX12_EN, HIGH);
        return E_OK;
    case OP_HV_OFF:
        hvOff(OR_COMMAND);
        return E_OK;
    case OP_FRAME: {
        uint16_t pts = d[6] | (d[7] << 8);
        for (int i = 0; i < TUBES; i++) {
            if (d[i] > 9 && d[i] != DIGIT_DARK) {
                return E_RANGE;
            }
        }
        if (pts & ~POINTS_MASK) {
            return E_RANGE;
        }
        if (!chainOk || fault != F_NONE) {
            return E_STATE;
        }
        memcpy(digit, d, TUBES);
        points = pts;
        if (!driverShow(digit, points)) {
            chainOk = false;
            trip(F_CHAIN);
        }
        return E_OK;
    }
    case OP_BRIGHTNESS:
        if (d[0] != 0 && d[0] < BRIGHTNESS_MIN) {
            return E_RANGE;
        }
        brightness = d[0];
        applyBrightness();
        return E_OK;
    case OP_CLEAR_FAULT: {
        uint8_t was = fault;
        fault = F_NONE;
        overCount = 0;
        runBlank();
        if (!chainOk && was == F_CHAIN) {
            fault = F_CHAIN;
        }
        return E_OK;
    }
    case OP_WWVB_START:
        if (d[0] > WM_TRACKING || d[1] > 2 || (d[0] == WM_TRACKING && d[1] == 0)) {
            return E_RANGE;
        }
        if (!es100Present() || hvOn || es100Busy()) {
            return E_STATE;
        }
        es100Start(d[0], d[1]);
        return E_OK;
    case OP_WWVB_CANCEL:
        es100Cancel();
        return E_OK;
    case OP_BOOTSEL:
        if (hvOn) {
            return E_STATE;
        }
        bootselAtMs = millis() + 100; // let the console print the reply first
        return E_OK;
    case OP_OWNER_LOCAL:
        owner = OWN_USB;
        return E_OK;
    case OP_OWNER_REMOTE:
        owner = OWN_I2C;
        lastI2cMs = millis(); // grace period before master loss applies again
        return E_OK;
    }
    return E_BAD_OP;
}

// Frames and executes one write; every processed write moves cmd_seq.
static uint8_t process(uint8_t src, const uint8_t *buf, int n)
{
    uint8_t err;
    if (n < 2) {
        err = E_BAD_LEN;
    } else {
        int want = opLength(buf[0]);
        if (want < 0 || (src == SRC_I2C && buf[0] >= OP_OWNER_LOCAL)) {
            err = E_BAD_OP;
        } else if (buf[1] != want || n != 2 + want) {
            err = E_BAD_LEN;
        } else if (src == SRC_I2C && owner == OWN_USB && buf[0] != OP_PING) {
            err = E_NOT_OWNER;
        } else {
            err = execute(buf[0], buf + 2);
        }
    }
    seq++;
    lastError = err;
    return err;
}

// ---- I2C target (IRQ context: queue and copy only) ----
static void onI2cReceive(int n)
{
    Command c = {};
    c.src = SRC_I2C;
    int k = 0;
    while (Wire1.available()) {
        int b = Wire1.read();
        if (k < (int)sizeof(c.data)) {
            c.data[k] = (uint8_t)b;
        }
        k++;
    }
    lastI2cMs = millis();
    if (k == 0) {
        return; // address probe
    }
    c.n = (uint8_t)min(k, (int)sizeof(c.data) + 1);
    queue_try_add(&cmdQueue, &c);
}

static void onI2cRequest()
{
    lastI2cMs = millis();
    Status s;
    critical_section_enter_blocking(&statusLock);
    s = shared;
    critical_section_exit(&statusLock);
    Wire1.write((const uint8_t *)&s, sizeof(s));
}

static void snapshot()
{
    Status s = {};
    s.protocol = PROTOCOL_VERSION;
    s.module = MODULE_ID;
    s.firmware = FIRMWARE_VERSION;
    s.boot_count = bootCount;
    s.uptime_ms = millis();
    s.cmd_seq = seq;
    s.last_error = lastError;
    s.owner = owner;
    s.hv = hvOn ? 1 : 0;
    s.fault = fault;
    s.off_reason = offReason;
    s.flags = (chainOk ? FL_CHAIN_OK : 0) | (hvOn ? FL_NIX12_EN : 0) | (masterLoss ? FL_MASTER_LOSS : 0) |
              (watchdogReset ? FL_WATCHDOG_RESET : 0) | (es100Present() ? FL_WWVB_PRESENT : 0) |
              (es100Busy() ? FL_WWVB_BUSY : 0);
    s.brightness = brightness;
    memcpy(s.digit, digit, TUBES);
    s.points = points;
    s.hv_dv = (uint16_t)(fmaxf(hvV, 0) * 10 + 0.5f);
    s.hv_peak_dv = (uint16_t)(fmaxf(hvPeakV, 0) * 10 + 0.5f);
    s.sw12_cv = (uint16_t)(fmaxf(sw12V, 0) * 100 + 0.5f);
    EncoderState e = encoderRead();
    s.enc_count = e.count;
    s.enc_presses = e.presses;
    s.enc_releases = e.releases;
    s.enc_button = e.held;
    const Es100Result &w = es100Result();
    s.wwvb_state = w.state;
    s.wwvb_status0 = w.status0;
    s.wwvb_attempts = w.attempts;
    s.wwvb_year = w.year;
    s.wwvb_month = w.month;
    s.wwvb_day = w.day;
    s.wwvb_hour = w.hour;
    s.wwvb_minute = w.minute;
    s.wwvb_second = w.second;
    s.wwvb_dst_month = w.dstMonth;
    s.wwvb_dst_day = w.dstDay;
    s.wwvb_dst_hour = w.dstHourRaw;
    s.wwvb_irq_ms = w.irqMs;
    s.wwvb_receptions = w.receptions;
    critical_section_enter_blocking(&statusLock);
    shared = s;
    critical_section_exit(&statusLock);
}

// ---- USB console ----
static const char *errName(uint8_t e)
{
    static const char *names[] = {"ok", "bad_op", "bad_len", "range", "state", "not_owner"};
    return e < sizeof(names) / sizeof(names[0]) ? names[e] : "?";
}

static void printStatus()
{
    Status s;
    critical_section_enter_blocking(&statusLock);
    s = shared;
    critical_section_exit(&statusLock);
    static const char *fl[] = {"none", "hv_over", "sw12_low", "chain"};
    static const char *orn[] = {"boot", "command", "fault", "master_loss"};
    static const char *ws[] = {"idle", "receiving", "received", "failed", "cancelled", "bus_error"};
    char dig[TUBES + 1];
    for (int i = 0; i < TUBES; i++) {
        dig[i] = s.digit[i] <= 9 ? (char)('0' + s.digit[i]) : '-';
    }
    dig[TUBES] = '\0';
    Serial.printf("OK t_ms=%lu boots=%u fw=%u.%u owner=%s hv_on=%u fault=%s off_reason=%s chain=%d master_loss=%d "
                  "wdt_reset=%d bl=%u frame=%s points=%03x hv=%.1f peak=%.1f sw12=%.2f enc=%d presses=%u releases=%u "
                  "button=%u wwvb_present=%d wwvb=%s status0=%02x attempts=%u utc=20%02u-%02u-%02u %02u:%02u:%02u "
                  "irq_ms=%lu dst_next=%02u-%02u h%02x receptions=%u seq=%u err=%s spare=%d\n",
                  (unsigned long)s.uptime_ms, s.boot_count, s.firmware >> 8, s.firmware & 0xFF,
                  s.owner == OWN_USB ? "usb" : "i2c", s.hv, s.fault < 4 ? fl[s.fault] : "?",
                  s.off_reason < 4 ? orn[s.off_reason] : "?", (s.flags & FL_CHAIN_OK) ? 1 : 0,
                  (s.flags & FL_MASTER_LOSS) ? 1 : 0, (s.flags & FL_WATCHDOG_RESET) ? 1 : 0, s.brightness, dig,
                  s.points, s.hv_dv / 10.0f, s.hv_peak_dv / 10.0f, s.sw12_cv / 100.0f, s.enc_count, s.enc_presses,
                  s.enc_releases, s.enc_button, (s.flags & FL_WWVB_PRESENT) ? 1 : 0,
                  s.wwvb_state < 6 ? ws[s.wwvb_state] : "?", s.wwvb_status0, s.wwvb_attempts, s.wwvb_year,
                  s.wwvb_month, s.wwvb_day, s.wwvb_hour, s.wwvb_minute, s.wwvb_second, (unsigned long)s.wwvb_irq_ms,
                  s.wwvb_dst_month, s.wwvb_dst_day, s.wwvb_dst_hour, s.wwvb_receptions, s.cmd_seq,
                  errName(s.last_error), digitalRead(pin::SPARE));
}

static void send(const uint8_t *f, int n)
{
    uint8_t err = process(SRC_USB, f, n);
    snapshot();
    if (err == E_OK) {
        Serial.println("OK");
    } else {
        Serial.printf("ERR %s\n", errName(err));
    }
}

static const char *HELP =
    "OK status | local | remote | ping | on | off | show <6 of 0-9 or -> [points hex] | bl <0|8-255> | clear | "
    "wwvb frame [0|1|2] | wwvb track <1|2> | wwvb cancel | inject <readings> | bootsel | help";

static void handleLine(char *cmd)
{
    char *argv[4] = {};
    int argc = 0;
    for (char *t = strtok(cmd, " "); t && argc < 4; t = strtok(nullptr, " ")) {
        argv[argc++] = t;
    }
    if (argc == 0) {
        return;
    }
    const char *c = argv[0];
    uint8_t f[12] = {};
    auto simple = [&](uint8_t op) { f[0] = op; f[1] = 0; send(f, 2); };

    if (!strcmp(c, "status")) {
        printStatus();
    } else if (!strcmp(c, "help")) {
        Serial.println(HELP);
    } else if (!strcmp(c, "local")) {
        simple(OP_OWNER_LOCAL);
    } else if (!strcmp(c, "remote")) {
        simple(OP_OWNER_REMOTE);
    } else if (!strcmp(c, "ping")) {
        simple(OP_PING);
    } else if (!strcmp(c, "on")) {
        simple(OP_HV_ON);
    } else if (!strcmp(c, "off")) {
        simple(OP_HV_OFF);
    } else if (!strcmp(c, "clear")) {
        simple(OP_CLEAR_FAULT);
    } else if (!strcmp(c, "bootsel")) {
        simple(OP_BOOTSEL);
    } else if (!strcmp(c, "show") && argc >= 2 && strlen(argv[1]) == TUBES) {
        f[0] = OP_FRAME;
        f[1] = 8;
        for (int i = 0; i < TUBES; i++) {
            char ch = argv[1][i];
            f[2 + i] = ch == '-' ? DIGIT_DARK : (uint8_t)(ch - '0'); // anything else: range
        }
        uint32_t pts = argc >= 3 ? strtoul(argv[2], nullptr, 16) : 0;
        f[8] = pts & 0xFF;
        f[9] = (pts >> 8) & 0xFF;
        send(f, 10);
    } else if (!strcmp(c, "bl") && argc >= 2) {
        long v = strtol(argv[1], nullptr, 10);
        if (v < 0 || v > 255) {
            Serial.println("ERR range");
            return;
        }
        f[0] = OP_BRIGHTNESS; f[1] = 1; f[2] = (uint8_t)v;
        send(f, 3);
    } else if (!strcmp(c, "wwvb") && argc >= 2) {
        if (!strcmp(argv[1], "cancel")) {
            simple(OP_WWVB_CANCEL);
            return;
        }
        f[0] = OP_WWVB_START; f[1] = 2;
        f[2] = !strcmp(argv[1], "track") ? WM_TRACKING : !strcmp(argv[1], "frame") ? WM_FRAME : 0xFF;
        f[3] = argc >= 3 ? (uint8_t)strtoul(argv[2], nullptr, 10) : 0;
        send(f, 4);
    } else if (!strcmp(c, "inject") && argc >= 2) {
        injectReadings = (uint8_t)min(strtoul(argv[1], nullptr, 10), 255ul);
        Serial.printf("OK inject %u readings at 250 V\n", injectReadings);
    } else {
        Serial.printf("ERR unknown %s (help)\n", c);
    }
}

static void updateLed()
{
    static uint32_t next;
    static uint32_t last = 0xFFFFFFFF;
    if ((int32_t)(millis() - next) < 0) {
        return;
    }
    next = millis() + 100;
    uint32_t color = 0;
    if (fault != F_NONE) {
        color = (millis() / 500) % 2 ? led.Color(16, 0, 0) : 0; // blinking: fault latched
    } else if (hvOn) {
        color = led.Color(8, 0, 0); // dim red: HV on (as the bring-up firmware)
    } else if (es100Busy()) {
        color = led.Color(0, 4, 0); // dim green: WWVB reception
    } else if (owner == OWN_USB) {
        color = led.Color(0, 0, 4); // dim blue: console owns it
    }
    if (color != last) {
        led.setPixelColor(0, color);
        led.show();
        last = color;
    }
}

static void feed()
{
    rp2040.wdt_reset();
    sample();
}

void setup()
{
    // 12 V switch off, tubes blanked and the ES100 in shutdown before anything else; the reset
    // pull-downs held them until now.
    digitalWrite(pin::NIX12_EN, LOW);
    pinMode(pin::NIX12_EN, OUTPUT);
    digitalWrite(pin::WWVB_EN, LOW);
    pinMode(pin::WWVB_EN, OUTPUT);
    driverBegin();
    // Inputs without the RP2040's default pulls: each has its own on the board, and the main-bus
    // pins must not load SDA / SCL before the target starts.
    pinMode(pin::SPARE, INPUT);
    watchdogReset = watchdog_enable_caused_reboot();
    rp2040.wdt_begin(WDT_MS);
    countBoot();
    queue_init(&cmdQueue, sizeof(Command), 16);
    critical_section_init(&statusLock);
    analogReadResolution(12);
    // The first read of each ADC pin sets it up and comes back low (dekatron board 1): discard it.
    adcVolts(pin::HV_SENSE, 1);
    adcVolts(pin::SW12_SENSE, 1);
    led.begin();
    led.setPixelColor(0, 0);
    led.show();
    Serial.begin(115200);
    // Blank frame latched before BL can be released. With the 12 V logic rail absent the check
    // fails and BL stays low; loop() retries it every second until it passes.
    runBlank();
    encoderBegin();
    es100Probe(feed);
    snapshot();
    Wire1.setSDA(pin::SDA);
    Wire1.setSCL(pin::SCL);
    Wire1.begin(I2C_ADDRESS);
    Wire1.onReceive(onI2cReceive);
    Wire1.onRequest(onI2cRequest);
    lastI2cMs = millis();
}

void loop()
{
    rp2040.wdt_reset();
    sample();

    Command c;
    while (queue_try_remove(&cmdQueue, &c)) {
        process(SRC_I2C, c.data, c.n);
    }

    // Master loss: HV off and the tubes blanked. A WWVB reception is left running: the master pauses
    // bus traffic during a reception window by design, with HV already off.
    if (owner == OWN_I2C && hvOn && millis() - lastI2cMs > MASTER_LOSS_MS) {
        hvOff(OR_MASTER_LOSS);
        masterLoss = true;
        blankDigits();
        if (chainOk && fault == F_NONE && !driverShow(digit, points)) {
            chainOk = false;
            trip(F_CHAIN);
        }
        Serial.println("# master loss: HV off");
    }

    if (!chainOk && fault == F_NONE && (int32_t)(millis() - nextChainRetryMs) >= 0) {
        nextChainRetryMs = millis() + 1000;
        runBlank();
    }

    es100Poll();

    if (bootselAtMs && (int32_t)(millis() - bootselAtMs) >= 0 && !hvOn) {
        rp2040.rebootToBootloader();
    }

    snapshot();
    updateLed();

    while (Serial.available()) {
        int ch = Serial.read();
        if (ch == '\r') {
            continue;
        }
        if (ch == '\n') {
            line[lineLen] = '\0';
            handleLine(line);
            lineLen = 0;
        } else if (lineLen < sizeof(line) - 1) {
            line[lineLen++] = (char)ch;
        }
    }
}
