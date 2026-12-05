#ifndef CHUPA_FRAME_PACING_H
#define CHUPA_FRAME_PACING_H

#include <stdint.h>

/* A caller-owned cadence phase, initialized to zero. Divisible refresh/target
 * rates use a constant interval and do not advance the phase. */
uint16_t chupa_vblank_cadence(uint16_t *phase, uint16_t refresh_hz, uint16_t target_hz);

/* With finite inputs and a nonnegative tick rate, return the first blank that reaches the supplied
 * tick threshold, capped at the longest interval of the nominal cadence. */
uint16_t chupa_vblank_until_tick(uint16_t refresh_hz, uint16_t target_hz,
    float tick_fraction, float ticks_per_blank, float threshold);

/* Convert nonnegative counter samples to seconds. An unavailable previous sample
 * or frequency yields zero. The caller owns clamping and capture overrides. */
float chupa_counter_seconds(int64_t previous, int64_t current, int64_t frequency);

#endif
