#ifndef HALO_V5_BLOOD_OBJECTS_H
#define HALO_V5_BLOOD_OBJECTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Full offline object-schema catalog (all named fields, dependencies and
 * node-local CBSP digests) for the supplied v5 tag bank. The source digest is
 * the SHA-256 of the original packed Xbox map. */
bool halo_objects_catalog(const unsigned char *tags, size_t tags_bytes,
                          const unsigned char *source_sha256, size_t digest_bytes,
                          void **out, uint64_t *out_bytes);

#endif
