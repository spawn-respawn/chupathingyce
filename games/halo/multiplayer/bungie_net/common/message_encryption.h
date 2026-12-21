/*
MESSAGE_ENCRYPTION.H

header included in hcex build.
*/

#ifndef __MESSAGE_ENCRYPTION_H
#define __MESSAGE_ENCRYPTION_H
#include <stdint.h>
#pragma once

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

/* ---------- prototypes/EXAMPLE.C */

/* ---------- globals */

/* ---------- public code */

void reversible_crypt(
	byte *data,
	int32_t data_size,
	byte const *key,
	int32_t key_size);
void tea_encipher(
	uint32_t const input[2],
	uint32_t output[2],
	int32_t const key[4]);
void tea_decipher(
	uint32_t const input[2],
	uint32_t output[2],
	int32_t const key[4]);
void message_encrypt(
	word *msgptr,
	uint32_t const key[2]);
void message_decrypt(
	word *msgptr,
	uint32_t const key[2]);

#endif // __MESSAGE_ENCRYPTION_H
