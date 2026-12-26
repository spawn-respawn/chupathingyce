#ifndef CHUPA_BSP_CATALOG_H
#define CHUPA_BSP_CATALOG_H

#include "chupa_library.h"

/* Borrow the verified structure bytes until close. The tag directory and
 * section-relative addresses are needed only during open. */
int bsp_catalog_open(const unsigned char *tags, uint32_t tag_bytes, const unsigned char *structures,
                     uint32_t structure_bytes, uint32_t bank_start);
void bsp_catalog_close(void);

#endif
