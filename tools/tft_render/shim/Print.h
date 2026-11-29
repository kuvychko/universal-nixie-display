// Host stand-in for Arduino's Print (ui.h names it for printTouch, which the renderer never calls).
// SPDX-License-Identifier: MIT
#pragma once
#include "Arduino.h"
class Print {
public:
    virtual ~Print() {}
    virtual size_t write(uint8_t c) = 0;
};
