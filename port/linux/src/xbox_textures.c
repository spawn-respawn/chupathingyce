/*
XBOX_TEXTURES.C

Xbox texture decoding and the OpenGL texture cache.

An Xbox texture is a Direct3D header - Common, Data (physical address),
Lock, Format and Size - over texels in guest memory. Power-of-two textures
are swizzled (Morton order, one level after another); textures with a Size
field are linear, with a pitch, and are addressed with texel coordinates.
DXT textures are stored as plain 4x4 blocks. Everything except DXT is
converted to 32-bit BGRA on upload (BC7, a Custom Edition map's, decoded).

A cached texture stays valid until any page it was read from is written;
memory_watch.c detects that by write-protecting the pages.
*/

#include "xgpu.h"
#include "xgpu_bc_decode.h"
#include "../../../engine/render/texel_decode.h"
#include "hud_hires.h"
#include "menu_files.h"
#include "text_hires.h"
#include "port_config.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#ifdef HALO_GL_ES
#define GL_BGRA GL_RGBA
#endif
#include <stdlib.h>
#include <string.h>

#ifndef GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83f1
#define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT 0x83f2
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83f3
#endif

/* ---------- formats */

enum
{
	_texel_unknown,
	_texel_dxt1 = CHUPA_TEXEL_FORMAT_COUNT, _texel_dxt3, _texel_dxt5, _texel_bc7,
};

struct format_information
{
	unsigned char kind;
	unsigned char bytes; /* per texel; per 4x4 block for DXT and BC7 */
	unsigned char linear;
};

static struct format_information format_information(DWORD format)
{
	static const struct format_information table[0x43] =
	{
		[0x00] = { CHUPA_TEXEL_L8, 1, 0 },
		[0x01] = { CHUPA_TEXEL_AL8, 1, 0 },
		[0x02] = { CHUPA_TEXEL_A1R5G5B5, 2, 0 },
		[0x03] = { CHUPA_TEXEL_X1R5G5B5, 2, 0 },
		[0x04] = { CHUPA_TEXEL_A4R4G4B4, 2, 0 },
		[0x05] = { CHUPA_TEXEL_R5G6B5, 2, 0 },
		[0x06] = { CHUPA_TEXEL_A8R8G8B8, 4, 0 },
		[0x07] = { CHUPA_TEXEL_X8R8G8B8, 4, 0 },
		[0x0b] = { CHUPA_TEXEL_P8, 1, 0 },
		[0x0c] = { _texel_dxt1, 8, 0 },
		[0x0e] = { _texel_dxt3, 16, 0 },
		[0x0f] = { _texel_dxt5, 16, 0 },
		[0x10] = { CHUPA_TEXEL_A1R5G5B5, 2, 1 },
		[0x11] = { CHUPA_TEXEL_R5G6B5, 2, 1 },
		[0x12] = { CHUPA_TEXEL_A8R8G8B8, 4, 1 },
		[0x13] = { CHUPA_TEXEL_L8, 1, 1 },
		[0x16] = { CHUPA_TEXEL_R8B8, 2, 1 },
		[0x17] = { CHUPA_TEXEL_G8B8, 2, 1 },
		[0x19] = { CHUPA_TEXEL_A8, 1, 0 },
		[0x1a] = { CHUPA_TEXEL_A8L8, 2, 0 },
		[0x1b] = { CHUPA_TEXEL_AL8, 1, 1 },
		[0x1c] = { CHUPA_TEXEL_X1R5G5B5, 2, 1 },
		[0x1d] = { CHUPA_TEXEL_A4R4G4B4, 2, 1 },
		[0x1e] = { CHUPA_TEXEL_X8R8G8B8, 4, 1 },
		[0x1f] = { CHUPA_TEXEL_A8, 1, 1 },
		[0x20] = { CHUPA_TEXEL_A8L8, 2, 1 },
		[0x24] = { CHUPA_TEXEL_YUY2, 2, 1 },
		[0x25] = { CHUPA_TEXEL_UYVY, 2, 1 },
		[0x27] = { CHUPA_TEXEL_R6G5B5, 2, 0 },
		[0x28] = { CHUPA_TEXEL_G8B8, 2, 0 },
		[0x29] = { CHUPA_TEXEL_R8B8, 2, 0 },
		[0x2a] = { CHUPA_TEXEL_D24S8, 4, 0 },
		[0x2b] = { CHUPA_TEXEL_D24S8, 4, 0 },
		[0x2c] = { CHUPA_TEXEL_D16, 2, 0 },
		[0x2d] = { CHUPA_TEXEL_D16, 2, 0 },
		[0x2e] = { CHUPA_TEXEL_D24S8, 4, 1 },
		[0x2f] = { CHUPA_TEXEL_D24S8, 4, 1 },
		[0x30] = { CHUPA_TEXEL_D16, 2, 1 },
		[0x31] = { CHUPA_TEXEL_D16, 2, 1 },
		[0x32] = { CHUPA_TEXEL_L16, 2, 0 },
		[0x33] = { CHUPA_TEXEL_V16U16, 4, 0 },
		[0x35] = { CHUPA_TEXEL_L16, 2, 1 },
		[0x36] = { CHUPA_TEXEL_V16U16, 4, 1 },
		[0x37] = { CHUPA_TEXEL_R6G5B5, 2, 1 },
		[0x38] = { CHUPA_TEXEL_R5G5B5A1, 2, 0 },
		[0x39] = { CHUPA_TEXEL_R4G4B4A4, 2, 0 },
		[0x3a] = { CHUPA_TEXEL_A8B8G8R8, 4, 0 },
		[0x3b] = { CHUPA_TEXEL_B8G8R8A8, 4, 0 },
		[0x3c] = { CHUPA_TEXEL_R8G8B8A8, 4, 0 },
		[0x3d] = { CHUPA_TEXEL_R5G5B5A1, 2, 1 },
		[0x3e] = { CHUPA_TEXEL_R4G4B4A4, 2, 1 },
		[0x3f] = { CHUPA_TEXEL_A8B8G8R8, 4, 1 },
		[0x40] = { CHUPA_TEXEL_B8G8R8A8, 4, 1 },
		[0x41] = { CHUPA_TEXEL_R8G8B8A8, 4, 1 },
		[D3DFMT_PORT_BC7] = { _texel_bc7, 16, 0 },
	};
	struct format_information unknown = { CHUPA_TEXEL_A8R8G8B8, 4, 0 };

