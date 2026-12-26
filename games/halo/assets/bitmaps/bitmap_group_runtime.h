/*
BITMAP_GROUP_RUNTIME.H
*/

#ifndef __BITMAP_GROUP_RUNTIME_H
#define __BITMAP_GROUP_RUNTIME_H
#include <stdint.h>
#pragma once

#include "bitmaps/bitmap_group.h"

/* ---------- prototypes/BITMAP_GROUP.C */

struct bitmap_data *bitmap_group_try_and_get_bitmap(
	int32_t bitmap_group_index,
	short bitmap_index);

#endif // __BITMAP_GROUP_RUNTIME_H
