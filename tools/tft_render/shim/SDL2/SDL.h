// A stand-in for SDL2, just enough for LovyanGFX's SDL platform layer (timing) and the declarations
// in Panel_sdl.hpp. The renderer never opens a window: it draws into an LGFX_Sprite. Panel_sdl.inl is
// left out of the build (lgfx_host.cpp).
// SPDX-License-Identifier: MIT
#pragma once
#define SDL_h_
#include <stdint.h>
typedef struct SDL_Window SDL_Window;
typedef struct SDL_Renderer SDL_Renderer;
typedef struct SDL_Texture SDL_Texture;
typedef struct SDL_mutex SDL_mutex;
typedef int32_t SDL_KeyCode;
enum { SDLK_UNKNOWN = 0 };
typedef int32_t SDL_Keymod;
uint32_t SDL_GetTicks(void);
uint64_t SDL_GetPerformanceCounter(void);
uint64_t SDL_GetPerformanceFrequency(void);
void SDL_Delay(uint32_t ms);