	if (format < sizeof(table) / sizeof(table[0]) && table[format].kind != _texel_unknown)
		return table[format];
	return unknown;
}

static BOOL kind_compressed(unsigned char kind)
{
	return kind == _texel_dxt1 || kind == _texel_dxt3 || kind == _texel_dxt5 || kind == _texel_bc7;
}

/* ---------- geometry of a texture in memory */

static unsigned long floor_log2(unsigned long value)
{
	unsigned long result = 0;

	while (value > 1)
	{
		value >>= 1;
		result++;
	}
	return result;
}

static unsigned long level_dimension(unsigned long base, unsigned long level)
{
	unsigned long value = base >> level;

	return value ? value : 1;
}

void xgpu_texture_describe(DWORD format_word, DWORD size_word, struct xgpu_texture_description *description)
{
	struct format_information information;

	memset(description, 0, sizeof(*description));
	description->format = (format_word & D3DFORMAT_FORMAT_MASK) >> D3DFORMAT_FORMAT_SHIFT;
	information = format_information(description->format);
	description->cube_map = (format_word & D3DFORMAT_CUBEMAP) != 0;
	description->compressed = kind_compressed(information.kind);
	if (size_word)
	{
		description->width = (size_word & D3DSIZE_WIDTH_MASK) + 1;
		description->height = ((size_word & D3DSIZE_HEIGHT_MASK) >> D3DSIZE_HEIGHT_SHIFT) + 1;
		description->depth = 1;
		description->levels = 1;
		description->pitch = (((size_word & D3DSIZE_PITCH_MASK) >> D3DSIZE_PITCH_SHIFT) + 1) * D3DTEXTURE_PITCH_ALIGNMENT;
		description->linear = TRUE;
	}
	else
	{
		description->width = 1UL << ((format_word & D3DFORMAT_USIZE_MASK) >> D3DFORMAT_USIZE_SHIFT);
		description->height = 1UL << ((format_word & D3DFORMAT_VSIZE_MASK) >> D3DFORMAT_VSIZE_SHIFT);
		description->depth = 1UL << ((format_word & D3DFORMAT_PSIZE_MASK) >> D3DFORMAT_PSIZE_SHIFT);
		description->levels = (format_word & D3DFORMAT_MIPMAP_MASK) >> D3DFORMAT_MIPMAP_SHIFT;
		if (!description->levels)
			description->levels = 1;
		description->linear = information.linear;
		description->pitch = description->width * information.bytes;
	}
	if ((format_word & D3DFORMAT_DIMENSION_MASK) >> D3DFORMAT_DIMENSION_SHIFT != 3)
		description->depth = 1;
}

static unsigned long level_bytes(const struct xgpu_texture_description *description, unsigned long level)
{
	struct format_information information = format_information(description->format);
	unsigned long width = level_dimension(description->width, level);
	unsigned long height = level_dimension(description->height, level);
	unsigned long depth = level_dimension(description->depth, level);

	if (description->compressed)
		return ((width + 3) / 4) * ((height + 3) / 4) * information.bytes * depth;
	if (description->linear)
		return description->pitch * height;
	return width * height * depth * information.bytes;
}

unsigned long xgpu_texture_level_offset(const struct xgpu_texture_description *description, unsigned long level)
{
	unsigned long offset = 0;
	unsigned long index;

	for (index = 0; index < level && index < description->levels; index++)
		offset += level_bytes(description, index);
	return offset;
}

unsigned long xgpu_texture_face_size(const struct xgpu_texture_description *description)
{
	unsigned long size = xgpu_texture_level_offset(description, description->levels);

	if (description->cube_map)
		size = (size + D3DTEXTURE_CUBEFACE_ALIGNMENT - 1) & ~(unsigned long)(D3DTEXTURE_CUBEFACE_ALIGNMENT - 1);
	return size;
}

/* whether the size is one D3DDevice_GetDeviceCaps allows (d3d8_gl.c): up
to 4096 by 4096, and 512 each way for a volume */
static BOOL texture_size_supported(const struct xgpu_texture_description *description)
{
	if (description->depth > 1)
		return description->width <= 512 && description->height <= 512 && description->depth <= 512;
	return description->width <= 4096 && description->height <= 4096;
}

unsigned long xgpu_texture_level_pitch(const struct xgpu_texture_description *description, unsigned long level)
{
	struct format_information information = format_information(description->format);

	if (description->linear)
		return description->pitch;
	if (description->compressed)
		return ((level_dimension(description->width, level) + 3) / 4) * information.bytes;
	return level_dimension(description->width, level) * information.bytes;
}

