/*
CRC.C

symbols in this file:
001088D0 0010:
	_crc_new (0000)
001088E0 0040:
	_build_crc_table (0000)
00108920 0080:
	_crc_checksum_buffer (0000)
0027D2E4 000f:
	??_C@_0P@JPGOHOCM@buffer_size?$DO?$DN0?$AA@ (0000)
0027D2F4 001c:
	??_C@_0BM@FPJPBIIF@c?3?2halo?2SOURCE?2memory?2crc?4c?$AA@ (0000)
00456220 0401:
	_crc_globals (0000)
*/

/* ---------- headers */

#include "cseries.h"
#include "memory/crc.h"
#include "serialization/crc32.h"

/* ---------- public code */

void crc_new(
	unsigned long *crc_reference)
{
	*crc_reference = chupa_crc32_begin();
}

void crc_checksum_buffer(
	unsigned long *crc_reference,
	void const *buffer,
	long buffer_size)
{
	match_assert("c:\\halo\\SOURCE\\memory\\crc.c", 42, buffer_size>=0);

	if (buffer_size > 0)
		*crc_reference = chupa_crc32_update((uint32_t)*crc_reference, buffer, (size_t)buffer_size);
}

/* ---------- private code */
