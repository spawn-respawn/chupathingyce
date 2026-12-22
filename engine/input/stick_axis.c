#include "stick_axis.h"

#ifdef CHUPA_BLOOD_INPUT
#include "blood_abi.h"
#endif

int16_t chupa_stick_dead_zone(
    int16_t value,
    int16_t dead_range)
{
#ifdef CHUPA_BLOOD_INPUT
    return (int16_t)chupa_blood_stick_dead_zone(
        value, dead_range);
#else
    int32_t axis = value;
    int32_t dead = dead_range;

    if (dead < 0)
        dead = 0;

    if (axis > dead)
        return (int16_t)(
            (axis - dead) * INT16_MAX /
            (INT16_MAX - dead));

    if (axis < -dead)
        return (int16_t)(
            (axis + dead) * INT16_MIN /
            (INT16_MIN + dead));

    return 0;
#endif
}