/* Decode the one level the texture cache has mapped. Halo PC rows are
tight even when a guest Size word limits the level's mapped bytes. */
static BOOL decode_level(const struct xgpu_texture_description *description, unsigned long level,
	const unsigned char *source, const D3DCOLOR *palette, unsigned long *destination)
{
	const struct format_information information = format_information(description->format);
	const BOOL linear = description->linear || description->pc_layout;
	const struct chupa_texel_layout layout = {
		.format = (enum chupa_texel_format)information.kind,
		.width = level_dimension(description->width, level),
		.height = level_dimension(description->height, level),
		.depth = level_dimension(description->depth, level),
		.order = linear ? CHUPA_TEXEL_LINEAR : CHUPA_TEXEL_MORTON,
		.pitch_bytes = description->linear && !description->pc_layout ? description->pitch :
			(size_t)level_dimension(description->width, level) * information.bytes,
	};
	const size_t destination_bytes = (size_t)layout.width * layout.height * layout.depth *
		sizeof(*destination);

	return chupa_texel_decode(&layout, source, level_bytes(description, level), palette,
		palette ? 256 * sizeof(*palette) : 0, destination, destination_bytes);
}

static void bc7_decode_level(const unsigned char *source, unsigned long width, unsigned long height,
	unsigned long depth, unsigned long *destination)
{
	xgpu_bc_decode_level(CHUPA_BC7, source, width, height, depth, destination);
}

#if defined(HALO_GL_ES) || !defined(HALO_CONSOLE_NO_GUIDE)
static void dxt_decode_level(unsigned char kind, const unsigned char *source, unsigned long width, unsigned long height,
	unsigned long depth, unsigned long *destination)
{
	enum chupa_bc_format format = kind == _texel_dxt1 ? CHUPA_BC1 : kind == _texel_dxt3 ? CHUPA_BC2 : CHUPA_BC3;

	xgpu_bc_decode_level(format, source, width, height, depth, destination);
}
#endif

static GLenum compressed_format(unsigned char kind)
{
	switch (kind)
	{
	case _texel_dxt1: return GL_COMPRESSED_RGBA_S3TC_DXT1_EXT;
	case _texel_dxt3: return GL_COMPRESSED_RGBA_S3TC_DXT3_EXT;
	default: return GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
	}
}

/* ---------- upload */

/* debug.texture_dump_directory writes level 0 of every upload as a TGA, read back from GL */
static void texture_dump(GLenum target, const struct xgpu_texture_description *description)
{
#ifdef HALO_GL_ES
	/* ES cannot read textures back */
	(void)target;
	(void)description;
}
#else
	static unsigned long dump_index = 0;
	const char *directory = *config_string("debug.texture_dump_directory") ?
		config_string("debug.texture_dump_directory") : NULL;
	unsigned long width = description->width, height = description->height;
	unsigned char header[18];
	unsigned char *pixels;
	char path[512];
	FILE *file;

	if (!directory || target != GL_TEXTURE_2D)
		return;
	pixels = malloc(width * height * 4);
	if (!pixels)
		return;
	glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_BYTE, pixels);
	snprintf(path, sizeof(path), "%s/tex%05lu_fmt%02x_%lux%lu.tga", directory, dump_index++,
		(unsigned)description->format, width, height);
	file = fopen(path, "wb");
	if (file)
	{
		memset(header, 0, sizeof(header));
		header[2] = 2;
		header[12] = (unsigned char)width; header[13] = (unsigned char)(width >> 8);
		header[14] = (unsigned char)height; header[15] = (unsigned char)(height >> 8);
		header[16] = 32; header[17] = 0x28;
		fwrite(header, 1, sizeof(header), file);
		fwrite(pixels, 4, width * height, file);
		fclose(file);
	}
	free(pixels);
}
#endif

#if defined(HALO_BGFX) || defined(HALO_CONSOLE_NATIVE_RENDERER)
BOOL xgpu_texture_decode_level(const struct xgpu_texture_description *description, unsigned long level,
	const unsigned char *source, const D3DCOLOR *palette, unsigned long *destination)
{
	/* (a BC7 one decoded as the OpenGL upload decodes it) */
	if (format_information(description->format).kind == _texel_bc7)
	{
		bc7_decode_level(source, level_dimension(description->width, level), level_dimension(description->height, level),
			level_dimension(description->depth, level), destination);
		return TRUE;
	}
	return decode_level(description, level, source, palette, destination);
}

int xgpu_texture_dxt(const struct xgpu_texture_description *description)
{
	switch (format_information(description->format).kind)
	{
	case _texel_dxt1: return 1;
	case _texel_dxt3: return 3;
	case _texel_dxt5: return 5;
	default: return 0;
	}
}

BOOL xgpu_texture_bc7(const struct xgpu_texture_description *description)
{
	return format_information(description->format).kind == _texel_bc7;
}

unsigned long xgpu_texture_level_bytes(const struct xgpu_texture_description *description, unsigned long level)
{
	return level_bytes(description, level);
}
#endif

#if defined(HALO_BGFX) && (defined(HALO_GL_ES) || !defined(HALO_CONSOLE_NO_GUIDE))
BOOL xgpu_texture_dxt_decode_level(const struct xgpu_texture_description *description, unsigned long level,
	const unsigned char *source, unsigned long *destination)
{
	unsigned char kind = format_information(description->format).kind;

	if (kind != _texel_dxt1 && kind != _texel_dxt3 && kind != _texel_dxt5)
		return FALSE;
	dxt_decode_level(kind, source, level_dimension(description->width, level),
		level_dimension(description->height, level), level_dimension(description->depth, level), destination);
	return TRUE;
}
#endif

