// Host stand-in for the ESP32 NVS Preferences: an empty store, so settings.cpp keeps its defaults.
// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
#include <stdint.h>

class Preferences {
public:
    bool begin(const char *, bool = false) { return true; }
    void end() {}
    bool isKey(const char *) { return false; }
    bool remove(const char *) { return false; }
    bool getBool(const char *, bool d = false) { return d; }
    int16_t getShort(const char *, int16_t d = 0) { return d; }
    uint8_t getUChar(const char *, uint8_t d = 0) { return d; }
    uint16_t getUShort(const char *, uint16_t d = 0) { return d; }
    uint32_t getULong(const char *, uint32_t d = 0) { return d; }
    size_t getBytesLength(const char *) { return 0; }
    size_t getBytes(const char *, void *, size_t) { return 0; }
    size_t getString(const char *, char *, size_t) { return 0; }
    size_t putBool(const char *, bool) { return 1; }
    size_t putShort(const char *, int16_t) { return 2; }
    size_t putUChar(const char *, uint8_t) { return 1; }
    size_t putUShort(const char *, uint16_t) { return 2; }
    size_t putULong(const char *, uint32_t) { return 4; }
    size_t putBytes(const char *, const void *, size_t n) { return n; }
    size_t putString(const char *, const char *v)
    {
        size_t n = 0;
        while (v[n]) {
            n++;
        }
        return n;
    }
};
