/*
HASHTABLE.C

symbols in this file:
0010B070 0100:
	_hashtable_new (0000)
0010B170 0010:
	_hashtable_set_user_data (0000)
0010B180 00a0:
	_hashtable_delete (0000)
0010B220 0050:
	_default_hash_function (0000)
0010B270 0120:
	_code_0010b270 (0000)
0010B390 00b0:
	_hashtable_get (0000)
0010B440 01f0:
	_hashtable_remove (0000)
0010B630 00a0:
	_code_0010b630 (0000)
0010B6D0 0240:
	_hashtable_grow (0000)
0010B910 00c0:
	_hashtable_put (0000)
0027DB74 0020:
	??_C@_0CA@EAIKHNMM@load_factor?$DO0?5?$CG?$CG?5load_factor?$DM?$DN1?$AA@ (0000)
0027DB94 000b:
	??_C@_0L@LMBHJBKN@key_size?$DO0?$AA@ (0000)
0027DBA0 0006:
	??_C@_05LCLENNFI@table?$AA@ (0000)
0027DBA8 0022:
	??_C@_0CC@GCDECDDH@c?3?2halo?2SOURCE?2memory?2hashtable?4@ (0000)
0027DBCC 0017:
	??_C@_0BH@CIIOJKNJ@hashtable_valid?$CItable?$CJ?$AA@ (0000)
0027DBE4 001e:
	??_C@_0BO@PNMEFFDL@removing?5key?5not?5in?5hashtable?$AA@ (0000)
0027DC04 0021:
	??_C@_0CB@FCCGJANJ@putting?5key?5already?5in?5hashtable@ (0000)
0027DC28 002c:
	??_C@_0CM@FCICEOBE@table?9?$DOcapacity_bits?$CLgrowth_bits@ (0000)
0027DC54 000e:
	??_C@_0O@LDIFINGJ@growth_bits?$DO0?$AA@ (0000)
00309E5C 001e:
	_default_hash_polynomial (0000)
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/hashtable.h"
#include "../../engine/memory/hash_probe.h"

/* ---------- constants */

/* ---------- macros */

#define hashtable_valid(table) \
	((table) && \
	(table)->key_size>0 && \
	(table)->element_size>0 && \
	(table)->load_factor>0 && \
	(table)->load_factor<=1 && \
	((table)->capacity_bits==NONE || \
	(1<<(table)->capacity_bits)==(table)->elements.count))

/* ---------- structures */

/* ---------- prototypes */

short default_hash_function(
	const void *key,
	unsigned long key_size);
static enum chupa_hash_result hashtable_search(
	struct hashtable *table,
	const void *key,
	short *element_index);
static void *hashtable_capacious_put(
	struct hashtable *table,
	const void *key);

/* ---------- globals */

short default_hash_polynomial[] =
{
	3, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59
};

/* ---------- public code */

void hashtable_new(
	struct hashtable *table,
	short key_size,
	short element_size,
	real load_factor,
	hashtable_hash_function hash_function,
	hashtable_compare_function compare_function)
{
	match_assert("c:\\halo\\SOURCE\\memory\\hashtable.c", 41, table);
	match_assert("c:\\halo\\SOURCE\\memory\\hashtable.c", 42, key_size>0);
	match_assert("c:\\halo\\SOURCE\\memory\\hashtable.c", 43, element_size>0);
	match_assert("c:\\halo\\SOURCE\\memory\\hashtable.c", 44, load_factor>0 && load_factor<=1);

	table->key_size = key_size;
	table->element_size = element_size;
	table->count = 0;
	table->capacity_bits = NONE;
	table->load_factor = load_factor;
	table->hash_function = hash_function;
	table->compare_function = compare_function;
	dynamic_array_new(&table->elements, key_size + element_size);
	table->used_slots = NULL;

	return;
}

void hashtable_set_user_data(
	struct hashtable *table,
	void *user_data)
{
	table->user_data = user_data;

	return;
}

void hashtable_delete(
	struct hashtable *table)
{
	match_assert("c:\\halo\\SOURCE\\memory\\hashtable.c", 110, hashtable_valid(table));

