#ifndef CHUPA_HALO_SOUND_SCENERY_ABI_H
#define CHUPA_HALO_SOUND_SCENERY_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* C ABI for the sound scenery lifecycle policy. The datum is the
 * object_datum prefix from games/halo/gameplay/objects/objects.h. */
struct chupa_halo_sound_scenery_datum {
    int32_t definition_index;
    uint32_t flags;
};

bool chupa_blood_halo_sound_scenery_new(
    struct chupa_halo_sound_scenery_datum *datum, size_t datum_len);

void chupa_blood_halo_sound_scenery_delete(void);

#endif
