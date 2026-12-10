// Stand-in for libctru's <3ds.h> for PC previews that compile game files which
// only need types, buttons and the touch screen (tools/coop_page_preview.c).
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
typedef s32 Result;
typedef struct { u16 px, py; } touchPosition;
enum { KEY_A = 1, KEY_B = 2, KEY_SELECT = 4, KEY_START = 8, KEY_DRIGHT = 16, KEY_DLEFT = 32, KEY_DUP = 64, KEY_DDOWN = 128,
       KEY_R = 256, KEY_L = 512, KEY_X = 1024, KEY_Y = 2048, KEY_ZL = 1 << 14, KEY_ZR = 1 << 15, KEY_TOUCH = 1 << 20 };
u32  hidKeysDown(void);
u32  hidKeysHeld(void);
void hidTouchRead(touchPosition* t);
u64  osGetTime(void);