	dynamic_array_delete(&table->elements);
	if (table->used_slots)
		match_free("c:\\halo\\SOURCE\\memory\\hashtable.c", 116, table->used_slots);

	return;
}

short default_hash_function(
	const void *key,
	unsigned long key_size)
{
	short hash = 0;
	short polynomial_index = 0;
	const byte *key_byte;

	if (polynomial_index < key_size)
	{
		key_byte = key;
		do
		{
			if (polynomial_index == NUMBEROF(default_hash_polynomial))
			{
				polynomial_index = 0;
				key_size -= NUMBEROF(default_hash_polynomial);
			}

			hash += default_hash_polynomial[polynomial_index] * (short)*key_byte;
			polynomial_index++;
			key_byte++;
		}
		while (polynomial_index < key_size);
	}

	return hash;
}

void *hashtable_get(
	struct hashtable *table,
	const void *key)
{
	void *result = NULL;
	short element_index;

	match_assert("c:\\halo\\SOURCE\\memory\\hashtable.c", 77, hashtable_valid(table));
	if (table->count && hashtable_search(table, key, &element_index) == CHUPA_HASH_FOUND)
	{
		result = (byte *)dynamic_array_get_element(
			&table->elements,
			element_index,
			table->elements.element_size) + table->key_size;
	}

	return result;
}

void hashtable_remove(
	struct hashtable *table,
	const void *key)
{
	short empty_index;
	short element_index;
	short home_index;
	long hash;
	void *element;
	short visited;

	match_assert("c:\\halo\\SOURCE\\memory\\hashtable.c", 195, hashtable_valid(table));
	match_assert("c:\\halo\\SOURCE\\memory\\hashtable.c", 196, key);

	if (hashtable_search(table, key, &empty_index) == CHUPA_HASH_FOUND)
	{
		element_index = (empty_index + 1) & (table->elements.count - 1);
		for (visited = 1; visited < table->elements.count &&
			BIT_VECTOR_TEST_FLAG(table->used_slots, element_index); ++visited)
		{
			element = dynamic_array_get_element(
				&table->elements,
				element_index,
				table->elements.element_size);
			if (table->hash_function)
			{
				hash = table->hash_function(table->user_data, element);
			}
			else
			{
				hash = default_hash_function(element, table->key_size);
			}

			home_index = hash & (table->elements.count - 1);
			if (chupa_hash_should_backshift((size_t)table->elements.count - 1,
				(size_t)home_index, (size_t)element_index, (size_t)empty_index))
			{
				csmemcpy(
					dynamic_array_get_element(
						&table->elements,
						empty_index,
						table->elements.element_size),
					dynamic_array_get_element(
						&table->elements,
						element_index,
						table->elements.element_size),
					table->elements.element_size);
				empty_index = element_index;
			}

			element_index = (element_index + 1) & (table->elements.count - 1);
		}

		BIT_VECTOR_SET_FLAG(table->used_slots, empty_index, FALSE);
		--table->count;
	}
	else
	{
		match_vassert(
			"c:\\halo\\SOURCE\\memory\\hashtable.c",
			225,
			FALSE,
			"removing key not in hashtable");
	}

	return;
}

