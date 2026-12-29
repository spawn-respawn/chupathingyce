#ifndef CHUPA_GAME_ENGINE_BLOOD_ABI_H
#define CHUPA_GAME_ENGINE_BLOOD_ABI_H

#include <stdbool.h>
#include <stdint.h>

bool chupa_blood_game_engine_has_teams(bool engine, bool teams);
bool chupa_blood_game_engine_allow_pause(int32_t postgame_state, int32_t active_state);
bool chupa_blood_game_engine_allow_dynamic_lighting(bool engine, uint32_t flags, uint32_t mask);
bool chupa_blood_game_engine_allow_integrated_lights(bool engine, uint32_t flags, uint32_t mask);
bool chupa_blood_game_engine_display_team_indicators(bool engine, uint32_t flags,
                                                     uint32_t friendly_mask, bool teams);
bool chupa_blood_game_engine_can_score(bool engine, int32_t postgame_state, int32_t active_state);
bool chupa_blood_game_engine_infinite_grenades_internal(uint32_t engine_flags, uint32_t five_mask,
                                                        uint32_t variant_flags, uint32_t infinite_mask);
bool chupa_blood_game_engine_infinite_grenades(bool running, bool player_present,
                                               uint32_t engine_flags, uint32_t five_mask,
                                               uint32_t variant_flags, uint32_t infinite_mask);
bool chupa_blood_game_engine_showing_postgame(bool engine, int32_t postgame_state,
                                              int32_t rasterize_state);
bool chupa_blood_game_engine_force_single_screen(bool engine, int32_t postgame_state,
                                                 int32_t minimum, int32_t maximum);
int32_t chupa_blood_game_engine_time_limit_ticks_left(int32_t time_limit, int64_t game_time,
                                                      int64_t ticks_per_second);
int32_t chupa_blood_game_engine_starting_grenade_count(uint8_t starting_grenades, int32_t count,
                                                       int32_t maximum_count);

struct chupa_game_engine_weapon_result {
    bool keep_original;
    int32_t list_index;
};
struct chupa_game_engine_weapon_result chupa_blood_game_engine_remap_weapon(
    int32_t weapon_list_index, bool shadowrun_active, bool ce_or_mcc,
    bool custom_loadout, int32_t weapon_set);

#endif
