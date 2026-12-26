#ifndef CHUPA_OBJECT_CATALOG_H
#define CHUPA_OBJECT_CATALOG_H

#include "chupa_library.h"
#include "../../../../source/objects/definition_values.h"

/* Copy the common v5 object fields once per level. No tag data is borrowed. */
int object_catalog_open(const unsigned char *data, uint32_t bytes);
void object_catalog_close(void);
uint32_t object_catalog_bytes(void);

#endif
