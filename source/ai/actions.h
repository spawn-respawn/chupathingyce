/*
ACTIONS.H

header included in hcex build.
*/

#ifndef __ACTIONS_H
#define __ACTIONS_H
#include <stdint.h>
#pragma once

/* ---------- headers */

#include "../math/real_math.h"

/* ---------- constants */

enum
{
	_obey_metadata_targeting_bit = 0,
	_obey_metadata_commands_finished_bit,
	_obey_metadata_action_changed_bit,
	_obey_metadata_told_to_advance_bit,
	_obey_metadata_waiting_for_advance_notification_bit,
	NUMBER_OF_OBEY_METADATA_FLAGS,
};

enum
{
	_obey_simple_directmovement_bit = 0,
	_obey_simple_directmovement_update_continuously_bit,
	_obey_simple_jump_bit,
	_obey_simple_jump_jumped_bit,
	_obey_simple_jump_targeted_bit,
};

enum
{
	_pursuit_location_target = 0,
	_pursuit_location_position,
	_pursuit_location_undirected,
};

enum
{
	_charge_goal_close_range = 0,
	_charge_goal_stalking,
	_charge_goal_melee,
	_charge_goal_melee_leaping,
	_charge_goal_vehicle_strafing,
	_charge_goal_vehicle_ramming,
	NUMBER_OF_CHARGE_GOALS,
};

enum action_class
{
	_action_class_noncombat = 0,
	_action_class_passive,
	_action_class_transitory,
	_action_class_pursuit,
	_action_class_active,
	NUMBER_OF_ACTION_CLASSES,
};

#define ACTOR_MAXIMUM_AVOIDANCE_RAYS 9

/* ---------- macros */

/* ---------- structures */

struct action_specification
{
	int32_t action;
	const char *name;
	real_argb_color const *const *color;
	uint32_t data_size;
	short action_class;
	void (*begin)(
		int32_t actor_index);
	boolean (*perform)(
		int32_t actor_index);
	void (*update)(
		int32_t actor_index);
	void (*control)(
		int32_t actor_index);
	void (*end)(
		int32_t actor_index);
	void (*modify_color)(
		int32_t actor_index,
		real_argb_color *color);
	void (*replace_prop)(
		int32_t actor_index,
		int32_t invalid_prop_index,
		int32_t replacement_prop_index);
	void (*flush_position_indices)(
		int32_t actor_index);
	void (*flush_structure_indices)(
		int32_t actor_index);
};

struct sleep_state_data
{
	word pad;
};

struct move_position_definition
{
	real_point3d position;
	real facing;
	real weight;
	real time_lower_bound;
	real time_upper_bound;
	short animation_reference_index;
	char sequence_id;
	byte pad2;
	int32_t unused[2];
	short cluster_index;
	word pad;
	int32_t unused2[8];
	int32_t surface_index;
};

struct alert_state_data
{
	short move_position_order;
	short wait_ticks;
	boolean move_position_increasing;
	short target_move_position_index;
	short pending_move_position_index;
	boolean must_play_animation;
	struct move_position_definition target_position_definition;
};

struct fight_state_data
{
	short firing_position_timer;
	word pad;
};

struct guard_state_data
{
	short wait_ticks;
	short look_ticks;
	boolean path_begun;
	boolean post_combat;
	boolean post_combat_vocalized;
	boolean post_combat_shooting;
	boolean cower;
	boolean cower_panicked;
	boolean cower_from_retreat;
	short cower_ticks;
	boolean find_new_guard_position;
	boolean shout_about_dead_friend;
	int32_t shout_dead_friend_prop_index;
	boolean has_guard_direction;
	boolean aim_in_guard_direction;
	real_vector3d guard_direction;
	short guard_location_type;

	union
	{
		short guard_firing_position_index;
		struct
		{
			real_point3d position;
			int32_t surface_index;
			real radius;
		} guard_point;
	};

	int32_t guard_look_prop_index;
	boolean guard_look_until_reached_point; HALO2(short h2_cower_forced_ticks; short h2_cower_voice_ticks; boolean h2_cower;)
};

struct flee_state_data
{
	short forced_flee_ticks;
	short flee_stationary_ticks;
	boolean flee_from_last_visible_location;
	boolean allow_occluded_points;
	boolean find_new_flee_position;
	short flee_firing_position_index;
	boolean flee_firing_position_found_randomly;
	short panic_type;
	boolean unable_to_flee;
	boolean done_fleeing;
	boolean communicated_flee;
	int32_t last_communication_time;
	int32_t flee_timer;
	int32_t flee_prop_index;
	boolean has_approach_point;
	real_point3d approach_point; HALO2(boolean h2_retreat; short h2_retreat_forced_ticks; short h2_retreat_timeout_ticks;)
};

