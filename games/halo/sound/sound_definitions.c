#ifdef CHUPA_BLOOD_HALO_SOUND_DEFINITIONS
/* Blood adapter for sound/sound_definitions.c. The pure distance, pitch-range,
 * mouth-aperture, played-mask and next-permutation policy lives in
 * games/halo/blood/sound_definitions.blood; this file keeps the tag/class/
 * random/error host calls and the original C fallback remains in #else. */
#include <stdlib.h>
#include "cseries.h"
#include "errors.h"
#include "sound_classes.h"
#include "sound_definitions.h"
#include "blood/sound_definitions_abi.h"

uint32_t const sound_sample_rate_samples_per_second[2] =
{
	22050,
	44100
};

real const oo_unsigned_char_max = 1.f / 255.f;

real sound_definition_get_maximum_distance(
	int32_t sound_index)
{
	struct sound_definition *definition = sound_definition_get(sound_index);
	real class_maximum_distance = 0.f;

	if (definition->maximum_distance == 0.f)
		class_maximum_distance = sound_class_get(definition->sound_class)->maximum_distance;

	return chupa_blood_halo_sound_definitions_maximum_distance(
		definition->maximum_distance, class_maximum_distance);
}

real sound_definition_get_minimum_distance(
	int32_t sound_index)
{
	struct sound_definition *definition = sound_definition_get(sound_index);
	real class_minimum_distance = 0.f;

	if (definition->minimum_distance == 0.f)
		class_minimum_distance = sound_class_get(definition->sound_class)->minimum_distance;

	return chupa_blood_halo_sound_definitions_minimum_distance(
		definition->minimum_distance, class_minimum_distance);
}

byte *sound_permutation_get_mouth_aperture(
	struct sound_permutation *permutation,
	short tick_index)
{
	match_assert(
		"c:\\halo\\SOURCE\\sound\\sound_definitions.c",
		800,
		chupa_blood_halo_sound_definitions_permutation_mouth_aperture_valid(
			(int32_t)tick_index, permutation->mouth_data.size));

	return (byte *)xbox_pointer(permutation->mouth_data.address) + tick_index;
}

short sound_definition_find_pitch_range_by_pitch(
	struct sound_definition *definition,
	real pitch,
	short old_range_index)
{
	struct chupa_halo_sound_pitch_range_policy stack_ranges[MAXIMUM_PITCH_RANGES_PER_SOUND];
	struct chupa_halo_sound_pitch_range_policy *ranges = stack_ranges;
	int32_t range_limit = definition->pitch_ranges.count > 0 ?
		definition->pitch_ranges.count : 0;
	int32_t filled_count = 0;
	boolean heap_ranges = FALSE;
	short result;

	if (range_limit > MAXIMUM_PITCH_RANGES_PER_SOUND)
	{
		ranges = (struct chupa_halo_sound_pitch_range_policy *)malloc(
			sizeof(*ranges) * (size_t)range_limit);
		if (ranges == NULL)
			return NONE;
		heap_ranges = TRUE;
	}

	while (filled_count < definition->pitch_ranges.count && filled_count < range_limit)
	{
		struct sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(
			&definition->pitch_ranges,
			filled_count,
			struct sound_pitch_range);

		ranges[filled_count].bend_lower = range->bend_bounds.lower;
		ranges[filled_count].bend_upper = range->bend_bounds.upper;
		ranges[filled_count].permutation_count = range->permutations.count;
		ranges[filled_count].actual_permutation_count = range->actual_permutation_count;
		ranges[filled_count].previous_permutation_index = range->previous_permutation_index;
		ranges[filled_count].forced_permutation_index = range->forced_permutation_index;
		ranges[filled_count].pad0 = 0;
		ranges[filled_count].played_permutation_mask = range->played_permutation_mask;
		filled_count++;
	}

	result = chupa_blood_halo_sound_definitions_find_pitch_range_by_pitch(
		ranges, (size_t)filled_count, pitch, old_range_index);

	if (heap_ranges)
		free(ranges);

	return result;
}

