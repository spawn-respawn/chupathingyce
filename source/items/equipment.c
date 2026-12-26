/*
EQUIPMENT.C

symbols in this file:
000E5F40 0060:
	_equipment_place (0000)
000E5FA0 0040:
	_equipment_handle_pickup (0000)
000E5FE0 0030:
	_equipment_definition_handle_pickup (0000)
*/

/* ---------- headers */

#include "../cseries/cseries.h"
#include "equipment.h"

#include "equipment_definitions.h"
#include "items.h"
#include "../objects/object_types.h"
#include "../objects/objects.h"
#include "../sound/game_sound.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

/* ---------- prototypes */

/* ---------- globals */

/* ---------- public code */

void equipment_place(
	int32_t equipment_index,
	struct scenario_equipment_datum *scenario_equipment)
{
	struct item_datum *equipment = equipment_get(equipment_index);

	SET_FLAG(
		equipment->object.flags,
		_object_at_rest_bit,
		TEST_FLAG(scenario_equipment->object.misc_flags, _scenario_equipment_levitate_bit));
	equipment->object.flags |= FLAG(_object_cannot_be_garbage_bit) | FLAG(_object_shadowless_bit);
	SET_FLAG(
		equipment->item.flags,
		_equipment_orient_to_ground_bit,
		!TEST_FLAG(scenario_equipment->object.misc_flags, _scenario_equipment_does_not_orient_to_ground_bit));

	if (!TEST_FLAG(scenario_equipment->object.misc_flags, _scenario_equipment_levitate_bit))
		equipment->object.position.z += 0.05f;

	return;
}

#ifndef CHUPA_SHELL
#include "weapon_definitions.h"

boolean item_read(int index, struct item_values *out)
{
	const struct item_definition *definition = item_definition_get(index);
	out->scale = definition->item.scale;
	out->hud_message_index = definition->item.hud_message_index;
	out->hud_message_value_scale = definition->item.hud_message_value_scale;
	out->weapon_flags = definition->object.type == _object_type_weapon
		? ((const struct weapon_definition *)definition)->weapon.flags : 0;
	return TRUE;
}

boolean equipment_read(int index, struct equipment_values *out)
{
	const struct equipment_definition *definition = equipment_definition_get(index);
	out->powerup_type = definition->equipment.powerup_type;
	out->grenade_type = definition->equipment.grenade_type;
	out->powerup_time = definition->equipment.powerup_time;
	out->pickup_sound = definition->equipment.pickup_sound.index;
	return TRUE;
}
#endif

boolean equipment_read_network(int32_t index, struct equipment_values *out)
{
#ifndef CHUPA_SHELL
	boolean tag_index_is_group(int32_t tag_index, int32_t group_tag);
	if (!tag_index_is_group(index, EQUIPMENT_DEFINITION_TAG)) return FALSE;
#endif
	return equipment_read(index, out);
}

void equipment_handle_pickup(int32_t equipment_index)
{
	equipment_definition_handle_pickup(equipment_get(equipment_index)->definition_index);
}

void equipment_definition_handle_pickup(int32_t equipment_definition_index)
{
	struct equipment_values values;
	if (equipment_read(equipment_definition_index, &values) && values.pickup_sound != NONE)
		unspatialized_impulse_sound_new(values.pickup_sound, 1.f);
}

/* ---------- private code */
