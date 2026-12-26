#ifndef HALO_SIMULATION_POOLS_H
#define HALO_SIMULATION_POOLS_H

#include "../../../engine/serialization/datum_checkpoint.h"
#include "../../../engine/state/registry.h"

/* Same-map tick barriers only. The enclosing world owns the tag namespace.
 * These pools are a partial checkpoint, not a replacement for world saves. */
enum { HALO_GROUPS, HALO_VOLUMES, HALO_LIGHTNINGS, HALO_WIDGETS, HALO_POOL_COUNT };
enum { HALO_WIDGET_VOLUME = 3, HALO_WIDGET_LIGHTNING = 4, HALO_WIDGET_TYPES = 5, HALO_WIDGET_LIMIT = 2048 };
extern const struct chupa_datum_codec halo_group_codec, halo_volume_codec, halo_lightning_codec, halo_widget_codec;
struct chupa_datum_pool *chupa_widgets(void);
int halo_pool_links_valid(const void *context);
struct chupa_datum_pool *chupa_lightnings(void);
struct data_array *chupa_lightning_slot(void);
struct chupa_datum_pool *chupa_light_volumes(void);
struct data_array *chupa_light_volume_slot(void);

struct halo_pool_region {
    struct chupa_datum_pool *live;
    struct chupa_datum_pool candidate;
    const struct chupa_datum_codec *codec;
};

/* Candidates must have disjoint storage and the same shape as live pools.
 * Both the image loader and logical checkpoints reuse them, never concurrently. */
int halo_pool_regions(struct chupa_state *state, struct chupa_region regions[HALO_POOL_COUNT],
                      struct halo_pool_region pools[HALO_POOL_COUNT]);
size_t halo_simulation_pools_save(unsigned char *out, size_t capacity);
int halo_simulation_pools_restore(const unsigned char *in, size_t bytes);

/* Globals are fixed for the lifetime of the map; only their values change. */
int halo_globals_region(struct chupa_region *region, struct halo_pool_region *globals,
                        struct chupa_datum_pool *live, unsigned char *scratch, size_t bytes);

/* Coordinated CST1: four pools, globals, lists, threads, actors, swarms,
 * components, effects, locations, CLK1 and HOB1. Requires the same map
 * and matching external state; not a complete campaign save. */
size_t halo_simulation_save(unsigned char *out, size_t capacity);
int halo_simulation_restore(const unsigned char *in, size_t bytes);

/* Original little-endian data_array slots. Keep guest addresses untouched. */
enum { HALO_DATUM_COUNTS = 44, HALO_DATUM_HEADER = 56 };
int halo_pool_capture(const struct chupa_datum_pool *pool, const struct chupa_datum_codec *codec,
                      void *slot, size_t size);
int halo_pool_stage(struct chupa_datum_pool *candidate, const struct chupa_datum_codec *codec,
                    const void *slot, size_t size);
void halo_pool_publish(void *context);

#endif
