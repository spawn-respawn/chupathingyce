#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include "../../../games/halo/multiplayer/game_engine_blood_abi.h"

int main(void)
{
    assert(chupa_blood_game_engine_has_teams(true, true));
    assert(!chupa_blood_game_engine_has_teams(false, true));
    assert(chupa_blood_game_engine_allow_pause(1, 1));
    assert(!chupa_blood_game_engine_allow_pause(2, 1));
    assert(chupa_blood_game_engine_allow_dynamic_lighting(false, 1u, 1u));
    assert(!chupa_blood_game_engine_allow_dynamic_lighting(true, 1u, 1u));
    assert(chupa_blood_game_engine_allow_integrated_lights(true, 2u, 1u));
    assert(!chupa_blood_game_engine_allow_integrated_lights(true, 2u, 2u));
    assert(chupa_blood_game_engine_display_team_indicators(true, 2u, 2u, true));
    assert(!chupa_blood_game_engine_display_team_indicators(true, 0u, 2u, true));
    assert(chupa_blood_game_engine_can_score(false, 2, 1));
    assert(!chupa_blood_game_engine_can_score(true, 2, 1));
    assert(chupa_blood_game_engine_infinite_grenades_internal(0u, 1u, 2u, 2u));
    assert(!chupa_blood_game_engine_infinite_grenades_internal(1u, 1u, 2u, 2u));
    assert(chupa_blood_game_engine_infinite_grenades(true, true, 0u, 1u, 2u, 2u));
    assert(!chupa_blood_game_engine_infinite_grenades(true, false, 0u, 1u, 2u, 2u));
    assert(chupa_blood_game_engine_showing_postgame(true, 3, 3));
    assert(chupa_blood_game_engine_force_single_screen(true, 1, 1, 2));
    assert(!chupa_blood_game_engine_force_single_screen(false, 1, 1, 2));
    assert(chupa_blood_game_engine_time_limit_ticks_left(0, 600, 30) == -1);
    assert(chupa_blood_game_engine_time_limit_ticks_left(1, 600, 30) == 1200);
    assert(chupa_blood_game_engine_time_limit_ticks_left(1, 2000, 30) == 0);
    assert(chupa_blood_game_engine_starting_grenade_count(0, 3, 4) == 3);
    assert(chupa_blood_game_engine_starting_grenade_count(1, 3, 4) == 0);
    assert(chupa_blood_game_engine_starting_grenade_count(5, 1, 2) == 2);
    assert(chupa_blood_game_engine_starting_grenade_count(6, 3, 4) == 3);
    struct chupa_game_engine_weapon_result remap =
        chupa_blood_game_engine_remap_weapon(0, false, false, false, 0);
    assert(!remap.keep_original && remap.list_index == 0);
    remap = chupa_blood_game_engine_remap_weapon(1, false, false, false, 0);
    assert(!remap.keep_original && remap.list_index == 7);
    remap = chupa_blood_game_engine_remap_weapon(1, false, true, false, 0);
    assert(remap.keep_original);
    remap = chupa_blood_game_engine_remap_weapon(1, false, true, false, 1);
    assert(!remap.keep_original && remap.list_index == 5);
    remap = chupa_blood_game_engine_remap_weapon(4, false, false, false, 2);
    assert(!remap.keep_original && remap.list_index == 6);
    remap = chupa_blood_game_engine_remap_weapon(5, false, false, false, 2);
    assert(!remap.keep_original && remap.list_index == 0);
    remap = chupa_blood_game_engine_remap_weapon(0, false, false, false, 11);
    assert(!remap.keep_original && remap.list_index == 6);
    remap = chupa_blood_game_engine_remap_weapon(0, false, false, true, 11);
    assert(!remap.keep_original && remap.list_index == 0);
    return 0;
}
