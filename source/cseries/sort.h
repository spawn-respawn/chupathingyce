/*
SORT.H
*/

#ifndef __SORT_H
#define __SORT_H
#include <stdint.h>
#pragma once

/* ---------- prototypes/SORT.C */

void qsort_2byte(
	word *elements,
	uint32_t element_count,
	boolean (*compare)(word, word));
void qsort_4byte(
	int32_t *elements,
	uint32_t element_count,
	boolean (*compare)(int32_t, int32_t));

#endif // __SORT_H
