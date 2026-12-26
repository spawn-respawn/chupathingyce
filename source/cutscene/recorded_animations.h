/*
RECORDED_ANIMATIONS.H

header included in hcex build.
*/

#ifndef __RECORDED_ANIMATIONS_H
#define __RECORDED_ANIMATIONS_H
#include <stdint.h>
#pragma once

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

/* ---------- prototypes/RECORDED_ANIMATIONS.C */

void recorded_animations_initialize(
	void);
void recorded_animations_dispose(
	void);
void recorded_animations_dispose_from_old_map(
	void);
void recorded_animations_initialize_for_new_map(
	void);
void recorded_animations_update(
	void);
void recorded_animations_clear_debug_storage(
	void);

boolean recorded_animation_controlling_unit(
	int32_t unit_index);
void recorded_animation_kill(
	int32_t unit_index);
int32_t recorded_animation_get_time_left(
	int32_t unit_index);

boolean recorded_animation_play(
	int32_t unit_index,
	short animation_index);
boolean recorded_animation_play_and_delete(
	int32_t unit_index,
	short animation_index);
boolean recorded_animation_play_and_hover(
	int32_t unit_index,
	short animation_index);
void render_debug_recording(
	void);

/* ---------- globals */

/* ---------- public code */

#ifdef HALO_64BIT
void render_debug_recording(
	void);

#endif
#endif // __RECORDED_ANIMATIONS_H
