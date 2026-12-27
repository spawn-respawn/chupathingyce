/* Blood adapter for sound/sound_definitions.c. The pure distance, pitch-range,
 * mouth-aperture, played-mask and next-permutation policy lives in
 * games/halo_blood/sound/sound_definitions.blood; this file keeps the tag/class/
 * random/error host calls and the original C fallback remains in #else. */
#include <stdlib.h>
#include "cseries.h"
#include "errors.h"
#include "sound_classes.h"
#include "sound_definitions.h"
#include "../../sound/sound_definitions_abi.h"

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

