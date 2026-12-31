#pragma once
// Minimal no-op blip_buf stub for TIC-80 Lite Phase 1 (video + gamepad).
// Phase 2 replaces this with the real blip_buf.c wired to CBDos AudioHAL I2S.

#include <stdint.h>

typedef struct blip_t blip_t;
typedef blip_t blip_buffer_t;

static inline blip_t* blip_new(int sample_count) { (void)sample_count; return 0; }
static inline void blip_delete(blip_t* b) { (void)b; }
static inline void blip_set_rates(blip_t* b, double clock_rate, double sample_rate) {
    (void)b; (void)clock_rate; (void)sample_rate;
}
static inline void blip_add_delta(blip_t* b, unsigned int clock_time, int delta) {
    (void)b; (void)clock_time; (void)delta;
}
static inline void blip_end_frame(blip_t* b, unsigned int clock_duration) {
    (void)b; (void)clock_duration;
}
static inline int blip_read_samples(blip_t* b, int16_t out[], int count, int stereo) {
    (void)b;
    if (out && count > 0) {
        int step = stereo ? 2 : 1;
        for (int i = 0; i < count; ++i) out[i * step] = 0;
    }
    return count;
}
