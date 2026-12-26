#ifdef CHUPA_BLOOD_CORE
#include "sort.h"
#include <stdint.h>

bool chupa_host_core_sort_after(uint64_t callback, uint64_t context,
                                uint64_t left, uint64_t right)
{
    if (!callback) return false;
    chupa_sort_after_fn after = (chupa_sort_after_fn)(uintptr_t)callback;
    return after((const void *)(uintptr_t)left, (const void *)(uintptr_t)right,
                 (void *)(uintptr_t)context);
}

extern uint32_t chupa_blood_core_sort(uint64_t records, uint64_t count, uint64_t stride,
    uint64_t callback, uint64_t context);

bool chupa_sort(void *records, size_t count, size_t stride, chupa_sort_after_fn after, void *context)
{
    return chupa_blood_core_sort((uint64_t)(uintptr_t)records, count, stride,
        (uint64_t)(uintptr_t)after, (uint64_t)(uintptr_t)context) != 0;
}
#else
#include "sort.h"

#include <assert.h>
#include <limits.h>
#include <stdint.h>

struct sort_range
{
	size_t first, end; /* half-open */
};

struct sort_state
{
	unsigned char *records;
	size_t stride;
	chupa_sort_after_fn after;
	void *context;
};

static bool comes_after(const struct sort_state *sort, size_t left, size_t right)
{
	return sort->after(sort->records + left * sort->stride, sort->records + right * sort->stride,
		sort->context);
}

static void swap(const struct sort_state *sort, size_t left, size_t right)
{
	unsigned char *a = sort->records + left * sort->stride;
	unsigned char *b = sort->records + right * sort->stride;
	for (size_t index = 0; index < sort->stride; ++index)
	{
		unsigned char byte = a[index];
		a[index] = b[index];
		b[index] = byte;
	}
}

static void sort_short_range(const struct sort_state *sort, struct sort_range range)
{
	for (size_t end = range.end; end - range.first > 1; --end)
	{
		size_t last = end - 1;
		size_t best = range.first;
		for (size_t scan = best + 1; scan <= last; ++scan)
			if (comes_after(sort, scan, best))
				best = scan;
		swap(sort, best, last);
	}
}

bool chupa_sort(void *records, size_t count, size_t stride, chupa_sort_after_fn after, void *context)
{
	if (!stride || !after || (count && !records) || count > SIZE_MAX / stride)
		return false;
	if (count < 2)
		return true;

	const struct sort_state sort = {records, stride, after, context};
	struct sort_range range = {0, count};
	/* Continue on the smaller partition; each pending ancestor at least
	 * halves the size of the active range. */
	struct sort_range stack[sizeof(size_t) * CHAR_BIT];
	size_t depth = 0;
	for (;;)
	{
		size_t count_in_range = range.end - range.first;
		if (count_in_range <= 8)
		{
			sort_short_range(&sort, range);
			if (!depth)
				return true;
			range = stack[--depth];
			continue;
		}

		swap(&sort, range.first + (count_in_range >> 1), range.first);
		size_t scan_left = range.first;
		size_t scan_right = range.end;
		for (;;)
		{
			do
				++scan_left;
			while (scan_left < range.end && !comes_after(&sort, scan_left, range.first));
			do
				--scan_right;
			while (scan_right > range.first && comes_after(&sort, scan_right, range.first));
			if (scan_right < scan_left)
				break;
			swap(&sort, scan_left, scan_right);
		}
		swap(&sort, range.first, scan_right);

		struct sort_range large = {range.first, scan_right};
		struct sort_range small = {scan_left, range.end};
		if (large.end - large.first < small.end - small.first)
		{
			struct sort_range other = large;
			large = small;
			small = other;
		}
		if (small.end - small.first < 2)
			range = large;
		else
		{
			assert(depth < sizeof stack / sizeof stack[0]);
			stack[depth++] = large;
			range = small;
		}
	}
}
#endif
