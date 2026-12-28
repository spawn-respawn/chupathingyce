/* Blood adapter for sound/sound_classes.c. Class defaults, gain/wet
 * interpolation, new-map reset and name-scan policy live in
 * games/halo_blood/sound/classes/sound_classes.blood; this file owns sound_class_data and
 * the class-name table and keeps the original C fallback in #else. */
#include "cseries.h"
#include "errors.h"
#include "sound_classes.h"
#include "game_state.h"
#include "../../sound/sound_classes_abi.h"

enum
{
	NUMBER_OF_SOUND_CLASSES = CHUPA_HALO_SOUND_CLASSES_NUMBER_OF_CLASSES
};

struct sound_class_datum
{
	real desired_gain;
	real gain;
	short ticks;
};

typedef char verify_sound_class_definition_size[
	sizeof(struct sound_class_definition) == 0x2C ? 1 : -1];
typedef char verify_chupa_sound_class_definition_size[
	sizeof(struct chupa_halo_sound_class_definition) ==
		sizeof(struct sound_class_definition) ? 1 : -1];
typedef char verify_chupa_sound_class_datum_size[
	sizeof(struct chupa_halo_sound_class_datum) ==
		sizeof(struct sound_class_datum) ? 1 : -1];

struct sound_class_datum *sound_class_data;

static struct sound_class_definition sound_classes[NUMBER_OF_SOUND_CLASSES];
static boolean sound_classes_defaults_ready = FALSE;
static boolean sound_class_error_reported = FALSE;

char const *sound_class_names[NUMBER_OF_SOUND_CLASSES] =
{
	"projectile_impact", "projectile_detonation", "", "",
	"weapon_fire", "weapon_ready", "weapon_reload", "weapon_empty",
	"weapon_charge", "weapon_overheat", "weapon_idle", "", "",
	"object_impacts", "particle_impacts", "slow_particle_impacts", "", "",
	"unit_footsteps", "unit_dialog", "", "", "vehicle_collision",
	"vehicle_engine", "", "", "device_door", "device_force_field",
	"device_machinery", "device_nature", "device_computers", "", "music",
	"ambient_nature", "ambient_machinery", "ambient_computers", "", "", "",
	"first_person_damage", "", "", "", "", "scripted_dialog_player",
	"scripted_effect", "scripted_dialog_other",
	"scripted_dialog_force_unspatialized", "", "", "game_event",
};

static void sound_classes_ensure_defaults(void)
{
	if (!sound_classes_defaults_ready)
	{
		(void)chupa_blood_halo_sound_classes_initialize(
			(struct chupa_halo_sound_class_definition *)sound_classes,
			NUMBER_OF_SOUND_CLASSES);
		sound_classes_defaults_ready = TRUE;
	}
}

/* port: a class the engine has (a sound's class is the map's value, asked
on every play). One out of range is the nearest class, said once a run. */
static short sound_class_index_valid(
	short class_index)
{
	short clamped_index = chupa_blood_halo_sound_classes_clamp_index(class_index);

	if (clamped_index != class_index)
	{
		if (!sound_class_error_reported)
		{
			error(
				_error_silent,
				"sound class %d is not one of the %d sound classes",
				class_index,
				NUMBER_OF_SOUND_CLASSES);
			sound_class_error_reported = TRUE;
		}
	}

	return clamped_index;
}

static int32_t sound_classes_string_length(
	char const *text)
{
	int32_t length = 0;

	if (text == NULL)
		return 0;
	while (text[length] != 0)
		length++;

	return length;
}

static void sound_classes_flatten_names(
	char *flat)
{
	int32_t class_index;
	int32_t offset;
	int32_t row_offset;
	char const *name;

	for (class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		row_offset = class_index * CHUPA_HALO_SOUND_CLASSES_NAME_STRIDE;
		for (offset = 0; offset < CHUPA_HALO_SOUND_CLASSES_NAME_STRIDE; offset++)
			flat[row_offset + offset] = 0;
		name = sound_class_names[class_index];
		if (name != NULL)
		{
			for (offset = 0;
				offset < CHUPA_HALO_SOUND_CLASSES_NAME_STRIDE - 1 && name[offset] != 0;
				offset++)
				flat[row_offset + offset] = name[offset];
		}
	}
}

struct sound_class_definition *sound_class_get(
	short class_index)
{
	struct sound_class_definition *definition;
	short clamped_index;
	short blood_index;

	sound_classes_ensure_defaults();
	clamped_index = sound_class_index_valid(class_index);
	blood_index = chupa_blood_halo_sound_classes_get(
		(const struct chupa_halo_sound_class_definition *)sound_classes,
		NUMBER_OF_SOUND_CLASSES,
		clamped_index);
	if (blood_index < 0)
		blood_index = clamped_index;
	definition = &sound_classes[blood_index];
	match_assert(
		"c:\\halo\\source\\sound\\sound_classes.h",
		131,
		blood_index>=0 && blood_index<NUMBER_OF_SOUND_CLASSES);
	match_assert(
		"c:\\halo\\source\\sound\\sound_classes.h",
		132,
		sound_class_names[blood_index][0]);
	match_assert(
		"c:\\halo\\source\\sound\\sound_classes.h",
		133,
		definition->maximum_number_per_definition<=MAXIMUM_SOUND_INSTANCES_PER_DEFINITION);
	match_assert(
		"c:\\halo\\source\\sound\\sound_classes.h",
		134,
		definition->maximum_number_per_object<=MAXIMUM_SOUND_INSTANCES_PER_OBJECT_PER_DEFINITION);

	return &sound_classes[blood_index];
}