void try_to_reset_permutations(
	struct sound_pitch_range *range)
{
	range->played_permutation_mask =
		chupa_blood_halo_sound_definitions_permutation_resulting_mask(
			range->actual_permutation_count,
			range->previous_permutation_index,
			range->played_permutation_mask);

	return;
}

real sound_permutation_get_real_mouth_aperture(
	struct sound_permutation *permutation,
	int32_t tick_index)
{
	byte empty_mouth = 0;
	byte const *mouth_data = &empty_mouth;
	size_t mouth_data_size = 0;
	real aperture;

	if (permutation->mouth_data.size > 0)
	{
		mouth_data = (byte const *)xbox_pointer(permutation->mouth_data.address);
		mouth_data_size = (size_t)permutation->mouth_data.size;
	}
	aperture = chupa_blood_halo_sound_definitions_permutation_real_mouth_aperture(
		mouth_data, mouth_data_size, tick_index);
	if (permutation->mouth_data.size > 0)
		return aperture;

	{
		enum
		{
			MAXIMUM_SILENT_MOUTHS = 32,
		};
		static struct sound_permutation *silent_mouths[MAXIMUM_SILENT_MOUTHS];
		static int32_t silent_mouth_count = 0;
		int32_t index;

		for (index = 0; index < silent_mouth_count; index++)
		{
			if (silent_mouths[index] == permutation)
				return 0.f;
		}
		if (silent_mouth_count >= MAXIMUM_SILENT_MOUTHS)
			return 0.f;
		silent_mouths[silent_mouth_count++] = permutation;
	}
	error(
		_error_silent,
		"but how can you speak if you have no mouth data? (permutation %s)",
		permutation->name);

	return 0.f;
}

short sound_definition_next_permutation(
	struct sound_definition *definition,
	short pitch_range_index,
	short permutation_index)
{
	struct sound_pitch_range *range;
	struct chupa_halo_sound_pitch_range_policy range_policy;
	struct chupa_halo_sound_permutation_policy stack_permutations[MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE];
	struct chupa_halo_sound_permutation_policy *permutations = stack_permutations;
	struct chupa_halo_sound_next_permutation_result result;
	uint32_t seed;
	short original_actual_count;
	short original_forced_index;
	int32_t permutation_count;
	int32_t permutation_limit;
	int32_t filled_count;
	boolean heap_permutations = FALSE;

	if (!VALID_INDEX(pitch_range_index, definition->pitch_ranges.count))
		return NONE;

	range = TAG_BLOCK_GET_ELEMENT(
		&definition->pitch_ranges,
		pitch_range_index,
		struct sound_pitch_range);

	match_assert(
		"c:\\halo\\SOURCE\\sound\\sound_definitions.c",
		892,
		range->permutations.count);

	original_actual_count = range->actual_permutation_count;
	original_forced_index = range->forced_permutation_index;
	range_policy.bend_lower = range->bend_bounds.lower;
	range_policy.bend_upper = range->bend_bounds.upper;
	range_policy.permutation_count = range->permutations.count;
	range_policy.actual_permutation_count = range->actual_permutation_count;
	range_policy.previous_permutation_index = range->previous_permutation_index;
	range_policy.forced_permutation_index = range->forced_permutation_index;
	range_policy.pad0 = 0;
	range_policy.played_permutation_mask = range->played_permutation_mask;

	permutation_count = range->permutations.count;
	permutation_limit = permutation_count > 0 ? permutation_count : 0;
	if (permutation_limit > MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE)
	{
		permutations = (struct chupa_halo_sound_permutation_policy *)malloc(
			sizeof(*permutations) * (size_t)permutation_limit);
		if (permutations != NULL)
			heap_permutations = TRUE;
		else
			permutation_limit = 0;
	}
	filled_count = 0;
	while (filled_count < permutation_limit)
	{
		struct sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(
			&range->permutations,
			filled_count,
			struct sound_permutation);

		permutations[filled_count].skip_fraction = permutation->skip_fraction;
		permutations[filled_count].next_permutation_index = permutation->next_permutation_index;
		permutations[filled_count].pad0 = 0;
		filled_count++;
	}

	seed = *get_global_local_random_seed_address();
	chupa_blood_halo_sound_definitions_next_permutation(
		definition->flags,
		pitch_range_index,
		definition->pitch_ranges.count,
		&range_policy, 1,
		permutations, (size_t)filled_count,
		permutation_index,
		seed,
		&result, 1);

	if (result.error_actual_count)
	{
		error(
			_error_silent,
			"pitch range %s picks from %d of its %d permutations",
			range->name,
			original_actual_count,
			range->permutations.count);
	}
	if (result.error_forced_index)
	{
		error(
			_error_silent,
			"pitch range %s forces permutation %d of %d",
			range->name,
			original_forced_index,
			range->permutations.count);
	}
	if (result.error_linked_next)
	{
		struct sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(
			&range->permutations,
			permutation_index,
			struct sound_permutation);

		error(
			_error_silent,
			"permutation %s is followed by permutation %d of %d",
			permutation->name,
			permutation->next_permutation_index,
			range->permutations.count);
		permutation->next_permutation_index = NONE;
	}

	range->actual_permutation_count = result.actual_permutation_count;
	range->forced_permutation_index = result.forced_permutation_index;
	range->previous_permutation_index = result.previous_permutation_index;
	range->played_permutation_mask = result.played_permutation_mask;
	*get_global_local_random_seed_address() = result.seed;

	if (heap_permutations)
		free(permutations);

	return result.permutation_index;
}

