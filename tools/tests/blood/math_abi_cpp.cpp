#include "../../../source/math/blood_abi.h"

#include <cstdint>

static_assert(sizeof(uint32_t) == 4);
static_assert(sizeof(uint64_t) == 8);

int main()
{
    return chupa_blood_math_lcg32_advance(0) == UINT32_C(1013904223) ? 0 : 1;
}
