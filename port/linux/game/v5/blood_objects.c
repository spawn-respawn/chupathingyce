#include "blood_objects.h"
#include <stdlib.h>

#ifdef CHUPA_BLOOD_OBJECTS
#include "object_schema.inc"

extern uint64_t chupa_blood_halo_objects_catalog_wrap(
    const unsigned char *tags, size_t tags_bytes,
    const unsigned char *schema, size_t schema_bytes,
    const unsigned char *digest, size_t digest_bytes,
    unsigned char *out, size_t out_bytes);

bool halo_objects_catalog(const unsigned char *tags, size_t tags_bytes,
                          const unsigned char *source_sha256, size_t digest_bytes,
                          void **out, uint64_t *out_bytes)
{
    if (!out || !out_bytes || !tags || !source_sha256 || digest_bytes != 32) return false;
    *out = NULL;
    *out_bytes = 0;
    uint64_t bytes = chupa_blood_halo_objects_catalog_wrap(tags, tags_bytes,
        chupa_object_schema, sizeof(chupa_object_schema),
        source_sha256, digest_bytes, NULL, 0);
    if (!bytes || bytes == UINT64_MAX || bytes > SIZE_MAX) return false;
    unsigned char *data = malloc((size_t)bytes);
    if (!data) return false;
    uint64_t written = chupa_blood_halo_objects_catalog_wrap(tags, tags_bytes,
        chupa_object_schema, sizeof(chupa_object_schema),
        source_sha256, digest_bytes, data, (size_t)bytes);
    if (written != bytes) { free(data); return false; }
    *out = data;
    *out_bytes = bytes;
    return true;
}
#else
bool halo_objects_catalog(const unsigned char *tags, size_t tags_bytes,
                          const unsigned char *source_sha256, size_t digest_bytes,
                          void **out, uint64_t *out_bytes)
{
    (void)tags; (void)tags_bytes; (void)source_sha256; (void)digest_bytes;
    if (out) *out = NULL;
    if (out_bytes) *out_bytes = 0;
    return false;
}
#endif