static void upload(GLuint texture, GLenum target, const struct xgpu_texture_description *description,
	const unsigned char *base, const D3DCOLOR *palette)
{
	struct format_information information = format_information(description->format);
	unsigned long face_count = description->cube_map ? 6 : 1;
	unsigned long face_size = xgpu_texture_face_size(description);
	unsigned long largest = description->width * description->height * description->depth;
	BOOL decode_compressed = FALSE;
	unsigned long *converted;
	unsigned long face, level;

#ifdef HALO_GL_ES
	decode_compressed = description->compressed && !xgpu_capabilities.s3tc;
#endif
	if (information.kind == _texel_bc7)
		decode_compressed = TRUE;
	converted = description->compressed && !decode_compressed ? NULL : malloc(largest * sizeof(unsigned long));
	if (!converted && !(description->compressed && !decode_compressed))
	{
		platform_log("textures: no memory to convert a %lux%lux%lu texture; it is not drawn",
			description->width, description->height, description->depth);
		return;
	}
	glBindTexture(target, texture);
	xgpu_gl_state_invalidate();
	/* the channel each channel is sampled from, set on every upload: a
	texture object is reused for whatever pixels arrive at its address */
	{
		GLint channels[4] = { GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA };

#ifdef HALO_GL_ES
		/* converted texels are BGRA in memory (32-bit ARGB words); ES takes
		RGBA */
		if (converted)
		{
			channels[0] = GL_BLUE;
			channels[2] = GL_RED;
		}
#endif
		/* (a Halo PC HUD meter's bitmap is sampled as it is: the meter
		shader reads its fill order and shape where Halo PC keeps them,
		rasterizer_xbox_dynavobgeom.c, and a static element drawing the
		same bitmap needs its own colors) */
		/* a Halo PC multipurpose map: specular (blue), self-illumination
		(green), color change (alpha) and the auxiliary mask (red) sampled
		where the Xbox's model shaders read them, red, green, blue and alpha
		(D3DCOMMON_PORT_PC_MULTIPURPOSE) */
		if (description->pc_multipurpose)
		{
			GLint red = channels[0];

			channels[0] = channels[2];
			channels[2] = channels[3];
			channels[3] = red;
		}
		glTexParameteri(target, GL_TEXTURE_SWIZZLE_R, channels[0]);
		glTexParameteri(target, GL_TEXTURE_SWIZZLE_G, channels[1]);
		glTexParameteri(target, GL_TEXTURE_SWIZZLE_B, channels[2]);
		glTexParameteri(target, GL_TEXTURE_SWIZZLE_A, channels[3]);
	}
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexParameteri(target, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(target, GL_TEXTURE_MAX_LEVEL, (GLint)description->levels - 1);
	for (face = 0; face < face_count; face++)
	{
		GLenum image_target = description->cube_map ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + face : target;

		for (level = 0; level < description->levels; level++)
		{
			const unsigned char *source = base + face * face_size + xgpu_texture_level_offset(description, level);
			GLsizei width = (GLsizei)level_dimension(description->width, level);
			GLsizei height = (GLsizei)level_dimension(description->height, level);
			GLsizei depth = (GLsizei)level_dimension(description->depth, level);

			/* (Halo PC's cube map: its levels one after another, each the six
			faces', the second and third swapped) */
			if (description->pc_layout && description->cube_map)
				source = base + xgpu_texture_level_offset(description, level) * 6 +
					(face == 1 ? 2 : face == 2 ? 1 : face) * level_bytes(description, level);

			if (description->compressed && !decode_compressed)
			{
				if (target == GL_TEXTURE_3D)
					glCompressedTexImage3D(image_target, (GLint)level, compressed_format(information.kind), width, height, depth, 0,
						(GLsizei)level_bytes(description, level), source);
				else
					glCompressedTexImage2D(image_target, (GLint)level, compressed_format(information.kind), width, height, 0,
						(GLsizei)level_bytes(description, level), source);
			}
			else
			{
				if (information.kind == _texel_bc7)
					bc7_decode_level(source, (unsigned long)width, (unsigned long)height, (unsigned long)depth,
						converted);
				else
#ifdef HALO_GL_ES
				if (decode_compressed)
					dxt_decode_level(information.kind, source, (unsigned long)width, (unsigned long)height,
						(unsigned long)depth, converted);
				else
#endif
				if (!decode_level(description, level, source, palette, converted))
				{
					platform_log("textures: invalid layout for a %lux%lux%lu texture; it is not drawn",
						description->width, description->height, description->depth);
					free(converted);
					return;
				}
#ifdef HALO_BIG_ENDIAN
				/* (each texel is a host word, 0xAARRGGBB: GL_BGRA's bytes are a
				little-endian word's) */
				{
					unsigned long texel, texels = (unsigned long)width * (unsigned long)height *
						(unsigned long)(target == GL_TEXTURE_3D ? depth : 1);

					for (texel = 0; texel < texels; texel++)
						converted[texel] = __builtin_bswap32(converted[texel]);
				}
#endif
				if (target == GL_TEXTURE_3D)
					glTexImage3D(image_target, (GLint)level, GL_RGBA8, width, height, depth, 0, GL_BGRA, GL_UNSIGNED_BYTE, converted);
				else
					glTexImage2D(image_target, (GLint)level, GL_RGBA8, width, height, 0, GL_BGRA, GL_UNSIGNED_BYTE, converted);
			}
		}
	}
	free(converted);
	texture_dump(target, description);
}

/* MCC bounded immutable upload. The original guest-memory uploader above
 * remains unchanged; native format decoding is shared, ownership is separate. */
BOOL xgpu_mcc_texture_upload(GLuint texture, GLenum target, const struct xgpu_texture_description *description,
	void const *pixels, unsigned long bytes, const D3DCOLOR *palette)
{
	const unsigned char *base = pixels;
	struct format_information information = format_information(description->format);
	unsigned long face_count = description->cube_map ? 6 : 1;
	unsigned long face_size = xgpu_texture_face_size(description);
	unsigned long largest = description->width * description->height * description->depth;
	BOOL decode_compressed = FALSE;
	unsigned long *converted;
	unsigned long face, level;
	GLenum gl_error;
	GLint maximum;
	/* MCC effects can use a 15360-pixel strip. Keep the legacy texture cache's
	 * size policy unchanged; this entry point owns only checked MCC pixels. */
	if (!base || !description->width || !description->height || !description->depth ||
		description->width > 16384 || description->height > 16384 || description->depth > 512 ||
		(description->depth > 1 && (description->width > 512 || description->height > 512)) ||
		!description->levels || description->levels > 14 || !face_size || face_size > bytes / face_count ||
		information.kind == _texel_unknown) return FALSE;
	glGetIntegerv(target == GL_TEXTURE_CUBE_MAP ? GL_MAX_CUBE_MAP_TEXTURE_SIZE :
		target == GL_TEXTURE_3D ? GL_MAX_3D_TEXTURE_SIZE : GL_MAX_TEXTURE_SIZE, &maximum);
	if (maximum <= 0 || description->width > (unsigned long)maximum ||
		description->height > (unsigned long)maximum || description->depth > (unsigned long)maximum) {
		platform_log("mcc textures: %lux%lux%lu exceeds this GPU's %d-texel limit",
			description->width,description->height,description->depth,maximum);
		return FALSE;
	}
	/* Account for this upload's errors independently of earlier rendering. */
	gl_error = glGetError();
	if (gl_error != GL_NO_ERROR)
		platform_log("mcc textures: prior GL error %lx", (unsigned long)gl_error);

#ifdef HALO_ANDROID
	decode_compressed = description->compressed && !xgpu_capabilities.s3tc;
#endif
	converted = description->compressed && !decode_compressed ? NULL : malloc(largest * sizeof(unsigned long));
	if (!converted && !(description->compressed && !decode_compressed))
	{
		platform_log("mcc textures: no memory to convert a %lux%lux%lu texture; it is not drawn",
			description->width, description->height, description->depth);
		return FALSE;
	}
	glBindTexture(target, texture);
	xgpu_gl_state_invalidate();
	/* the channel of the texels each channel is sampled from, set on every
	upload: a texture object can be reused for other texels */
	{
		GLint channels[4] = { GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA };

#ifdef HALO_ANDROID
		/* converted texels are BGRA in memory (32-bit ARGB words); ES takes
		RGBA */
		if (converted)
		{
			channels[0] = GL_BLUE;
			channels[2] = GL_RED;
		}
#endif

		glTexParameteri(target, GL_TEXTURE_SWIZZLE_R, channels[0]);
		glTexParameteri(target, GL_TEXTURE_SWIZZLE_G, channels[1]);
		glTexParameteri(target, GL_TEXTURE_SWIZZLE_B, channels[2]);
		glTexParameteri(target, GL_TEXTURE_SWIZZLE_A, channels[3]);
	}
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexParameteri(target, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(target, GL_TEXTURE_MAX_LEVEL, (GLint)description->levels - 1);
	for (face = 0; face < face_count; face++)
	{
		GLenum image_target = description->cube_map ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + face : target;

		for (level = 0; level < description->levels; level++)
		{
			const unsigned char *source = base + face * face_size + xgpu_texture_level_offset(description, level);
			GLsizei width = (GLsizei)level_dimension(description->width, level);
			GLsizei height = (GLsizei)level_dimension(description->height, level);
			GLsizei depth = (GLsizei)level_dimension(description->depth, level);

			if (description->compressed && !decode_compressed)
			{
				if (target == GL_TEXTURE_3D)
					glCompressedTexImage3D(image_target, (GLint)level, compressed_format(information.kind), width, height, depth, 0,
						(GLsizei)level_bytes(description, level), source);
				else
					glCompressedTexImage2D(image_target, (GLint)level, compressed_format(information.kind), width, height, 0,
						(GLsizei)level_bytes(description, level), source);
			}
			else
			{
#ifdef HALO_ANDROID
				if (decode_compressed)
					dxt_decode_level(information.kind, source, (unsigned long)width, (unsigned long)height,
						(unsigned long)depth, converted);
				else
#endif
				if (!decode_level(description, level, source, palette, converted))
				{
					platform_log("mcc textures: invalid layout for a %lux%lux%lu texture; it is not drawn",
						description->width, description->height, description->depth);
					free(converted);
					return FALSE;
				}
				if (target == GL_TEXTURE_3D)
					glTexImage3D(image_target, (GLint)level, GL_RGBA8, width, height, depth, 0, GL_BGRA, GL_UNSIGNED_BYTE, converted);
				else
					glTexImage2D(image_target, (GLint)level, GL_RGBA8, width, height, 0, GL_BGRA, GL_UNSIGNED_BYTE, converted);
			}
		}
	}
	free(converted);
	gl_error = glGetError();
	if (gl_error != GL_NO_ERROR) {
		platform_log("mcc textures: upload failed, GL error %lx", (unsigned long)gl_error);
		return FALSE;
	}
	texture_dump(target, description);
	return TRUE;
}

/* ---------- cache */

struct texture_entry
{
	struct texture_entry *next;
	DWORD data, format_word, size_word;
	unsigned long palette_hash;
	GLuint texture;
	GLenum target;
	struct xgpu_texture_description description;
	unsigned long address, size;
	unsigned long generation;
	unsigned long last_used_frame;
	/* the high-res HUD texture drawn in its place (hud_hires.h), or -1, as
of its settings' changes (hud_hires_settings) */
	long override;
	unsigned long override_settings;
	/* the newest generation of its pages (memory_watch_generation) as of the
	memory watch serial read before it was found: the same while no watched
	page has been written since (0: never found) */
	unsigned long watched_serial, watched_generation;
};

#define TEXTURE_BUCKET_COUNT 4096
#define TEXTURE_SWEEP_SECONDS 10
#define TEXTURE_IDLE_SECONDS 30
#define TEXTURE_SWEEP_COUNT (TEXTURE_IDLE_SECONDS / TEXTURE_SWEEP_SECONDS)
#define MAXIMUM_PALETTE_VARIANTS 8

static struct texture_entry *texture_buckets[TEXTURE_BUCKET_COUNT];

/* Draws mostly bind the textures the draws before them bound. A lookup of a
texture that is not palettized is remembered with the memory watch serial it
started at: while no watched page has been written since, and no texture
has been dropped, the same lookup finds the same current texture. */
#define RECENT_TEXTURE_COUNT 512

static struct
{
	DWORD data, format_word, size_word;
	struct texture_entry *entry;
	unsigned long watch_serial;
	unsigned long drop_serial;
} recent_textures[RECENT_TEXTURE_COUNT];
static unsigned long texture_drop_serial = 1;
static unsigned long texture_frame = 0;
/* the frame of each of the last sweeps, a sweep apart, and when the next
is due */
static unsigned long texture_sweep_frames[TEXTURE_SWEEP_COUNT];
static unsigned long texture_sweep_count = 0;
static Uint64 texture_next_sweep = 0;

/* (every bit of the three mixed into the top ones: textures are aligned,
and few sizes and formats are common) */
static unsigned long bucket_index(DWORD data, DWORD format_word, DWORD size_word)
{
	unsigned long hash = (unsigned long)data * 2654435761UL ^ (unsigned long)format_word * 2246822519UL ^
		(unsigned long)size_word * 3266489917UL;

	return ((hash & 0xffffffffUL) >> 20) % TEXTURE_BUCKET_COUNT;
}

/* palettized textures are cached per palette contents: the game rewrites
palettes freely, and often cycles a texture through a few of them */
static unsigned long palette_hash(const D3DCOLOR *palette)
{
	unsigned long hash = 2166136261UL, index;

	if (!palette)
		return 0;
	for (index = 0; index < 256; index++)
		hash = (hash ^ palette[index]) * 16777619UL;
	return hash ? hash : 1;
}

/* an entry's GL texture and description: its high-res HUD texture's, if it has
one, with the bitmap's own size (which its coordinates are in) */
static GLuint texture_entry_result(struct texture_entry *entry, GLenum *target,
	struct xgpu_texture_description *description)
{
	*target = entry->target;
	*description = entry->description;
	/* (the high-res text's atlas, for its placeholder bitmap: text_hires.h) */
	{
		GLuint atlas = text_hires_atlas_texture(entry->data);

		if (atlas)
		{
			description->levels = 1;
			/* (distance fields are read between their texels: filtered,
			and decoded by the shader) */
			if (text_hires_atlas_fields())
				description->hires = description->hires_fields = TRUE;
			return atlas;
		}
	}
	/* (a menu's bitmap: menu_files.h) */
	{
		unsigned long levels;
		GLuint art = menu_art_texture(entry->data, &levels);

		if (art)
		{
			description->levels = levels;
			description->hires = TRUE;
			return art;
		}
	}
	if (entry->override >= 0)
	{
		GLuint texture = hud_hires_override_texture(entry->override, &description->levels);

		if (texture)
		{
			description->hires = TRUE;
			description->hires_coverage = hud_hires_override_coverage(entry->override);
			description->hires_point_threshold = hud_hires_override_point_threshold(entry->override);
			return texture;
		}
	}
	return entry->texture;
}

/* A new texture's name. On desktop OpenGL they come 64 at a time: a
glGenTextures call each could stall Windows drivers the first time a
texture was drawn. A name holds no storage until its image is uploaded,
and the cache entry owns it once handed out. Based on work by chester
(GulchCE). */
static GLuint texture_name_new(void)
{
#if !defined(HALO_GL_ES) && !defined(HALO_CONSOLE_GL_LAYER)
	static GLuint names[64];
	static unsigned long name_count;

	if (!name_count)
	{
		unsigned long i;

		memset(names, 0, sizeof(names));
		glGenTextures((GLsizei)(sizeof(names) / sizeof(names[0])), names);
		for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
		{
			if (names[i])
				names[name_count++] = names[i];
		}
	}
	return name_count ? names[--name_count] : 0;
#else
	GLuint texture = 0;

	glGenTextures(1, &texture);
	return texture;
#endif
}

#ifndef HALO_CONSOLE_NO_GUIDE
unsigned char *xgpu_texture_rgba(const DWORD *resource, unsigned long *width, unsigned long *height)
{
	struct xgpu_texture_description description;
	struct format_information information;
	const unsigned char *source;
	unsigned long *texels, count, index, size;
	unsigned char *rgba;
	DWORD data = resource[1];
#ifdef HALO_64BIT
	unsigned int address = (unsigned int)data | PLATFORM_CONTIGUOUS_BASE;
#else
	unsigned long address = (unsigned long)PLATFORM_PHYSICAL_TO_VIRTUAL(data);
#endif

	xgpu_texture_describe(resource[3], resource[4], &description);
	description.pc_layout = (resource[0] & D3DCOMMON_PORT_PC_LAYOUT) != 0;
	information = format_information(description.format);
	/* (a plain picture: no cube, volume or palette, and not a huge one) */
	if (description.cube_map || description.depth > 1 || !description.width || !description.height ||
		description.width > 1024 || description.height > 1024 || information.kind == CHUPA_TEXEL_P8 ||
		information.kind == _texel_unknown || resource[0] & (D3DCOMMON_PORT_PC_METER | D3DCOMMON_PORT_PC_MULTIPURPOSE))
	{
		return NULL;
	}
	size = level_bytes(&description, 0);
#ifdef HALO_64BIT
	source = xbox_pointer(address);
#else
	source = (const unsigned char *)address;
#endif
	if (!size || !platform_is_contiguous((void *)source) || !platform_is_contiguous((void *)(source + size - 1)))
		return NULL;
	count = description.width * description.height;
	texels = malloc(count * sizeof(unsigned long));
	rgba = malloc(count * 4);
	if (!texels || !rgba)
	{
		free(texels);
		free(rgba);
		return NULL;
	}
	if (information.kind == _texel_bc7)
		bc7_decode_level(source, description.width, description.height, 1, texels);
	else if (description.compressed)
		dxt_decode_level(information.kind, source, description.width, description.height, 1, texels);
	else if (!decode_level(&description, 0, source, NULL, texels))
	{
		free(texels);
		free(rgba);
		return NULL;
	}
	/* (0xAARRGGBB words to R, G, B, A bytes) */
	for (index = 0; index < count; index++)
	{
		unsigned long texel = texels[index];

		rgba[index * 4] = (unsigned char)(texel >> 16);
		rgba[index * 4 + 1] = (unsigned char)(texel >> 8);
		rgba[index * 4 + 2] = (unsigned char)texel;
		rgba[index * 4 + 3] = (unsigned char)(texel >> 24);
	}
	free(texels);
	*width = description.width;
	*height = description.height;
	return rgba;
}
#endif

GLuint xgpu_texture_get(const DWORD *resource, const D3DCOLOR *palette, GLenum *target,
	struct xgpu_texture_description *description)
{
	GLuint mcc_texture;
	if (xgpu_mcc_texture_get(resource, palette, &mcc_texture, target, description))
		return mcc_texture;

	DWORD data = resource[1], format_word = resource[3], size_word = resource[4];
	struct texture_entry **bucket = &texture_buckets[bucket_index(data, format_word, size_word)];
	struct texture_entry *entry;
	unsigned long generation;
	BOOL palettized = ((format_word & D3DFORMAT_FORMAT_MASK) >> D3DFORMAT_FORMAT_SHIFT) == 0x0b;
	unsigned long hash = palettized ? palette_hash(palette) : 0;

	struct texture_entry *oldest_variant = NULL;
	unsigned long variant_count = 0;
	static int no_cache = -1;
	unsigned long recent = bucket_index(data, format_word, size_word) % RECENT_TEXTURE_COUNT;
	unsigned long watch_serial = memory_watch_serial();

	/* (a texture that is not palettized has the one entry, until one is
	dropped: remembered, a page written since only means checking it) */
	entry = NULL;
	if (!palettized && recent_textures[recent].entry && recent_textures[recent].data == data &&
		recent_textures[recent].format_word == format_word && recent_textures[recent].size_word == size_word &&
		recent_textures[recent].drop_serial == texture_drop_serial)
	{
		entry = recent_textures[recent].entry;
		/* (and the high-res HUD and text settings as they were: changed,
		the entry is checked below and finds its stand-in again, even with
		no page written since, as on a still menu) */
		if (recent_textures[recent].watch_serial == watch_serial &&
			entry->override_settings == hud_hires_settings())
		{
			entry->last_used_frame = texture_frame;
			return texture_entry_result(entry, target, description);
		}
	}

	if (!entry)
	{
		for (entry = *bucket; entry; entry = entry->next)
		{
			if (entry->data == data && entry->format_word == format_word && entry->size_word == size_word)
			{
				if (entry->palette_hash == hash)
					break;
				variant_count++;
				if (!oldest_variant || entry->last_used_frame < oldest_variant->last_used_frame)
					oldest_variant = entry;
			}
		}
	}
	if (!entry && variant_count >= MAXIMUM_PALETTE_VARIANTS)
	{
		/* a palette that keeps changing reuses the stalest copy */
		entry = oldest_variant;
		entry->palette_hash = hash;
		entry->generation = 0;
	}
	if (!entry)
	{
		entry = calloc(1, sizeof(*entry));
		if (!entry)
		{
			xgpu_texture_describe(format_word, size_word, description);
			*target = GL_TEXTURE_2D;
			return 0;
		}
		entry->data = data;
		entry->format_word = format_word;
		entry->size_word = size_word;
		entry->palette_hash = hash;
		xgpu_texture_describe(format_word, size_word, &entry->description);
		entry->target = entry->description.cube_map ? GL_TEXTURE_CUBE_MAP :
			entry->description.depth > 1 ? GL_TEXTURE_3D : GL_TEXTURE_2D;
#ifdef HALO_64BIT
		entry->address = (unsigned int)data | PLATFORM_CONTIGUOUS_BASE; /* an Xbox address */
#else
		entry->address = (unsigned long)PLATFORM_PHYSICAL_TO_VIRTUAL(data);
#endif
		/* (a size beyond D3DDevice_GetDeviceCaps' is never uploaded: its
		byte counts would not fit in 32 bits) */
		entry->size = texture_size_supported(&entry->description) ?
			xgpu_texture_face_size(&entry->description) * (entry->description.cube_map ? 6 : 1) : 0;
		if (!entry->size)
		{
			platform_log("textures: a %lux%lux%lu texture is larger than the device takes; it is not drawn",
				entry->description.width, entry->description.height, entry->description.depth);
		}
		entry->generation = 0;
		entry->override = -1;
		entry->texture = texture_name_new();
		entry->next = *bucket;
		*bucket = entry;
	}

	if (no_cache < 0)
		no_cache = config_boolean("debug.texture_no_cache");
	/* (its pages' newest generation, found again only once a watched page
	has been written: a large texture's pages, scanned for every draw that
	bound it, were much of a frame with many objects) */
	if (entry->watched_serial && entry->watched_serial == watch_serial)
		generation = entry->watched_generation;
	else
	{
		generation = memory_watch_generation(entry->address, entry->size);
		entry->watched_serial = watch_serial;
		entry->watched_generation = generation;
	}
	if (!entry->generation || generation > entry->generation || no_cache ||
		entry->override_settings != hud_hires_settings())
	{
		/* (whose layout, as the bitmap now here is laid out) */
		entry->description.pc_layout = (resource[0] & D3DCOMMON_PORT_PC_LAYOUT) != 0;
		entry->description.pc_meter = (resource[0] & D3DCOMMON_PORT_PC_METER) != 0;
		entry->description.pc_multipurpose = (resource[0] & D3DCOMMON_PORT_PC_MULTIPURPOSE) != 0;
		/* protect first, so a write racing with the upload is noticed */
		memory_watch_protect(entry->address, entry->size);
		entry->generation = memory_watch_generation(entry->address, entry->size);
		if (!entry->generation)
			entry->generation = 1;
		/* (which bitmap is here may have changed with the pixels, and
		whether it has a stand-in with the settings) */
		entry->override = -1;
		entry->override_settings = hud_hires_settings();
		if (entry->size && !palettized && !entry->description.cube_map && entry->description.depth == 1)
		{
			unsigned long levels;

			entry->override = hud_hires_override_find(entry->address, entry->description.width,
				entry->description.height, entry->description.levels > 1 ?
				xgpu_texture_level_offset(&entry->description, 1) : xgpu_texture_face_size(&entry->description));
			if (entry->override >= 0 && !hud_hires_override_texture(entry->override, &levels))
				entry->override = -1;
		}
#ifdef HALO_64BIT
		if (entry->override < 0 && entry->size && platform_is_contiguous(xbox_pointer(entry->address)) &&
			platform_is_contiguous(xbox_pointer(entry->address + entry->size - 1)))
#else
		if (entry->override < 0 && entry->size && platform_is_contiguous((void *)entry->address) &&
			platform_is_contiguous((void *)(entry->address + entry->size - 1)))
#endif
		{
			if (config_boolean("debug.texture_log"))
			{
#ifdef HALO_64BIT
				const unsigned char *bytes = xbox_pointer(entry->address);
				unsigned int index, ones = 0, zeros = 0;
#else
				const unsigned char *bytes = (const unsigned char *)entry->address;
				unsigned long index, ones = 0, zeros = 0;
#endif

				for (index = 0; index < entry->size; index++)
				{
					ones += bytes[index] == 0xff;
					zeros += bytes[index] == 0;
				}
				platform_log("texture upload %08lx fmt %02lx %lux%lu size %lu gen %lu ff %lu%% 00 %lu%%",
					(unsigned long)data, (unsigned long)entry->description.format, entry->description.width,
					entry->description.height, entry->size, entry->generation,
					ones * 100 / entry->size, zeros * 100 / entry->size);
			}
			upload(entry->texture, entry->target, &entry->description, (const unsigned char *)xbox_pointer(entry->address), palette);
		}
	}
	entry->last_used_frame = texture_frame;
	if (!palettized && !no_cache)
	{
		recent_textures[recent].data = data;
		recent_textures[recent].format_word = format_word;
		recent_textures[recent].size_word = size_word;
		recent_textures[recent].entry = entry;
		recent_textures[recent].watch_serial = watch_serial;
		recent_textures[recent].drop_serial = texture_drop_serial;
	}
	return texture_entry_result(entry, target, description);
}

/* drops the entries not used since 'frame' */
static unsigned long texture_cache_drop_unused_since(unsigned long frame)
{
	unsigned long index, dropped = 0;

	for (index = 0; index < TEXTURE_BUCKET_COUNT; index++)
	{
		struct texture_entry **link = &texture_buckets[index];

		while (*link)
		{
			struct texture_entry *entry = *link;

			if (texture_frame - entry->last_used_frame > texture_frame - frame)
			{
				*link = entry->next;
				glDeleteTextures(1, &entry->texture);
				xgpu_gl_state_invalidate();
				texture_drop_serial++;
				free(entry);
				dropped++;
			}
			else
			{
				link = &entry->next;
			}
		}
	}
	return dropped;
}

unsigned long xgpu_texture_cache_drop_idle(unsigned long frames)
{
	if (frames < 1)
		frames = 1;
	if (frames > texture_frame)
		return 0;
	return texture_cache_drop_unused_since(texture_frame - frames);
}

void xgpu_texture_cache_reload(GLuint texture)
{
	unsigned long index;

	for (index = 0; index < TEXTURE_BUCKET_COUNT; index++)
	{
		struct texture_entry *entry;

		for (entry = texture_buckets[index]; entry; entry = entry->next)
		{
			if (entry->texture == texture)
			{
				entry->generation = 0;
				/* (and not found again by a recent lookup, which skips the
				generation check) */
				texture_drop_serial++;
				return;
			}
		}
	}
}

unsigned long xgpu_texture_cache_reload_missing(int (*missing)(GLuint texture))
{
	unsigned long index, reloaded = 0;

	for (index = 0; index < TEXTURE_BUCKET_COUNT; index++)
	{
		struct texture_entry *entry;

		for (entry = texture_buckets[index]; entry; entry = entry->next)
		{
			if (missing(entry->texture))
			{
				entry->generation = 0;
				reloaded++;
			}
		}
	}
	if (reloaded)
		texture_drop_serial++;
	return reloaded;
}

void xgpu_texture_cache_begin_frame(void)
{
	unsigned long idle_since;
	Uint64 now;

	texture_frame++;
	now = SDL_GetTicks();
	if (now < texture_next_sweep)
		return;
	texture_next_sweep = now + TEXTURE_SWEEP_SECONDS * 1000;
	/* drop the textures not used since the sweep half a minute ago (none
	before the first sweeps, which find frame 0). The time is counted in
	seconds, not frames: 1800 frames, half a minute at 60 frames a second, is
	five seconds at 360, and a texture out of sight that long was converted
	and uploaded again when it came back into view */
	idle_since = texture_sweep_frames[texture_sweep_count % TEXTURE_SWEEP_COUNT];
	texture_sweep_frames[texture_sweep_count % TEXTURE_SWEEP_COUNT] = texture_frame;
	texture_sweep_count++;
	texture_cache_drop_unused_since(idle_since);
}
