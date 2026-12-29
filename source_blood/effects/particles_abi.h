#ifndef CHUPA_HALO_PARTICLES_ABI_H
#define CHUPA_HALO_PARTICLES_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../camera/static_camera_abi.h"

struct chupa_halo_particle_location {
    int32_t leaf_index;
    int16_t cluster_index;
    uint16_t bonus;
};

struct chupa_halo_particle_argb_color {
    float alpha;
    float red;
    float green;
    float blue;
};

struct chupa_halo_particle_rgb_color {
    float red;
    float green;
    float blue;
};

struct chupa_halo_particle_definition {
    uint32_t flags;
    int32_t bitmap_index;
    int32_t physics_index;
    int32_t collision_material_effects_index;
    int32_t collision_effect_index;
    int32_t effect_index;
    float life_span_lower_bound;
    float life_span_upper_bound;
    float fade_in_time;
    float fade_out_time;
    float minimum_pixels;
    float radius_lower_bound;
    float radius_upper_bound;
    float frames_per_second_lower_bound;
    float frames_per_second_upper_bound;
    float frames_per_second_contact_deterioration;
    float lod_falloff;
    float lod_cutoff;
    int16_t first_sequence_index;
    int16_t initial_sequence_count;
    int16_t looping_sequence_count;
    int16_t final_sequence_count;
    float runtime_oo_width;
    int16_t sprite_orientation;
    uint32_t effect_group_tag;
    uint32_t collision_effect_group_tag;
};

struct chupa_halo_particle_datum {
    int16_t identifier;
    uint16_t flags;
    int32_t definition_index;
    int32_t object_index;
    int16_t node_index;
    uint8_t state;
    uint8_t local_player_index;
    int32_t last_rendered_frame_index;
    float age;
    float lifespan;
    float frame_time;
    float frame_span;
    int16_t sequence_index;
    int16_t frame_index;
    struct chupa_halo_particle_location location;
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_vector3 direction;
    struct chupa_halo_camera_vector3 translational_velocity;
    float rotation;
    float angular_velocity;
    float radius;
    struct chupa_halo_particle_argb_color color;
};

struct chupa_halo_particle_new_data {
    int32_t definition_index;
    int32_t object_index;
    int16_t node_index;
    int16_t local_player_index;
    uint8_t attached_to_local_player;
    uint8_t dont_draw_first_person;
    uint8_t dont_draw_third_person;
    uint8_t pad0;
    struct chupa_halo_camera_point3 position;
    struct chupa_halo_camera_vector3 direction;
    struct chupa_halo_camera_vector3 velocity;
    struct chupa_halo_camera_vector3 initial_impulse;
    float rotation;
    float angular_velocity;
    float radius;
    struct chupa_halo_particle_argb_color color;
};

struct chupa_halo_particle_physics_outcome {
    uint8_t alive;
    uint8_t died;
    uint8_t deleted;
    uint8_t collision_effect;
    uint8_t material_effect;
    uint8_t pad[3];
    float collision_effect_scale;
};

struct chupa_halo_particle_tick_state {
    float leftover_ticks;
    int32_t update_ticks;
    int32_t frame_head;
    uint8_t each_frame;
    uint8_t plasma_sparks;
    uint8_t pad[2];
    int32_t frame_indices[16];
};

struct chupa_halo_particle_made_state {
    int32_t made_oldest;
    int32_t made_count;
    int32_t limit;
    int32_t refused;
    int32_t retired;
    int32_t updating_index;
};

bool chupa_blood_halo_valid_real_argb_color(
    const struct chupa_halo_particle_argb_color *color, size_t color_len);

float chupa_blood_halo_particle_get_radius(
    const struct chupa_halo_particle_datum *particle, size_t particle_len,
    const struct chupa_halo_particle_definition *definition,
    size_t definition_len);

