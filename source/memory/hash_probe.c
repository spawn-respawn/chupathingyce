#ifdef CHUPA_BLOOD_MEMORY
#include "hash_probe.h"
#include "blood_abi.h"
#include <stdint.h>

uint32_t chupa_host_memory_hash_inspect(uint64_t callback, uint64_t context, uint64_t index,
                                        uint64_t *state, size_t state_len)
{
    (void)state; (void)state_len;
    if (!callback) return 1;
    chupa_hash_inspect inspect = (chupa_hash_inspect)(uintptr_t)callback;
    return (uint32_t)inspect((void *)(uintptr_t)context, (size_t)index);
}
#endif
