/* HOB1 field order. The shell uses little-endian fixed-width Halo scalars.
 * Project named fields only, never compiler gaps, reserved type tails,
 * native pointers, or the three derived node block references. */
#ifdef CHUPA_SHELL
#include <stddef.h>
#include <stdint.h>
#include "../../units/bipeds.h"
#include "../../units/vehicle_datum.h"
#include "../../items/garbage.h"
#include "../../items/projectiles.h"
#include "../../objects/scenery.h"
#include "../../devices/device_controls.h"
#include "../../devices/device_light_fixtures.h"

#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error HOB1 requires little-endian Halo scalar storage
#endif

struct object_field { uint16_t offset, bytes; };
#define MEMBER(field) {offsetof(RECORD, field), sizeof(((RECORD *)0)->field)}

#define RECORD struct object_datum
static const struct object_field object_fields[] = {
    MEMBER(definition_index), MEMBER(object.flags), MEMBER(object.magic_number), MEMBER(object.position),
    MEMBER(object.translational_velocity), MEMBER(object.forward), MEMBER(object.up),
    MEMBER(object.angular_velocity), MEMBER(object.location.leaf_index),
    MEMBER(object.location.cluster_index), MEMBER(object.location.bonus),
    MEMBER(object.bounding_sphere_center), MEMBER(object.bounding_sphere_radius), MEMBER(object.scale),
    MEMBER(object.type), MEMBER(object.render_flags), MEMBER(object.owner_team_index),
    MEMBER(object.name_index), MEMBER(object.idle_ticks), MEMBER(object.variant_number),
    MEMBER(object.owner_player_index), MEMBER(object.owner_object_index),
    MEMBER(object.owner_object_definition_index), MEMBER(object.animation.animation_graph_index),
    MEMBER(object.animation.state.index), MEMBER(object.animation.state.frame_index),
    MEMBER(object.animation.interpolation_frame_index), MEMBER(object.animation.interpolation_frame_count),
    MEMBER(object.maximum_body_vitality), MEMBER(object.maximum_shield_vitality),
    MEMBER(object.body_vitality), MEMBER(object.shield_vitality), MEMBER(object.current_shield_damage),
    MEMBER(object.current_body_damage), MEMBER(object.umbrella_shield_object_index),
    MEMBER(object.recent_shield_damage), MEMBER(object.recent_body_damage),
    MEMBER(object.shield_damage_decay_timer), MEMBER(object.body_damage_decay_timer),
    MEMBER(object.shield_stun_ticks), MEMBER(object.damage_flags), MEMBER(object.scenery_idx),
    MEMBER(object.first_cluster_reference_index), MEMBER(object.next_garbage_object_index),
    MEMBER(object.next_object_index), MEMBER(object.first_child_object_index),
    MEMBER(object.parent_object_index), MEMBER(object.parent_node_index),
    MEMBER(object.force_shield_update), MEMBER(object.functions_active_flags),
    MEMBER(object.incoming_function_values), MEMBER(object.outgoing_function_values),
    MEMBER(object.attachment_types), MEMBER(object.attachment_indices), MEMBER(object.first_widget_index),
    MEMBER(object.cached_render_state_index), MEMBER(object.regions_destroyed_flags),
    MEMBER(object.forced_shader_permutation_index), MEMBER(object.region_damage),
    MEMBER(object.region_permutations), MEMBER(object.base_change_colors),
    MEMBER(object.outgoing_change_colors),
};
#undef RECORD

