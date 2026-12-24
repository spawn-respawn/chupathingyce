#ifndef CHUPA_CORE_BLOOD_ABI_H
#define CHUPA_CORE_BLOOD_ABI_H
#include <stdint.h>

uint64_t chupa_blood_core_fixed_step_ticks(uint32_t remainder_ns, uint64_t elapsed_ns,
    uint32_t tick_ns, uint32_t max_ticks);
#endif
