/*
GAME_SOUND.H

header included in hcex build.
*/

#ifndef __GAME_SOUND_H
#define __GAME_SOUND_H
#include <stdint.h>
#pragma once

/* ---------- headers */

#include "../objects/objects.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

struct sound_source;

struct sound_location
{
	real_point3d position;
	real_vector3d forward;
	real_vector3d translational_velocity;
	struct location game_location;
};

/* ---------- prototypes/GAME_SOUND.C */

void game_sound_initialize(
	void);
void game_sound_dispose(
	void);
void game_sound_initialize_for_new_map(
	void);
void game_sound_dispose_from_old_map(
	void);
void game_sound_clear(
	void);
void game_sound_restore(
	void);
void game_sound_update(
	real dt);
int32_t game_looping_sound_new(
	int32_t object_index,
	int32_t definition_index,
	char const *marker_name,
	short function_index);
void game_looping_sound_delete(
	int32_t looping_sound_index);
int32_t object_impulse_sound_new(
	int32_t object_index,
	int32_t definition_index,
	short node_index,
	real_point3d const *position,
	real_vector3d const *forward,
	real scale);
int32_t unattached_impulse_sound_new(
	int32_t definition_index,
	struct sound_location const *location,
	real scale);
int32_t unspatialized_impulse_sound_new(
	int32_t definition_index,
	real scale);
int32_t unattached_looping_sound_start(
	int32_t definition_index,
	int32_t source_object_index,
	real scale);
void unattached_looping_sound_stop(
	int32_t looping_sound_index);
void scripted_sound_new(
	int32_t definition_index,
	int32_t source_object_index,
	real scale);
void scripted_sound_stop(
	int32_t sound_index);
int32_t scripted_sound_time(
	int32_t sound_index);
void scripted_foley_predict(
	int32_t definition_index);
void scripted_looping_sound_start(
	int32_t sound_index,
	int32_t source_object_index,
	real gain);
void scripted_looping_sound_stop(
	int32_t sound_index);
void scripted_looping_sound_set_scale(
	int32_t sound_index,
	real scale);
void scripted_looping_sound_set_alternate(
	int32_t sound_index,
	boolean alternate);
void compute_sound_obstruction(
	short local_player_index,
	struct sound_source *source,
	real distance);
void game_sound_set_mouth_aperture(
	int32_t object_index,
	real mouth_aperture);
boolean track_object_impulse_sound(
	int32_t object_index,
	void const *attachment_data,
	struct sound_source *source);

/* ---------- globals */

/* ---------- public code */

#endif // __GAME_SOUND_H
