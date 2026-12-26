#ifndef CHUPA_CORE_BLOOD_ABI_H
#define CHUPA_CORE_BLOOD_ABI_H
#include <stdint.h>

uint64_t chupa_blood_core_fixed_step_ticks(uint32_t remainder_ns, uint64_t elapsed_ns,
    uint32_t tick_ns, uint32_t max_ticks);

uint64_t chupa_blood_core_vblank_cadence(uint16_t phase, uint16_t refresh_hz, uint16_t target_hz);
uint16_t chupa_blood_core_vblank_until_tick(uint16_t refresh_hz, uint16_t target_hz,
    float tick_fraction, float ticks_per_blank, float threshold);
float chupa_blood_core_counter_seconds(int64_t previous, int64_t current, int64_t frequency);
uint32_t chupa_blood_core_sort(uint64_t records, uint64_t count, uint64_t stride, uint64_t callback, uint64_t context);
#endif
