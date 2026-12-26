/* MCC weapon-only recordings have no direction to pass to native unit control.
 * Inherit the target's current directions; preserve all events and timing. */
#ifndef HALO_MCC
#include "../../../port/linux/include/halo_port_features.h"
#endif
#if !defined(HALO_MCC) || HALO_MCC /* Halo MCC maps (halo_port_features.h, above): a console builds this to nothing */
#include "../../../source/cseries/cseries.h"
#include "mcc_cache.h"
#include "mcc_recordings.h"
#include "../../../source/cutscene/recorded_animation_definitions.h"
#include "../../../source/units/unit_control_data.h"
#include "../../../source/units/units.h"

void mcc_recording_control_begin(int32_t unit_index,
    struct recorded_animation_definition const *animation, struct unit_control_data *control)
{
    struct unit_datum *unit;
    if (!mcc_cache_tags_loaded() || !animation || !control ||
        !mcc_cache_contains(xbox_pointer(animation->event_stream.address), animation->event_stream.size) ||
        !mcc_recording_weapon_only(xbox_pointer(animation->event_stream.address), animation->event_stream.size,
            animation->version, animation->unit_control_data_version)) return;
    unit = unit_try_and_get(unit_index);
    if (!unit || !valid_real_normal3d(&unit->object.forward) ||
        !valid_real_normal3d(&unit->unit.aiming_vector) ||
        !valid_real_normal3d(&unit->unit.looking_vector)) return;
    control->facing_vector = unit->object.forward;
    control->aiming_vector = unit->unit.aiming_vector;
    control->looking_vector = unit->unit.looking_vector;
}
#endif /* HALO_MCC */
