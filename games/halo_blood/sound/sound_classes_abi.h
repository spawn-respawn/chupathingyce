#ifndef CHUPA_HALO_SOUND_CLASSES_ABI_H
#define CHUPA_HALO_SOUND_CLASSES_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    CHUPA_HALO_SOUND_CLASSES_NUMBER_OF_CLASSES = 51,
    CHUPA_HALO_SOUND_CLASSES_MAXIMUM_INSTANCES_PER_DEFINITION = 16,
    CHUPA_HALO_SOUND_CLASSES_MAXIMUM_INSTANCES_PER_OBJECT_PER_DEFINITION = 16,
    CHUPA_HALO_SOUND_CLASSES_DATA_BYTES = 0x264,
    CHUPA_HALO_SOUND_CLASSES_NAME_STRIDE = 64,
};

/* Matches struct sound_class_definition in games/halo/sound/sound_classes.h. */
struct chupa_halo_sound_class_definition {
    int16_t maximum_number_per_definition;
    int16_t maximum_number_per_object;
    int32_t preemption_time;
    uint8_t speech;
    uint8_t pad_9;
    int16_t priority;
    int16_t cache_miss_mode;
    int16_t pad_E;
    float wet_gain;
    float pad_14;
    float minimum_distance;
    float maximum_distance;
    float unknown_gain;
    float unknown_scale;
    uint8_t disabled;
    uint8_t pad_29[3];
};

/* Matches struct sound_class_datum in games/halo/sound/sound_classes.c. */
struct chupa_halo_sound_class_datum {
    float desired_gain;
    float gain;
    int16_t ticks;
    uint16_t pad;
};

int16_t chupa_blood_halo_sound_classes_clamp_index(int16_t class_index);

bool chupa_blood_halo_sound_classes_initialize(
    struct chupa_halo_sound_class_definition *classes, size_t classes_len);

void chupa_blood_halo_sound_classes_dispose(void);

void chupa_blood_halo_sound_classes_dispose_from_old_map(void);

void chupa_blood_halo_sound_classes_initialize_for_new_map(
    struct chupa_halo_sound_class_datum *data, size_t data_len);

void chupa_blood_halo_sound_classes_update(
    struct chupa_halo_sound_class_datum *data, size_t data_len,
    int32_t ticks);

int16_t chupa_blood_halo_sound_classes_get(
    const struct chupa_halo_sound_class_definition *classes,
    size_t classes_len, int16_t class_index);

float chupa_blood_halo_sound_classes_get_gain(
    const struct chupa_halo_sound_class_datum *data, size_t data_len,
    int16_t class_index);

void chupa_blood_halo_sound_classes_set_gain(
    struct chupa_halo_sound_class_datum *data, size_t data_len,
    const uint8_t *names_flat, size_t names_flat_len, size_t name_stride,
    const uint8_t *name, size_t name_len, float gain,
    int16_t interpolation_ticks);

void chupa_blood_halo_sound_classes_debug_enable(
    struct chupa_halo_sound_class_definition *classes, size_t classes_len,
    const uint8_t *names_flat, size_t names_flat_len, size_t name_stride,
    const uint8_t *name, size_t name_len, bool enable);

void chupa_blood_halo_sound_classes_debug_set_distances(
    struct chupa_halo_sound_class_definition *classes, size_t classes_len,
    const uint8_t *names_flat, size_t names_flat_len, size_t name_stride,
    const uint8_t *name, size_t name_len, float minimum_distance,
    float maximum_distance);

void chupa_blood_halo_sound_classes_debug_set_wet(
    struct chupa_halo_sound_class_definition *classes, size_t classes_len,
    const uint8_t *names_flat, size_t names_flat_len, size_t name_stride,
    const uint8_t *name, size_t name_len, float wet);

#endif
