/*
H3_X360.C

The Xbox 360's Halo 3 maps read as MCC's (h3_x360.h).

What the 360 file is (the retail disc, build 11855, read with
a local inspector of the file, and Assembly's Halo 3 layouts, a reference):
- the header (0x3000 bytes, big-endian): 'head', version 11, the file's size
  at 8, the index's address at 0x10, the build at 0x11C, the string ids'
  count, data size, offsets' and data's offsets at 0x158..0x164, the name at
  0x18C, the scenario's path at 0x1B0, the tag names' count, data offset,
  size and offsets' offset at 0x2B4..0x2C0, the tag section's virtual base
  at 0x2E8; the sections' (debug, resource, tag, localization) masks at
  0x46C and addresses and sizes at 0x47C (a section's file offset its
  address plus its mask, as MCC's); 'foot' at 0x2FFC;
- the index: the group count, the groups' address, the tag count, the tags'
  address (32-bit each); a group 16 bytes, a tag 8 (group index, salt,
  its virtual address: the tag section's base plus its offset).

Each tag reachable from the index is rebuilt in MCC's layout by its group's
table, its blocks and data with it; a tag of a group the tables do not know
(the abstract ones, and the few no plugin describes) has no data.
*/

/* ---------- headers */

#include "h3_x360.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#undef malloc
#undef free
#undef realloc
#undef calloc
#include "h2_heap.h" /* (64-bit: the C heap in the Xbox address space) */

#define H3X_ALIGN __attribute__((force_align_arg_pointer))

/* ---------- tables */

enum
{
	K_COPY,
	K_SWAP2,
	K_SWAP4,
	K_REF,
	K_DATA,
	K_BLOCK,
	K_DATUM,
	K_SWAP8,
};

struct h3x_field
{
	unsigned short mcc, x360;
	unsigned char kind;
	unsigned short size;
	short child;
};

struct h3x_struct
{
	unsigned short mcc_size, x360_size;
	int32_t first, count;
};

struct h3x_group
{
	uint32_t tag;
	int32_t structure;
};

#include "h3_x360_tags.inc"

enum
{
	H3X_MAXIMUM_TAGS = 0xFFF0,
	H3X_MAXIMUM_ELEMENTS = 0x400000,
	H3X_MAXIMUM_DATA = 0x4000000,
	/* the most output a tag section may become: this many times its own
	size, and this much more (h3x_output_budget) */
	H3X_OUTPUT_FACTOR = 4,
	H3X_OUTPUT_ROOM = 16 * 1024 * 1024,
	/* (MCC's scenario: its script expressions, 0x18 each) */
	MCC_SCNR_EXPRESSIONS = 0x49C,
	H3X_EXPRESSION_SIZE = 0x18,
	/* (MCC's sLdT: the per-pixel lightmap BSPs, tag references) */
	MCC_SLDT_LIGHTMAP_BSPS = 0x4,
	MCC_TAG_REFERENCE_SIZE = 0x10,
};

/* ---------- private code */

struct translation
{
	unsigned char const *in;
	uint32_t in_size;
	uint32_t base;
	unsigned char *out;
	uint32_t out_size, out_capacity;
	/* the most the output may grow to (h3x_output_budget) */
	uint32_t out_budget;
	boolean over_budget;
	boolean failed;
	int32_t depth;
};

