#ifndef CHUPA_WORLD_GROUND_H
#define CHUPA_WORLD_GROUND_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct ground_probe {
    double x, y, z;
    bool hit;
    double height;
    uint32_t surface;
    int material;
};

/* Accumulate the highest upward-facing polygon at or below the source-space point.
 * Returns false on malformed geometry; discard the probe on failure. */
bool ground_query(const unsigned char *data, size_t size, struct ground_probe *probe);
#endif
