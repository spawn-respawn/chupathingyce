/*
VEHICLES.H

header included in hcex build.
*/

#ifndef __VEHICLES_H
#define __VEHICLES_H
#include <stdint.h>
#pragma once

/* ---------- headers */

#include "units.h"

/* ---------- constants */

enum vehicle_flags
{
	_vehicle_blurred_bit = 0,
	_vehicle_hovering_bit,
	_vehicle_control_crouch_bit,
	_vehicle_control_jump_bit,
	_vehicle_upending_bit,
	NUMBER_OF_VEHICLE_FLAGS,
};

/* ---------- macros */

#define vehicle_get(index) ((struct unit_datum *)object_get_and_verify_type((index), _object_mask_vehicle))
#define vehicle_try_and_get(index) ((struct unit_datum *)object_try_and_get_and_verify_type((index), _object_mask_vehicle))
#define vehicle_runtime_get(index) ((struct vehicle_runtime_datum *)object_get_and_verify_type((index), _object_mask_vehicle))

/* ---------- structures */

struct vehicle_runtime_datum;

/* ---------- prototypes/VEHICLES.C */

#ifdef HALO_FEATURE_BOTS
/* port: vehicle classes the bot driver policy can operate. */
boolean vehicle_supports_bot_driver(int32_t vehicle_index);
boolean vehicle_is_fixed_turret(int32_t vehicle_index);
#endif

void vehicle_hover(
	int32_t vehicle_index,
	boolean hover);
void vehicle_reset(
	int32_t object_index);
boolean vehicle_new(
	int32_t object_index);

void vehicles_initialize(
	void);
void vehicles_initialize_for_new_map(
	void);
void vehicles_dispose_from_old_map(
	void);
void vehicles_dispose(
	void);
boolean vehicle_moving_near_any_player(
	void);
boolean vehicle_moving_near_unit(
	int32_t unit_index);
boolean vehicle_stuck(
	int32_t vehicle_index,
	real_vector3d *direction);
void vehicle_export_function_values(
	int32_t object_index);
void vehicle_delete(
	int32_t vehicle_index);
boolean vehicle_causes_collision_damage(
	int32_t vehicle_index);
int32_t vehicle_find_pathfinding_surface_index(
	int32_t vehicle_index,
	real_point3d *position);
void vehicle_preprocess_node_orientations(
	int32_t object_index,
	struct real_orientation *node_orientations);
boolean vehicle_update(
	int32_t object_index);
void vehicle_accelerate(
	int32_t vehicle_index,
	real_vector3d const *acceleration);
void vehicle_render_debug(
	int32_t object_index);

/* ---------- globals */

/* ---------- public code */

#endif // __VEHICLES_H
