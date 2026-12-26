#ifndef CHUPA_SCALAR_SCHEMA_H
#define CHUPA_SCALAR_SCHEMA_H

#include <stddef.h>
#include <stdint.h>

/* Trusted schema for explicit scalar projections, not arbitrary structs.
 * Record offsets are relative to the supplied payload. Wire fields are
 * packed in declaration order. The wire and record spans must be disjoint. */
struct chupa_field { uint16_t offset; uint8_t width; };

struct chupa_schema {
    const struct chupa_field *fields;
    uint16_t count, record_bytes, wire_bytes;
};

int chupa_schema_encode(const struct chupa_schema *schema, unsigned char *wire,
                        const unsigned char *record);
int chupa_schema_decode(const struct chupa_schema *schema, unsigned char *record,
                        const unsigned char *wire);

#endif