struct pursuit_location
{
	short type;
	short firing_position_index;
	short cluster_index;
	int32_t surface_index;
	real_point3d position;
};

struct uncover_state_data
{
	boolean sneaking;
	boolean uncover_done;
	boolean uncover_exit_failure;
	boolean able_to_search;
	boolean no_target_sight_available;
	struct pursuit_location pursuit_location;
	boolean pursuit_location_inspected;
	int32_t current_position_hold_timer;
	int32_t uncover_desired_time;
	int32_t uncover_remaining_time;
	int32_t uncover_exit_persistent_timer;
};

struct search_state_data
{
	boolean search_done;
	boolean search_failed;
	boolean at_destination;
	boolean sneaking;
	boolean tenacious;
	boolean charging;
	struct pursuit_location pursuit_location;
	int32_t search_desired_time;
	int32_t search_remaining_time;
	int32_t search_failure_timer;
};

struct wait_state_data
{
	boolean wait_done;
	boolean waiting_as_coordinator;
	boolean was_actively_searching;
	boolean desire_move;
	boolean move_failed;
	int32_t entry_time;
	short look_timer;
	short exit_timer;
	short query_timer;
	int32_t coordinator_prop_index;
};

struct vehicle_state_data
{
	int32_t vehicle_index;
	short seat_index;
	boolean impromptu;
	boolean ignore_hint;
	boolean started_entry;
	boolean vehicle_entry_done;
	boolean vehicle_entry_failed;
	short pathfinding_failures;
	short stuck_detection_counter;
	int32_t stuck_detection_time;
	real_point3d stuck_detection_point;
	real attempt_distance;
	real continue_distance;
	boolean currently_within_range;
	boolean currently_correct_facing;
	short fake_entry_potential_timer;
	boolean lock_facing;
	real_point3d destination_point;
	real_vector3d destination_facing;
	int32_t destination_surface_index;
};

struct charge_state_data
{
	int32_t charge_start_time;
	short goal;
	boolean launched_melee_attack;
	boolean finished_melee_attack;
	boolean aborted_melee_attack;
	boolean alignment_incorrect;
	boolean leap_possible_if_at_range;
	boolean launched_leap;
	boolean leap_pending;
	short leap_failure_timer;
	int32_t leap_start_time;
	real_vector2d leap_alignment_vector;
	real leap_horizontal_velocity;
	real leap_vertical_velocity;
	boolean stalking_currently_exposed;
	boolean stalking_catch_target;
	short stalking_discovery_timer;
	boolean advancing;
	boolean unable_to_advance;
	real acceptable_target_range;
	boolean melee_suicide;
	short melee_ticks_until_dangerous;
	real melee_danger_range;
};

struct obey_individual_directmovement_control
{
	short facing;
	real_vector3d vector;
	real_point3d start_position;
};

struct obey_individual_jump_control
{
	short delay_ticks;
	real target_horizontal_vel;
	real target_vertical_vel;
};

struct obey_individual_simple_control
{
	byte current_command_index;
	byte loop_counter;
	short pause_timer;
	byte metadata_flags;
	byte simple_control_flags;
	
	union 
	{
		struct obey_individual_directmovement_control directmovement;
		struct obey_individual_jump_control jump;
	};
};

struct obey_individual_complex_control
{
	boolean override_crouch;
	short override_movement_type;
	boolean destination_valid;
	boolean destination_keep_moving;
	real_point3d destination_point;
	int32_t destination_surface_index;
	boolean destination_facing;
	real_point3d destination_facing_point;
	boolean destination_radius_valid;
	real destination_radius;
	boolean play_action;
	short action_animation_impulse;
	short action_communication_type;
	boolean shoot_at_target;
	real_point3d shoot_target;
	real shoot_burst_length;
	boolean grenade_throw_depress_trigger;
	boolean grenade_throw_started;
	short grenade_throw_trajectory_type;
	real_point3d grenade_target;
};


struct obey_state_data
{
	short command_list_index;
	boolean initiative;
	boolean allow_looking;
	boolean allow_communication;
	boolean finished;
	struct obey_individual_simple_control simple_control;
	struct obey_individual_complex_control complex_control;
};

