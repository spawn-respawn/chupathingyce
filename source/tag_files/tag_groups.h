/*
TAG_GROUPS.H

header included in hcex build.
*/

#ifndef __TAG_GROUPS_H
#define __TAG_GROUPS_H
#include <stdint.h>
#pragma once

/* ---------- headers */

#include "../memory/byte_swapping.h"

/* ---------- constants */

enum tag_field_type
{
	_tag_field_string = 0,
	_tag_field_char_integer = 1,
	_tag_field_short_integer = 2,
	_tag_field_long_integer = 3,
	_tag_field_enum = 6,
	_tag_field_word_flags = 8,
	_tag_field_byte_flags = 9,
	_tag_field_real_point3d = 17,
	_tag_field_real_plane2d = 23,
	_tag_field_real_plane3d = 24,
	_tag_field_tag_reference = 33,
	_tag_field_block = 34,
	_tag_field_data = 37,
	_tag_field_pad = 40,
	_tag_field_terminator = 44,
};

/* ---------- macros */

#ifdef HALO_CONSOLE_INLINE_ACCESSORS
/* port: a console's busiest units', inline (tag_block_get_element_fast, below) */
#define TAG_BLOCK_GET_ELEMENT(block_address, index, type) ((type *)tag_block_get_element_fast((block_address), (index), sizeof(type)))
#else
#define TAG_BLOCK_GET_ELEMENT(block_address, index, type) ((type *)tag_block_get_element_with_size((block_address), (index), sizeof(type)))
#endif

/* ---------- structures */

/* a loaded tag (cache_files.c's table; here for a console's inline tag_get,
below) */
struct cache_file_tag_instance
{
	int32_t group_tag;
	int32_t parent_group_tags[2];
	int32_t tag_index;
	/* read from the cache file: Xbox addresses */
	XPTR(char) name;
	XPTR(void) base_address;
	uint32_t unused[2];
};

typedef void (*byte_swap_block_proc)(void *);
typedef boolean (*postprocess_block_proc)(void *, boolean);
typedef byte *(*format_block_proc)(int32_t, struct tag_block *, int32_t, byte *);
typedef void (*delete_block_proc)(struct tag_block *, int32_t);
typedef void (*byte_swap_data_proc)(void *, void *, int32_t);

struct tag_enum_definition
{
	int32_t count;
	char **names;
	void *unused;
};

struct tag_field
{
	short type;
	word pad;
	char *name;
	void *definition;
};

struct tag_data_definition
{
	char *name;
	uint32_t flags;
	int32_t maximum_size;
	byte_swap_data_proc byte_swap_data;
};

struct tag_block_definition
{
	char *name;
	uint32_t flags;
	int32_t maximum_element_count;
	int32_t element_size;
	void *default_element;
	struct tag_field *fields;
	byte_swap_block_proc byte_swap_block;
	postprocess_block_proc postprocess_block;
	format_block_proc format_block;
	delete_block_proc delete_block;
	byte_swap_code *byte_swap_codes;
};

struct tag_block
{
	int32_t count;
	XPTR(void) address;
	XPTR(struct tag_block_definition) definition;
};
#ifdef HALO_64BIT

typedef char tag_block_size_assert[
	sizeof(struct tag_block) == 0xC ? 1 : -1];
#endif

struct tag_reference
{
	uint32_t group_tag;
	XPTR(char) name;
	int32_t name_length;
	int32_t index;
};
#ifdef HALO_64BIT

typedef char tag_reference_size_assert[
	sizeof(struct tag_reference) == 0x10 ? 1 : -1];
#endif

struct tag_reference_definition
{
	uint32_t flags;
	uint32_t group_tag;
	uint32_t *group_tags;
};

#ifndef HALO_64BIT
typedef char tag_reference_definition_size_assert[
	sizeof(struct tag_reference_definition) == 0xC ? 1 : -1];

#endif
struct tag_data
{
	int32_t size;
	uint32_t pad;
	int32_t file_offset;
	XPTR(void) address;
	XPTR(struct tag_data_definition) definition;
};
#ifdef HALO_ADDRESS_TRANSLATED

typedef char tag_data_size_assert[
	sizeof(struct tag_data) == 0x14 ? 1 : -1];

#define TAG_BLOCK_ADDRESS(block) XBOX_POINTER(void, (block)->address)
#define TAG_DATA_ADDRESS(data) XBOX_POINTER(void, (data)->address)
#define TAG_REFERENCE_NAME(reference) XBOX_POINTER(char, (reference)->name)
#endif

/* ---------- prototypes/TAG_GROUPS.C */

