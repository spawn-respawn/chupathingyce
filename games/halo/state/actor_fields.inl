/* Explicit little-endian CE projections. Keep the full bit pattern of
 * pointer-free unions: switching actions can leave previous variant state.
 * Use the largest overlapping member once, never the translated tag or
 * firing-position lookup contexts (neither is part of actor_datum). */
#ifdef CHUPA_SHELL
/* Included by the converted actors.c after its CE layout declarations. */
#include "map_fields.h"

_Static_assert(sizeof(struct actor_datum) == 1828 && sizeof(struct action_state_data) == 132,
               "review ACT1 fields and action union");
_Static_assert(sizeof(struct swarm_datum) == 152 && sizeof(struct swarm_component_datum) == 64 &&
               sizeof(struct obey_individual_simple_control) == 36, "review SWM1 and CMP1 fields");

#define ACTOR_FIELDS(F, T) \
    F(T, meta.type) F(T, meta.swarm) F(T, meta.frozen) F(T, meta.active) F(T, meta.encounterless) \
    F(T, meta.force_active) F(T, meta.erase_next_tick) F(T, meta.last_active_time) \
    F(T, meta.encounterless_active_timer) F(T, meta.dormant_desire) F(T, meta.dormant) \
    F(T, meta.become_dormant_timer) F(T, meta.unit_index) F(T, meta.unique_leader) \
    F(T, meta.swarm_unit_count) F(T, meta.swarm_original_unit_count) F(T, meta.swarm_unit_index) \
    F(T, meta.swarm_cache_index) F(T, meta.next_actor_index) F(T, meta.disconnected_encounter_index) \
    F(T, meta.encounter_index) F(T, meta.disconnected_squad_index) F(T, meta.squad_index) \
    F(T, meta.platoon_index) F(T, meta.team_index) F(T, meta.stored_prevehicle_encounter) \
    F(T, meta.prevehicle_encounter_index) F(T, meta.prevehicle_squad_index) F(T, meta.service_timer) \
    F(T, meta.timeslice) F(T, meta.highest_prop_timer) F(T, meta.first_prop_index) \
    F(T, meta.interesting_orphan_index) F(T, meta.definition_index) F(T, meta.variant_definition_index) \
    F(T, state.initial_state) F(T, state.default_state) F(T, state.last_default_state_time) \
    F(T, state.noncombat_sequence_id) F(T, state.mode) F(T, state.action) F(T, state.combat_status) \
    F(T, state.action_changed) F(T, state.artificial_combat_status) F(T, state.suspicion_combat_status) \
    F(T, state.suspicion_timer) F(T, state.combat_mode_timer) F(T, state.in_combat_timer) \
    F(T, state.certain_combat_timer) F(T, state.uncertain_combat_timer) F(T, state.had_visible_enemy) \
    F(T, state.been_in_combat) F(T, state.command_list_immediate) F(T, state.command_list_index) \
    F(T, state.command_list_delay_timer) F(T, state.last_command_list_time) F(T, state.searching) \
    F(T, state.flying) F(T, state.action_data) F(T, input.position.head_position) \
    F(T, input.position.body_position) F(T, input.position.body_facing) F(T, input.position.body_location) \
    F(T, input.position.velocity) F(T, input.vehicle_index) F(T, input.in_midair) F(T, input.underwater) \
    F(T, input.vehicle_driver_type) F(T, input.vehicle_passenger) F(T, input.vehicle_gunner) \
    F(T, input.vehicle_gunner_bombardment) F(T, input.pathfinding_surface_index) \
    F(T, input.pathfinding_point) F(T, input.facing_vector) F(T, input.aiming_vector) \
    F(T, input.looking_vector) F(T, input.looking_left_vector) F(T, input.looking_up_vector) \
    F(T, input.delayed_attached_projectile_index) F(T, input.melee_attacker_attached) \
    F(T, input.burning_to_death) F(T, input.body_vitality) F(T, input.shield_vitality) \
    F(T, input.recent_body_damage) F(T, input.recent_shield_damage) F(T, external_orders.stand_down) \
    F(T, external_orders.defending) F(T, external_orders.playfighting) \
    F(T, external_orders.disable_charging) F(T, external_orders.pursuit_is_coordinator) \
    F(T, external_orders.pursuit_group_prop_index) F(T, external_orders.desired_target_type) \
    F(T, external_orders.desired_target_ai_index) F(T, external_orders.conversation_index) \
    F(T, external_orders.conversation_attention_unit_index) F(T, external_orders.postcombat_type) \
    F(T, external_orders.postcombat_prop_index) F(T, situation.known_enemies) \
    F(T, situation.visible_reachable_enemies) F(T, situation.specific_threats) \
    F(T, situation.cumulative_threats) F(T, situation.area_friends) F(T, situation.area_fighting_friends) \
    F(T, situation.area_fire_support_friends) F(T, situation.area_friends_by_type) \
    F(T, situation.area_fighting_friends_by_type) F(T, situation.visible_friends) \
    F(T, situation.visible_fighting_friends) F(T, situation.visible_friends_by_type) \
    F(T, situation.visible_fighting_friends_by_type) F(T, situation.close_friends) \
    F(T, situation.close_fighting_friends) F(T, situation.close_friends_by_type) \
    F(T, situation.close_fighting_friends_by_type) F(T, target.target_type) \
    F(T, target.artificial_target_knowledge) F(T, target.target_last_visible_time) \
    F(T, target.target_prop_index) F(T, target.any_target_ever) \
    F(T, target.since_any_target_visible_timer) F(T, target.target_really_alive) \
    F(T, danger_zone.danger_type) F(T, danger_zone.hostility) F(T, danger_zone.acknowledgement_timer) \
    F(T, danger_zone.currently_perceived) F(T, danger_zone.noticed_danger) \
    F(T, danger_zone.allow_dive_evasion) F(T, danger_zone.communicated) F(T, danger_zone.attached_to_us) \
    F(T, danger_zone.object_index) F(T, danger_zone.owner_unit_index) F(T, danger_zone.danger_radius) \
    F(T, danger_zone.initial_position) F(T, danger_zone.initial_velocity) F(T, danger_zone.position) \
    F(T, danger_zone.velocity) F(T, danger_zone.predict_danger_position) \
    F(T, danger_zone.current_distance_from_actor) F(T, danger_zone.bounding_sphere_radius) \
    F(T, danger_zone.bounding_sphere_center) F(T, danger_zone.projectile.time_until_explosion) \
    F(T, stimuli.was_damaged) F(T, stimuli.vehicle_eviction) F(T, stimuli.surprise_level) \
    F(T, stimuli.was_surprised) F(T, stimuli.surprise_prop_index) F(T, stimuli.surprise_has_vector) \
    F(T, stimuli.surprise_vector) F(T, stimuli.panic_type) F(T, stimuli.panic_prop_index) \
    F(T, stimuli.berserk_type) F(T, stimuli.combat_transition) \
    F(T, stimuli.combat_transition_guard_at_point) F(T, stimuli.combat_transition_guard_point) \
    F(T, stimuli.combat_transition_guard_point_surface_index) \
    F(T, stimuli.combat_transition_guard_point_distance) F(T, stimuli.combat_transition_has_vector) \
    F(T, stimuli.combat_transition_vector) F(T, stimuli.combat_transition_guard_timer) \
    F(T, stimuli.combat_transition_prop_index) F(T, stimuli.combat_transition_prop_look_timer) \
    F(T, stimuli.combat_transition_prop_look_while_moving) F(T, stimuli.suspicion_combat_status) \
    F(T, stimuli.suspicion_timer) F(T, emotions.instantaneous_danger) F(T, emotions.perceived_danger) \
    F(T, emotions.defensive_crouch) F(T, emotions.defensive_crouch_timer) \
    F(T, emotions.crouch_blocking_player_line_of_fire) F(T, emotions.crouch_blocking_line_of_fire) \
    F(T, emotions.crouch_friends_in_line_of_fire) F(T, emotions.moving_into_player_line_of_fire) \
    F(T, emotions.moving_into_fire_timer) F(T, emotions.crouch_switching_active) \
    F(T, emotions.crouch_switching_current_value) F(T, emotions.crouch_switching_change_timer) \
    F(T, emotions.crouch_switching_stay_timer) F(T, emotions.evasion_delay_timer) \
    F(T, emotions.last_defensive_cover_seeking_time) F(T, emotions.last_active_cover_seeking_time) \
    F(T, emotions.currently_defending) F(T, emotions.forced_to_charge) \
    F(T, emotions.ignorant_of_broken_surfaces) F(T, emotions.sighted_friendly_player) \
    F(T, emotions.berserk) F(T, emotions.played_berserk_sound) F(T, emotions.last_melee_check_time) \
    F(T, emotions.last_melee_attack_time) F(T, emotions.last_vehicle_check_time) \
    F(T, emotions.last_vehicle_charge_time) F(T, emotions.last_vehicle_exit_forced) \
    F(T, emotions.vehicle_ignore_index) F(T, emotions.vehicle_ignore_time) \
    F(T, emotions.last_flee_failed_time) F(T, emotions.flee_with_friends_disable_time) \
    F(T, emotions.corpse_ignore_time) F(T, emotions.unopposable_friend_ignore_time) \
    F(T, emotions.unopposable_retreat_timer) F(T, emotions.unopposable_retreat_prop_index) \
    F(T, emotions.unopposable_retreat_start_time) F(T, emotions.original_body_vitality) \
    F(T, firing_positions.current_position_index) \
    F(T, firing_positions.current_position_found_outside_range) \
    F(T, firing_positions.moved_away_from_firing_position) F(T, firing_positions.pursuit_fired_at_orphan) \
    F(T, firing_positions.pursuit_communicated_lost_contact) F(T, firing_positions.pursuit_prop_index) \
    F(T, firing_positions.pursuit_positions_count) \
    F(T, firing_positions.next_discarded_firing_positions_entry) \
    F(T, firing_positions.discarded_firing_positions[0].temporary) \
    F(T, firing_positions.discarded_firing_positions[0].index) \
    F(T, firing_positions.discarded_firing_positions[1].temporary) \
    F(T, firing_positions.discarded_firing_positions[1].index) \
    F(T, firing_positions.discarded_firing_positions[2].temporary) \
    F(T, firing_positions.discarded_firing_positions[2].index) \
    F(T, firing_positions.discarded_firing_positions[3].temporary) \
    F(T, firing_positions.discarded_firing_positions[3].index) \
    F(T, firing_positions.last_discarded_firing_position_valid) \
    F(T, firing_positions.last_discarded_firing_position_temporary) \
    F(T, firing_positions.last_discarded_firing_position) F(T, orders.look.primary_priority) \
    F(T, orders.look.primary_direction.type) F(T, orders.look.primary_direction.point) \
    F(T, orders.look.idle_look_type) F(T, orders.move.destination.destination_type) \
    F(T, orders.move.destination.keep_moving) F(T, orders.move.destination.raw) \
    F(T, orders.move.destination.ignore_target_object_index) F(T, orders.move.animation.impulse) \
    F(T, orders.move.animation.alignment_vector) F(T, orders.move.dive_into_cover) \
    F(T, orders.move.emerge_from_cover) F(T, orders.move.stationary_crouch) \
    F(T, orders.move.moving_crouch) F(T, orders.move.panicked) F(T, orders.move.flaming) \
    F(T, orders.move.move_face_exactly) F(T, orders.move.override_movement_type) \
    F(T, orders.move.override_movement_facing) F(T, orders.move.override_movement_direction) \
    F(T, orders.move.override_movement_direction_vector) F(T, orders.move.jump) \
    F(T, orders.move.jump_leap) F(T, orders.move.jump_targeted) F(T, orders.move.jump_alignment_vector) \
    F(T, orders.move.jump_target_horizontal_vel) F(T, orders.move.jump_target_vertical_vel) \
    F(T, orders.combat.shoot_at_target) F(T, orders.combat.bombard_target) F(T, orders.combat.abort_burst) \
    F(T, orders.combat.override_firing_restrictions) F(T, orders.combat.override_burst_duration) \
    F(T, orders.combat.throw_grenade) F(T, orders.combat.use_manual_target_point) \
    F(T, orders.combat.target_point) F(T, control.path.destination_orders.destination_type) \
    F(T, control.path.destination_orders.keep_moving) F(T, control.path.destination_orders.raw) \
    F(T, control.path.destination_orders.ignore_target_object_index) F(T, control.path.at_destination) \
    F(T, control.path.destination) F(T, control.path.destination_distance) \
    F(T, control.path.destination_original_distance) F(T, control.path.refreshed_this_tick) \
    F(T, control.path.path.valid) F(T, control.path.path.endpoint) \
    F(T, control.path.path.steps_finish_path) F(T, control.path.path.step_count) \
    F(T, control.path.path.step_index) F(T, control.path.path.steps[0].surface_index) \
    F(T, control.path.path.steps[0].point) F(T, control.path.path.steps[1].surface_index) \
    F(T, control.path.path.steps[1].point) F(T, control.path.path.steps[2].surface_index) \
    F(T, control.path.path.steps[2].point) F(T, control.path.path.steps[3].surface_index) \
    F(T, control.path.path.steps[3].point) F(T, control.moving) F(T, control.moving_forced_by_aiming) \
    F(T, control.movement_complete) F(T, control.movement_thwarted) F(T, control.crouching) \
    F(T, control.moving_facing_direction) F(T, control.moving_towards_point) \
    F(T, control.moving_towards_vector) F(T, control.moving_forced_aim_direction) \
    F(T, control.jumping_targeted) F(T, control.jump_alignment_vector) \
    F(T, control.jump_target_horizontal_vel) F(T, control.jump_target_vertical_vel) \
    F(T, control.secondary_look_type) F(T, control.secondary_look_priority) \
    F(T, control.secondary_look_timer) F(T, control.secondary_look_direction.type) \
    F(T, control.secondary_look_direction.point) F(T, control.idle_major_active) \
    F(T, control.idle_major_is_aiming) F(T, control.idle_major_direction_is_interesting) \
    F(T, control.idle_minor_active) F(T, control.idle_facing_timer) F(T, control.idle_major_timer) \
    F(T, control.idle_minor_timer) F(T, control.idle_major_direction.type) \
    F(T, control.idle_major_direction.point) F(T, control.idle_minor_direction.type) \
    F(T, control.idle_minor_direction.point) F(T, control.aiming_away_from_primary) \
    F(T, control.free_facing_vector) F(T, control.optional_facing_vector) \
    F(T, control.desire_stationary_facing) F(T, control.fixed_stationary_facing) \
    F(T, control.face_exactly) F(T, control.face_exactly_oversteer_angle) \
    F(T, control.fixed_stationary_facing_vector) F(T, control.desired_facing_vector) \
    F(T, control.desired_aiming_vector) F(T, control.desired_looking_vector) \
    F(T, control.vector_avoidance_clear_times) F(T, control.vector_avoidance_current_direction) \
    F(T, control.vector_avoidance_rotation) F(T, control.vector_avoidance_rotation_emergency) \
    F(T, control.vector_avoidance_rotation_emergency_instantaneous) \
    F(T, control.vector_avoidance_sharp_turn_timer) F(T, control.fire_state) \
    F(T, control.fire_state_timer) F(T, control.burst_disable_timer) F(T, control.trigger_delay_timer) \
    F(T, control.blocked_communication_timer) F(T, control.special_fire_delay) \
    F(T, control.special_fire_deny_attempts) F(T, control.firing_at_new_target) \
    F(T, control.firing_while_moving) F(T, control.overcharging_weapon) F(T, control.fire_burst_secondary) \
    F(T, control.next_burst_secondary) F(T, control.weapon_maximum_range) \
    F(T, control.current_fire_target_type) F(T, control.current_fire_target_manual_point) \
    F(T, control.current_fire_target_timer) F(T, control.current_fire_target_visible) \
    F(T, control.current_fire_target_underwater) F(T, control.current_fire_target_superballistic) \
    F(T, control.current_fire_target_bombardment) F(T, control.current_fire_target_outside_active_area) \
    F(T, control.current_fire_target_line_of_sight) F(T, control.aiming_at_fire_target) \
    F(T, control.current_fire_target_position) F(T, control.current_fire_target_range) \
    F(T, control.current_fire_target_aim_vector) F(T, control.current_fire_target_distance) \
    F(T, control.burst_initial_position) F(T, control.burst_origin) F(T, control.burst_relative_position) \
    F(T, control.burst_adjustment) F(T, control.burst_target) F(T, control.burst_aim_by_vector) \
    F(T, control.burst_aim_vector) F(T, control.burst_error) F(T, control.burst_damage_modifier) \
    F(T, control.grenade_trying_to_throw) F(T, control.grenade_current_lob) \
    F(T, control.grenade_last_check_time) F(T, control.grenade_current_target) \
    F(T, control.grenade_current_prop_index) F(T, control.grenade_current_ignore_object_index) \
    F(T, control.grenade_current_aim_vector) F(T, control.grenade_current_aim_speed) \
    F(T, control.idle_vocalization_combat) F(T, control.idle_vocalization_timer) \
    F(T, output.control_flags) F(T, output.persistent_control_ticks) F(T, output.persistent_control_flags) \
    F(T, output.movement_type) F(T, output.throttle) F(T, output.animation.impulse) \
    F(T, output.animation.alignment_vector) F(T, output.aiming_speed) F(T, output.facing_vector) \
    F(T, output.aiming_vector) F(T, output.looking_vector) F(T, output.analog_primary_trigger)
HALO_MAP_CODEC(actor, 0x31544341, struct actor_datum, ACTOR_FIELDS)
#undef ACTOR_FIELDS

#define SWARM_FIELDS(F, T) \
    F(T, unit_count) F(T, actor_index) F(T, swarm_intermittent_action_timer) F(T, swarm_center) \
    F(T, unit_indices) F(T, component_indices)
HALO_MAP_CODEC(swarm, 0x314d5753, struct swarm_datum, SWARM_FIELDS)
#undef SWARM_FIELDS

#define COMPONENT_FIELDS(F, T) \
    F(T, flags) F(T, position) F(T, surface_index) F(T, combat_target_prop_index) \
    F(T, attached_to_unit_ticks) F(T, ground_ticks) F(T, attack_delay_ticks) F(T, obey)
HALO_MAP_CODEC(component, 0x31504d43, struct swarm_component_datum, COMPONENT_FIELDS)
#undef COMPONENT_FIELDS
#endif /* CHUPA_SHELL */
