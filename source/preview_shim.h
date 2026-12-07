// Tiny stand-in for libctru/citro2d so scenery.c can be rendered on a PC.
#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef uint8_t u8; typedef uint32_t u32; typedef uint64_t u64;
#define C2D_Color32(r, g, b, a) ((u32)(u8)(r) | ((u32)(u8)(g) << 8) | ((u32)(u8)(b) << 16) | ((u32)(u8)(a) << 24))
bool C2D_DrawRectSolid(float x, float y, float z, float w, float h, u32 clr);
u64 osGetTime(void);
