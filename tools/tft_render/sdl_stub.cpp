// The four SDL calls LovyanGFX's SDL platform layer makes (timing), for the headless renderer. The
// renderer's own time is simulated (host.cpp); these only serve the library's delay().
// SPDX-License-Identifier: MIT
#include <SDL2/SDL.h>

#include <chrono>

static const auto t0 = std::chrono::steady_clock::now();
static uint64_t ns() { return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count(); }
uint32_t SDL_GetTicks(void) { return (uint32_t)(ns() / 1000000); }
uint64_t SDL_GetPerformanceCounter(void) { return ns(); }
uint64_t SDL_GetPerformanceFrequency(void) { return 1000000000ull; }
void SDL_Delay(uint32_t) {}