#else
/*
SOUND_DEFINITIONS.C

symbols in this file:
001B8800 0040:
	_sound_definition_get_maximum_distance (0000)
001B8840 0040:
	_sound_definition_get_minimum_distance (0000)
001B8880 0050:
	_sound_permutation_get_mouth_aperture (0000)
001B88D0 0100:
	_sound_definition_find_pitch_range_by_pitch (0000)
001B89D0 0040:
	_try_to_reset_permutations (0000)
001B8A10 0060:
	_sound_permutation_get_real_mouth_aperture (0000)
001B8A70 0160:
	_sound_definition_next_permutation (0000)
002AB1D0 000c:
	_sound_sample_rate_samples_per_second (0000)
	_oo_unsigned_char_max (0008)
002AB1DC 0039:
	??_C@_0DJ@MJNMCFCL@tick_index?$DO?$DN0?5?$CG?$CG?5tick_index?$DMperm@ (0000)
002AB218 0029:
	??_C@_0CJ@KBJMLIGI@c?3?2halo?2SOURCE?2sound?2sound_defin@ (0000)
002AB248 0042:
	??_C@_0EC@IMDGFJGB@but?5how?5can?5you?5speak?5if?5you?5hav@ (0000)
002AB28C 001a:
	??_C@_0BK@DPJOOPFK@range?9?$DOpermutations?4count?$AA@ (0000)
*/

/* ---------- headers */

#include "cseries.h"
#include "errors.h"
#include "sound_classes.h"
#include "sound_definitions.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

/* ---------- prototypes */

/* ---------- globals */

uint32_t const sound_sample_rate_samples_per_second[2] =
{
	22050,
	44100
};

real const oo_unsigned_char_max = 1.f / 255.f;

/* ---------- public code */

real sound_definition_get_maximum_distance(
	int32_t sound_index)
{
	struct sound_definition *definition = sound_definition_get(sound_index);
	real maximum_distance = definition->maximum_distance;

	if (maximum_distance == 0.f)
		maximum_distance = sound_class_get(definition->sound_class)->maximum_distance;

	return maximum_distance;
}

real sound_definition_get_minimum_distance(
	int32_t sound_index)
{
	struct sound_definition *definition = sound_definition_get(sound_index);
	real minimum_distance = definition->minimum_distance;

	if (minimum_distance == 0.f)
		minimum_distance = sound_class_get(definition->sound_class)->minimum_distance;

	return minimum_distance;
}