struct converse_state_data
{
	int32_t conversation_index;
	boolean failed;
	boolean in_range;
	real run_to_distance;
	int32_t run_to_unit_index;
	int32_t run_to_prop_index;
};

struct avoid_state_data
{
	int32_t pad;
};

struct action_state_data
{
	union
	{
		struct sleep_state_data sleep;
		struct alert_state_data alert;
		struct fight_state_data fight;
		struct guard_state_data guard;
		struct flee_state_data flee;
		struct uncover_state_data uncover;
		struct search_state_data search;
		struct wait_state_data wait;
		struct vehicle_state_data vehicle;
		struct charge_state_data charge;
		struct obey_state_data obey;
		struct converse_state_data converse;
		struct avoid_state_data avoid;
	};
};

/* ---------- prototypes/ACTIONS.C */

boolean actor_action_perform(
	int32_t actor_index);
void actor_action_update(
	int32_t actor_index);
void actor_action_control(
	int32_t actor_index);
void actor_action_replace_prop(
	int32_t actor_index,
	int32_t invalid_prop_index,
	int32_t replacement_prop_index);
void actor_action_flush_position_indices(
	int32_t actor_index);
void actor_action_flush_structure_indices(
	int32_t actor_index);
void actor_action_change(
	int32_t actor_index,
	int32_t action,
	struct action_state_data *action_data);
char const *actor_action_name(
	short action);
short actor_action_class(
	int32_t actor_index);
short actor_action_get_default_state(
	short initial_state);
boolean actor_action_set_default_state(
	int32_t actor_index,
	short override_state);

boolean actor_action_handle_initial_action(
	int32_t actor_index);
void action_charge_begin(
	int32_t actor_index);
void action_charge_update(
	int32_t actor_index);
void action_charge_control(
	int32_t actor_index);
boolean action_charge_is_leaping(
	int32_t actor_index);
boolean action_charge_perform(
	int32_t actor_index);
boolean action_charge_setup(
	int32_t actor_index,
	short goal,
	struct charge_state_data *state_data);
boolean actor_action_handle_pending_command_list(
	int32_t actor_index);
boolean actor_action_handle_surprise(
	int32_t actor_index,
	short surprise_level);
boolean actor_action_deny_transition(
	int32_t actor_index);
boolean actor_action_handle_panic_from_surprise(
	int32_t actor_index);
boolean actor_action_handle_panic_from_damage(
	int32_t actor_index);
boolean actor_action_handle_panic_from_attached_projectiles(
	int32_t actor_index);
boolean actor_action_handle_panic_from_attached_melee_attackers(
	int32_t actor_index);
boolean actor_action_handle_panic_from_burning_to_death(
	int32_t actor_index);
boolean actor_action_handle_panic_transition(
	int32_t actor_index,
	short minimum_panic_type,
	boolean communicate_failure,
	short force_panic_type);
boolean actor_action_handle_berserking_from_attacking_mode(
	int32_t actor_index);
boolean actor_action_handle_berserking_from_damage(
	int32_t actor_index);
boolean actor_action_handle_berserking_from_proximity(
	int32_t actor_index);
boolean actor_action_handle_berserking_from_attached_projectiles(
	int32_t actor_index);
boolean actor_action_handle_berserk_transition(
	int32_t actor_index,
	short berserk_count);
boolean actor_action_handle_combat_transition(
	int32_t actor_index);
boolean actor_action_handle_active_cover_seeking(
	int32_t actor_index,
	boolean allow_defensive_cover,
	boolean allow_active_cover);
boolean actors_searching_same_position(
	int32_t actor_index,
	int32_t other_actor_index);
boolean actor_action_handle_danger_avoidance(
	int32_t actor_index);
boolean actor_action_handle_vehicle_entry(
	int32_t actor_index);
boolean actor_action_handle_vehicle_exit(
	int32_t actor_index);
boolean actor_action_handle_grenade_throwing(
	int32_t actor_index);
boolean actor_action_handle_combat_status(
	int32_t actor_index,
	boolean initiative,
	boolean finished);
boolean actor_action_handle_combat_failure(
	int32_t actor_index);
boolean actor_action_handle_evasion(
	int32_t actor_index);
boolean actor_action_can_stop_guarding(
	int32_t actor_index,
	short guard_investigate_threshold,
	short cower_investigate_threshold);
boolean actor_action_handle_done_fleeing(
	int32_t actor_index);
boolean actor_action_consider_grenade(
	int32_t actor_index);
boolean actor_action_handle_exit_pursuit(
	int32_t actor_index);
