/*
OBJECT_LISTS.H
*/

#ifndef __OBJECT_LISTS_H
#define __OBJECT_LISTS_H
#pragma once

#include "../cseries/cseries.h"

/* ---------- constants */

/* ---------- macros */

#define object_list_header_get(index)	((struct object_list_header_datum*)(datum_get(object_list_header_data, (index))))

#define object_list_get(index)	((struct data_reference*)(datum_get(object_list_data, (index))))

/* ---------- structures */

struct object_list_header_datum
{
	short identifier;
	word pad;
	short reference_count;
	short count;
	int32_t first_reference_index;
};

/* ---------- prototypes/OBJECT_LISTS.C */

void object_lists_initialize(void);
void object_lists_dispose(void);
void object_lists_initialize_for_new_map(void);
void object_lists_dispose_from_old_map(void);
int32_t object_list_new(void);
void object_list_delete(int32_t list_index);
void object_list_add(int32_t object_list_index, int32_t object_index);
int32_t object_list_get_first(
	int32_t object_list_index,
	int32_t *reference_index);
int32_t object_list_get_next(
	int32_t object_list_index,
	int32_t *reference_index);
void object_list_add_reference(
	int32_t object_list_index);
void object_list_remove_reference(
	int32_t object_list_index);
void object_list_gc(
	void);
short object_list_count(
	int32_t object_list_index);


/* ---------- globals */

extern struct data_array *object_list_header_data;
extern struct data_array *object_list_data;

/* ---------- public code */

#ifdef HALO_64BIT
void object_list_gc(
	void);

#endif
#endif // __OBJECT_LISTS_H
