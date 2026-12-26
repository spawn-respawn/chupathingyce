#ifndef CHUPA_ENTITIES_HANDLE_H
#define CHUPA_ENTITIES_HANDLE_H

#include <stdint.h>

/* A slot and generation pair. Storage, validity and reserved values are
 * caller policy; this type does not keep an entity alive. */
static inline uint32_t chupa_entity_handle(uint16_t slot, uint16_t generation)
{
	return ((uint32_t)generation << 16) | slot;
}

static inline uint16_t chupa_entity_slot(uint32_t handle)
{
	return (uint16_t)handle;
}

static inline uint16_t chupa_entity_generation(uint32_t handle)
{
	return (uint16_t)(handle >> 16);
}

#endif
