#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Weak hooks overridden by CBDos Tic80Runtime to allocate in PSRAM with strict caps.
void* tic80_cbdos_alloc(size_t size);
void* tic80_cbdos_realloc(void* ptr, size_t size);
void  tic80_cbdos_free(void* ptr);

// Instruction limit per frame (prevents infinite loops from hanging FreeRTOS / WDT).
#define TIC80_LUA_MAX_MEM_BYTES       (12 * 1024 * 1024)
#define TIC80_LUA_MAX_INSTR_PER_FRAME 2000000

// Reset the anti-infinite-loop instruction hook before each frame tick.
void tic80_lua_reset_hook(void* corePtr);

// Release lazy PSRAM scratch buffers allocated by draw.c (ZBuffer).
void tic80_draw_cleanup(void);

#ifdef __cplusplus
}
#endif
