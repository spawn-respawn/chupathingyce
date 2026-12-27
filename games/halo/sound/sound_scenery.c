#ifdef CHUPA_BLOOD_HALO_SOUND_SCENERY
/* Blood adapter for sound/sound_scenery.c. The shadowless-flag decision lives
 * in games/halo/blood/sound_scenery.blood; the object lookup and datum
 * mutation stay here and the original C implementation remains in #else. */
#include "cseries.h"
#include "object_types.h"
#include "objects.h"
#include "sound/sound_scenery.h"
#include "blood/sound_scenery_abi.h"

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

#else
/*
SOUND_SCENERY.C

symbols in this file:
001BF330 0030:
	_sound_scenery_new (0000)
001BF360 0010:
	_sound_scenery_delete (0000)
*/

/* ---------- headers */

#include "cseries.h"
#include "object_types.h"
#include "objects.h"
#include "sound/sound_scenery.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

/* ---------- prototypes */

/* ---------- globals */

/* ---------- public code */

boolean sound_scenery_new(
	int32_t object_index)
{
	struct object_datum *object;

	object = sound_scenery_get(object_index);
	object->object.flags |= FLAG(_object_shadowless_bit);

	return TRUE;
}

void sound_scenery_delete(
	int32_t object_index)
{
	return;
}

/* ---------- private code */
#endif
