#ifndef HALO_MAP_ARRAYS_H
#define HALO_MAP_ARRAYS_H

#include "../../../engine/memory/arena.h"
#include "../../../engine/entities/datum.h"
#include <stdint.h>

/* Explicit allocation-site IDs, not names or allocation order. The image
 * slot and native array have equal strides, but independent addresses. */
enum halo_map_id {
    HALO_ACTORS, HALO_SWARMS, HALO_COMPONENTS,
    HALO_THREADS, HALO_GLOBALS, HALO_LISTS, HALO_REFERENCES,
    HALO_EFFECTS, HALO_LOCATIONS,
    HALO_PARTICLES,
    HALO_CONTRAILS, HALO_CONTRAIL_POINTS,
    HALO_PARTICLE_SYSTEMS, HALO_SYSTEM_PARTICLES,
    HALO_DECALS,
    HALO_FLAGS,
    HALO_ANTENNAS,
    HALO_GLOWS, HALO_GLOW_PARTICLES,
    /* The following providers have image projections but no CST1 region yet. */
    HALO_CST_ARRAY_COUNT,
    HALO_PLAYERS = HALO_CST_ARRAY_COUNT, HALO_TEAMS,
    HALO_PROPS, HALO_ENCOUNTERS, HALO_PURSUITS, HALO_CONVERSATIONS, HALO_RECORDINGS,
    HALO_MAP_COUNT
};

enum halo_plain_id {
    HALO_PLAIN_PLAYERS, HALO_PLAIN_CONTROL, HALO_PLAIN_ALLEGIANCE, HALO_PLAIN_AI,
    HALO_PLAIN_SQUADS, HALO_PLAIN_PLATOONS, HALO_PLAIN_DIALOGUE, HALO_PLAIN_REPLIES,
    HALO_PLAIN_COUNT
};

void *game_state_owned_malloc(enum halo_plain_id id, const char *name, const char *type,
                              int32_t bytes);

struct halo_map_array {
    struct data_array *live, *image;
    uint16_t count, stride;
};

extern struct halo_map_array halo_map_arrays[HALO_MAP_COUNT];
extern struct chupa_arena halo_map_arena;

static inline int halo_map_owns(const void *array)
{
    return (uintptr_t)array - (uintptr_t)halo_map_arena.storage < halo_map_arena.used;
}

struct data_array *game_state_owned_data_new(enum halo_map_id id, const char *name, short count, short stride);
int halo_widget_children_valid(const struct chupa_datum_pool *nodes, const struct chupa_datum_pool *arrays);
struct chupa_datum_codec;
extern const struct chupa_datum_codec halo_actor_codec, halo_swarm_codec, halo_component_codec;
extern const struct chupa_datum_codec halo_list_codec, halo_reference_codec;
int halo_list_links_valid(const struct chupa_datum_pool *lists, const struct chupa_datum_pool *refs);
extern const struct chupa_datum_codec halo_particle_codec, halo_contrail_codec, halo_contrail_point_codec;
extern const struct chupa_datum_codec halo_particle_system_codec, halo_ps_particle_codec, halo_decal_codec;
extern const struct chupa_datum_codec halo_flag_codec, halo_antenna_codec, halo_glow_codec, halo_glow_particle_codec;
int halo_systems_valid(const struct chupa_datum_pool *systems, const struct chupa_datum_pool *particles);
int halo_decals_valid(const struct chupa_datum_pool *decals, int staged);
void halo_decals_publish(void);
int halo_flags_valid(const struct chupa_datum_pool *flags);
int halo_antennas_valid(const struct chupa_datum_pool *antennas);
int halo_glows_valid(const struct chupa_datum_pool *arrays);
int halo_particles_valid(const struct chupa_datum_pool *particles);
int halo_contrails_valid(const struct chupa_datum_pool *trails, const struct chupa_datum_pool *points);
int halo_checkpoint_tag_valid(int32_t index, uint32_t group);
enum { HALO_EFFECT_STRIDE = 264, HALO_LOCATION_STRIDE = 60 };
extern const struct chupa_datum_codec halo_effect_codec, halo_location_codec;
struct object_datum;
int halo_effect_attachments_valid(const struct chupa_datum_pool *effects,
                                 const struct object_datum *object, uint32_t owner);
int halo_effect_definitions_valid(const struct chupa_datum_pool *effects);
int halo_effect_links_valid(const struct chupa_datum_pool *pools);
int halo_glow_links_valid(const struct chupa_datum_pool *pools, int capture);
void halo_glow_rebind(void);
int halo_actor_links_valid(const struct chupa_datum_pool *pools);
int halo_map_rows_valid(const void *rows, uint16_t count, uint16_t stride,
                        uint16_t cursor, uint16_t end, uint16_t live, uint16_t next);

#endif
