/*
RASTERIZER_GEOMETRY.H

header included in hcex build.
*/

#ifndef __RASTERIZER_GEOMETRY_H
#define __RASTERIZER_GEOMETRY_H
#include <stdint.h>
#pragma once

/* ---------- constants */

enum
{
	_rasterizer_vertex_type_environment_uncompressed = 0,
	_rasterizer_vertex_type_environment_compressed,
	_rasterizer_vertex_type_environment_lightmap_uncompressed,
	_rasterizer_vertex_type_environment_lightmap_compressed,
	_rasterizer_vertex_type_model_uncompressed,
	_rasterizer_vertex_type_model_compressed,
	_rasterizer_vertex_type_dynamic_unlit,
	_rasterizer_vertex_type_dynamic_lit,
	_rasterizer_vertex_type_dynamic_screen,
	_rasterizer_vertex_type_debug,
	_rasterizer_vertex_type_decal,
	_rasterizer_vertex_type_detail_object,
	NUMBER_OF_RASTERIZER_VERTEX_TYPES,
};

/* ---------- macros */

/* ---------- structures */

union real_vector3d;

struct vertex_buffer
{
	short type;
	word pad;
	int32_t count;
	int32_t offset;
#ifdef HALO_64BIT
	/* tag data: Xbox addresses */
	XPTR(void) base_address;
	XPTR(IDirect3DVertexBuffer8) hardware_format;
#else
	void *base_address;
	void *hardware_format;
#endif
};

enum
{
	_triangle_buffer_type_triangles,
	_triangle_buffer_type_precompiled_strip,
	NUMBER_OF_TRIANGLE_BUFFER_TYPES,
};

struct triangle_buffer
{
	short type;
	word pad;
	int32_t count;
#ifdef HALO_64BIT
	/* tag data: Xbox addresses */
	XPTR(void) base_address;
	XPTR(IDirect3DIndexBuffer8) hardware_format;
#else
	void *base_address;
	void *hardware_format;
#endif
};

/* ---------- prototypes/RASTERIZER_GEOMETRY.C */

union real_vector3d uncompress_int32_to_real_vector3d(
	uint32_t compressed);

byte compress_real_to_int8(
	real value);

uint32_t compress_real_vector3d_to_int32_clamp(
	union real_vector3d const *vector);

int32_t rasterizer_geometry_get_vertex_size(
	short type);

void rasterizer_geometry_uncompress_vertices(
	short type,
	int32_t count,
	void *uncompressed,
	int32_t uncompressed_size,
	void *compressed,
	int32_t compressed_size);

void rasterizer_geometry_compress_vertices(
	short type,
	int32_t count,
	void *compressed,
	int32_t compressed_size,
	void *uncompressed,
	int32_t uncompressed_size);

/* ---------- globals */

/* ---------- public code */

#endif // __RASTERIZER_GEOMETRY_H
