#ifndef CHUPA_HOST_CATALOG_H
#define CHUPA_HOST_CATALOG_H

#include <stdbool.h>
#include <stddef.h>

enum world_kind { WORLD_SECTION, WORLD_GLB, WORLD_CBSP, WORLD_SPAWNS, WORLD_OBJECTS, WORLD_HULLS };
struct world_resource {
    enum world_kind kind;
    const char *id;
    const unsigned char *data;
    size_t size;
    size_t materials;
};

/* Views expire when visit returns. A later failure can follow earlier visits;
 * discard staged results unless the entire load succeeds. */
typedef bool (*world_visit)(void *context, const struct world_resource *resource);
bool world_load(const char *directory, const char *world, world_visit visit, void *context);

#endif