int32_t verify_tag_reference(struct tag_reference const *reference);
/* port: zeros in place of an element, data or tag that is not there */
void *tag_empty_data(void);
void *tag_data_get_pointer(struct tag_data const *data, int32_t offset, int32_t size);
void *tag_block_get_element_with_size(struct tag_block const *block, int32_t index, int32_t element_size);

#ifdef HALO_CUSTOM_EDITION
/* port: where a Custom Edition map's tags are (ce_map_checks.h's
CE_IMAGE_TAG_CACHE_BASE and _SIZE, which ce_map_checks.c checks these
against), for the inline TAG_BLOCK_GET_ELEMENT */
#define TAG_GROUPS_CE_TAG_CACHE_BASE 0x40440000UL
#define TAG_GROUPS_CE_TAG_CACHE_SIZE 0x01700000UL
#endif

#ifdef HALO_CONSOLE_INLINE_ACCESSORS
/* port: a console's busiest units' TAG_BLOCK_GET_ELEMENT
(halo_port_features.h): the element tag_block_get_element_with_size gives,
without the call, when the index is in the block, the block has an address
and, in a Custom Edition map, the element is in its tag cache
(ce_tags_pointer's bounds, ce_map_checks.c). Anything else is the
function's, which checks it again */
#ifdef HALO_CUSTOM_EDITION
/* (whether the map is Halo PC's: port/linux/include/map_kind.h) */
#include "../../port/linux/include/map_kind.h"
#endif

static __inline__ void *tag_block_get_element_fast(
	struct tag_block const *block,
	int32_t index,
	int32_t element_size)
{
	if (index >= 0 && index < block->count && block->address)
	{
#ifdef HALO_CUSTOM_EDITION
		if (map_kind_is(MAP_KIND_HALO_PC))
		{
			uint32_t address = (uint32_t)block->address + index * element_size;

			if (!element_size || (address >= TAG_GROUPS_CE_TAG_CACHE_BASE && element_size > 0 &&
				address - TAG_GROUPS_CE_TAG_CACHE_BASE <= TAG_GROUPS_CE_TAG_CACHE_SIZE &&
				(uint32_t)element_size <= TAG_GROUPS_CE_TAG_CACHE_SIZE - (address - TAG_GROUPS_CE_TAG_CACHE_BASE)))
			{
				return xbox_pointer(address);
			}
		}
		else
#endif
#ifdef HALO_ADDRESS_TRANSLATED
		return (void *)((byte *)TAG_BLOCK_ADDRESS(block) + (index * element_size));
#else
		return (void *)((byte *)block->address + (index * element_size));
#endif
	}

	return tag_block_get_element_with_size(block, index, element_size);
}
#endif

/* ---------- prototypes/CACHE_FILES.C */

int32_t tag_loaded(int32_t group_tag, const char *name);
/* port: tag_loaded, trying the reference's own index first (cache_files.c) */
int32_t tag_loaded_near(int32_t group_tag, const char *name, int32_t hint_index);

void *tag_get(int32_t group_tag, int32_t tag_index);

#ifdef HALO_CONSOLE_INLINE_ACCESSORS
/* port: a console's busiest units' tag_get (halo_port_features.h): the
tag's data without the call when the index is a loaded tag's (in a Custom
Edition map whatever its salt, as cache_get_tag_instance takes it), of the
group asked for or one it inherits from, and its data is loaded. Anything
else is the function's, which asserts on it or gives the empty tag, as
always */
extern struct cache_file_tag_instance *global_tag_instances;
/* (the loaded tags' count, 0 while none are: cache_files.c) */
extern int32_t const *cache_file_loaded_tag_count;

static __inline__ void *tag_get_fast(
	int32_t group_tag,
	int32_t tag_index)
{
	short absolute_index = (short)tag_index;

	if (absolute_index >= 0 && absolute_index < *cache_file_loaded_tag_count && global_tag_instances)
	{
		struct cache_file_tag_instance *tag_instance = &global_tag_instances[absolute_index];

		if ((!(tag_index & 0xFFFF0000) || tag_instance->tag_index == tag_index
#ifdef HALO_CUSTOM_EDITION
				|| map_kind_is(MAP_KIND_HALO_PC)
#endif
			) &&
			(tag_instance->group_tag == group_tag ||
				tag_instance->parent_group_tags[0] == group_tag ||
				tag_instance->parent_group_tags[1] == group_tag) &&
			tag_instance->base_address)
		{
			return xbox_pointer(tag_instance->base_address);
		}
	}

	return (tag_get)(group_tag, tag_index);
}
#define tag_get(group_tag, tag_index) tag_get_fast((group_tag), (tag_index))
#endif

/* ---------- globals */

/* ---------- public code */

#endif // __TAG_GROUPS_H
