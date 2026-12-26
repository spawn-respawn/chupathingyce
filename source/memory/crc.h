/*
CRC.H

header included in hcex build.
*/

#ifndef __CRC_H
#define __CRC_H
#include <stdint.h>
#pragma once

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

/* ---------- prototypes/CRC.C */

void crc_new(
	uint32_t *crc_reference);
void crc_checksum_buffer(
	uint32_t *crc_reference,
	void const *buffer,
	int32_t buffer_size);

/* ---------- globals */

/* ---------- public code */

#endif // __CRC_H
