/*
ARRAY.H

header included in hcex build.
*/

#ifndef __ARRAY_H
#define __ARRAY_H
#pragma once

#include "cseries/cseries.h"

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

struct dynamic_array
{
	int32_t element_size;
	int32_t count;
	void *elements;
};

/* ---------- prototypes/EXAMPLE.C */

void dynamic_array_new(
	struct dynamic_array *array,
	int32_t element_size);
boolean dynamic_array_resize(
	struct dynamic_array *array,
	int32_t count);
void dynamic_array_delete(
	struct dynamic_array *array);
int32_t dynamic_array_add_element(
	struct dynamic_array *array);
void *dynamic_array_get_element(
	struct dynamic_array *array,
	int32_t index,
	int32_t element_size);
void dynamic_array_delete_element(
	struct dynamic_array *array,
	int32_t index);
void static_array_new(
	unsigned char *count,
	void *elements,
	short element_size,
	short maximum_count);
boolean static_array_resize(
	unsigned char *count,
	void *elements,
	short element_size,
	short maximum_count,
	short new_count);
short static_array_add_element(
	unsigned char *count,
	void *elements,
	short element_size,
	short maximum_count);
void *static_array_get_element(
	unsigned char count,
	void *elements,
	short element_size,
	short index);
void static_array_delete_element(
	unsigned char *count,
	void *elements,
	short element_size,
	short index);

/* ---------- globals */

/* ---------- public code */

#endif // __ARRAY_H
