#ifndef HALO_MCC
#include "../../../port/linux/include/halo_port_features.h"
#endif
#if !defined(HALO_MCC) || HALO_MCC /* Halo MCC maps (halo_port_features.h, above): a console builds this to nothing */
#include "../../../source/cseries/cseries.h"
#include "mcc_object_names.h"
#include "mcc_cache.h"
#include "../../../source/scenario/scenario.h"
#include "../../../source/scenario/scenario_definitions.h"
#include "../../../source/objects/objects.h"
#include <string.h>

/* Signed script and placement indices reserve -1 for no name. A count of
 * 32767 also lets the native short-index loops terminate without wrapping. */
typedef char mcc_name_handle_size[sizeof(int32_t) == 4 ? 1 : -1];
static int32_t mcc_names[MCC_OBJECT_NAMES_MAXIMUM];

int32_t mcc_object_names_count(void)
{
    int32_t count;
    if (!mcc_cache_tags_loaded()) return 0;
    count = global_scenario_get()->object_names.count;
    return count > MAXIMUM_OBJECT_NAMES_PER_SCENARIO && count <= MCC_OBJECT_NAMES_MAXIMUM ? count : 0;
}

int mcc_object_names_active(void) { return mcc_object_names_count() != 0; }

void mcc_object_names_clear(void)
{
    memset(mcc_names, 0xFF, sizeof(mcc_names));
}

int32_t mcc_object_names_get(short name)
{
    return name >= 0 && name < mcc_object_names_count() ? mcc_names[name] : NONE;
}

void mcc_object_names_set(short name, int32_t object)
{
    if (name >= 0 && name < mcc_object_names_count()) mcc_names[name] = object;
}

void mcc_object_names_claim(short name, int32_t object)
{
    if (object == NONE || name < 0 || name >= mcc_object_names_count()) return;
    if (mcc_names[name] != NONE) return;
    mcc_names[name] = object;
    object_get(object)->object.name_index = name;
}

void mcc_object_names_delete(int32_t object)
{
    int32_t i, count = mcc_object_names_count();
    /* Script reassignment can give an object several names. Clear all of them. */
    for (i = 0; i < count; ++i) if (mcc_names[i] == object) mcc_names[i] = NONE;
    object_get(object)->object.name_index = NONE;
}

uint32_t mcc_object_names_snapshot(void *out)
{
    uint32_t bytes = (uint32_t)mcc_object_names_count() * 4;
    if (out && bytes) memcpy(out, mcc_names, bytes);
    return bytes;
}

int mcc_object_names_validate(void const *in, uint32_t bytes)
{
    return bytes == mcc_object_names_snapshot(NULL) && (!bytes || in != NULL);
}

int mcc_object_names_restore(void const *in, uint32_t bytes)
{
    if (!mcc_object_names_validate(in, bytes)) return 0;
    if (bytes) memcpy(mcc_names, in, bytes);
    return 1;
}
#endif /* HALO_MCC */
