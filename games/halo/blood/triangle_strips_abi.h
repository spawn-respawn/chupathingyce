#ifndef CHUPA_HALO_TRIANGLE_STRIPS_ABI_H
#define CHUPA_HALO_TRIANGLE_STRIPS_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* C ABI for Halo's triangle strip iterator. Layout matches
 * struct triangle_strip_iterator in games/halo/render/triangle_strips.h on
 * LP64 (pointer stored as uint64_t, boolean/char as bytes). */
struct chupa_halo_triangle_strip_iterator {
    int16_t strip_count;
    int16_t vertex_count;
    uint64_t triangle_strip_vertex_indices;
    uint8_t reverse_winding;
    uint8_t signature;
};

enum {
    CHUPA_HALO_TRIANGLE_STRIP_SIGNATURE = 115,
};

void chupa_blood_halo_triangle_strip_iterator_new(
    struct chupa_halo_triangle_strip_iterator *iterator, size_t iterator_len,
    uint64_t triangle_strip_vertex_indices, int16_t strip_count);

bool chupa_blood_halo_triangle_strip_iterator_get_triangle(
    struct chupa_halo_triangle_strip_iterator *iterator, size_t iterator_len,
    uint16_t *vertices, size_t vertices_len);

#endif
