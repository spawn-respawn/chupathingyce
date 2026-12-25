/*
GAME_ENGINE_KING.H
*/

#ifndef __GAME_ENGINE_KING_H
#define __GAME_ENGINE_KING_H
#include <stdint.h>
#pragma once

/* ---------- headers */

#include "game/game_engine.h"

/* ---------- constants */

enum king_message
{
	king_message_enemy_on_the_hill = 0x1E,
	king_message_ally_on_the_hill,
	king_message_you_are_on_the_hill,
};

enum king_hill_state
{
	king_hill_uncontrolled = 0,
	king_hill_controlled,
	king_hill_controlled_red,
	king_hill_controlled_blue,
	king_hill_contested,
};

/* ---------- structures */

struct model_vertex_uncompressed;
struct render_animation;
struct render_lighting;

struct king_globals
{
	/* port: score and score_tick are indexed by team (free for all gives
	every player a team), on_the_hill by absolute player index, so all three
	follow the session player limit (halo_port_limits.h) */
	int32_t score[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
	int32_t score_tick[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
	boolean on_the_hill[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
	int32_t hill_point_count;
	real_point3d hill_points[12];
	real_point2d convex_hull[12];
	real_point3d hill_center;
	int32_t hill_state;
	int32_t hill_controlled_count;
	int32_t hill_previous_controller;
	real hill_top;
	real hill_bottom;
	int32_t hill_id;
	int32_t hill_timer;
};

/* January's layout; the port's per-player arrays are larger */

/* ---------- prototypes/GAME_ENGINE_KING.C */

void render_dynamic_quad_initialize(
	void);

void render_dynamic_quad(
	struct model_vertex_uncompressed *vertices,
	int32_t shader_index,
	struct render_lighting const *lighting,
	struct render_animation const *animation,
	real u_scale,
	real v_scale);

#ifdef HALO_GAME_BROWSER
/* port: Headhunter's (port/linux/game/headhunter.c) */
boolean game_engine_king_player_on_hill(
	int32_t player_index);
int32_t game_engine_king_add_score(
	int32_t player_index,
	int32_t score);
#endif

/* ---------- globals */

extern struct game_engine king_engine;

#endif // __GAME_ENGINE_KING_H
