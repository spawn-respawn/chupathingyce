/*
H2_TERRITORIES.H

Halo 2's Territories (h2_territories.c): the calls of the port's own files
past game_engine.h's (the Halo 2 rules', the menus', the network tests').
*/

#ifndef HALO_H2_TERRITORIES_H
#define HALO_H2_TERRITORIES_H

#include "game/game_engine.h"
#include "math/real_math.h"

struct h2_cache;

/* (h2_rules_map_loaded) a Halo 2 level's territories, from its scenario's
netgame flags (type 10, territory i: identifier i); none for another map */
void h2_territories_map_loaded(
	struct h2_cache *cache,
	char const *map_name);
void h2_territories_map_cleared(
	void);

/* the built-in game types: MCC's "3 Plots" (team), and the same free for all */
struct game_variant *build_game_variant_territories(
	struct game_variant *variant);
struct game_variant *build_game_variant_ffa_territories(
	struct game_variant *variant);

/* (game_engine.c's hooks) a King variant with Territories' magic; its
settings in their ranges; its engine (King's with Territories' callbacks);
whether that engine is the running game's */
boolean territories_variant(
	struct game_variant const *variant);
void territories_variant_clamp(
	struct game_variant *variant);
struct game_engine *territories_engine_get(
	void);
boolean territories_active(
	void);
/* (game_engine_render_nav_points) a territory's nav point colour (0xRRGGBB)
for the player (FALSE: the nav point's own) */
boolean territories_goal_color(
	int32_t player_index,
	int32_t goal_index,
	uint32_t *rgb);
/* (game_engine_port_player_goals) where a bot goes: the territories its side
does not hold; how many */
int32_t territories_bot_goals(
	int32_t player_index,
	real_point3d *positions,
	int32_t maximum);
/* the distributed netcode: the game type's state, in King's place */
int32_t territories_network_state_size(
	void);
int32_t territories_write_network_state(
	byte *buffer,
	int32_t size);
boolean territories_read_network_state(
	byte const *buffer,
	int32_t size,
	boolean first);

/* (h2_hud.c) the territories in play for the HUD's bars: each one's
holder, the contender of a neutral one, its bar's fraction; the player's
own capture progress (his charge): the count, 0 if not a Territories game */
int32_t h2_territories_hud(
	int32_t player_index,
	int32_t *holders,
	int32_t *contenders,
	real *fractions,
	int32_t maximum,
	real *charge);

/* (h2_rules.c, a player's spawn) the middles of the territories the
player's side holds; how many */
int32_t h2_territories_held(
	int32_t player_index,
	real_point3d *centers,
	int32_t maximum);

#endif