#define RECORD struct _unit_datum
static const struct object_field unit_fields[] = {
    MEMBER(actor_index), MEMBER(swarm_actor_index), MEMBER(swarm_next_unit_index),
    MEMBER(swarm_prev_unit_index), MEMBER(flags), MEMBER(control_flags), MEMBER(timer),
    MEMBER(shield_sap_timeout), MEMBER(magic_seat_index), MEMBER(persistent_control_timer),
    MEMBER(persistent_control_flags), MEMBER(player_index), MEMBER(last_unit_effect_type),
    MEMBER(override_emotion_animation_index), MEMBER(game_time_at_last_unit_effect),
    MEMBER(desired_facing_vector), MEMBER(desired_aiming_vector), MEMBER(aiming_vector),
    MEMBER(aiming_velocity), MEMBER(desired_looking_vector), MEMBER(looking_vector),
    MEMBER(looking_velocity), MEMBER(throttle), MEMBER(primary_trigger), MEMBER(aiming_speed),
    MEMBER(melee_attack_state), MEMBER(melee_continuous_damage_effect_timer), MEMBER(flaming_death_delay),
    MEMBER(weapon_drop_delay_ticks), MEMBER(grenade_throw_state), MEMBER(grenade_throw_ticks),
    MEMBER(grenade_throw_full_power_ticks), MEMBER(grenade_object_index), MEMBER(animation.flags),
    MEMBER(animation.aiming_screen_index), MEMBER(animation.looking_screen_index),
    MEMBER(animation.last_ping_animation_index), MEMBER(animation.seat_index),
    MEMBER(animation.weapon_index), MEMBER(animation.weapon_type_index), MEMBER(animation.state),
    MEMBER(animation.action), MEMBER(animation.overlay_action), MEMBER(animation.desired_state),
    MEMBER(animation.base_seat_index), MEMBER(animation.emotion_index),
    MEMBER(animation.action_animation.index), MEMBER(animation.action_animation.frame_index),
    MEMBER(animation.overlay_action_animation.index),
    MEMBER(animation.overlay_action_animation.frame_index), MEMBER(animation.soft_ping_animation.index),
    MEMBER(animation.soft_ping_animation.frame_index), MEMBER(animation.aiming_with_euler_screen),
    MEMBER(animation.looking_with_euler_screen), MEMBER(animation.aiming_screen_bounds),
    MEMBER(animation.looking_screen_bounds), MEMBER(animation.external_animation_graph_index),
    MEMBER(animation.external_animation.index), MEMBER(animation.external_animation.frame_index),
    MEMBER(ambient_illumination), MEMBER(self_illumination), MEMBER(mouth_aperture),
    MEMBER(last_entrance_attempt), MEMBER(parent_seat_index), MEMBER(current_weapon_index),
    MEMBER(desired_weapon_index), MEMBER(weapon_object_indices), MEMBER(weapon_last_used_at_game_time),
    MEMBER(equipment_object_index), MEMBER(current_grenade_index), MEMBER(desired_grenade_index),
    MEMBER(grenade_counts), MEMBER(current_zoom_level), MEMBER(desired_zoom_level),
    MEMBER(gunner_inactive_ticks), MEMBER(aiming_change), MEMBER(driver_object_index),
    MEMBER(gunner_object_index), MEMBER(last_vehicle_index), MEMBER(game_time_at_last_vehicle_exit),
    MEMBER(fake_encounter_index), MEMBER(fake_squad_index), MEMBER(seat_power),
    MEMBER(integrated_light_power), MEMBER(integrated_light_battery), MEMBER(integrated_night_vision_power),
    MEMBER(seat_last_position), MEMBER(seat_last_velocity), MEMBER(seat_acceleration),
    MEMBER(seat_desired_acceleration), MEMBER(active_camouflage), MEMBER(active_camouflage_super_amount),
    MEMBER(dialogue_index), MEMBER(speech.current.priority), MEMBER(speech.current.vocalization_type),
    MEMBER(speech.current.sound_definition_index), MEMBER(speech.current.delay_time),
    MEMBER(speech.current.ai_notification_delay), MEMBER(speech.current.pause_time),
    MEMBER(speech.current.ai.target_unit_index), MEMBER(speech.current.ai.communication_type),
    MEMBER(speech.current.ai.dialogue_type_index), MEMBER(speech.current.ai.damage_category),
    MEMBER(speech.current.ai.updated_dialogue_timers), MEMBER(speech.current.ai.look_priority),
    MEMBER(speech.current.ai.look_type), MEMBER(speech.current.ai.look_data),
    MEMBER(speech.current.ai.information_type), MEMBER(speech.current.ai.information_data),
    MEMBER(speech.queued.priority), MEMBER(speech.queued.vocalization_type),
    MEMBER(speech.queued.sound_definition_index), MEMBER(speech.queued.delay_time),
    MEMBER(speech.queued.ai_notification_delay), MEMBER(speech.queued.pause_time),
    MEMBER(speech.queued.ai.target_unit_index), MEMBER(speech.queued.ai.communication_type),
    MEMBER(speech.queued.ai.dialogue_type_index), MEMBER(speech.queued.ai.damage_category),
    MEMBER(speech.queued.ai.updated_dialogue_timers), MEMBER(speech.queued.ai.look_priority),
    MEMBER(speech.queued.ai.look_type), MEMBER(speech.queued.ai.look_data),
    MEMBER(speech.queued.ai.information_type), MEMBER(speech.queued.ai.information_data),
    MEMBER(speech.damage_minor_decay_timer), MEMBER(speech.damage_minor_sounds),
    MEMBER(speech.damage_minor_timer), MEMBER(speech.damage_major_timer),
    MEMBER(speech.last_speech_finished_time), MEMBER(speech.played), MEMBER(speech.notified_ai),
    MEMBER(speech.finished), MEMBER(speech.pre_delay_timer), MEMBER(speech.sound_timer),
    MEMBER(speech.ai_delay_timer), MEMBER(speech.post_delay_timer), MEMBER(speech.impulse_sound_index),
    MEMBER(last_damage_category), MEMBER(delayed_damage_timer), MEMBER(delayed_damage_peak),
    MEMBER(delayed_damage_attacker_object_index), MEMBER(flaming_death_attacker_object_index),
    MEMBER(run_blindly_angle), MEMBER(run_blindly_angle_delta), MEMBER(time_of_death),
    MEMBER(feign_death_timer), MEMBER(cause_for_camo_regrowth), MEMBER(body_stun), MEMBER(body_stun_ticks),
    MEMBER(killing_spree_count), MEMBER(killing_spree_last_time), MEMBER(attackers),
    MEMBER(user_animation_indices),
};
#undef RECORD

