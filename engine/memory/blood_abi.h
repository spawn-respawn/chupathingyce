#ifndef CHUPA_MEMORY_BLOOD_ABI_H
#define CHUPA_MEMORY_BLOOD_ABI_H
#include <stddef.h>
#include <stdint.h>
uint32_t chupa_blood_memory_hash_probe(uint64_t capacity, uint64_t hash,
    uint64_t callback, uint64_t context, uint64_t *index, size_t index_len);
uint32_t chupa_blood_memory_hash_should_backshift(uint64_t mask, uint64_t home,
    uint64_t slot, uint64_t hole);
#endif
