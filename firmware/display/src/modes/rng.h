// A small seeded random source for the modes that must be able to repeat a run (a landscape, a
// set of cities): xorshift32, with uniform and normal draws.
// SPDX-License-Identifier: MIT
#pragma once

#include <math.h>
#include <stdint.h>

class Rng {
public:
    explicit Rng(uint32_t s = 1) { seed(s); }
    void seed(uint32_t s) { s_ = s ? s : 0x9E3779B9u; }
    uint32_t next()
    {
        s_ ^= s_ << 13;
        s_ ^= s_ >> 17;
        s_ ^= s_ << 5;
        return s_;
    }
    float uniform() { return (next() >> 8) / 16777216.0f; }    // [0, 1)
    float uniform(float lo, float hi) { return lo + (hi - lo) * uniform(); }
    float normal() // Box-Muller, one of the pair
    {
        float u = uniform();
        float v = uniform();
        return sqrtf(-2 * logf(u > 1e-7f ? u : 1e-7f)) * cosf(2 * (float)M_PI * v);
    }

private:
    uint32_t s_;
};
