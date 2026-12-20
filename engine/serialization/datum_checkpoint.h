#ifndef CHUPA_DATUM_CHECKPOINT_H
#define CHUPA_DATUM_CHECKPOINT_H

#include "../entities/datum.h"

/* DPM1: little-endian allocator state, ascending full handles and fixed-size
 * logical payloads. Codecs own the schema and must not persist host pointers.
 * Payload starts immediately after the two-byte generation. A decoder must
 * not publish side effects: later rows can still fail validation. */
struct chupa_datum_codec {
    uint32_t schema, bytes, stride; /* wire bytes and required native record stride */
    int (*encode)(unsigned char *wire, const unsigned char *payload);
    int (*decode)(unsigned char *payload, const unsigned char *wire);
};

/* Returns bytes written or zero. Wire storage must not overlap the pool. */
size_t chupa_datum_save(const struct chupa_datum_pool *pool, const struct chupa_datum_codec *codec,
                        unsigned char *wire, size_t capacity);
/* Decode directly into an initialized, isolated candidate. Failure may leave
 * partial state; never use this on a live pool. */
int chupa_datum_stage(struct chupa_datum_pool *candidate, const struct chupa_datum_codec *codec,
                      const unsigned char *wire, size_t length);
/* A distinct, non-overlapping scratch buffer of capacity*stride bytes is
 * required. Failure leaves the live pool untouched. Restore at a tick barrier. */
int chupa_datum_restore(struct chupa_datum_pool *pool, const struct chupa_datum_codec *codec,
                        const unsigned char *wire, size_t length, void *scratch, size_t bytes);

#endif
