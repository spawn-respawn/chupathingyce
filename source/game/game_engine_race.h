/*
GAME_ENGINE_RACE.H
*/

#ifndef __GAME_ENGINE_RACE_H
#define __GAME_ENGINE_RACE_H
#pragma once

/* ---------- headers */

#include "game/game_engine.h"

/* ---------- structures */

struct race_globals;

/* ---------- prototypes/GAME_ENGINE_RACE.C */

void race_flags_make_unique(
	void);
#if defined(HALO_SERVER) || defined(HALO_LUA)
/* port: Race's state (game_engine_race.c) */
void game_engine_race_get_state(
	int32_t const **first_flags,
	int32_t const **lap_flags,
	int32_t const **team_laps,
	uint32_t *lap_completed_value,
	int32_t *rally_flag);
#endif

/* ---------- globals */

extern struct game_engine race_engine;

#endif // __GAME_ENGINE_RACE_H