#define RECORD struct _biped_datum
static const struct object_field biped_fields[] = {
    MEMBER(flags), MEMBER(landing_recovery_counter), MEMBER(landing_recovery_time), MEMBER(state),
    MEMBER(elevator_ticks), MEMBER(elevator_object_index), MEMBER(support_surface_index),
    MEMBER(pathfinding_surface_index), MEMBER(pathfinding_point), MEMBER(last_pathfinding_attempt_time),
    MEMBER(last_pathfinding_surface_index), MEMBER(impact_target_object_index),
    MEMBER(last_falling_communication_time), MEMBER(bump_object_index), MEMBER(bump_ticks),
    MEMBER(airborne_ticks), MEMBER(slipping_ticks), MEMBER(stop_ticks), MEMBER(jump_recovery_timer),
    MEMBER(player_melee_ticks), MEMBER(player_melee_attack_tick), MEMBER(landing), MEMBER(crouch),
    MEMBER(bank), MEMBER(ground_plane), MEMBER(limp_body_current_relaxation_iterations),
    MEMBER(limp_body_max_relaxation_iterations), MEMBER(opensauce_grenade_counts),
};
#undef RECORD

#define RECORD struct _vehicle_datum
static const struct object_field vehicle_fields[] = {
    MEMBER(flags), MEMBER(stop_time), MEMBER(airborne_ticks), MEMBER(upending_type), MEMBER(upending_ticks),
    MEMBER(on_ground_ticks), MEMBER(speed), MEMBER(slide), MEMBER(turn), MEMBER(wheel), MEMBER(left_tread),
    MEMBER(right_tread), MEMBER(hover), MEMBER(thrust), MEMBER(suspension), MEMBER(hover_position),
    MEMBER(collision_force), MEMBER(collision_torque), MEMBER(stuck_mass_point_flags),
};
#undef RECORD

#define RECORD struct _item_datum
static const struct object_field item_fields[] = {
    MEMBER(flags), MEMBER(detonation_ticks), MEMBER(rested_surface_index), MEMBER(bsp_index),
    MEMBER(ignore_object_index), MEMBER(last_owned_time), MEMBER(item_on_rest_object_index),
    MEMBER(item_rest_object_offset), MEMBER(rotation_axis), MEMBER(rotation_sine), MEMBER(rotation_cosine),
};
#undef RECORD

#define RECORD struct _weapon_datum
static const struct object_field weapon_fields[] = {
    MEMBER(flags), MEMBER(control_flags), MEMBER(primary_trigger), MEMBER(state),
    MEMBER(last_reported_state), MEMBER(state_timer), MEMBER(heat), MEMBER(age), MEMBER(overcharged),
    MEMBER(integrated_light_power), MEMBER(integrated_light_delay_ticks), MEMBER(tracked_object_index),
    MEMBER(recoil_angular_velocity), MEMBER(recoil_recovery_time), MEMBER(shots_until_demotion),
    MEMBER(alternate_shots_loaded), MEMBER(triggers), MEMBER(magazines), MEMBER(animation.index),
    MEMBER(animation.frame_index), MEMBER(overheated_effect_index), MEMBER(game_time_last_fired),
};
#undef RECORD

#define RECORD struct _projectile_datum
static const struct object_field projectile_fields[] = {
    MEMBER(flags), MEMBER(action), MEMBER(hit_material_type), MEMBER(ignore_object_index),
    MEMBER(target_object_index), MEMBER(tracer_attachment_index), MEMBER(detonation_timer),
    MEMBER(detonation_timer_delta), MEMBER(arming_time), MEMBER(arming_time_delta), MEMBER(odometer),
    MEMBER(deceleration_timer), MEMBER(deceleration_timer_delta), MEMBER(deceleration),
    MEMBER(maximum_damage_distance), MEMBER(rotation_axis), MEMBER(rotation_sine), MEMBER(rotation_cosine),
};
#undef RECORD

#define RECORD struct _device_datum
static const struct object_field device_fields[] = {
    MEMBER(flags), MEMBER(power_group_index), MEMBER(power), MEMBER(power_velocity),
    MEMBER(position_group_index), MEMBER(position), MEMBER(position_velocity), MEMBER(delay_ticks),
};
#undef RECORD

#define RECORD struct _machine_datum
static const struct object_field machine_fields[] = {
    MEMBER(flags), MEMBER(door_open_ticks), MEMBER(elevator_position),
};
#undef RECORD

#define RECORD struct _control_datum
static const struct object_field control_fields[] = {
    MEMBER(flags), MEMBER(custom_name_index),
};
#undef RECORD

#define RECORD struct _light_fixture_datum
static const struct object_field light_fixture_fields[] = {
    MEMBER(color), MEMBER(intensity), MEMBER(falloff_angle), MEMBER(cutoff_angle),
};
#undef RECORD

#undef MEMBER
#endif /* CHUPA_SHELL */
