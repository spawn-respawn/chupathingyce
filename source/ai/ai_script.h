/*
AI_SCRIPT.H

header included in hcex build.
*/

#ifndef __AI_SCRIPT_H
#define __AI_SCRIPT_H
#include <stdint.h>
#pragma once

/* ---------- headers */

#include "../math/real_math.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

struct platoon_datum;
struct scenario;
struct squad_datum;

struct ai_script_platoon_iterator
{
	int32_t encounter_index;
	int32_t platoon_index;
	int32_t last_platoon_index;
};

struct ai_script_squad_iterator
{
	int32_t encounter_index;
	int32_t required_platoon_index;
	int32_t squad_index;
	int32_t next_squad_index;
	int32_t last_squad_index;
};

struct ai_script_actor_reference_iterator
{
	int32_t encounter_index;
	int32_t squad_index;
	int32_t platoon_index;
	int32_t actor_encounter_index;
	int32_t actor_index;
	int32_t next_actor_index;
};

/* ---------- prototypes/AI_SCRIPT.C */

void ai_script_initialize(
	void);
void ai_script_dispose(
	void);
void ai_script_initialize_for_new_map(
	void);
void ai_script_dispose_from_old_map(
	void);
void ai_scripting_reconnect(
	void);
short ai_scripting_conversation_line(
	short conversation_index);
short ai_scripting_conversation_status(
	short conversation_index);
void ai_scripting_retreat(
	int32_t ai_reference);
void ai_scripting_erase_all(
	void);
void ai_index_to_string(
	int32_t ai_reference,
	struct scenario *scenario,
	char *buffer,
	int32_t buffer_size);
boolean ai_index_from_string(
	struct scenario *scenario,
	char const *ai_string,
	int32_t *ai_reference);
void ai_index_squad_iterator_new(
	int32_t ai_reference,
	struct ai_script_squad_iterator *iterator);
struct squad_datum *ai_index_squad_iterator_next(
	struct ai_script_squad_iterator *iterator);
void ai_index_platoon_iterator_new(
	int32_t ai_reference,
	struct ai_script_platoon_iterator *iterator);
struct platoon_datum *ai_index_platoon_iterator_next(
	struct ai_script_platoon_iterator *iterator);
int32_t object_list_from_ai_reference(
	int32_t ai_reference);
struct ai_vehicle_enterable *ai_scripting_find_vehicle_enterable(
	int32_t vehicle_index);
void ai_scripting_vehicle_enterable_distance(
	int32_t ai_reference,
	real distance);
void ai_scripting_vehicle_enterable_team(
	int32_t object_list_index,
	short team);
void ai_scripting_vehicle_enterable_actor_type(
	int32_t object_list_index,
	short actor_type);
void ai_scripting_vehicle_enterable_actors(
	int32_t vehicle_index,
	int32_t actor_list_index);
void ai_scripting_vehicle_enterable_disable(
	int32_t vehicle_index);
void ai_scripting_detach_unit(
	int32_t unit_index);
void ai_scripting_attach_unit(
	int32_t unit_index,
	int32_t ai_reference);
void ai_scripting_magically_see_unit(
	int32_t ai_reference,
	int32_t unit_index);
void ai_scripting_magically_see_players(
	int32_t ai_reference);
void ai_index_actor_iterator_new(
	int32_t ai_reference,
	struct ai_script_actor_reference_iterator *iterator);
struct actor_datum *ai_index_actor_iterator_next(
	struct ai_script_actor_reference_iterator *iterator);
void ai_scripting_go_to_vehicle(
	int32_t ai_reference,
	int32_t unit_index,
	char const *seat_substring_name);
void ai_scripting_go_to_vehicle_override(
	int32_t ai_reference,
	int32_t unit_index,
	char const *seat_substring_name);
void ai_scripting_attack(
	int32_t ai_reference);
void ai_scripting_defend(
	int32_t ai_reference);
void ai_scripting_maneuver(
	int32_t ai_reference);
void ai_scripting_maneuver_enable(
	int32_t ai_reference,
	boolean enable);
void ai_scripting_migrate_by_unit(
	int32_t object_list_index,
	int32_t target_ai_reference);
void ai_scripting_migrate_and_speak(
	int32_t source_ai_reference,
	int32_t target_ai_reference,
	char const *speech_type);
void ai_scripting_allegiance_remove(
	short team_a,
	short team_b);
void ai_scripting_berserk(
	int32_t ai_reference,
	boolean berserk);
void ai_scripting_playfight(
	int32_t ai_reference,
	boolean playfight);
void ai_scripting_braindead(
	int32_t ai_reference,
	boolean braindead);
void ai_scripting_allow_charge(
	int32_t ai_reference,
	boolean allow);
void ai_scripting_allow_dormant(
	int32_t ai_reference,
	boolean allow);
void ai_scripting_timer_start(
	int32_t ai_reference);
void ai_scripting_timer_expire(
	int32_t ai_reference);