void sound_classes_initialize(
	void)
{
	sound_classes_ensure_defaults();
	sound_class_data = game_state_malloc(
		"sound classes",
		NULL,
		0x264);

	return;
}

void sound_classes_dispose_from_old_map(
	void)
{
	chupa_blood_halo_sound_classes_dispose_from_old_map();

	return;
}

void sound_classes_dispose(
	void)
{
	chupa_blood_halo_sound_classes_dispose();
	sound_class_data = NULL;

	return;
}

real sound_class_get_gain(
	short index)
{
	short clamped_index;

	clamped_index = sound_class_index_valid(index);
	match_assert(
		"c:\\halo\\SOURCE\\sound\\sound_classes.c",
		288,
		clamped_index>=0 && clamped_index<NUMBER_OF_SOUND_CLASSES);
	match_assert(
		"c:\\halo\\SOURCE\\sound\\sound_classes.c",
		289,
		sound_class_data);
	if (sound_class_data == NULL)
		return 0.0f;

	return chupa_blood_halo_sound_classes_get_gain(
		(const struct chupa_halo_sound_class_datum *)sound_class_data,
		NUMBER_OF_SOUND_CLASSES,
		clamped_index);
}

void debug_sound_classes_enable(
	char const *name,
	boolean enable)
{
	char names_flat[NUMBER_OF_SOUND_CLASSES * CHUPA_HALO_SOUND_CLASSES_NAME_STRIDE];
	int32_t name_length;

	sound_classes_ensure_defaults();
	sound_classes_flatten_names(names_flat);
	name_length = sound_classes_string_length(name);
	chupa_blood_halo_sound_classes_debug_enable(
		(struct chupa_halo_sound_class_definition *)sound_classes,
		NUMBER_OF_SOUND_CLASSES,
		(const uint8_t *)names_flat,
		sizeof(names_flat),
		CHUPA_HALO_SOUND_CLASSES_NAME_STRIDE,
		(const uint8_t *)name,
		(size_t)name_length,
		enable != 0);

	return;
}

void debug_sound_classes_set_distances(
	char const *name,
	real minimum_distance,
	real maximum_distance)
{
	char names_flat[NUMBER_OF_SOUND_CLASSES * CHUPA_HALO_SOUND_CLASSES_NAME_STRIDE];
	int32_t name_length;

	sound_classes_ensure_defaults();
	sound_classes_flatten_names(names_flat);
	name_length = sound_classes_string_length(name);
	chupa_blood_halo_sound_classes_debug_set_distances(
		(struct chupa_halo_sound_class_definition *)sound_classes,
		NUMBER_OF_SOUND_CLASSES,
		(const uint8_t *)names_flat,
		sizeof(names_flat),
		CHUPA_HALO_SOUND_CLASSES_NAME_STRIDE,
		(const uint8_t *)name,
		(size_t)name_length,
		minimum_distance,
		maximum_distance);

	return;
}

void sound_classes_initialize_for_new_map(
	void)
{
	match_assert(
		"c:\\halo\\SOURCE\\sound\\sound_classes.c",
		289,
		sound_class_data);
	chupa_blood_halo_sound_classes_initialize_for_new_map(
		(struct chupa_halo_sound_class_datum *)sound_class_data,
		sound_class_data != NULL ? NUMBER_OF_SOUND_CLASSES : 0);

	return;
}

void sound_classes_update(
	int32_t ticks)
{
	if (ticks > 0)
	{
		match_assert(
			"c:\\halo\\SOURCE\\sound\\sound_classes.c",
			289,
			sound_class_data);
	}
	chupa_blood_halo_sound_classes_update(
		(struct chupa_halo_sound_class_datum *)sound_class_data,
		sound_class_data != NULL ? NUMBER_OF_SOUND_CLASSES : 0,
		ticks);

	return;
}

void debug_sound_classes_set_wet(
	char const *name,
	real wet)
{
	char names_flat[NUMBER_OF_SOUND_CLASSES * CHUPA_HALO_SOUND_CLASSES_NAME_STRIDE];
	int32_t name_length;

	sound_classes_ensure_defaults();
	sound_classes_flatten_names(names_flat);
	name_length = sound_classes_string_length(name);
	chupa_blood_halo_sound_classes_debug_set_wet(
		(struct chupa_halo_sound_class_definition *)sound_classes,
		NUMBER_OF_SOUND_CLASSES,
		(const uint8_t *)names_flat,
		sizeof(names_flat),
		CHUPA_HALO_SOUND_CLASSES_NAME_STRIDE,
		(const uint8_t *)name,
		(size_t)name_length,
		wet);

	return;
}

void sound_class_set_gain(
	char const *name,
	real gain,
	short interpolation_ticks)
{
	char names_flat[NUMBER_OF_SOUND_CLASSES * CHUPA_HALO_SOUND_CLASSES_NAME_STRIDE];
	int32_t name_length;

	match_assert(
		"c:\\halo\\SOURCE\\sound\\sound_classes.c",
		289,
		sound_class_data);
	if (sound_class_data == NULL)
		return;
	sound_classes_flatten_names(names_flat);
	name_length = sound_classes_string_length(name);
	chupa_blood_halo_sound_classes_set_gain(
		(struct chupa_halo_sound_class_datum *)sound_class_data,
		NUMBER_OF_SOUND_CLASSES,
		(const uint8_t *)names_flat,
		sizeof(names_flat),
		CHUPA_HALO_SOUND_CLASSES_NAME_STRIDE,
		(const uint8_t *)name,
		(size_t)name_length,
		gain,
		interpolation_ticks);

	return;
}

