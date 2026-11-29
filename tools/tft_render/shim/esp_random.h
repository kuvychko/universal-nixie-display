// Host stand-in for the ESP32 hardware random number generator: a seeded generator, so a render is
// the same on every run (host.cpp).
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>
uint32_t esp_random();
