#ifdef CHUPA_BLOOD_CORE
#include "frame_pacing.h"
#include "blood_abi.h"
#include <assert.h>

uint16_t chupa_vblank_cadence(uint16_t *phase, uint16_t refresh_hz, uint16_t target_hz)
{
    assert(phase);
    uint64_t result = chupa_blood_core_vblank_cadence(*phase, refresh_hz, target_hz);
    if ((result >> 32) & 1) *phase = (uint16_t)(result >> 16);
    return (uint16_t)result;
}

uint16_t chupa_vblank_until_tick(uint16_t refresh_hz, uint16_t target_hz,
    float tick_fraction, float ticks_per_blank, float threshold)
{
    return chupa_blood_core_vblank_until_tick(refresh_hz, target_hz,
        tick_fraction, ticks_per_blank, threshold);
}

float chupa_counter_seconds(int64_t previous, int64_t current, int64_t frequency)
{
    return chupa_blood_core_counter_seconds(previous, current, frequency);
}

#else
#include "frame_pacing.h"

#include <assert.h>

uint16_t chupa_vblank_cadence(uint16_t *phase, uint16_t refresh_hz, uint16_t target_hz)
{
    uint32_t previous, next, interval;

    assert(phase);
    if (!target_hz || target_hz >= refresh_hz) return 1;
    if (refresh_hz % target_hz == 0) return (uint16_t)(refresh_hz / target_hz);

    /* At most (UINT16_MAX + 1) * UINT16_MAX + UINT16_MAX - 1. */
    previous = (uint32_t)*phase;
    next = previous + 1;
    interval = (next * refresh_hz + target_hz - 1) / target_hz -
        (previous * refresh_hz + target_hz - 1) / target_hz;
    *phase = (uint16_t)(next % target_hz);
    assert(interval > 0 && interval <= refresh_hz);
    return (uint16_t)interval;
}

uint16_t chupa_vblank_until_tick(uint16_t refresh_hz, uint16_t target_hz,
    float tick_fraction, float ticks_per_blank, float threshold)
{
    uint32_t lower = 1;
    uint32_t upper;

    if (!target_hz || target_hz >= refresh_hz) return 1;
    assert(ticks_per_blank >= 0.0f);
    upper = ((uint32_t)refresh_hz + target_hz - 1) / target_hz;

    /* Keep the same floating-point comparison at each candidate as a linear
     * scan, but bound the work to 16 comparisons for all supported rates. */
    while (lower < upper) {
        uint32_t middle = lower + (upper - lower) / 2;
        if (tick_fraction + (float)middle * ticks_per_blank < threshold)
            lower = middle + 1;
        else
            upper = middle;
    }
    return (uint16_t)lower;
}

float chupa_counter_seconds(int64_t previous, int64_t current, int64_t frequency)
{
    if (previous <= 0 || current < 0 || frequency <= 0) return 0.0f;
    return (float)((double)(current - previous) / (double)frequency);
}
#endif