H3X_ALIGN static uint32_t be32(unsigned char const *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

H3X_ALIGN static void le32_put(unsigned char *p, uint32_t v)
{
	p[0] = (unsigned char)v;
	p[1] = (unsigned char)(v >> 8);
	p[2] = (unsigned char)(v >> 16);
	p[3] = (unsigned char)(v >> 24);
}

H3X_ALIGN static void swap2_copy(unsigned char *o, unsigned char const *i, uint32_t n)
{
	uint32_t k;

	for (k = 0; k + 1 < n; k += 2)
	{
		o[k] = i[k + 1];
		o[k + 1] = i[k];
	}
}

H3X_ALIGN static void swap4_copy(unsigned char *o, unsigned char const *i, uint32_t n)
{
	uint32_t k;

	for (k = 0; k + 3 < n; k += 4)
	{
		o[k] = i[k + 3];
		o[k + 1] = i[k + 2];
		o[k + 2] = i[k + 1];
		o[k + 3] = i[k];
	}
}

/* a collision BSP's 3D node: one 64-bit value - its plane the low 16 bits,
its back child the 24 above, its front child the top 24 -, stored whole,
big-endian on the 360 (its bytes: front, back, plane), little-endian in MCC
(plane, back, front; h3_level.c). Checked on the retail Guardian: the
scenario's spawn points land in the BSP's leaves read this way, in solid
read with the children the other way round.
Assembly's Halo 3 plugin names the first three bytes the back child */
H3X_ALIGN static void h3x_collision_node(unsigned char *o, unsigned char const *e)
{
	unsigned char t[8];
	int b;

	for (b = 0; b < 8; b++)
		t[b] = e[7 - b];
	memcpy(o, t, 8);
}

/* size bytes of the output, 16-aligned, zeroed: their offset (0: failed) */
H3X_ALIGN static uint32_t out_alloc(struct translation *t, uint32_t size)
{
	uint32_t at = (t->out_size + 15) & ~15UL;

	if (size > H3X_MAXIMUM_DATA * 4UL || at + size > 0x7FFFFFF0UL || at + size > t->out_budget)
	{
		t->over_budget = TRUE;
		t->failed = TRUE;
		return 0;
	}
	if (at + size > t->out_capacity)
	{
		uint32_t want = t->out_capacity ? t->out_capacity : (1UL << 20);
		unsigned char *grown;

		while (want < at + size)
			want += want / 2;
		grown = realloc(t->out, want);
		if (!grown)
		{
			t->failed = TRUE;
			return 0;
		}
		memset(grown + t->out_capacity, 0, want - t->out_capacity);
		t->out = grown;
		t->out_capacity = want;
	}
	t->out_size = at + size;
	return at;
}

/* a 360 virtual address as an offset of the input (NONE: not in it, or
not room for size bytes there) */
H3X_ALIGN static uint32_t in_offset(struct translation const *t, uint32_t address, uint32_t size)
{
	uint32_t at = address - t->base;

	if (address < t->base || at > t->in_size || size > t->in_size - at)
		return 0xFFFFFFFFUL;
	return at;
}

H3X_ALIGN static uint32_t translate_elements(struct translation *t, int32_t structure, uint32_t in_at, int32_t count);

/* the most a tag section of this size may become. Each block and each data
of a map made by the tools is its own bytes of the input, so the output is
the input in MCC's larger structures: the disc's maps come to between 1.0 and
1.2 times their tag sections. Nothing stops a file's blocks from all
pointing at the same bytes, though, and then every level of blocks
multiplies the output: such a file grew it until the 2 GB limit, minutes and
gigabytes later. Past the budget the translation fails, as it does there */
H3X_ALIGN static uint32_t h3x_output_budget(uint32_t tags_size)
{
	unsigned long long budget = (unsigned long long)tags_size * H3X_OUTPUT_FACTOR + H3X_OUTPUT_ROOM;

	return budget > 0x7FFFFFF0ULL ? 0x7FFFFFF0UL : (uint32_t)budget;
}

/* one element of structure: at in_at of the input to out_at of the output */
H3X_ALIGN static void translate_element(struct translation *t, int32_t structure, uint32_t in_at, uint32_t out_at)
{
	struct h3x_struct const *s = &h3x_structs[structure];
	int32_t i;

	for (i = 0; i < s->count && !t->failed; i++)
	{
		struct h3x_field const *f = &h3x_fields[s->first + i];
		unsigned char const *in = t->in + in_at + f->x360;

		if (f->x360 + (uint32_t)f->size > s->x360_size || f->mcc + (uint32_t)f->size > s->mcc_size)
		{
			if (f->kind != K_BLOCK)
				continue;
		}
		switch (f->kind)
		{
		case K_COPY:
			memcpy(t->out + out_at + f->mcc, in, f->size);
			break;
		case K_SWAP2:
			swap2_copy(t->out + out_at + f->mcc, in, f->size);
			break;
		case K_SWAP4:
		case K_DATUM:
			swap4_copy(t->out + out_at + f->mcc, in, f->size);
			break;
		case K_SWAP8:
		{
			uint32_t k;

			for (k = 0; k + 7 < f->size; k += 8)
				h3x_collision_node(t->out + out_at + f->mcc + k, in + k);
			break;
		}
		case K_REF:
			swap4_copy(t->out + out_at + f->mcc, in, 4);
			swap4_copy(t->out + out_at + f->mcc + 0xC, in + 0xC, 4);
			break;
		case K_DATA:
		{
			uint32_t size = be32(in), from = in_offset(t, be32(in + 0xC), size), to;

			if (!size || size > H3X_MAXIMUM_DATA || from == 0xFFFFFFFFUL)
				break;
			to = out_alloc(t, size);
			if (!to)
				break;
			memcpy(t->out + to, t->in + from, size);
			le32_put(t->out + out_at + f->mcc, size);
			swap4_copy(t->out + out_at + f->mcc + 4, in + 4, 8);
			le32_put(t->out + out_at + f->mcc + 0xC, to >> 2);
			break;
		}
		case K_BLOCK:
		{
			int32_t count = (int32_t)be32(in);
			uint32_t address = be32(in + 4), to;

			if (count <= 0 || count > H3X_MAXIMUM_ELEMENTS || f->child < 0)
				break;
			to = translate_elements(t, f->child, address, count);
			if (!to)
				break;
			le32_put(t->out + out_at + f->mcc, (uint32_t)count);
			le32_put(t->out + out_at + f->mcc + 4, to >> 2);
			break;
		}
		}
	}
}

/* count elements of structure at the 360 address: their offset in the
output (0: none, or not in the input) */
H3X_ALIGN static uint32_t translate_elements(struct translation *t, int32_t structure, uint32_t address, int32_t count)
{
	struct h3x_struct const *s = &h3x_structs[structure];
	uint32_t from, to;
	int32_t i;

	if (t->depth > 16)
		return 0;
	from = in_offset(t, address, (uint32_t)count * s->x360_size);
	if (from == 0xFFFFFFFFUL || !s->mcc_size)
		return 0;
	to = out_alloc(t, (uint32_t)count * s->mcc_size);
	if (!to)
		return 0;
	t->depth++;
	for (i = 0; i < count && !t->failed; i++)
		translate_element(t, structure, from + (uint32_t)s->x360_size * i, to + (uint32_t)s->mcc_size * i);
	t->depth--;

	return to;
}

/* a scenario's script expressions' values made little-endian: the value
(0x10, four bytes the plugins copy as they are) is a 32-bit datum or index
for a function call, a script call and a global, and a value of its type's
size for a constant (two bytes: a short at 0x10; four: a word; one: a
byte) - H3_Scripting.xml's sizes */
H3X_ALIGN static void expressions_fix(struct translation *t, uint32_t scenario)
{
	uint32_t count = 0, at, i;

	if (scenario + MCC_SCNR_EXPRESSIONS + 8 > t->out_size)
		return;
	count = (uint32_t)t->out[scenario + MCC_SCNR_EXPRESSIONS] | ((uint32_t)t->out[scenario + MCC_SCNR_EXPRESSIONS + 1] << 8) |
		((uint32_t)t->out[scenario + MCC_SCNR_EXPRESSIONS + 2] << 16) | ((uint32_t)t->out[scenario + MCC_SCNR_EXPRESSIONS + 3] << 24);
	at = ((uint32_t)t->out[scenario + MCC_SCNR_EXPRESSIONS + 4] | ((uint32_t)t->out[scenario + MCC_SCNR_EXPRESSIONS + 5] << 8) |
		((uint32_t)t->out[scenario + MCC_SCNR_EXPRESSIONS + 6] << 16) | ((uint32_t)t->out[scenario + MCC_SCNR_EXPRESSIONS + 7] << 24)) << 2;
	if (!count || at + count * H3X_EXPRESSION_SIZE > t->out_size)
		return;
	for (i = 0; i < count; i++)
	{
		unsigned char *e = t->out + at + H3X_EXPRESSION_SIZE * i, v[4];
		unsigned short type = (unsigned short)(e[4] | (e[5] << 8));
		unsigned char kind = e[6];
		int size = 4;

		/* (9: a constant, of its type's size) */
		if (kind == 9)
			size = type < sizeof(h3x_script_type_sizes) ? h3x_script_type_sizes[type] : 4;
		memcpy(v, e + 0x10, 4);
		/* (a constant of the object types - object, unit, vehicle, weapon,
		device, scenery, effect scenery: 0x41..0x47, four bytes - is the
		object name's index, a 16-bit word, then 0xFFFF on the retail disc:
		two 16-bit words, so the index is the low word as an object name's is.
		Read as one 32-bit word it was the high word, and every script call
		naming a door, switch or object by name read 0xFFFF) */
		if (kind == 9 && type >= 0x41 && type <= 0x47 && v[2] == 0xFF && v[3] == 0xFF)
		{
			e[0x10] = v[1];
			e[0x11] = v[0];
			continue;
		}
		if (size == 2)
		{
			e[0x10] = v[1];
			e[0x11] = v[0];
		}
		else if (size != 1 && size != 0)
		{
			e[0x10] = v[3];
			e[0x11] = v[2];
			e[0x12] = v[1];
			e[0x13] = v[0];
		}
	}
}

H3X_ALIGN static int32_t group_structure(uint32_t tag)
{
	int32_t i;

	for (i = 0; i < (int32_t)(sizeof(h3x_groups) / sizeof(h3x_groups[0])); i++)
	{
		if (h3x_groups[i].tag == tag)
			return h3x_groups[i].structure;
	}
	return NONE;
}

/* ---------- public code */

H3X_ALIGN boolean h3x_translate(unsigned char const *tags, uint32_t tags_size, uint32_t virtual_base,
	uint32_t index_address, struct h3x_section *section, char *why, int32_t why_size)
{
	struct translation t;
	uint32_t index, groups, tag_table;
	int32_t group_count, tag_count, i, extra = 0, lbsp_structure = group_structure('Lbsp');
	uint32_t *group_tags = NULL;

	memset(section, 0, sizeof(*section));
	memset(&t, 0, sizeof(t));
	t.in = tags;
	t.in_size = tags_size;
	t.base = virtual_base;
	index = in_offset(&t, index_address, 0x28);
	if (index == 0xFFFFFFFFUL)
	{
		snprintf(why, (size_t)why_size, "its tag index is not in its tag section");
		return FALSE;
	}
	group_count = (int32_t)be32(tags + index);
	groups = in_offset(&t, be32(tags + index + 4), 16UL * (uint32_t)(group_count > 0 ? group_count : 0));
	tag_count = (int32_t)be32(tags + index + 8);
	tag_table = in_offset(&t, be32(tags + index + 0xC), 8UL * (uint32_t)(tag_count > 0 ? tag_count : 0));
	if (group_count <= 0 || group_count > 0x400 || tag_count <= 0 || tag_count > H3X_MAXIMUM_TAGS ||
		groups == 0xFFFFFFFFUL || tag_table == 0xFFFFFFFFUL)
	{
		snprintf(why, (size_t)why_size, "its tag index is damaged");
		return FALSE;
	}
	/* (room for the lightmap BSPs made from the sLdT tags: counted first) */
	group_tags = malloc(group_count * sizeof(*group_tags));
	if (!group_tags)
		goto no_memory;
	for (i = 0; i < group_count; i++)
		group_tags[i] = be32(tags + groups + 16 * i);
	for (i = 0; i < tag_count; i++)
	{
		unsigned char const *e = tags + tag_table + 8 * i;
		unsigned short g = (unsigned short)((e[0] << 8) | e[1]);
		uint32_t at;

		if (g < group_count && group_tags[g] == 'sLdT' &&
			(at = in_offset(&t, be32(e + 4), H3X_SLDT_LIGHTMAP_BSPS + 8)) != 0xFFFFFFFFUL)
		{
			int32_t n = (int32_t)be32(tags + at + H3X_SLDT_LIGHTMAP_BSPS);

			if (n > 0 && n < 64)
				extra += n;
		}
	}
	section->map_tag_count = tag_count;
	section->tag_count = tag_count + extra;
	section->tag_groups = calloc(section->tag_count + 1, sizeof(uint32_t));
	section->tag_addresses = calloc(section->tag_count + 1, sizeof(uint32_t));
	if (!section->tag_groups || !section->tag_addresses)
		goto no_memory;
	/* (the output a little larger than the input: MCC's structures are) */
	t.out_budget = h3x_output_budget(tags_size);
	t.out_capacity = tags_size + tags_size / 4 + (1UL << 20);
	t.out = calloc(1, t.out_capacity);
	if (!t.out)
		goto no_memory;
	t.out_size = 16;
	extra = tag_count;
	for (i = 0; i < tag_count && !t.failed; i++)
	{
		unsigned char const *e = tags + tag_table + 8 * i;
		unsigned short g = (unsigned short)((e[0] << 8) | e[1]);
		int32_t structure;

		if (g >= group_count)
			continue;
		section->tag_groups[i] = group_tags[g];
		structure = group_structure(group_tags[g]);
		if (structure == NONE)
		{
			section->untranslated++;
			continue;
		}
		section->tag_addresses[i] = translate_elements(&t, structure, be32(e + 4), 1);
		if (group_tags[g] == 'scnr' && section->tag_addresses[i])
			expressions_fix(&t, section->tag_addresses[i]);
		/* the sLdT's lightmap BSPs as Lbsp tags, and MCC's references to them */
		if (group_tags[g] == 'sLdT' && section->tag_addresses[i] && lbsp_structure != NONE)
		{
			uint32_t at = in_offset(&t, be32(e + 4), H3X_SLDT_LIGHTMAP_BSPS + 8);
			int32_t n = at == 0xFFFFFFFFUL ? 0 : (int32_t)be32(tags + at + H3X_SLDT_LIGHTMAP_BSPS), k;
			uint32_t elements = at == 0xFFFFFFFFUL ? 0 : be32(tags + at + H3X_SLDT_LIGHTMAP_BSPS + 4), refs;

			if (n <= 0 || n >= 64 || extra + n > section->tag_count)
				continue;
			refs = out_alloc(&t, MCC_TAG_REFERENCE_SIZE * (uint32_t)n);
			if (!refs)
				break;
			le32_put(t.out + section->tag_addresses[i] + MCC_SLDT_LIGHTMAP_BSPS, (uint32_t)n);
			le32_put(t.out + section->tag_addresses[i] + MCC_SLDT_LIGHTMAP_BSPS + 4, refs >> 2);
			for (k = 0; k < n; k++)
			{
				int32_t tag = extra++;

				section->tag_groups[tag] = 'Lbsp';
				section->tag_addresses[tag] = translate_elements(&t, lbsp_structure,
					elements + H3X_SLDT_LIGHTMAP_BSP_SIZE * (uint32_t)k, 1);
				le32_put(t.out + refs + MCC_TAG_REFERENCE_SIZE * k, 'Lbsp');
				le32_put(t.out + refs + MCC_TAG_REFERENCE_SIZE * k + 0xC, (uint32_t)tag);
			}
		}
	}
	free(group_tags);
	group_tags = NULL;
	if (t.failed)
		goto no_memory;
	section->data = t.out;
	section->size = t.out_size;

	return TRUE;

no_memory:
	free(group_tags);
	free(t.out);
	h3x_section_free(section);
	snprintf(why, (size_t)why_size, t.over_budget ? "its tags come to more than a map's can" : "out of memory for its tags");
	return FALSE;
}

H3X_ALIGN void h3x_section_free(struct h3x_section *section)
{
	free(section->data);
	free(section->tag_groups);
	free(section->tag_addresses);
	memset(section, 0, sizeof(*section));
}

/* the string table's sets (Assembly's Formats/Halo3/H3_StringIDs.xml, for
build 11855: set n's first string's place; set 0's strings from 0x4B7 on
come after every other set's) */
H3X_ALIGN int32_t h3x_string_index(uint32_t string_id)
{
	static uint32_t const set_start[] = { 0xC11, 0x4B7, 0xA7D, 0xB0F, 0xBAF, 0xB63, 0xBBF, 0xBF0, 0xC04 };
	uint32_t set = (string_id >> 16) & 0xFF, index = string_id & 0xFFFF;

	if (!string_id)
		return 0;
	if (set == 0)
		return (int32_t)(index < 0x4B7 ? index : index - 0x4B7 + set_start[0]);
	if (set >= sizeof(set_start) / sizeof(set_start[0]))
		return NONE;
	return (int32_t)(index + set_start[set]);
}

H3X_ALIGN void h3x_swap16(unsigned char *data, uint32_t size)
{
	uint32_t k;

	for (k = 0; k + 1 < size; k += 2)
	{
		unsigned char a = data[k];

		data[k] = data[k + 1];
		data[k + 1] = a;
	}
}

H3X_ALIGN void h3x_swap32(unsigned char *data, uint32_t size)
{
	uint32_t k;

	for (k = 0; k + 3 < size; k += 4)
	{
		unsigned char a = data[k], b = data[k + 1];

		data[k] = data[k + 3];
		data[k + 1] = data[k + 2];
		data[k + 2] = b;
		data[k + 3] = a;
	}
}

/* a word swapped as one that is two 16-bit fields: its halves exchanged */
H3X_ALIGN static void halves(unsigned char *p)
{
	unsigned char a = p[0], b = p[1];

	p[0] = p[2];
	p[1] = p[3];
	p[2] = a;
	p[3] = b;
}

H3X_ALIGN static uint32_t le32_at(unsigned char const *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

H3X_ALIGN void h3x_swap_control(char const *type_name, unsigned char *control, uint32_t size, uint32_t root)
{
	/* (called with the control's words swapped and its fixups applied) */
	if (!type_name || !control)
		return;
	if (!strcmp(type_name, "model_animation_tag_resource") && root + 8 <= size)
	{
		/* the members (0x30 each, the list at the root's 4): flags' sizes
		(two bytes) and the movement's (16 bits) at 0xC, two 16-bit sizes
		at 0x10 (the static block's the second) */
		uint32_t count = le32_at(control + root), list = le32_at(control + root + 4), k;

		if ((list >> 28) != 2 || count > 0x10000)
			return;
		list &= 0x0FFFFFFFUL;
		for (k = 0; k < count && list + 0x30 * k + 0x14 <= size; k++)
		{
			unsigned char *m = control + list + 0x30 * k, t;

			halves(m + 0xC);
			t = m[0xC];
			m[0xC] = m[0xD];
			m[0xD] = t;
			halves(m + 0x10);
		}
		return;
	}
	if (!strcmp(type_name, "render_geometry_api_resource_definition") && root + 0x24 <= size)
	{
		/* the vertex buffers' definitions: count, then declaration and
		stride (16-bit each), size; the list at the root's 0x18 */
		uint32_t count = le32_at(control + root + 0x18), list = le32_at(control + root + 0x1C), k;

		if ((list >> 28) != 2 || count > 0x10000)
			return;
		list &= 0x0FFFFFFFUL;
		for (k = 0; k < count && list + 12 * k + 4 <= size; k++)
		{
			uint32_t d = le32_at(control + list + 12 * k);

			if ((d >> 28) != 2)
				continue;
			d &= 0x0FFFFFFFUL;
			if (d + 8 <= size)
				halves(control + d + 4);
		}
	}
}

H3X_ALIGN void h3x_swap_vertices(short declaration, short stride, unsigned char *data, uint32_t size)
{
	uint32_t n, count;

	if (stride <= 0 || !data)
		return;
	count = size / (uint32_t)stride;
	for (n = 0; n < count; n++)
	{
		unsigned char *v = data + (uint32_t)stride * n;

		switch (declaration)
		{
		case 2: /* rigid, compressed: position (4 x 16 bits), texture coordinates (2 x 16) */
		case 3: /* skinned: the same, then its nodes and weights */
			if (stride >= 12)
			{
				h3x_swap16(v, 12);
				h3x_swap32(v + 12, (uint32_t)stride - 12);
				/* (unsigned 16-bit fractions of the mesh's bounds, as MCC's:
				on Guardian each axis of a mesh's positions spans 0..65535) */
			}
			break;
		case 6: /* per-vertex light: five words of four bytes, the
			exponent last, in the same byte order on both */
			break;
		case 4: /* lightmap coordinates: 2 x 16 bits */
			h3x_swap16(v, (uint32_t)stride);
			break;
		default: /* floats and packed words */
			h3x_swap32(v, (uint32_t)stride);
			break;
		}
	}
}

/* a collision BSP's array k (Halo 3's normal BSP: 3D nodes, planes, leaves,
2D references, 2D nodes, surfaces, edges, vertices) of count elements made
little-endian, in MCC's order (Assembly's Halo 3 collision layouts; MCC's as
h3_level.c reads it) */
H3X_ALIGN void h3x_swap_collision(int k, unsigned char *data, int32_t count)
{
	int32_t i;

	if (!data || count <= 0)
		return;
	for (i = 0; i < count; i++)
	{
		switch (k)
		{
		case 0:
		{
			h3x_collision_node(data + 8 * i, data + 8 * i);
			break;
		}
		case 1: /* plane: 4 floats */
			h3x_swap32(data + 16 * i, 16);
			break;
		case 2: /* leaf: flags, -, 2D reference count (16), first 2D reference (32) */
			h3x_swap16(data + 8 * i + 2, 2);
			h3x_swap32(data + 8 * i + 4, 4);
			break;
		case 3: /* 2D reference: plane, node (16 each) */
			h3x_swap16(data + 4 * i, 4);
			break;
		case 4: /* 2D node: a 2D plane (3 floats), left and right child (16) */
			h3x_swap32(data + 16 * i, 12);
			h3x_swap16(data + 16 * i + 12, 4);
			break;
		case 5: /* surface: plane, first edge, material, breakable set, breakable surface (16), flags, best vertex */
			h3x_swap16(data + 12 * i, 10);
			break;
		case 6: /* edge: six 16-bit indices */
			h3x_swap16(data + 12 * i, 12);
			break;
		case 7: /* vertex: a point, first edge, sink */
			h3x_swap32(data + 16 * i, 12);
			h3x_swap16(data + 16 * i + 12, 4);
			break;
		}
	}
}

/* ---------- textures */

/* The 360's textures are tiled: a texture's blocks (4x4 texels of a DXT
format, a texel of the others) lie in 32 x 32 block tiles, each tile's
blocks in a fixed order, its pitch aligned to 32 blocks; and each 16-bit
word (32-bit for the 32-bit formats) is big-endian. A block's byte offset,
after the public description of the 360's tiled layout in Xenia
(xenia/gpu/texture_util.cc GetTiledOffset2D, BSD-3-Clause; itself after
UModel's UnTexture.cpp): x and y in blocks, pitch in blocks, the block's
bytes 1 << log_bytes */
H3X_ALIGN static uint32_t tiled_offset(uint32_t x, uint32_t y, uint32_t pitch, uint32_t log_bytes)
{
	uint32_t macro = ((x >> 5) + (y >> 5) * (pitch >> 5)) << (log_bytes + 7);
	uint32_t micro = ((x & 7) + ((y & 0xE) << 2)) << log_bytes;
	uint32_t offset = macro + ((micro & ~0xFUL) << 1) + (micro & 0xF) + ((y & 1) << 4);

	return ((offset & ~0x1FFUL) << 3) + ((y & 16) << 7) + ((offset & 0x1C0) << 2) +
		(((((y & 8) >> 2) + (x >> 3)) & 3) << 6) + (offset & 0x3F);
}

/* the whole 32 x 32 block tiles' bytes: a tiled level's stride where several lie one after another (a 360 cube's
faces, a fake lightmap's slices, a ripple pattern's) - see h3x_tiled_extent for the bytes one level reaches.
(This function is not the extent itself, which h3x_tiled_extent gives: taken as the extent,
every stride above
came out short - the main menu's 16 x 16 fake lightmap read one slice of eight, and its ground drew black) */
H3X_ALIGN uint32_t h3x_tiled_size(uint32_t blocks_wide, uint32_t blocks_high, uint32_t block_bytes)
{
	return ((blocks_wide + 31) & ~31UL) * ((blocks_high + 31) & ~31UL) * block_bytes;
}

/* the bytes the level's tiles reach: the furthest block's offset, not the whole 32 x 32 block tiles. A
level less than 32 blocks high (or wide) fills only part of its last tiles, and the 360 keeps it in no more:
Floodgate's clouds_horizon_distant_color (512x32 DXT5) is 55296 bytes in its page, not 65536 - the whole tiles' size
did not fit, the required page's bytes past its own (its mips, then other bitmaps') were read instead, and its clouds
drew a coloured checkerboard; the Phantom's 384x393 maps (182256, 91120) were refused. Each matches the furthest offset
exactly. The furthest block is in the last two rows of tiles (the 360 lays a tile's halves out among its
neighbours'): those rows are looked at whole. HALO_H3X_TILED_SIZE=whole: the whole tiles, as before */
H3X_ALIGN uint32_t h3x_tiled_extent(uint32_t blocks_wide, uint32_t blocks_high, uint32_t block_bytes)
{
	static int whole = -1;
	uint32_t pitch = (blocks_wide + 31) & ~31UL, log_bytes = 0, x, y, furthest = 0;

	if (whole < 0)
		whole = getenv("HALO_H3X_TILED_SIZE") && !strcmp(getenv("HALO_H3X_TILED_SIZE"), "whole");
	if (!blocks_wide || !blocks_high)
		return 0;
	while ((1UL << log_bytes) < block_bytes)
		log_bytes++;
	if (whole || (1UL << log_bytes) != block_bytes)
		return h3x_tiled_size(blocks_wide, blocks_high, block_bytes);
	for (y = ((blocks_high - 1) & ~31UL) >= 32 ? ((blocks_high - 1) & ~31UL) - 32 : 0; y < blocks_high; y++)
	{
		for (x = 0; x < blocks_wide; x++)
		{
			uint32_t end = tiled_offset(x, y, pitch, log_bytes) + block_bytes;

			if (end > furthest)
				furthest = end;
		}
	}
	return furthest;
}

H3X_ALIGN boolean h3x_untile_at(unsigned char const *in, uint32_t in_size, unsigned char *out, uint32_t blocks_wide,
	uint32_t blocks_high, uint32_t block_bytes, int word, uint32_t x0, uint32_t y0)
{
	uint32_t pitch = (blocks_wide + x0 + 31) & ~31UL, log_bytes = 0, x, y;

	while ((1UL << log_bytes) < block_bytes)
		log_bytes++;
	if ((1UL << log_bytes) != block_bytes)
		return FALSE;
	for (y = 0; y < blocks_high; y++)
	{
		for (x = 0; x < blocks_wide; x++)
		{
			uint32_t from = tiled_offset(x + x0, y + y0, pitch, log_bytes);
			unsigned char *o = out + (y * blocks_wide + x) * block_bytes;

			if (from + block_bytes > in_size)
				return FALSE;
			memcpy(o, in + from, block_bytes);
			if (word == 2)
				h3x_swap16(o, block_bytes);
			else if (word == 4)
				h3x_swap32(o, block_bytes);
		}
	}
	return TRUE;
}

H3X_ALIGN boolean h3x_untile(unsigned char const *in, uint32_t in_size, unsigned char *out, uint32_t blocks_wide,
	uint32_t blocks_high, uint32_t block_bytes, int word)
{
	uint32_t pitch = (blocks_wide + 31) & ~31UL, log_bytes = 0, x, y;

	while ((1UL << log_bytes) < block_bytes)
		log_bytes++;
	if ((1UL << log_bytes) != block_bytes || in_size < h3x_tiled_extent(blocks_wide, blocks_high, block_bytes))
		return FALSE;
	for (y = 0; y < blocks_high; y++)
	{
		for (x = 0; x < blocks_wide; x++)
		{
			uint32_t from = tiled_offset(x, y, pitch, log_bytes);
			unsigned char *o = out + (y * blocks_wide + x) * block_bytes;

			if (from + block_bytes > in_size)
				return FALSE;
			memcpy(o, in + from, block_bytes);
			if (word == 2)
				h3x_swap16(o, block_bytes);
			else if (word == 4)
				h3x_swap32(o, block_bytes);
		}
	}
	return TRUE;
}

H3X_ALIGN uint32_t h3x_linear_size(uint32_t blocks_wide, uint32_t blocks_high, uint32_t block_bytes)
{
	if (!blocks_wide || !blocks_high)
		return 0;
	return (((blocks_wide + 31) & ~31UL) * (blocks_high - 1) + blocks_wide) * block_bytes;
}

H3X_ALIGN boolean h3x_unlinear(unsigned char const *in, uint32_t in_size, unsigned char *out, uint32_t blocks_wide,
	uint32_t blocks_high, uint32_t block_bytes, int word)
{
	uint32_t pitch = ((blocks_wide + 31) & ~31UL) * block_bytes, row = blocks_wide * block_bytes, y;

	if (in_size < h3x_linear_size(blocks_wide, blocks_high, block_bytes))
		return FALSE;
	for (y = 0; y < blocks_high; y++)
	{
		memcpy(out + y * row, in + y * pitch, row);
		if (word == 2)
			h3x_swap16(out + y * row, row);
		else if (word == 4)
			h3x_swap32(out + y * row, row);
	}
	return TRUE;
}

/* ---------- models (h3_spartan.c's reader) */

/* a packed unit vector of the 360's (a 32-bit word, little-endian once
swapped: x 10 bits, y 11, z 11, each signed) as three signed 16-bit
fractions, MCC's. The widths are measured on the disc's models: read this
way every normal, tangent and binormal has length 1 within a thousandth;
read as 11, 11, 10 the x and y of half the vectors took a stray sign bit
from the next field and the lengths spread from 0.3 to 1.7 */
H3X_ALIGN static void packed_to_shorts(uint32_t v, unsigned char *out)
{
	int32_t x = (int32_t)(v & 0x3FF), y = (int32_t)((v >> 10) & 0x7FF), z = (int32_t)((v >> 21) & 0x7FF);
	int32_t c[3];
	int k;

	if (x & 0x200)
		x -= 0x400;
	if (y & 0x400)
		y -= 0x800;
	if (z & 0x400)
		z -= 0x800;
	c[0] = x * 32767 / 511;
	c[1] = y * 32767 / 1023;
	c[2] = z * 32767 / 1023;
	for (k = 0; k < 3; k++)
	{
		short s = (short)(c[k] > 32767 ? 32767 : c[k] < -32767 ? -32767 : c[k]);

		out[2 * k] = (unsigned char)s;
		out[2 * k + 1] = (unsigned char)((unsigned short)s >> 8);
	}
	out[6] = out[7] = 0;
}

H3X_ALIGN unsigned char *h3x_model_vertices(unsigned char const *in, int32_t count, short stride, short *mcc_stride)
{
	short out_stride = stride == 32 ? 44 : 36;
	unsigned char *out;
	int32_t n;

	if ((stride != 24 && stride != 32) || count <= 0)
		return NULL;
	out = calloc((size_t)count, (size_t)out_stride);
	if (!out)
		return NULL;
	for (n = 0; n < count; n++)
	{
		unsigned char const *v = in + (uint32_t)stride * n;
		unsigned char *o = out + (uint32_t)out_stride * n;
		int k;

		/* position (4 x 16 bits), texture coordinates (2 x 16) */
		memcpy(o, v, 12);
		h3x_swap16(o, 12);
		/* normal, tangent, binormal: a packed word each */
		for (k = 0; k < 3; k++)
			packed_to_shorts(be32(v + 12 + 4 * k), o + 12 + 8 * k);
		/* (skinned) the nodes' indices and weights, four bytes each */
		if (stride == 32)
			memcpy(o + 36, v + 24, 8);
	}
	*mcc_stride = out_stride;
	return out;
}

/* ---------- animations (h3_animation.c) */

H3X_ALIGN static uint32_t le32_get(unsigned char const *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* one codec block (Halo 2's codecs, h2_animation.c codec_decode_port: its
header's codec and node counts bytes, its offsets and the regions between
them by kind - 16-bit quaternions, float translations and scales, 32-bit
key frame definitions, 8- or 16-bit key frames) made little-endian */
H3X_ALIGN static void codec_swap(unsigned char *d, uint32_t size)
{
	unsigned char codec;

	if (size < 12)
		return;
	codec = d[0];
	h3x_swap32(d + 4, 8);
	if ((codec == 1 || codec == 3 || codec == 8) && size >= 32)
	{
		uint32_t toff, soff;

		h3x_swap32(d + 12, 20);
		toff = le32_get(d + 12);
		soff = le32_get(d + 16);
		if (toff < 32 || toff > size || soff < toff || soff > size)
			return;
		if (codec == 8)
			h3x_swap32(d + 32, toff - 32);
		else
			h3x_swap16(d + 32, toff - 32);
		h3x_swap32(d + toff, soff - toff);
		h3x_swap32(d + soff, size - soff);
	}
	else if (codec >= 4 && codec <= 7 && size >= 48)
	{
		uint32_t o[8], key_size = codec == 4 || codec == 6 ? 1 : 2;
		int i;

		h3x_swap32(d + 12, 36);
		for (i = 0; i < 8; i++)
		{
			o[i] = le32_get(d + 12 + 4 * i);
			if (o[i] < 48 || o[i] > size || (i && o[i] < o[i - 1]))
				return;
		}
		h3x_swap32(d + 48, o[2] - 48);              /* the three channels' key frame definitions */
		if (key_size == 2)
			h3x_swap16(d + o[2], o[5] - o[2]);      /* their key frames */
		h3x_swap16(d + o[5], o[6] - o[5]);          /* rotations: 16-bit quaternions */
		h3x_swap32(d + o[6], size - o[6]);          /* translations, scales: floats */
	}
}

H3X_ALIGN void h3x_swap_animation(unsigned char *data, uint32_t static_size, uint32_t animated_size,
	uint32_t static_flags, uint32_t animated_flags, uint32_t movement)
{
	unsigned char *flags = data + static_size + animated_size;

	/* (the node flags: three arrays a block of 32-bit words, node n's bit
	n % 32 of word n / 32 - big-endian words on the 360: read as bytes the
	nodes past 24 of a word came out of the wrong byte, and a block's
	flagged nodes no longer matched its header's counts) */
	h3x_swap32(flags, static_flags + animated_flags);
	if (static_size)
		codec_swap(data, static_size);
	codec_swap(data + static_size, animated_size);
	/* (the movement data after the flags: floats) */
	h3x_swap32(flags + static_flags + animated_flags, movement);
}
