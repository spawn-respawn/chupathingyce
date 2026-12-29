/*
MESSAGE_ENCRYPTION.C

symbols in this file:
0006EE40 0050:
	_reversible_crypt (0000)
0006EE90 0090:
	_tea_encipher (0000)
0006EF20 0090:
	_tea_decipher (0000)
0006EFB0 0100:
	_message_encrypt (0000)
0006F0B0 0100:
	_message_decrypt (0000)
0025579C 0030:
	??_C@_0DA@EDCJMCDB@?$CI0?$DM?$DNflags?$CJ?5?$CG?$CG?5?$CI?$CIflags?$CJ?$DM?$DNMESSAGE_@ (0000)
002557CC 000e:
	??_C@_0O@IIKLGMGM@msgptr?5?$CG?$CG?5key?$AA@ (0000)
002557DC 0036:
	??_C@_0DG@HFDJMHM@c?3?2halo?2SOURCE?2bungie_net?2common@ (0000)
*/

/* ---------- headers */

#include "cseries/cseries.h"

#include "bungie_net/common/message_encryption.h"
#include "bungie_net/common/message_header.h"

/* ---------- constants */

enum
{
	MESSAGE_ENCRYPTED_FLAG = FLAG(0),
	TEA_ROUND_COUNT = 32,
	TEA_BLOCK_SIZE = 8,
};

/* ---------- macros */

/* ---------- structures */

union message_header_value
{
	word value;
	struct
	{
		word flags : 2;
		word type : 2;
		word message_size : 12;
	} fields;
};

/* ---------- prototypes */

/* ---------- globals */

/* ---------- public code */

void reversible_crypt(
	byte *data,
	int32_t data_size,
	byte const *key,
	int32_t key_size)
{
	int32_t data_index;
	int32_t key_index;
	int32_t key_step;

	data_index = 0;
	key_index = 0;
	key_step = 1;
	while (data_index < data_size)
	{
		data[data_index] = ~(data[data_index] ^ key[key_index]);
		key_index += key_step;
		data_index++;
		if (key_index == key_size || key_index < 0)
		{
			key_step = -key_step;
			key_index += key_step;
		}
	}

	return;
}

void tea_encipher(
	uint32_t const input[2],
	uint32_t output[2],
	int32_t const key[4])
{
	uint32_t value0;
	uint32_t value1;
	int32_t sum;
	uint32_t rounds;
	int32_t key0;
	int32_t key1;
	int32_t key2;
	int32_t key3;

	value0 = input[0];
	value1 = input[1];
	sum = 0;
	rounds = TEA_ROUND_COUNT;
	key0 = key[0];
	key1 = key[1];
	key2 = key[2];
	key3 = key[3];
	do
	{
		sum += 0x9E3779B9;
		value0 += ((value1 >> 5) + key1) ^ (value1 * 0x10 + key0) ^ (value1 + sum);
		value1 += ((value0 >> 5) + key3) ^ (value0 * 0x10 + key2) ^ (value0 + sum);
	}
	while (--rounds);
	output[0] = value0;
	output[1] = value1;

	return;
}

void tea_decipher(
	uint32_t const input[2],
	uint32_t output[2],
	int32_t const key[4])
{
	uint32_t value0;
	uint32_t value1;
	int32_t sum;
	uint32_t rounds;
	int32_t key0;
	int32_t key1;
	int32_t key2;
	int32_t key3;

	value0 = input[0];
	value1 = input[1];
	sum = 0xC6EF3720;
	rounds = TEA_ROUND_COUNT;
	key0 = key[0];
	key1 = key[1];
	key2 = key[2];
	key3 = key[3];
	do
	{
		value1 -= ((value0 >> 5) + key3) ^ (value0 * 0x10 + key2) ^ (value0 + sum);
		value0 -= ((value1 >> 5) + key1) ^ (value1 * 0x10 + key0) ^ (value1 + sum);
		sum -= 0x9E3779B9;
	}
	while (--rounds);
	output[0] = value0;
	output[1] = value1;

	return;
}

void message_encrypt(
	word *msgptr,
	uint32_t const key[2])
{
	union message_header_value header;
	word message_size;
	word flags;
	word block_count;
	short remainder_size;
	word *cursor;
	int32_t key_copy[4];
	uint32_t block_index;

	match_assert("c:\\halo\\SOURCE\\bungie_net\\common\\message_encryption.c", 31, msgptr && key);
	header.value = *msgptr;
	flags = header.fields.flags;
	message_size = header.fields.message_size;
	if (!TEST_FLAG(flags, 0))
	{
		block_count = (message_size - sizeof(word)) >> 3;
		remainder_size = (message_size - sizeof(word)) & 7;
		cursor = msgptr + 1;
		key_copy[0] = key_copy[2] = key[0];
		key_copy[1] = key_copy[3] = key[1];
		if (block_count)
		{
			block_index = block_count;
			do
			{
				tea_encipher((uint32_t *)cursor, (uint32_t *)cursor, key_copy);
				cursor += TEA_BLOCK_SIZE / sizeof(word);
			}
			while (--block_index);
		}
		if (remainder_size)
		{
			reversible_crypt((byte *)cursor, (short)remainder_size, (byte const *)key, sizeof(uint32_t) * 2);
		}
		flags |= MESSAGE_ENCRYPTED_FLAG;
		match_assert("c:\\halo\\SOURCE\\bungie_net\\common\\message_encryption.c", 76, (0<=flags) && ((flags)<=MESSAGE_FLAG_BITS_MASK));
		*msgptr = (*msgptr & ~MESSAGE_FLAG_BITS_MASK) | flags;
	}

	return;
}

void message_decrypt(
	word *msgptr,
	uint32_t const key[2])
{
	union message_header_value header;
	word message_size;
	word flags;
	word block_count;
	short remainder_size;
	word *cursor;
	int32_t key_copy[4];
	uint32_t block_index;

	match_assert("c:\\halo\\SOURCE\\bungie_net\\common\\message_encryption.c", 88, msgptr && key);
	header.value = *msgptr;
	flags = header.fields.flags;
	message_size = header.fields.message_size;
	if (TEST_FLAG(flags, 0))
	{
		block_count = (message_size - sizeof(word)) >> 3;
		remainder_size = (message_size - sizeof(word)) & 7;
		cursor = msgptr + 1;
		key_copy[0] = key_copy[2] = key[0];
		key_copy[1] = key_copy[3] = key[1];
		if (block_count)
		{
			block_index = block_count;
			do
			{
				tea_decipher((uint32_t *)cursor, (uint32_t *)cursor, key_copy);
				cursor += TEA_BLOCK_SIZE / sizeof(word);
			}
			while (--block_index);
		}
		if (remainder_size)
		{
			reversible_crypt((byte *)cursor, (short)remainder_size, (byte const *)key, sizeof(uint32_t) * 2);
		}
		flags &= ~MESSAGE_ENCRYPTED_FLAG;
		match_assert("c:\\halo\\SOURCE\\bungie_net\\common\\message_encryption.c", 131, (0<=flags) && ((flags)<=MESSAGE_FLAG_BITS_MASK));
		*msgptr = (*msgptr & ~MESSAGE_FLAG_BITS_MASK) | flags;
	}

	return;
}

/* ---------- private code */
