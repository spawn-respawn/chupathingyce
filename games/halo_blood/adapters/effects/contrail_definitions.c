/* Blood adapter for effects/contrail_definitions.c. The tag-reference default
 * lives in games/halo_blood/effects/contrail_definitions.blood and
 * contrail_definitions_abi.h; this shim keeps the legacy global symbol
 * initialized from those ABI-defined values and the original C remains the
 * untouched reference/fallback. */
#include "cseries.h"
#include "tag_files/tag_groups.h"
#include "../../effects/contrail_definitions_abi.h"

struct tag_reference_definition global_contrail_reference =
{
	CHUPA_HALO_CONTRAIL_DEFINITIONS_REFERENCE_FLAGS,
	CHUPA_HALO_CONTRAIL_DEFINITIONS_REFERENCE_GROUP_TAG,
	CHUPA_HALO_CONTRAIL_DEFINITIONS_REFERENCE_GROUP_TAGS,
};