bool chupa_blood_halo_particle_stops_on_first_person_weapon(
    const struct chupa_halo_particle_datum *particle, size_t particle_len,
    int16_t local_player_index);

int32_t chupa_blood_halo_particles_initialize(bool particle_allocated);

uint32_t chupa_blood_halo_particles_initialize_for_new_map_actions(void);

bool chupa_blood_halo_particles_each_frame_enabled(int32_t config_value);

uint32_t chupa_blood_halo_particles_dispose_from_old_map_actions(void);

uint32_t chupa_blood_halo_particles_dispose_clear_mask(
    bool particle_present);

void chupa_blood_halo_particles_disconnect_from_structure_bsp(void);

int32_t chupa_blood_halo_particle_position_source(
    int32_t object_index, bool attached_to_local_player);

bool chupa_blood_halo_particle_reconnect_location_needs_delete(
    const struct chupa_halo_particle_location *location,
    size_t location_len);

bool chupa_blood_halo_particle_next_sequence(
    struct chupa_halo_particle_datum *particle, size_t particle_len,
    const struct chupa_halo_particle_definition *definition,
    size_t definition_len, int32_t sequence_count,
    uint32_t *rng, size_t rng_len);

int32_t chupa_blood_halo_particle_next_frame_begin(
    struct chupa_halo_particle_datum *particle, size_t particle_len);

int32_t chupa_blood_halo_particle_next_frame_forward(
    struct chupa_halo_particle_datum *particle, size_t particle_len,
    int32_t sprite_count);

void chupa_blood_halo_particle_next_frame_backward_finish(
    struct chupa_halo_particle_datum *particle, size_t particle_len,
    int32_t sprite_count);

int32_t chupa_blood_halo_particle_update_frame_time_begin(
    const struct chupa_halo_particle_definition *definition,
    size_t definition_len,
    const struct chupa_halo_particle_datum *particle, size_t particle_len,
    float delta_time, bool updates_this_tick);

int32_t chupa_blood_halo_particle_update_frame_time_step(
    struct chupa_halo_particle_datum *particle, size_t particle_len,
    float *delta_time, size_t delta_time_len);

float chupa_blood_halo_particle_first_frame_time(
    const struct chupa_halo_particle_definition *definition,
    size_t definition_len,
    const int32_t *sequence_sprite_counts,
    size_t sequence_sprite_counts_len,
    bool plasma_sparks, float delta_time);

bool chupa_blood_halo_particle_new_begin(
    struct chupa_halo_particle_datum *particle, size_t particle_len,
    uint32_t *rng, size_t rng_len,
    const struct chupa_halo_particle_definition *definition,
    size_t definition_len,
    const struct chupa_halo_particle_new_data *data, size_t data_len,
    int32_t render_frame_index);

void chupa_blood_halo_particle_new_set_shared_lifespan(
    struct chupa_halo_particle_datum *particle, size_t particle_len,
    int32_t local_player_count);

uint32_t chupa_blood_halo_particle_new_finish(
    struct chupa_halo_particle_datum *particle, size_t particle_len,
    uint32_t *rng, size_t rng_len,
    const struct chupa_halo_particle_definition *definition,
    size_t definition_len,
    const struct chupa_halo_particle_new_data *data, size_t data_len,
    const struct chupa_halo_particle_location *location,
    size_t location_len);

void chupa_blood_halo_particle_apply_impulse(
    struct chupa_halo_particle_datum *particle, size_t particle_len,
    const struct chupa_halo_camera_vector3 *initial_impulse,
    size_t initial_impulse_len, float mass);

void chupa_blood_halo_particle_apply_lighting(
    struct chupa_halo_particle_datum *particle, size_t particle_len,
    const struct chupa_halo_particle_definition *definition,
    size_t definition_len,
    const struct chupa_halo_particle_rgb_color *light, size_t light_len,
    const struct chupa_halo_particle_rgb_color *diffuse,
    size_t diffuse_len);

