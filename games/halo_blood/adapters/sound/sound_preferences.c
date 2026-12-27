/* Blood adapter for sound/sound_preferences.c. Defaults, channel flags and
 * voice capacity live in games/halo_blood/sound/sound_preferences.blood; the C
 * adapter keeps one static struct so read_sound_preferences preserves its
 * pointer-identity contract, and the original C remains in #else. */
#include "sound_preferences.h"
#include "../../sound/sound_preferences_abi.h"

static struct sound_preferences default_sound_preferences;
static int sound_preferences_loaded;

#ifdef HALO_CUSTOM_EDITION
#ifdef HALO_HALO2
short sound_channel_type_flags[12] = { 8, 9, 10, 14, 0, 1, 2, 6, 12, 13, 11, 15 };
#else
short sound_channel_type_flags[8] = { 8, 9, 10, 14, 0, 1, 2, 6 };
#endif
#else
short sound_channel_type_flags[4] = { 8, 9, 10, 14 };
#endif

static void sound_preferences_fill_default(void)
{
	struct chupa_halo_sound_preferences blood_preferences;
	int index;
	int channel_type_count;

	chupa_blood_halo_sound_preferences_default(&blood_preferences, 1);
	default_sound_preferences.platform = (short)blood_preferences.platform;
	channel_type_count = (int)(sizeof(default_sound_preferences.actual_channel_counts) /
		sizeof(default_sound_preferences.actual_channel_counts[0]));
	if (channel_type_count > (int)CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES)
		channel_type_count = (int)CHUPA_HALO_SOUND_PREFERENCES_CHANNEL_TYPES;
	for (index = 0; index < channel_type_count; index++)
	{
		default_sound_preferences.actual_channel_counts[index] =
			(short)blood_preferences.actual_channel_counts[index];
		default_sound_preferences.virtual_channel_counts[index] =
			(short)blood_preferences.virtual_channel_counts[index];
	}
	default_sound_preferences.unused = (short)blood_preferences.unused;
}

void read_sound_preferences(struct sound_preferences **preferences)
{
	if (!sound_preferences_loaded)
	{
		sound_preferences_fill_default();
		sound_preferences_loaded = 1;
	}
	*preferences = &default_sound_preferences;
}

void write_sound_preferences(void)
{
}

