#ifndef CHUPA_INPUT_STICK_AXIS_H
#define CHUPA_INPUT_STICK_AXIS_H

#include <stdint.h>

/* Zero the center, then rescale the rest to the full signed 16-bit range.
 * Negative dead zones are treated as zero. */
int16_t chupa_stick_dead_zone(int16_t value, int16_t dead_range);

#endif