byte *sound_permutation_get_mouth_aperture(
	struct sound_permutation *permutation,
	short tick_index)
{
	match_assert(
		"c:\\halo\\SOURCE\\sound\\sound_definitions.c",
		800,
		tick_index>=0 && tick_index<permutation->mouth_data.size);

	return (byte *)xbox_pointer(permutation->mouth_data.address) + tick_index;
}

short sound_definition_find_pitch_range_by_pitch(
	struct sound_definition *definition,
	real pitch,
	short old_range_index)
{
	short result = NONE;

	if (old_range_index != NONE && old_range_index < definition->pitch_ranges.count)
	{
		struct sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(
			&definition->pitch_ranges,
			old_range_index,
			struct sound_pitch_range);

		if (range->bend_bounds.lower <= pitch &&
			pitch <= range->bend_bounds.upper &&
			range->permutations.count)
		{
			result = old_range_index;
		}
	}

	if (result == NONE)
	{
		real closest_pitch_ratio = FLT_MAX;
		short range_index;

		for (range_index = 0; range_index < definition->pitch_ranges.count; range_index++)
		{
			struct sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(
				&definition->pitch_ranges,
				range_index,
				struct sound_pitch_range);

			if (range->permutations.count)
			{
				/* port: the first range with permutations if no pitch ratio
				picks one (a NaN pitch, or zero pitch or bounds, from the map's
				values); NONE would index the ranges at -1 */
				if (result == NONE)
					result = range_index;

				if (range->bend_bounds.lower <= pitch && pitch <= range->bend_bounds.upper)
				{
					result = range_index;
					break;
				}
				else
				{
					real pitch_ratio = range->bend_bounds.upper < pitch ?
						pitch / range->bend_bounds.upper :
						range->bend_bounds.lower / pitch;

					if (pitch_ratio < closest_pitch_ratio)
					{
						result = range_index;
						closest_pitch_ratio = pitch_ratio;
					}
				}
			}
		}
	}

	return result;
}

void try_to_reset_permutations(
	struct sound_pitch_range *range)
{
	short permutation_count = range->actual_permutation_count;
	/* port: the mask of no more permutations than it has bits, and the
	previous one's bit only if there was one (NONE shifted by 255) */
	uint32_t all_permutations_mask = permutation_count >= 32 ? 0xFFFFFFFFUL :
		permutation_count > 0 ? (FLAG(permutation_count) - 1) : 0;

	if ((~range->played_permutation_mask & all_permutations_mask) == 0)
	{
		range->played_permutation_mask = 0;
		if (permutation_count > 1 && range->previous_permutation_index >= 0 &&
			range->previous_permutation_index < 32)
		{
			range->played_permutation_mask = FLAG(range->previous_permutation_index);
		}
	}

	return;
}

real sound_permutation_get_real_mouth_aperture(
	struct sound_permutation *permutation,
	int32_t tick_index)
{
	/* port: and a size above none (the map's: a negative one pinned the
	tick to before the data) */
	if (permutation->mouth_data.size > 0)
	{
		int32_t aperture = *sound_permutation_get_mouth_aperture(
			permutation,
			PIN((short)tick_index, 0, permutation->mouth_data.size - 1));

		return aperture * oo_unsigned_char_max;
	}

	/* port: each permutation once (asked every frame of every sound of a
	speech class, a few such sounds logged hundreds of lines a second, a
	line written and flushed each, and slowed the game) */
	{
		enum
		{
			MAXIMUM_SILENT_MOUTHS = 32,
		};
		static struct sound_permutation *silent_mouths[MAXIMUM_SILENT_MOUTHS];
		static int32_t silent_mouth_count = 0;
		int32_t index;

		for (index = 0; index < silent_mouth_count; index++)
		{
			if (silent_mouths[index] == permutation)
				return 0.f;
		}
		if (silent_mouth_count >= MAXIMUM_SILENT_MOUTHS)
			return 0.f;
		silent_mouths[silent_mouth_count++] = permutation;
	}
	error(
		_error_silent,
		"but how can you speak if you have no mouth data? (permutation %s)",
		permutation->name);

	return 0.f;
}

