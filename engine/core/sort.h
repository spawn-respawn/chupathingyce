#ifndef CHUPA_CORE_SORT_H
#define CHUPA_CORE_SORT_H

#include <stdbool.h>
#include <stddef.h>

typedef bool (*chupa_sort_after_fn)(const void *left, const void *right, void *context);

/* Sort packed records in place without allocation. The callback returns true
 * if left belongs after right; it must define a strict weak ordering and not
 * modify the records. Equal records are not stable. Invalid arguments return
 * false without touching storage; a zero-count range needs no storage. */
bool chupa_sort(void *records, size_t count, size_t stride, chupa_sort_after_fn after, void *context);

#endif
