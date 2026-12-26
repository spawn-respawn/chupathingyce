#ifdef CHUPA_BLOOD_PHYSICS
#include "bsp2d_query.h"
#include "blood_abi.h"
#include <stdint.h>

bool chupa_host_physics_bsp2d_read(uint64_t callback, uint64_t context, uint64_t index,
                                   void *out, size_t out_len)
{
    (void)out_len;
    if (!callback || !out) return false;
    chupa_bsp2d_read read = (chupa_bsp2d_read)(uintptr_t)callback;
    return read((const void *)(uintptr_t)context, (size_t)index,
                (struct chupa_bsp2d_node *)out);
}
#endif
