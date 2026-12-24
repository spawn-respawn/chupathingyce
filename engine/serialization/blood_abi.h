#ifndef CHUPA_SERIALIZATION_BLOOD_ABI_H
#define CHUPA_SERIALIZATION_BLOOD_ABI_H

#include "schema.h"

#ifdef __cplusplus // NOLINT(no-reserved-identifiers): standard C++ linkage macro
extern "C" {
#endif

int chupa_blood_serialization_schema_encode(const struct chupa_field *fields, size_t fields_len,
    uint32_t count, uint32_t record_bytes, uint32_t wire_bytes,
    const unsigned char *record, size_t record_len,
    unsigned char *wire, size_t wire_len);
int chupa_blood_serialization_schema_decode(const struct chupa_field *fields, size_t fields_len,
    uint32_t count, uint32_t record_bytes, uint32_t wire_bytes,
    const unsigned char *wire, size_t wire_len,
    unsigned char *record, size_t record_len);

#ifdef __cplusplus // NOLINT(no-reserved-identifiers): standard C++ linkage macro
}
#endif

#endif
