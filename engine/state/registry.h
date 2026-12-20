#ifndef CHUPA_STATE_REGISTRY_H
#define CHUPA_STATE_REGISTRY_H

#include <stddef.h>
#include <stdint.h>

/* Caller-owned, immutable registration table. All regions required. Each
 * context owns disjoint live and candidate storage. Stage may only change
 * candidates; publish cannot fail. Keep contexts and storage stable until
 * publication at the same tick barrier. Never alias input/output with state. */
struct chupa_region {
    uint32_t id, version;
    void *context;
    /* NULL for externally captured, restore-only legacy spans. */
    size_t (*save)(void *context, unsigned char *out, size_t capacity);
    int (*stage)(void *context, const unsigned char *in, size_t bytes);
    void (*publish)(void *context);
};

struct chupa_state {
    const struct chupa_region *regions;
    size_t count;
    int ready;
    /* Optional cross-region checks, after all candidates decode and before
     * any publication. Install after init. Must not mutate live state. */
    int (*validate)(const void *context);
    const void *validation_context;
};

struct chupa_region_view {
    uint32_t id, version;
    const unsigned char *data;
    size_t bytes;
};

enum { CHUPA_STATE_LIMIT = 256 };

int chupa_state_init(struct chupa_state *state, const struct chupa_region *regions, size_t count);
/* For legacy containers with externally validated slot locations. */
int chupa_state_stage(struct chupa_state *state, const struct chupa_region_view *views, size_t count);
int chupa_state_publish(struct chupa_state *state);

/* CST1: magic, then (id,version,length,payload) per region, then CRC32.
 * All integers are little-endian u32. Discard output on save failure. */
size_t chupa_state_save(const struct chupa_state *state, unsigned char *out, size_t capacity);
int chupa_state_restore(struct chupa_state *state, const unsigned char *in, size_t bytes);

#endif