short sound_definition_next_permutation(
	struct sound_definition *definition,
	short pitch_range_index,
	short permutation_index)
{
	struct sound_pitch_range *range;
	short selected_permutation_index;
	short attempt_count = 0;

	/* port: no range (NONE, from a sound none of whose ranges has
	permutations), no permutation */
	if (!VALID_INDEX(pitch_range_index, definition->pitch_ranges.count))
		return NONE;

	range = TAG_BLOCK_GET_ELEMENT(
		&definition->pitch_ranges,
		pitch_range_index,
		struct sound_pitch_range);

	match_assert(
		"c:\\halo\\SOURCE\\sound\\sound_definitions.c",
		892,
		range->permutations.count);

	/* port: every index this returns is one of the range's permutations
	(the counts and indices are the map's, and the sound cache writes
	through the permutation). A bad one is fixed in the tag, so it is said
	once. */
	if (range->permutations.count <= 0)
		return NONE;
	if (range->actual_permutation_count < 1 ||
		range->actual_permutation_count > range->permutations.count)
	{
		error(
			_error_silent,
			"pitch range %s picks from %d of its %d permutations",
			range->name,
			range->actual_permutation_count,
			range->permutations.count);
		range->actual_permutation_count = (short)PIN(
			range->actual_permutation_count,
			1,
			range->permutations.count);
	}
	if (range->forced_permutation_index != NONE &&
		!VALID_INDEX(range->forced_permutation_index, range->permutations.count))
	{
		error(
			_error_silent,
			"pitch range %s forces permutation %d of %d",
			range->name,
			range->forced_permutation_index,
			range->permutations.count);
		range->forced_permutation_index = NONE;
	}

	if (range->forced_permutation_index != NONE)
	{
		selected_permutation_index = range->forced_permutation_index;
		range->forced_permutation_index = NONE;
		range->previous_permutation_index = selected_permutation_index;
		return selected_permutation_index;
	}

	/* port: and the permutation is one of this range's */
	if (TEST_FLAG(definition->flags, 1) &&
		VALID_INDEX(permutation_index, range->permutations.count))
	{
		struct sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(
			&range->permutations,
			permutation_index,
			struct sound_permutation);

		/* port: NONE ends the chain; any other index past the range ends it too */
		if (permutation->next_permutation_index != NONE &&
			!VALID_INDEX(permutation->next_permutation_index, range->permutations.count))
		{
			error(
				_error_silent,
				"permutation %s is followed by permutation %d of %d",
				permutation->name,
				permutation->next_permutation_index,
				range->permutations.count);
			permutation->next_permutation_index = NONE;
		}

		return permutation->next_permutation_index;
	}

	selected_permutation_index = seed_random_range(
		get_global_local_random_seed_address(),
		0,
		range->actual_permutation_count);

	for (;;)
	{
		try_to_reset_permutations(range);

		/* port: the mask has 32 bits; a Custom Edition sound may have more
		permutations, and those past the 32nd are not tracked (they may repeat) */
		if (selected_permutation_index >= 32 ||
			!TEST_FLAG(range->played_permutation_mask, selected_permutation_index))
		{
			struct sound_permutation *permutation;

			if (selected_permutation_index < 32)
				SET_FLAG(range->played_permutation_mask, selected_permutation_index, TRUE);
			if (attempt_count++ == 16)
				break;

			{
				real random = real_seed_random(get_global_local_random_seed_address());

				permutation = TAG_BLOCK_GET_ELEMENT(
				&range->permutations,
				selected_permutation_index,
				struct sound_permutation);
				if (random >= permutation->skip_fraction)
					break;
			}
		}

		selected_permutation_index++;
		if (selected_permutation_index == range->actual_permutation_count)
			selected_permutation_index = 0;
	}

	range->previous_permutation_index = selected_permutation_index;
	return selected_permutation_index;
}

/* ---------- private code */

#endif /* CHUPA_BLOOD_HALO_SOUND_DEFINITIONS */