void ai_scripting_follow_target_disable(
	int32_t ai_reference);
void ai_scripting_automatic_migration_target(
	int32_t ai_reference,
	boolean automatic);
void ai_scripting_follow_target_players(
	int32_t ai_reference);
void ai_scripting_follow_distance(
	int32_t ai_reference,
	real distance);
void ai_scripting_follow_target_unit(
	int32_t ai_reference,
	int32_t unit_index);
void ai_scripting_follow_target_ai(
	int32_t ai_reference,
	int32_t target_ai_reference);
void ai_scripting_force_active(
	int32_t ai_reference,
	boolean force);
void ai_scripting_deselect(
	void);
void ai_scripting_attach_units(
	int32_t ai_reference,
	int32_t object_list_index);
void ai_scripting_magically_see_units(
	int32_t ai_reference,
	int32_t object_list_index);
void ai_scripting_set_respawn(
	int32_t ai_reference,
	boolean respawn);
void ai_scripting_set_deaf(
	int32_t ai_reference,
	boolean deaf);
void ai_scripting_set_blind(
	int32_t ai_reference,
	boolean blind);
void ai_scripting_detach_units(
	int32_t object_list_index);
void ai_scripting_kill(
	int32_t ai_reference);
void ai_scripting_kill_silent(
	int32_t ai_reference);
short ai_scripting_swarm_count(
	int32_t ai_reference);
short ai_scripting_nonswarm_count(
	int32_t ai_reference);
short ai_scripting_living_count(
	int32_t ai_reference);
real ai_scripting_living_fraction(
	int32_t ai_reference);
real ai_scripting_strength(
	int32_t ai_reference);
boolean ai_scripting_is_attacking(
	int32_t encounter_index);
short ai_scripting_going_to_vehicle(
	int32_t ai_reference);
void ai_scripting_migrate(
	int32_t source_ai_index,
	int32_t destination_ai_index);
void ai_scripting_select(
	int32_t ai_reference);
short ai_scripting_status(
	int32_t ai_reference);
void ai_scripting_spawn_actor(
	int32_t ai_reference);
void ai_scripting_vehicle_encounter(
	int32_t unit_index,
	int32_t ai_reference);
void ai_scripting_allegiance(
	short team_index0,
	short team_index1);
boolean ai_scripting_allegiance_broken(
	short team1_index,
	short team2_index);
boolean ai_scripting_conversation(
	short conversation_index);
void ai_scripting_conversation_stop(
	short conversation_index);
void ai_scripting_conversation_advance(
	short conversation_index);
void ai_scripting_stop_looking(
	int32_t ai_index);
void ai_scripting_renew(
	int32_t ai_reference);
void ai_scripting_braindead_by_unit(
	int32_t object_list_index,
	boolean braindead);
void ai_scripting_force_active_by_unit(
	int32_t unit_index,
	boolean force);
void ai_scripting_attach_free(
	int32_t unit_index,
	int32_t actor_variant_definition_index);
void ai_scripting_try_to_fight(
	int32_t ai_reference,
	int32_t target_ai_reference);
void ai_scripting_set_return_state(
	int32_t ai_reference,
	short default_state);
void ai_scripting_magically_see_encounter(
	int32_t ai_reference,
	int32_t target_ai_reference);
void ai_scripting_link_activation(
	int32_t ai_reference,
	int32_t link_ai_reference);
void ai_scripting_free(
	int32_t ai_reference);
void ai_scripting_free_units(
	int32_t object_list_index);
void ai_scripting_exit_vehicle(
	int32_t ai_reference);
void ai_scripting_set_current_state(
	int32_t ai_reference,
	short current_state);
void ai_scripting_command_list(
	int32_t ai_reference,
	short command_list_index);
void ai_scripting_command_list_by_unit(
	int32_t unit_index,
	short command_list_index);
void ai_scripting_try_to_fight_nothing(
	int32_t ai_reference);
void ai_scripting_try_to_fight_player(
	int32_t ai_reference);
void ai_scripting_ignore(
	int32_t object_list_index,
	boolean ignore);
void ai_scripting_prefer_target(
	int32_t object_list_index,
	boolean prefer);
void ai_scripting_teleport_starting_location(
	int32_t ai_reference);
void ai_scripting_teleport_starting_location_if_unsupported(
	int32_t ai_reference);
void ai_scripting_command_list_advance(
	int32_t ai_reference);
void ai_scripting_erase(
	int32_t ai_reference);
void ai_scripting_place(
	int32_t ai_reference);
void ai_scripting_look_at_object(
	int32_t unit_index,
	int32_t object_index);
void ai_scripting_set_team(
	int32_t ai_reference,
	short team_index);
void ai_scripting_command_list_advance_by_unit(
	int32_t unit_index);
short ai_scripting_command_list_status(
	int32_t ai_reference);

/* ---------- globals */

/* ---------- public code */

#endif // __AI_SCRIPT_H
