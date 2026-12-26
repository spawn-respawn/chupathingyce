#ifndef CHUPA_MODEL_CATALOG_H
#define CHUPA_MODEL_CATALOG_H

#include "chupa_library.h"

/* The shell owns one open level. Borrow its verified tag bytes until close.
 * A failed open publishes no partial catalog. */
int model_catalog_open(const unsigned char *tags, uint32_t bytes);
void model_catalog_close(void);

#endif
