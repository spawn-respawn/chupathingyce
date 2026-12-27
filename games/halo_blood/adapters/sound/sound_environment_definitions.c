/* Blood adapter for sound/sound_environment_definitions.c. The default
 * environment values live in
 * games/halo_blood/sound/sound_environment_definitions.blood and
 * sound_environment_definitions_abi.h; this shim keeps the legacy const global
 * initialized from those ABI-defined values and the original C remains the
 * untouched reference/fallback. */
#include "sound_environment_definitions.h"
#include "../../sound/sound_environment_definitions_abi.h"

struct sound_environment_definition const default_sound_environment =
	CHUPA_HALO_SOUND_ENVIRONMENT_DEFINITIONS_DEFAULT_INITIALIZER;