int16_t chupa_blood_halo_particle_new_frame_index(
    uint32_t *rng, size_t rng_len,
    const struct chupa_halo_particle_definition *definition,
    size_t definition_len, uint16_t particle_flags, int32_t sprite_count);

bool chupa_blood_halo_particles_unrendered_expired(
    int32_t frame_index, int32_t last_rendered_frame_index);

bool chupa_blood_halo_particles_unrendered_expired_tick(
    int32_t frame_index, int32_t last_rendered_frame_index,
    const struct chupa_halo_particle_tick_state *state, size_t state_len);

void chupa_blood_halo_particles_update_tick_begin(
    struct chupa_halo_particle_tick_state *state, size_t state_len,
    float delta_time, int32_t render_frame_index);

bool chupa_blood_halo_particle_update_age(
    struct chupa_halo_particle_datum *particle, size_t particle_len,
    const struct chupa_halo_particle_definition *definition,
    size_t definition_len, float delta_time, bool was_new);

bool chupa_blood_halo_particle_physics_schedule(
    const struct chupa_halo_particle_datum *particle, size_t particle_len,
    const struct chupa_halo_particle_tick_state *state, size_t state_len,
    int32_t particle_index,
    int32_t *tick_owner, size_t tick_owner_len,
    struct chupa_halo_camera_point3 *tick_previous,
    size_t tick_previous_len,
    int16_t *tick_owed, size_t tick_owed_len,
    float delta_time, float *out_delta_time, size_t out_delta_time_len);

void chupa_blood_halo_particle_update_physics_free(
    struct chupa_halo_particle_datum *particle, size_t particle_len,
    const struct chupa_halo_particle_definition *definition,
    size_t definition_len, uint32_t collision_flags,
    const struct chupa_halo_camera_vector3 *collision_normal,
    size_t collision_normal_len, float delta_time,
    struct chupa_halo_particle_physics_outcome *out, size_t out_len);

void chupa_blood_halo_particle_update_physics_attached(
    struct chupa_halo_particle_datum *particle, size_t particle_len,
    const struct chupa_halo_particle_definition *definition,
    size_t definition_len, float air_friction, float mass,
    float delta_time,
    struct chupa_halo_particle_physics_outcome *out, size_t out_len);

void chupa_blood_halo_particle_render_position(
    const struct chupa_halo_particle_datum *particle, size_t particle_len,
    const struct chupa_halo_particle_tick_state *state, size_t state_len,
    int32_t particle_index, int32_t slot, int32_t capacity, int32_t owner,
    const struct chupa_halo_camera_point3 *previous, size_t previous_len,
    struct chupa_halo_camera_point3 *out, size_t out_len);

void chupa_blood_halo_particles_made(
    int32_t *order, size_t order_len,
    struct chupa_halo_particle_made_state *state, size_t state_len,
    int32_t particle_index);

bool chupa_blood_halo_particles_new_needs_room(
    int32_t limit, int32_t actual_count);

bool chupa_blood_halo_particles_make_room_candidate_allowed(
    bool present, int32_t candidate_index, int32_t updating_index,
    bool attached_to_local_player);

int32_t chupa_blood_halo_particles_make_room_next(
    int32_t *order, size_t order_len,
    struct chupa_halo_particle_made_state *state, size_t state_len);

void chupa_blood_halo_particles_make_room_accept(
    struct chupa_halo_particle_made_state *state, size_t state_len);

void chupa_blood_halo_particles_new_refuse(
    struct chupa_halo_particle_made_state *state, size_t state_len);

void chupa_blood_halo_particle_effect_velocity(
    const struct chupa_halo_particle_datum *particle, size_t particle_len,
    struct chupa_halo_camera_vector3 *out, size_t out_len);

void chupa_blood_halo_particle_normalize_direction(
    const struct chupa_halo_camera_vector3 *direction, size_t direction_len,
    struct chupa_halo_camera_vector3 *out, size_t out_len);

#endif
