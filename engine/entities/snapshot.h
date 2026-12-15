#ifndef CHUPA_ENTITIES_SNAPSHOT_H
#define CHUPA_ENTITIES_SNAPSHOT_H

#include "handle.h"

/* One complete presentation frame, in caller-selected world units. No game
 * addresses or GPU resources. Handle includes both slot and generation. */
struct chupa_entity_snapshot {
    uint32_t handle, definition;
    float world[16]; /* column-major local-to-world transform */
};

/* Caller preassigns a definition to each presentation slot and zeroes the
 * other fields. source is 1 + the current snapshot index, or 0 when hidden.
 * Reset slots on level changes. Each frame replaces all prior visibility. */
enum { CHUPA_ENTITY_BATCH_LIMIT = 256 };
struct chupa_entity_binding {
    uint32_t definition, handle, source;
};

/* Retain matching identities before assigning new ones. No allocations.
 * On duplicate simulation slots, nonfinite transforms, or insufficient
 * matching capacity, return 0 without changing any binding. */
int chupa_entity_bind(struct chupa_entity_binding *slots, uint32_t capacity,
                      const struct chupa_entity_snapshot *frame, uint32_t count);

#endif