boolean actor_action_can_stop_conversing(
	int32_t actor_index);
boolean actor_action_try_to_enter_vehicle(
	int32_t actor_index,
	int32_t vehicle_index,
	char const *seat_substring_name,
	short seat_desire_type,
	short precomputed_seat_count,
	short *precomputed_seat_indices);

struct pursuit_location *actor_get_pursuit_location(
	int32_t actor_index);
int32_t actor_pursuit_find_nearby_actors(
	int32_t actor_index,
	boolean pursuit_is_coordinator);

real_argb_color *actor_action_debug_color(
	int32_t actor_index);

/* ---------- prototypes/ACTION_ALERT.C */

boolean action_alert_setup(
	int32_t actor_index,
	int32_t move_position_order,
	short initial_move_position_index,
	struct alert_state_data *state_data);
void action_alert_begin(
	int32_t actor_index);
boolean action_alert_perform(
	int32_t actor_index);
void action_alert_update(
	int32_t actor_index);
void action_alert_control(
	int32_t actor_index);
void action_alert_flush_position_indices(
	int32_t actor_index);
void action_alert_flush_structure_indices(
	int32_t actor_index);

/* ---------- prototypes/ACTION_CHARGE.C */

/* ---------- prototypes/ACTION_OBEY.C */

boolean action_obey_command_list_setup(
	int32_t actor_index,
	short command_list_index,
	struct obey_state_data *state_data);
void action_obey_flush_command_indices(
	int32_t actor_index);
void action_obey_flush_structure_indices(
	int32_t actor_index);
void action_obey_advance_command_list(
	int32_t actor_index);
void action_obey_begin(
	int32_t actor_index);
boolean action_obey_perform(
	int32_t actor_index);
void action_obey_update(
	int32_t actor_index);
void action_obey_control(
	int32_t actor_index);
void action_obey_end(
	int32_t actor_index);
void action_obey_describe_command(
	struct scenario *scenario,
	struct ai_command_definition *command,
	char *string,
	int32_t string_size);

/* ---------- prototypes/ACTION_FIGHT.C */

boolean action_fight_setup(
	int32_t actor_index,
	struct fight_state_data *state_data);
void action_fight_begin(
	int32_t actor_index);
void action_fight_end(
	int32_t actor_index);
void action_fight_update(
	int32_t actor_index);
void action_fight_control(
	int32_t actor_index);
boolean action_fight_perform(
	int32_t actor_index);

/* ---------- prototypes/ACTION_FLEE.C */

boolean action_flee_setup(
	int32_t actor_index,
	short panic_type,
	int32_t panic_prop_index,
	boolean force_state_entry,
	boolean flee_from_last_visible_location,
	boolean allow_occluded_points,
	struct flee_state_data *state_data);
void action_flee_begin(
	int32_t actor_index);
boolean action_flee_perform(
	int32_t actor_index);
void action_flee_update(
	int32_t actor_index);
void action_flee_control(
	int32_t actor_index);
void action_flee_end(
	int32_t actor_index);
void action_flee_flush_position_indices(
	int32_t actor_index);
void action_flee_modify_color(
	int32_t actor_index,
	real_argb_color *color);
void action_flee_replace_prop(
	int32_t actor_index,
	int32_t invalid_prop_index,
	int32_t replacement_prop_index);
boolean action_flee_blind_panic(
	short panic_type);
#if defined(HALO_MAP_LIST) && !defined(HALO_XBOX_CONSOLE)
/* port: Stubbs's scripted flee (action_flee.c), Stubbs mode only */
boolean action_flee_setup_stubbs_scripted(
	int32_t actor_index,
	boolean cower,
	boolean chance_given,
	real chance,
	struct flee_state_data *state_data,
	real *chance_used);
/* (the flee begun: its chance kept with it) */
void action_flee_stubbs_scripted_begun(
	int32_t actor_index,
	real chance);
#endif

/* ---------- prototypes/ACTION_CONVERSE.C */

boolean action_converse_setup(
	int32_t actor_index,
	int32_t conversation_index,
	struct converse_state_data *state_data);
void action_converse_begin(
	int32_t actor_index);
boolean action_converse_perform(
	int32_t actor_index);
void action_converse_update(
	int32_t actor_index);
void action_converse_control(
	int32_t actor_index);
void action_converse_replace_prop(
	int32_t actor_index,
	int32_t old_prop_index,
	int32_t new_prop_index);
void actor_conversation_control(
	int32_t actor_index);
