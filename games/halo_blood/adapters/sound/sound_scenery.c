/* Blood adapter for sound/sound_scenery.c. The shadowless-flag decision lives
 * in games/halo_blood/sound/sound_scenery.blood; the object lookup and datum
 * mutation stay here and the original C implementation remains in #else. */
#include "cseries.h"
#include "object_types.h"
#include "objects.h"
#include "sound/sound_scenery.h"
#include "../../sound/sound_scenery_abi.h"

boolean sound_scenery_new(
	int32_t object_index)
{
	struct object_datum *object;
	struct chupa_halo_sound_scenery_datum datum;

	object = sound_scenery_get(object_index);
	datum.definition_index = object->definition_index;
	datum.flags = object->object.flags;
	if (!chupa_blood_halo_sound_scenery_new(&datum, 1))
		return FALSE;
	object->object.flags = datum.flags;

	return TRUE;
}

void sound_scenery_delete(
	int32_t object_index)
{
	(void)object_index;
	chupa_blood_halo_sound_scenery_delete();
	return;
}

