/*
PLAYLIST_PROFILE.H

header included in hcex build.
*/

#ifndef __PLAYLIST_PROFILE_H
#define __PLAYLIST_PROFILE_H
#pragma once

/* ---------- headers */

#include "../cseries/cseries.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

struct game_variant;

/* ---------- prototypes/PLAYLIST_PROFILE.C */

void playlist_profiles_initialize(
	void);
void playlist_profiles_dispose(
	void);
word playlist_profile_number_of_default_profiles_on_disk(
	void);
boolean playlist_profile_get(
	int32_t playlist_profile_index,
	struct game_variant *variant);
int32_t playlist_profile_new(
	short local_player_index,
	wchar_t *name);
void playlist_profile_save(
	int32_t playlist_profile_index,
	struct game_variant *variant);
/* port: a gametype's PC options (game_engine.h), and a gametype saved with
them */
struct game_variant_options;
boolean playlist_profile_get_options(
	int32_t playlist_profile_index,
	struct game_variant_options *options);
void playlist_profile_save_with_options(
	int32_t playlist_profile_index,
	struct game_variant *variant,
	struct game_variant_options const *options);
/* port: and its further options (the game modes layer's 16 bytes,
source/game/game_modes.c): the file's, else the defaults; a gametype saved
with both (NULL modes: the defaults) */
boolean playlist_profile_get_mode_options(
	int32_t playlist_profile_index,
	byte *modes);
void playlist_profile_save_with_modes(
	int32_t playlist_profile_index,
	struct game_variant *variant,
	struct game_variant_options const *options,
	byte const *modes);
void playlist_profile_delete(
	int32_t playlist_profile_index);
boolean playlist_profile_get_from_path(
	char *full_path,
	struct game_variant *variant);
boolean playlist_profile_get_display_name(
	int32_t playlist_profile_index,
	wchar_t *display_name);
/* port: a default gametype's name: the map's string list's (string_list_index:
ui\default_multiplayer_game_setting_names), else the port's own built-ins'
(Bomb, Grifball); NULL for none */
wchar_t const *playlist_profile_default_name(
	short profile_index,
	int32_t string_list_index);
void playlist_profiles_enumerate_available_to_local_player_index(
	short local_player_index,
	word *number_of_profiles,
	int32_t *playlist_profile_indices);

/* ---------- globals */

/* ---------- public code */

#endif // __PLAYLIST_PROFILE_H
