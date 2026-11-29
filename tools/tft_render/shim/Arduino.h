// Host stand-in for the Arduino core: just what the display firmware's modes, timekeeper and RTC
// driver use. Time is simulated: the renderer advances it (host.cpp), so a render is the same on
// every run.
// SPDX-License-Identifier: MIT
#pragma once

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t millis();
uint32_t micros();
inline void delay(uint32_t) {}
long random(long hi);
long random(long lo, long hi);

#ifndef __APPLE__
size_t strlcpy(char *dst, const char *src, size_t n);
#endif
