/*
OBJECT_TYPES.H
*/

#ifndef __OBJECT_TYPES_H
#define __OBJECT_TYPES_H
#include <stdint.h>
#pragma once

/* ---------- constants */

enum
{
	MAXIMUM_CHILDREN_PER_OBJECT_TYPE_DEFINITION = 16,
};

enum
{
	_object_type_biped = 0,
	_object_type_vehicle,
	_object_type_weapon,
	_object_type_equipment,
	_object_type_garbage,
	_object_type_projectile,
	_object_type_scenery,
	_object_type_machine,
	_object_type_control,
	_object_type_light_fixture,
	_object_type_placeholder,
	_object_type_sound_scenery,
	NUMBER_OF_OBJECT_TYPES,

	_object_mask_all =						UNSIGNED_LONG_MAX,
	_object_mask_unit =						(FLAG(_object_type_biped)|FLAG(_object_type_vehicle)),
	_object_mask_biped =					FLAG(_object_type_biped),
	_object_mask_vehicle =					FLAG(_object_type_vehicle),
	_object_mask_item =						(FLAG(_object_type_weapon)|FLAG(_object_type_equipment)|FLAG(_object_type_garbage)),
	_object_mask_weapon =					FLAG(_object_type_weapon),
	_object_mask_equipment =				FLAG(_object_type_equipment),
	_object_mask_garbage =					FLAG(_object_type_garbage),
	_object_mask_projectile =				FLAG(_object_type_projectile),
	_object_mask_scenery =					FLAG(_object_type_scenery),
	_object_mask_sound_scenery =			FLAG(_object_type_sound_scenery),
	_object_mask_device =					(FLAG(_object_type_machine)|FLAG(_object_type_control)|FLAG(_object_type_light_fixture)),
	_object_mask_machine =					FLAG(_object_type_machine),
	_object_mask_control =					FLAG(_object_type_control),
	_object_mask_light_fixture =			FLAG(_object_type_light_fixture),
	_object_mask_placeholder =				FLAG(_object_type_placeholder),

	_object_mask_sightblocking =			(FLAG(_object_type_vehicle)|FLAG(_object_type_scenery)|FLAG(_object_type_machine)),
	_object_mask_cannot_interpolate =		(FLAG(_object_type_projectile)|FLAG(_object_type_scenery)|FLAG(_object_type_machine)|FLAG(_object_type_control)|
											FLAG(_object_type_light_fixture)|FLAG(_object_type_placeholder)|FLAG(_object_type_sound_scenery)),
	_object_mask_remove_on_bsp_switch =		(FLAG(_object_type_scenery)|FLAG(_object_type_light_fixture))
};

/* ---------- structures */

struct object_type_definition
{
	char const *name;
	uint32_t group_tag;
	short game_datum_size;
	short placement_tag_block_offset;
	short palette_tag_block_offset;
	short placement_tag_block_element_size;
	void (*initialize)();
	void (*dispose)();
	void (*initialize_for_new_map)();
	void (*dispose_from_old_map)();
	void (*datum_adjust_placement)(int32_t, struct object_placement_data *);
	boolean (*datum_new)(int32_t);
	void (*datum_place)(int32_t, struct scenario_object_datum *);
	void (*datum_delete)(int32_t);
	boolean(*datum_update)(int32_t);
	void (*datum_export_function_values)(int32_t);
	void (*handle_deleted_object)(int32_t, int32_t);
	void (*handle_region_destroyed)(int32_t, short, uint32_t);
	boolean(*handle_parent_destroyed)(int32_t);
	void (*datum_preprocess_node_orientations)(int32_t, struct real_orientation *);
	void (*datum_postprocess_node_matrices)(int32_t, struct real_matrix4x3 *);
	void (*reset)(int32_t);
	void (*disconnect_from_structure_bsp)(int32_t);
	void (*notify_impulse_sound)(int32_t, int32_t, int32_t);
	void (*render_debug)(int32_t);
	struct object_type_definition *part_definitions[MAXIMUM_CHILDREN_PER_OBJECT_TYPE_DEFINITION];
	struct object_type_definition *next;
};

/* ---------- prototypes/OBJECT_TYPES.C */

struct object_type_definition *object_type_definition_get(short object_type);
short object_type_get_datum_size(short object_type);
char const *object_type_get_name(short object_type);
short object_definition_index_to_object_type(
	int32_t definition_index);

void object_types_place_all(
	struct scenario *scenario);
void object_names_postprocess(
	struct scenario *scenario,
	boolean postprocess);

void object_types_initialize(void);
void object_types_dispose(void);
void object_types_initialize_for_new_map(void);
void object_types_dispose_from_old_map(void);
void object_types_disconnect_from_structure_bsp(
	void);
void object_types_reconnect_to_structure_bsp(
	void);
void object_type_adjust_placement(int32_t object_index, struct object_placement_data *data);
boolean object_type_new(int32_t object_index);
void object_type_place(int32_t object_index, struct scenario_object_datum *scenario_object);

void object_type_handle_deleted_object(int32_t object_index, int32_t deleted_object_index);
#ifdef HALO_CONSOLE_FEWER_WALKS
/* port: the object types with a deleted-object handler in any part */
uint32_t object_types_handling_deleted_objects(void);
#endif
void object_type_handle_region_destroyed(int32_t object_index, short region_index, uint32_t damage_flags);
boolean object_type_handle_parent_destroyed(int32_t object_index);

void object_type_delete(int32_t object_index);
boolean object_type_update(int32_t object_index);
void object_type_export_function_values(int32_t object_index);

void object_type_preprocess_node_orientations(int32_t object_index, struct real_orientation *node_orientations);
void object_type_postprocess_node_matrices(int32_t object_index, struct real_matrix4x3 *node_matrices);
void object_type_reset(int32_t object_index);
void object_type_disconnect_from_structure_bsp(int32_t object_index);
void object_type_render_debug(int32_t object_index);
void object_type_notify_impulse_sound(int32_t object_index, int32_t sound_index, int32_t source_object_index);

struct tag_block *scenario_get_object_type_scenario_datums(
	struct scenario *scenario,
	short object_type,
	int32_t *size);
struct tag_block *scenario_get_object_type_scenario_palette(
	struct scenario *scenario,
	short object_type);

#endif // __OBJECT_TYPES_H
