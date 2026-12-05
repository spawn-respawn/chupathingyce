/*
SORT.C

symbols in this file:
00080360 0060:
	_code_00080360 (0000)
000803C0 0050:
	_code_000803c0 (0000)
00080410 0150:
	_qsort_2byte (0000)
00080560 0140:
	_qsort_4byte (0000)
*/

/* ---------- headers */

#include "cseries.h"
#include "sort.h"
#include "core/sort.h"

struct word_sort_order
{
	boolean (*compare)(word, word);
};

struct long_sort_order
{
	boolean (*compare)(long, long);
};

static bool word_after(const void *left, const void *right, void *context)
{
	const struct word_sort_order *order = context;
	return order->compare(*(const word *)left, *(const word *)right);
}

static bool long_after(const void *left, const void *right, void *context)
{
	const struct long_sort_order *order = context;
	return order->compare(*(const long *)left, *(const long *)right);
}

void qsort_2byte(
	word *elements,
	unsigned long element_count,
	boolean (*compare)(word, word))
{
	struct word_sort_order order = {compare};
	if (element_count > 1 && compare)
		chupa_sort(elements, element_count, sizeof *elements, word_after, &order);
}

void qsort_4byte(
	long *elements,
	unsigned long element_count,
	boolean (*compare)(long, long))
{
	struct long_sort_order order = {compare};
	if (element_count > 1 && compare)
		chupa_sort(elements, element_count, sizeof *elements, long_after, &order);
}