void action_converse_end(
	int32_t actor_index);

/* ---------- prototypes/ACTION_VEHICLE.C */

void action_vehicle_begin(
	int32_t actor_index);
void action_vehicle_update(
	int32_t actor_index);
void action_vehicle_control(
	int32_t actor_index);
boolean action_vehicle_setup_specific(
	int32_t actor_index,
	int32_t vehicle_index,
	short seat_index,
	struct vehicle_state_data *state_data);
boolean action_vehicle_perform(
	int32_t actor_index);
boolean action_vehicle_setup_impromptu(
	int32_t actor_index,
	int32_t vehicle_index,
	real attempt_distance,
	real continue_distance,
	struct vehicle_state_data *state_data);

/* ---------- prototypes/ACTION_GUARD.C */

boolean action_guard_setup_current_position(
	int32_t actor_index,
	struct guard_state_data *state_data);
boolean action_guard_setup_find_position(
	int32_t actor_index,
	int32_t wait_ticks,
	struct guard_state_data *state_data);
boolean action_guard_setup_postcombat(
	int32_t actor_index,
	struct guard_state_data *state_data);
boolean action_guard_setup_from_combat_transition(
	int32_t actor_index,
	struct guard_state_data *state_data);
boolean action_guard_setup_from_fleeing(
	int32_t actor_index,
	struct flee_state_data *flee_state,
	struct guard_state_data *state_data);
void action_guard_begin(
	int32_t actor_index);
void action_guard_end(
	int32_t actor_index);
void action_guard_flush_position_indices(
	int32_t actor_index);
void action_guard_flush_structure_indices(
	int32_t actor_index);
void action_guard_modify_color(
	int32_t actor_index,
	real_argb_color *color);
void action_guard_replace_prop(
	int32_t actor_index,
	int32_t old_prop_index,
	int32_t new_prop_index);
void action_guard_update(
	int32_t actor_index);
boolean action_guard_perform(
	int32_t actor_index);
void action_guard_control(
	int32_t actor_index);

/* ---------- prototypes/ACTION_UNCOVER.C */

boolean action_uncover_setup_target(
	int32_t actor_index,
	boolean able_to_search,
	struct uncover_state_data *state_data);
boolean action_uncover_setup_pursuit(
	int32_t actor_index,
	short firing_position_index,
	struct uncover_state_data *state_data);
boolean action_uncover_perform(
	int32_t actor_index);
void action_uncover_control(
	int32_t actor_index);
void action_uncover_flush_position_indices(
	int32_t actor_index);
void action_uncover_modify_color(
	int32_t actor_index,
	real_argb_color *color);
void action_uncover_begin(
	int32_t actor_index);
void action_uncover_update(
	int32_t actor_index);

/* ---------- prototypes/ACTION_SEARCH.C */

boolean action_search_setup_target(
	int32_t actor_index,
	boolean must_charge,
	struct search_state_data *state_data);
boolean action_search_setup_pursuit(
	int32_t actor_index,
	short firing_position_index,
	boolean tenacious,
	struct search_state_data *state_data);
boolean action_search_setup_undirected(
	int32_t actor_index,
	boolean tenacious,
	struct search_state_data *state_data);
void action_search_update(
	int32_t actor_index);
void action_search_flush_position_indices(
	int32_t actor_index);
void action_search_control(
	int32_t actor_index);
void action_search_begin(
	int32_t actor_index);
boolean action_search_perform(
	int32_t actor_index);

/* ---------- prototypes/ACTION_WAIT.C */

void action_wait_begin(
	int32_t actor_index);
boolean action_wait_perform(
	int32_t actor_index);
void action_wait_control(
	int32_t actor_index);
boolean action_wait_setup(
	int32_t actor_index,
	boolean was_actively_searching,
	struct wait_state_data *state_data);
void action_wait_update(
	int32_t actor_index);

/* ---------- prototypes/ACTION_AVOID.C */

boolean action_avoid_setup(
	int32_t actor_index,
	struct avoid_state_data *state_data);
void action_avoid_begin(
	int32_t actor_index);
void action_avoid_end(
	int32_t actor_index);
boolean action_avoid_perform(
	int32_t actor_index);
void action_avoid_update(
	int32_t actor_index);
void action_avoid_control(
	int32_t actor_index);

/* ---------- prototypes/ACTION_SLEEP.C */

void action_sleep_control(
	int32_t actor_index);

/* ---------- globals */

/* ---------- public code */

#endif // __ACTIONS_H
