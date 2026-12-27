/* Blood adapter for effects/effect_definitions.c. The tag-reference default
 * lives in games/halo_blood/effects/effect_definitions.blood and
 * effect_definitions_abi.h; this shim keeps the legacy global symbol
 * initialized from those ABI-defined values and the original C remains the
 * untouched reference/fallback. */
#include "cseries.h"
#include "effects/effect_definitions.h"
#include "tag_files/tag_groups.h"
#include "../../effects/effect_definitions_abi.h"

struct tag_reference_definition global_effect_reference =
{
	CHUPA_HALO_EFFECT_DEFINITIONS_REFERENCE_FLAGS,
	CHUPA_HALO_EFFECT_DEFINITIONS_REFERENCE_GROUP_TAG,
	CHUPA_HALO_EFFECT_DEFINITIONS_REFERENCE_GROUP_TAGS,
};
