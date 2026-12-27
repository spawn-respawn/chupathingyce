#ifndef CHUPA_HALO_SOUND_PREFERENCES_ABI_H
#define CHUPA_HALO_SOUND_PREFERENCES_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* C view of SoundPreferences in games/halo_blood/sound/sound_preferences.blood for
 * the compiled HALO_CUSTOM_EDITION configuration (eight channel types, no
 * HALO_HALO2). Layout matches games/halo/sound/sound_preferences.h. */
enum {
    CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES = 8,
};

struct chupa_halo_sound_preferences {
    int16_t platform;
    int16_t actual_channel_counts[CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES];
    int16_t virtual_channel_counts[CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES];
    int16_t unused;
};

/* Public C API implemented by games/halo/sound/sound_preferences.c. */
struct sound_preferences;
void read_sound_preferences(struct sound_preferences **preferences);
void write_sound_preferences(void);

/* Blood exports used by the C adapter and differential harness. */
void chupa_blood_halo_sound_preferences_default(
    struct chupa_halo_sound_preferences *out, size_t out_len);
void chupa_blood_halo_sound_preferences_channel_type_flags(
    int16_t *out, size_t out_len);
int16_t chupa_blood_halo_sound_preferences_channel_type_flag(
    int32_t channel_type);
int16_t chupa_blood_halo_sound_preferences_voice_capacity(
    const struct chupa_halo_sound_preferences *preferences,
    size_t preferences_len, int32_t channel_type, bool virtual_channels);

#endif
