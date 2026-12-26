#ifdef CHUPA_BLOOD_SERIALIZATION
#include "schema.h"
#include "blood_abi.h"

int chupa_schema_encode(const struct chupa_schema *schema, unsigned char *wire,
                        const unsigned char *record)
{
    if (!wire || !record || !schema) return 0;
    return chupa_blood_serialization_schema_encode(
        schema->fields, schema->count, schema->count, schema->record_bytes, schema->wire_bytes,
        record, schema->record_bytes, wire, schema->wire_bytes);
}

int chupa_schema_decode(const struct chupa_schema *schema, unsigned char *record,
                        const unsigned char *wire)
{
    if (!wire || !record || !schema) return 0;
    return chupa_blood_serialization_schema_decode(
        schema->fields, schema->count, schema->count, schema->record_bytes, schema->wire_bytes,
        wire, schema->wire_bytes, record, schema->record_bytes);
}

#else
#include "schema.h"
#include "../../port/linux/game/content_bytes.h"

static int valid(const struct chupa_schema *schema)
{
    if (!schema || !schema->fields || !schema->count) return 0;
    size_t bytes = 0;
    for (unsigned i = 0; i < schema->count; ++i) {
        const struct chupa_field f = schema->fields[i];
        if ((f.width != 1 && f.width != 2 && f.width != 4) ||
            f.offset + f.width > schema->record_bytes) return 0;
        bytes += f.width;
    }
    return bytes == schema->wire_bytes;
}

int chupa_schema_encode(const struct chupa_schema *schema, unsigned char *wire,
                        const unsigned char *record)
{
    if (!wire || !record || !valid(schema)) return 0;
    for (unsigned i = 0; i < schema->count; ++i) {
        const struct chupa_field f = schema->fields[i];
        const unsigned char *src = record + f.offset;
        uint32_t bits = f.width == 1 ? *src : f.width == 2 ? (uint16_t)content_s16(src) : content_u32(src);
        for (unsigned j = 0; j < f.width; ++j) *wire++ = (unsigned char)(bits >> (8 * j));
    }
    return 1;
}

int chupa_schema_decode(const struct chupa_schema *schema, unsigned char *record,
                        const unsigned char *wire)
{
    if (!wire || !record || !valid(schema)) return 0;
    for (unsigned i = 0; i < schema->count; ++i) {
        const struct chupa_field f = schema->fields[i];
        unsigned char *dst = record + f.offset;
        if (f.width == 1) *dst = *wire;
        else if (f.width == 2) {
            uint16_t bits = content_u16le(wire);
            memcpy(dst, &bits, sizeof(bits));
        } else {
            uint32_t bits = content_u32le(wire);
            memcpy(dst, &bits, sizeof(bits));
        }
        wire += f.width;
    }
    return 1;
}
#endif