boolean hashtable_grow(
	struct hashtable *table,
	short growth_bits)
{
	short old_capacity_bits = table->capacity_bits;
	short old_count = table->count;
	unsigned long *old_used_slots = table->used_slots;
	struct dynamic_array old_elements = table->elements;
	short old_element_index;
	short new_count;
	void *old_element;

	match_assert("c:\\halo\\SOURCE\\memory\\hashtable.c", 134, hashtable_valid(table));
	match_assert("c:\\halo\\SOURCE\\memory\\hashtable.c", 135, growth_bits>0);
	match_assert(
		"c:\\halo\\SOURCE\\memory\\hashtable.c",
		136,
		table->capacity_bits+growth_bits<SHORT_BITS);

	table->capacity_bits += growth_bits;
	new_count = 1<<table->capacity_bits;
	table->count = 0;
	table->used_slots = match_malloc(
		"c:\\halo\\SOURCE\\memory\\hashtable.c",
		143,
		BIT_VECTOR_SIZE_IN_BYTES(new_count));
	if (table->used_slots)
	{
		dynamic_array_new(&table->elements, table->elements.element_size);
		if (dynamic_array_resize(&table->elements, new_count))
		{
			csmemset(table->used_slots, 0, BIT_VECTOR_SIZE_IN_BYTES(new_count));
			for (old_element_index = 0;
				old_element_index<old_elements.count;
				old_element_index++)
			{
				if (BIT_VECTOR_TEST_FLAG(old_used_slots, old_element_index))
				{
					old_element = dynamic_array_get_element(
						&old_elements,
						old_element_index,
						old_elements.element_size);
					csmemcpy(
						hashtable_capacious_put(table, old_element),
						(byte *)old_element+table->key_size,
						table->element_size);
				}
			}

			if (old_used_slots)
			{
				match_free(
					"c:\\halo\\SOURCE\\memory\\hashtable.c",
					168,
					old_used_slots);
			}
			dynamic_array_delete(&old_elements);

			return TRUE;
		}

		match_free(
			"c:\\halo\\SOURCE\\memory\\hashtable.c",
			176,
			table->used_slots);
	}

	table->capacity_bits = old_capacity_bits;
	table->count = old_count;
	table->used_slots = old_used_slots;
	table->elements = old_elements;

	return FALSE;
}

void *hashtable_put(
	struct hashtable *table,
	const void *key)
{
	match_assert("c:\\halo\\SOURCE\\memory\\hashtable.c", 93, hashtable_valid(table));
	if ((table->capacity_bits == NONE ||
		table->count >= table->elements.count * table->load_factor) &&
		!hashtable_grow(table, 1 + (table->capacity_bits == NONE)))
	{
		return NULL;
	}

	return hashtable_capacious_put(table, key);
}

/* ---------- private code */

struct hashtable_probe_context
{
	struct hashtable *table;
	const void *key;
};

static enum chupa_hash_slot hashtable_inspect_slot(void *context, size_t index)
{
	struct hashtable_probe_context *probe = context;
	struct hashtable *table = probe->table;
	if (!BIT_VECTOR_TEST_FLAG(table->used_slots, index))
		return CHUPA_HASH_EMPTY;

	const void *element = dynamic_array_get_element(&table->elements, (short)index, table->elements.element_size);
	boolean equal = table->compare_function ?
		table->compare_function(table->user_data, element, probe->key) :
		!csmemcmp(element, probe->key, table->key_size);
	return equal ? CHUPA_HASH_MATCH : CHUPA_HASH_OCCUPIED;
}

static enum chupa_hash_result hashtable_search(
	struct hashtable *table,
	const void *key,
	short *element_index_reference)
{
	struct hashtable_probe_context probe = {table, key};
	long hash = table->hash_function ?
		table->hash_function(table->user_data, key) : default_hash_function(key, table->key_size);
	size_t index = 0;
	enum chupa_hash_result result = chupa_hash_probe((size_t)table->elements.count,
		(size_t)hash, hashtable_inspect_slot, &probe, &index);
	if (result != CHUPA_HASH_FULL)
		*element_index_reference = (short)index;
	return result;
}

static void *hashtable_capacious_put(
	struct hashtable *table,
	const void *key)
{
	short element_index;
	void *element;
	void *result = NULL;

	enum chupa_hash_result search = hashtable_search(table, key, &element_index);
	if (search == CHUPA_HASH_FOUND)
	{
		match_vassert(
			"c:\\halo\\SOURCE\\memory\\hashtable.c",
			241,
			FALSE,
			"putting key already in hashtable");
	}
	else if (search == CHUPA_HASH_VACANT)
	{
		element = dynamic_array_get_element(
			&table->elements,
			element_index,
			table->elements.element_size);
		csmemcpy(element, key, table->key_size);
		BIT_VECTOR_SET_FLAG(table->used_slots, element_index, TRUE);
		result = (byte *)element + table->key_size;
		table->count++;
	}

	return result;
}
