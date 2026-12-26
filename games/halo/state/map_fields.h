#ifndef HALO_MAP_FIELDS_H
#define HALO_MAP_FIELDS_H

#include "../../../engine/serialization/datum_checkpoint.h"
#include <stddef.h>
#include <string.h>

static inline int halo_fields_little_endian(void)
{
    const uint16_t one = 1;
    return *(const unsigned char *)&one == 1;
}

/* DPM1 carries the full handle separately. Field offsets are relative to
 * the payload after the generation. Register only fixed-width values,
 * never host links. A single declaration fixes order, size and both paths. */
struct halo_map_field { uint16_t offset, bytes; };

#define HALO_MAP_SIZE(T, member) + sizeof(((T *)0)->member)
#define HALO_MAP_FIELD(T, member) {offsetof(T, member)-2, sizeof(((T *)0)->member)},

/* A projected link slot holds a zero-extended handle, never a live pointer.
 * Little-endian encode takes the low four bytes; stage zeroes the high bytes. */
#define HALO_LINK_SIZE(T, member) + 4
#define HALO_LINK_FIELD(T, member) {offsetof(T, member)-2, 4},
#define HALO_NO_LINKS(F, T)
#define HALO_MAP_CODEC(name, id, T, fields) \
    HALO_MAP_LINK_CODEC(name, id, T, fields, HALO_NO_LINKS)
#define HALO_MAP_LINK_CODEC(name, id, T, fields, links) \
    static const struct halo_map_field name##_fields[] = {fields(HALO_MAP_FIELD, T) links(HALO_LINK_FIELD, T)}; \
    static int name##_encode(unsigned char *out, const unsigned char *in) \
    { \
        if (!halo_fields_little_endian()) return 0; \
        for (unsigned i = 0; i < sizeof(name##_fields)/sizeof(name##_fields[0]); ++i) { \
            const struct halo_map_field f = name##_fields[i]; \
            memcpy(out, in+f.offset, f.bytes); \
            out += f.bytes; \
        } \
        return 1; \
    } \
    static int name##_decode(unsigned char *out, const unsigned char *in) \
    { \
        if (!halo_fields_little_endian()) return 0; \
        /* chupa_datum_stage creates a zeroed row, including omitted fields. */ \
        for (unsigned i = 0; i < sizeof(name##_fields)/sizeof(name##_fields[0]); ++i) { \
            const struct halo_map_field f = name##_fields[i]; \
            memcpy(out+f.offset, in, f.bytes); \
            in += f.bytes; \
        } \
        return 1; \
    } \
    const struct chupa_datum_codec halo_##name##_codec = { \
        id, 0 fields(HALO_MAP_SIZE, T) links(HALO_LINK_SIZE, T), sizeof(T), name##_encode, name##_decode \
    };

#endif
