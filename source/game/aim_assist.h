/*
AIM_ASSIST.H

header included in hcex build.
*/

#ifndef __AIM_ASSIST_H
#define __AIM_ASSIST_H
#include <stdint.h>
#pragma once

/* ---------- headers */

#include "../math/real_math.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

struct aim_assist_target;

struct aim_assist_parameters
{
	real autoaim_angle;
	real autoaim_distance;
	real magnetism_angle;
	real magnetism_distance;
	real deviation_angle;
	real unused;
};

/* ---------- prototypes/AIM_ASSIST.C */

boolean aim_assist_clear_line_of_sight(
	real_point3d const *point0,
	real_point3d const *point1,
	int32_t ignore_object_index,
	int32_t target_object_index);
boolean aim_assist_compute_target(
	struct aim_assist_parameters const *parameters,
	int32_t object_index,
	real_point3d const *position,
	real_vector3d const *direction,
	struct aim_assist_target *target);
boolean autoaim_target_within_angle(
	int32_t object_index,
	real_point3d const *position,
	real_vector3d const *direction,
	int32_t unit_index,
	double maximum_angle);
boolean autoaim_compute_target(
	int32_t object_index,
	real_point3d const *position,
	real_vector3d const *direction,
	int32_t unit_index,
	real_point3d *target_position,
	real_vector3d *target_direction,
	real *target_distance,
	real *target_angle);
boolean aim_assist(
	struct aim_assist_parameters const *parameters,
	real_point3d const *position,
	real_vector3d const *direction,
	int32_t ignore_object_index,
	short ignore_team_index,
	struct aim_assist_target *target);
int32_t player_aim_projectile(
	int32_t player_index,
	real_point3d const *position,
	real_vector3d *direction);
/* port: expose target selection for independently calculated camera rays,
without changing the original projectile adjustment or recording a shot. */
int32_t player_get_aim_assist_target(int32_t player_index, real_point3d const *position,
	real_vector3d const *direction, real_point3d *target_position, real *autoaim_level);
int32_t local_player_aim_assist(
	short local_player_index,
	real *autoaim_level,
	real *magnetism_level,
	real_euler_angles2d *target_angular_position,
	real_euler_angles2d *target_angular_velocity);

/* ---------- globals */

/* ---------- public code */

#endif // __AIM_ASSIST_H
