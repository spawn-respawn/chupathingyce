#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#undef assert
#define assert(expr) do { if (!(expr)) abort(); } while (0)

#ifndef HALO_64BIT
#define HALO_64BIT 1
#endif
#if !defined(HALO_CUSTOM_EDITION) || defined(HALO_HALO2) || \
    defined(HALO_XBOX_CONSOLE)
#error "sound_preferences differential targets the compiled HALO_CUSTOM_EDITION configuration"
#endif
#include "sound_preferences.h"
#include "../../../games/halo_blood/sound/sound_preferences_abi.h"

#undef memset
#undef memcpy
#undef memcmp

/* Reference C implementation compiled with renamed symbols. */
void ref_read_sound_preferences(struct sound_preferences **preferences);
void ref_write_sound_preferences(void);
extern short ref_sound_channel_type_flags[CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES];

typedef char chupa_sound_preferences_size_check[
    sizeof(struct chupa_halo_sound_preferences) ==
    sizeof(struct sound_preferences) ? 1 : -1];
typedef char chupa_sound_preferences_align_check[
    _Alignof(struct chupa_halo_sound_preferences) ==
    _Alignof(struct sound_preferences) ? 1 : -1];
typedef char chupa_sound_preferences_platform_offset_check[
    offsetof(struct chupa_halo_sound_preferences, platform) ==
    offsetof(struct sound_preferences, platform) ? 1 : -1];
typedef char chupa_sound_preferences_actual_offset_check[
    offsetof(struct chupa_halo_sound_preferences, actual_channel_counts) ==
    offsetof(struct sound_preferences, actual_channel_counts) ? 1 : -1];
typedef char chupa_sound_preferences_virtual_offset_check[
    offsetof(struct chupa_halo_sound_preferences, virtual_channel_counts) ==
    offsetof(struct sound_preferences, virtual_channel_counts) ? 1 : -1];
typedef char chupa_sound_preferences_unused_offset_check[
    offsetof(struct chupa_halo_sound_preferences, unused) ==
    offsetof(struct sound_preferences, unused) ? 1 : -1];

static void test_defaults_pointer_identity_and_write(void)
{
    struct sound_preferences *reference = NULL;
    struct sound_preferences *actual = NULL;
    struct sound_preferences *actual_again = NULL;
    struct sound_preferences expected = {
        0,
        { 10, 51, 10, 10, 10, 51, 10, 10 },
        { 9, 46, 9, 9, 9, 46, 9, 9 },
        0,
    };
    struct sound_preferences before;

    ref_read_sound_preferences(&reference);
    read_sound_preferences(&actual);
    assert(reference != NULL && actual != NULL);
    assert(reference != actual);
    assert(memcmp(reference, &expected, sizeof expected) == 0);
    assert(memcmp(actual, &expected, sizeof expected) == 0);
    assert(memcmp(reference, actual, sizeof expected) == 0);
    assert((void const *)actual != (void const *)&actual);

    ref_read_sound_preferences(&reference);
    read_sound_preferences(&actual_again);
    assert(actual_again == actual);

    before = *actual;
    ref_write_sound_preferences();
    write_sound_preferences();
    assert(memcmp(&before, actual, sizeof before) == 0);
    assert(memcmp(reference, actual, sizeof expected) == 0);
    read_sound_preferences(&actual_again);
    assert(actual_again == actual);
    assert(memcmp(&before, actual, sizeof before) == 0);
}

static void test_flags_default_abi_and_capacity(void)
{
    static short const expected_flags[CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES] =
        { 8, 9, 10, 14, 0, 1, 2, 6 };
    int16_t blood_flags[CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES];
    struct chupa_halo_sound_preferences blood_preferences;
    struct sound_preferences *reference = NULL;
    int index;

    for (index = 0; index < CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES; index++)
    {
        assert(sound_channel_type_flags[index] == expected_flags[index]);
        assert(ref_sound_channel_type_flags[index] == expected_flags[index]);
        assert(sound_channel_type_flags[index] == ref_sound_channel_type_flags[index]);
        assert(chupa_blood_halo_sound_preferences_channel_type_flag(index) ==
            expected_flags[index]);
    }
    for (index = 0; index < CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES; index++)
        blood_flags[index] = -99;
    chupa_blood_halo_sound_preferences_channel_type_flags(blood_flags,
        CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES);
    for (index = 0; index < CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES; index++)
        assert(blood_flags[index] == ref_sound_channel_type_flags[index]);

    blood_flags[0] = -99;
    blood_flags[1] = -99;
    blood_flags[2] = -99;
    chupa_blood_halo_sound_preferences_channel_type_flags(blood_flags, 1);
    assert(blood_flags[0] == 8);
    assert(blood_flags[1] == -99 && blood_flags[2] == -99);
    chupa_blood_halo_sound_preferences_channel_type_flags(blood_flags, 0);
    assert(blood_flags[0] == 8 && blood_flags[1] == -99);

    assert(chupa_blood_halo_sound_preferences_channel_type_flag(-1) == -1);
    assert(chupa_blood_halo_sound_preferences_channel_type_flag(
        CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES) == -1);

    ref_read_sound_preferences(&reference);
    chupa_blood_halo_sound_preferences_default(&blood_preferences, 1);
    assert(memcmp(&blood_preferences, reference, sizeof blood_preferences) == 0);
    for (index = 0; index < CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES; index++)
    {
        assert(chupa_blood_halo_sound_preferences_voice_capacity(&blood_preferences,
            1, index, false) == reference->actual_channel_counts[index]);
        assert(chupa_blood_halo_sound_preferences_voice_capacity(&blood_preferences,
            1, index, true) == reference->virtual_channel_counts[index]);
    }
    assert(chupa_blood_halo_sound_preferences_voice_capacity(&blood_preferences,
        1, -1, false) == 0);
    assert(chupa_blood_halo_sound_preferences_voice_capacity(&blood_preferences,
        1, CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES, true) == 0);
    assert(chupa_blood_halo_sound_preferences_voice_capacity(NULL, 0, 0, false) == 0);
}

int main(void)
{
    test_defaults_pointer_identity_and_write();
    test_flags_default_abi_and_capacity();
    puts("sound_preferences differential ok");
    return 0;
}
