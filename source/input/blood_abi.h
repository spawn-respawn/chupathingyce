/* source/input/blood_abi.h */

#ifndef CHUPA_INPUT_BLOOD_ABI_H
#define CHUPA_INPUT_BLOOD_ABI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int64_t chupa_blood_stick_dead_zone(
    int64_t value,
    int64_t dead_range);

int64_t chupa_blood_input_key_axis(
    int64_t positive,
    int64_t negative);

float chupa_blood_input_mouse_delta(
    float delta);

#ifdef __cplusplus
}
#endif

#endif