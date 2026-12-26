/*
REFERENCE_LISTS.H

file has inline function assertions.
*/

#ifndef __REFERENCE_LISTS_H
#define __REFERENCE_LISTS_H
#include <stdint.h>
#pragma once

/* ---------- headers */

#include "../memory/data.h"
#include "../saved games/game_state.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

struct data_reference
{
	short identifier;
	word pad;
	int32_t datum_index;
	int32_t next_reference_index;
};

/* ---------- prototypes/EXAMPLE.C */

/* ---------- prototypes/CLUSTER_PARTITIONS.C */

/* port: a full list's warning, once a map (cluster_partitions.c) */
void reference_list_port_full(struct data_array *array);
void reference_list_port_report(struct data_array *array);

/* ---------- globals */

/* ---------- public code */

__inline struct data_array *reference_list_new(
	const char *name,
	short maximum_count)
{
	char buffer[256];

	sprintf(buffer, "%s reference", name);
	return game_state_data_new(buffer, maximum_count, sizeof(struct data_reference));
}

__inline int32_t reference_list_get_next_datum_index(
	struct data_array *array,
	int32_t *reference_index)
{
	int32_t result;
	struct data_reference *reference;

	if (*reference_index!=NONE)
	{
		reference = (struct data_reference *)datum_get(array, *reference_index);
		*reference_index = reference->next_reference_index;
		result = reference->datum_index;
	}
	else
	{
		result = NONE;
	}

	return result;
}

__inline void reference_list_add(
	struct data_array *array,
	int32_t *first_reference_index,
	int32_t datum_index)
{
	int32_t reference_index = datum_new(array);

	if (reference_index!=NONE)
	{
		struct data_reference *reference = (struct data_reference*)datum_get(array, reference_index);
		reference->datum_index = datum_index;
		reference->next_reference_index = *first_reference_index;
		*first_reference_index = reference_index;
	}
	else
	{
		/* port: once a map, the rest counted (reference_list_port_full) */
		reference_list_port_full(array);
	}

	return;
}

__inline void reference_list_delete(
	struct data_array *array,
	int32_t first_reference_index)
{
	int32_t i;
	struct data_reference *reference;

	for (i = first_reference_index; i!=NONE; i = reference->next_reference_index)
	{
		reference = (struct data_reference*)datum_get(array, i);
		datum_delete(array, i);
	}

	return;
}

#endif // __REFERENCE_LISTS_H
