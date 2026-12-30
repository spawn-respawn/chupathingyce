#define _DARWIN_C_SOURCE 1
#include <sys/syslimits.h>
#ifndef NGROUPS_MAX
#define NGROUPS_MAX 16
#endif
#define CHUPA_METAL 1
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#import <CoreText/CoreText.h>
#import <ImageIO/ImageIO.h>
#import <objc/runtime.h>
#include <SDL3/SDL.h>
#include <mach/mach.h>
#include <mach/task_info.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#pragma GCC visibility push(hidden)
@class ChupaMetalRenderer;
static bool draw_overlay(ChupaMetalRenderer *r, id<MTLCommandBuffer> commands, id<MTLTexture> target);
#define CHUPA_METAL_OVERLAY draw_overlay
#include "../../../engine/platform/metal_renderer.m"

enum { UI_WIDTH = 1280, UI_HEIGHT = 720 };
enum { OVERLAY_ATLAS_SIZE = 1024 };
#define OVERLAY_GLYPH_PAD 3.0f

typedef struct
{
	float x, y;
	float u, v;
	float r, g, b, a;
} BloodOverlayVertex;

_Static_assert(sizeof(BloodOverlayVertex) == 32, "Metal overlay vertex layout");

enum
{
	OVERLAY_BATCH_SOLID,
	OVERLAY_BATCH_TEXTURE,
	OVERLAY_BATCH_ALPHA,
};

typedef struct
{
	int kind;
	void *texture;
	uint32_t first;
	uint32_t count;
} BloodOverlayBatch;

__attribute__((visibility("hidden"))) @interface BloodOverlayGeometry : NSObject
{
@public
	BloodOverlayVertex *vertices;
	uint32_t vertexCount;
	uint32_t vertexCapacity;
	BloodOverlayBatch *batches;
	uint32_t batchCount;
	uint32_t batchCapacity;
	id<MTLBuffer> vertexBuffer;
	bool dirty;
}
@end

@implementation BloodOverlayGeometry
- (void)dealloc
{
	free(vertices);
	free(batches);
}
@end

__attribute__((visibility("hidden"))) @interface BloodImageTexture : NSObject
{
@public
	id<MTLTexture> texture;
	uint32_t width;
	uint32_t height;
}
@end

@implementation BloodImageTexture
@end

typedef struct
{
	CGGlyph glyph;
	float u0, v0, u1, v1;
	float width, height;
} BloodGlyphEntry;

__attribute__((visibility("hidden"))) @interface BloodFontAtlas : NSObject
{
@public
	CTFontRef font;
	id<MTLTexture> texture;
	uint32_t cursorX;
	uint32_t cursorY;
	float ascent;
	float descent;
	float cellHeight;
	float baselineFromTop;
	BloodGlyphEntry *glyphs;
	uint32_t glyphCount;
	uint32_t glyphCapacity;
}
@end

@implementation BloodFontAtlas
- (void)dealloc
{
	if (font) CFRelease(font);
	free(glyphs);
}
@end

__attribute__((visibility("hidden"))) @interface BloodOverlay : NSObject
{
@public
	id<MTLDevice> device;
	id<MTLRenderPipelineState> solidPipeline;
	id<MTLRenderPipelineState> texturePipeline;
	id<MTLRenderPipelineState> alphaPipeline;
	CGColorSpaceRef colorSpace;
	NSMutableDictionary<NSString *, BloodImageTexture *> *images;
	NSMutableDictionary<NSString *, BloodFontAtlas *> *fonts;
	BloodOverlayGeometry *geometry;
	bool hasContent;
}
@end

@implementation BloodOverlay
- (void)dealloc
{
	if (colorSpace) CGColorSpaceRelease(colorSpace);
}
@end

// The renderer owns its overlay. Only the current begin/end pair is implicit.
static char overlayKey;
static __weak BloodOverlay *activeOverlay;

static bool geometry_reserve_vertices(BloodOverlayGeometry *g, uint32_t needed)
{
	if (needed <= g->vertexCapacity) return true;
	uint32_t capacity = g->vertexCapacity ? g->vertexCapacity : 256;
	while (capacity < needed)
	{
		if (capacity > UINT32_MAX / 2) return false;
		capacity *= 2;
	}
	BloodOverlayVertex *grown = (BloodOverlayVertex *)realloc(g->vertices, capacity * sizeof(*grown));
	if (!grown) return false;
	g->vertices = grown;
	g->vertexCapacity = capacity;
	return true;
}

static bool geometry_reserve_batches(BloodOverlayGeometry *g, uint32_t needed)
{
	if (needed <= g->batchCapacity) return true;
	uint32_t capacity = g->batchCapacity ? g->batchCapacity : 32;
	while (capacity < needed)
	{
		if (capacity > UINT32_MAX / 2) return false;
		capacity *= 2;
	}
	BloodOverlayBatch *grown = (BloodOverlayBatch *)realloc(g->batches, capacity * sizeof(*grown));
	if (!grown) return false;
	g->batches = grown;
	g->batchCapacity = capacity;
	return true;
}

static void geometry_reset(BloodOverlayGeometry *g)
{
	g->vertexCount = 0;
	g->batchCount = 0;
	g->dirty = true;
}

static void overlay_rgba(uint32_t rgba, float *r, float *g, float *b, float *a)
{
	*r = ((rgba >> 24) & 255) / 255.0f;
	*g = ((rgba >> 16) & 255) / 255.0f;
	*b = ((rgba >> 8) & 255) / 255.0f;
	*a = (rgba & 255) / 255.0f;
}

static bool geometry_add_quad(BloodOverlayGeometry *g, int kind, id<MTLTexture> texture,
	float x, float y, float w, float h, float u0, float v0, float u1, float v1,
	float r, float gr, float b, float a)
{
	if (!(w > 0.0f) || !(h > 0.0f)) return true;
	if (!geometry_reserve_vertices(g, g->vertexCount + 6)) return false;
	uint32_t first = g->vertexCount;
	float nx0 = x / (float)UI_WIDTH * 2.0f - 1.0f;
	float nx1 = (x + w) / (float)UI_WIDTH * 2.0f - 1.0f;
	float ny0 = 1.0f - y / (float)UI_HEIGHT * 2.0f;
	float ny1 = 1.0f - (y + h) / (float)UI_HEIGHT * 2.0f;
	BloodOverlayVertex *v = g->vertices + first;
	v[0] = (BloodOverlayVertex){nx0, ny0, u0, v0, r, gr, b, a};
	v[1] = (BloodOverlayVertex){nx1, ny0, u1, v0, r, gr, b, a};
	v[2] = (BloodOverlayVertex){nx0, ny1, u0, v1, r, gr, b, a};
	v[3] = (BloodOverlayVertex){nx1, ny0, u1, v0, r, gr, b, a};
	v[4] = (BloodOverlayVertex){nx1, ny1, u1, v1, r, gr, b, a};
	v[5] = (BloodOverlayVertex){nx0, ny1, u0, v1, r, gr, b, a};
	g->vertexCount += 6;
	g->dirty = true;
	if (g->batchCount)
	{
		BloodOverlayBatch *last = &g->batches[g->batchCount - 1];
		if (last->kind == kind && last->texture == (__bridge void *)texture && last->first + last->count == first)
		{
			last->count += 6;
			return true;
		}
	}
	if (!geometry_reserve_batches(g, g->batchCount + 1)) return false;
	g->batches[g->batchCount++] = (BloodOverlayBatch){kind, (__bridge void *)texture, first, 6};
	return true;
}

static void geometry_add_rect(BloodOverlayGeometry *g, uint32_t x, uint32_t y,
	uint32_t w, uint32_t h, uint32_t rgba)
{
	if (!g || !w || !h) return;
	float r, gr, b, a;
	overlay_rgba(rgba, &r, &gr, &b, &a);
	geometry_add_quad(g, OVERLAY_BATCH_SOLID, nil, (float)x, (float)y, (float)w, (float)h,
		0.0f, 0.0f, 0.0f, 0.0f, r, gr, b, a);
}

static id<MTLRenderPipelineState> create_overlay_pipeline(id<MTLDevice> device, id<MTLLibrary> library,
	NSString *vertex_name, NSString *fragment_name, MTLPixelFormat format, NSError **error)
{
	MTLRenderPipelineDescriptor *desc = [MTLRenderPipelineDescriptor new];
	desc.vertexFunction = [library newFunctionWithName:vertex_name];
	desc.fragmentFunction = [library newFunctionWithName:fragment_name];
	MTLRenderPipelineColorAttachmentDescriptor *color = desc.colorAttachments[0];
	color.pixelFormat = format;
	color.blendingEnabled = YES;
	color.sourceRGBBlendFactor = color.sourceAlphaBlendFactor = MTLBlendFactorOne;
	color.destinationRGBBlendFactor = color.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
	return [device newRenderPipelineStateWithDescriptor:desc error:error];
}

static BloodOverlay *create_overlay(ChupaMetalRenderer *r)
{
	static NSString *const source = @"#include <metal_stdlib>\n"
		"using namespace metal;\n"
		"struct Vertex { float2 position; float2 uv; float4 color; };\n"
		"struct Raster { float4 position [[position]]; float2 uv; float4 color; };\n"
		"vertex Raster overlay_vertex(uint vid [[vertex_id]], const device Vertex *vertices [[buffer(0)]]) {\n"
		"    Vertex v = vertices[vid];\n"
		"    return {float4(v.position, 0.0, 1.0), v.uv, v.color};\n"
		"}\n"
		"fragment float4 overlay_solid(Raster in [[stage_in]]) {\n"
		"    float a = in.color.a;\n"
		"    return float4(in.color.rgb * a, a);\n"
		"}\n"
		"fragment float4 overlay_texture(Raster in [[stage_in]], texture2d<float> image [[texture(0)]]) {\n"
		"    constexpr sampler s(filter::linear, address::clamp_to_edge);\n"
		"    return image.sample(s, in.uv) * in.color;\n"
		"}\n"
		"fragment float4 overlay_alpha(Raster in [[stage_in]], texture2d<float> image [[texture(0)]]) {\n"
		"    constexpr sampler s(filter::linear, address::clamp_to_edge);\n"
		"    float coverage = image.sample(s, in.uv).r * in.color.a;\n"
		"    return float4(in.color.rgb * coverage, coverage);\n"
		"}\n";
	BloodOverlay *ui = [BloodOverlay new];
	id<MTLDevice> device = r->layer.device;
	NSError *error = nil;
	id<MTLLibrary> library = [device newLibraryWithSource:source options:nil error:&error];
	if (library)
	{
		ui->solidPipeline = create_overlay_pipeline(device, library, @"overlay_vertex", @"overlay_solid",
			r->layer.pixelFormat, &error);
		ui->texturePipeline = create_overlay_pipeline(device, library, @"overlay_vertex", @"overlay_texture",
			r->layer.pixelFormat, &error);
		ui->alphaPipeline = create_overlay_pipeline(device, library, @"overlay_vertex", @"overlay_alpha",
			r->layer.pixelFormat, &error);
	}
	if (!ui->solidPipeline || !ui->texturePipeline || !ui->alphaPipeline)
	{
		SDL_SetError("Metal overlay pipeline: %s", error.localizedDescription.UTF8String);
		return nil;
	}
	ui->device = device;
	ui->images = [NSMutableDictionary dictionary];
	ui->fonts = [NSMutableDictionary dictionary];
	ui->geometry = [BloodOverlayGeometry new];
	ui->colorSpace = CGColorSpaceCreateWithName(r->layer.pixelFormat == MTLPixelFormatBGRA8Unorm_sRGB
		? kCGColorSpaceLinearSRGB : kCGColorSpaceSRGB);
	if (!ui->colorSpace)
	{
		SDL_SetError("Overlay colour space allocation failed");
		return nil;
	}
	objc_setAssociatedObject(r, &overlayKey, ui, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return ui;
}

static BloodOverlay *renderer_overlay(ChupaMetalRenderer *r)
{
	BloodOverlay *ui = objc_getAssociatedObject(r, &overlayKey);
	if (!ui) ui = create_overlay(r);
	return ui;
}

static BloodImageTexture *overlay_image(BloodOverlay *ui, const uint8_t *path, size_t len, bool mask)
{
	if (!ui || !path || !len || len > PATH_MAX || memchr(path, 0, len)) return nil;
	@autoreleasepool {
		NSString *name = [[NSString alloc] initWithBytes:path length:len encoding:NSUTF8StringEncoding];
		if (!name) return nil;
		NSString *key = [NSString stringWithFormat:@"%c:%@", mask ? 'm' : 'i', name];
		BloodImageTexture *entry = ui->images[key];
		if (entry) return entry;
		CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, path, len, false);
		if (!url) return nil;
		CGImageSourceRef source = CGImageSourceCreateWithURL(url, NULL);
		CFRelease(url);
		if (!source) return nil;
		CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, NULL);
		CFRelease(source);
		if (!image) return nil;
		size_t width = CGImageGetWidth(image), height = CGImageGetHeight(image);
		if (!width || !height || width > 16384 || height > 16384)
		{
			CGImageRelease(image);
			return nil;
		}
		CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, width * 4,
			ui->colorSpace, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
		if (!context)
		{
			CGImageRelease(image);
			return nil;
		}
		CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
		CGImageRelease(image);
		const uint8_t *pixels = (const uint8_t *)CGBitmapContextGetData(context);
		MTLTextureDescriptor *desc = [MTLTextureDescriptor
			texture2DDescriptorWithPixelFormat:mask ? MTLPixelFormatR8Unorm : MTLPixelFormatBGRA8Unorm
			width:width height:height mipmapped:NO];
		desc.usage = MTLTextureUsageShaderRead;
		desc.storageMode = MTLStorageModeShared;
		id<MTLTexture> texture = [ui->device newTextureWithDescriptor:desc];
		if (!texture)
		{
			CGContextRelease(context);
			return nil;
		}
		if (mask)
		{
			uint8_t *alpha = (uint8_t *)malloc(width * height);
			if (!alpha)
			{
				CGContextRelease(context);
				return nil;
			}
			for (size_t i = 0; i < width * height; i++) alpha[i] = pixels[i * 4 + 3];
			[texture replaceRegion:MTLRegionMake2D(0, 0, width, height) mipmapLevel:0
				withBytes:alpha bytesPerRow:width];
			free(alpha);
		}
		else
		{
			[texture replaceRegion:MTLRegionMake2D(0, 0, width, height) mipmapLevel:0
				withBytes:pixels bytesPerRow:width * 4];
		}
		CGContextRelease(context);
		entry = [BloodImageTexture new];
		entry->texture = texture;
		entry->width = (uint32_t)width;
		entry->height = (uint32_t)height;
		ui->images[key] = entry;
		return entry;
	}
}

static CTFontRef overlay_font(uint32_t size, bool debug)
{
	if (debug)
	{
		CTFontRef font = CTFontCreateWithName(CFSTR("Menlo-Regular"), size, NULL);
		return font ? font : CTFontCreateWithName(CFSTR("Helvetica"), size, NULL);
	}
	static CGFontRef gothic;
	static bool tried;
	if (!tried)
	{
		tried = true;
		CGDataProviderRef provider = CGDataProviderCreateWithFilename(
			"port/assets/fonts/CyborgInterfaceGothic-Regular.ttf");
		if (provider)
		{
			gothic = CGFontCreateWithDataProvider(provider);
			CGDataProviderRelease(provider);
		}
	}
	if (gothic) return CTFontCreateWithGraphicsFont(gothic, size, NULL, NULL);
	return CTFontCreateWithName(CFSTR("HelveticaNeue-Medium"), size, NULL);
}

static BloodFontAtlas *overlay_font_atlas(BloodOverlay *ui, CTFontRef font)
{
	if (!ui || !font) return nil;
	@autoreleasepool {
		CFStringRef postscript = CTFontCopyPostScriptName(font);
		NSString *name = postscript ? (__bridge_transfer NSString *)postscript : @"?";
		CGFloat point_size = CTFontGetSize(font);
		NSString *key = [NSString stringWithFormat:@"%@:%.2f", name, (double)point_size];
		BloodFontAtlas *atlas = ui->fonts[key];
		if (atlas) return atlas;
		MTLTextureDescriptor *desc = [MTLTextureDescriptor
			texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm
			width:OVERLAY_ATLAS_SIZE height:OVERLAY_ATLAS_SIZE mipmapped:NO];
		desc.usage = MTLTextureUsageShaderRead;
		desc.storageMode = MTLStorageModeShared;
		id<MTLTexture> texture = [ui->device newTextureWithDescriptor:desc];
		if (!texture) return nil;
		atlas = [BloodFontAtlas new];
		atlas->font = (CTFontRef)CFRetain(font);
		atlas->texture = texture;
		atlas->ascent = (float)CTFontGetAscent(font);
		atlas->descent = (float)CTFontGetDescent(font);
		atlas->cellHeight = ceilf(atlas->ascent + atlas->descent) + 2.0f * OVERLAY_GLYPH_PAD;
		atlas->baselineFromTop = atlas->cellHeight - (OVERLAY_GLYPH_PAD + atlas->descent);
		ui->fonts[key] = atlas;
		return atlas;
	}
}

static bool overlay_atlas_glyph(BloodOverlay *ui, BloodFontAtlas *atlas, CGGlyph glyph,
	CGFloat advance, BloodGlyphEntry *out)
{
	for (uint32_t i = 0; i < atlas->glyphCount; i++)
	{
		if (atlas->glyphs[i].glyph == glyph)
		{
			*out = atlas->glyphs[i];
			return true;
		}
	}
	CGRect bounds;
	CTFontGetBoundingRectsForGlyphs(atlas->font, kCTFontOrientationDefault, &glyph, &bounds, 1);
	float glyph_width = (float)advance;
	if ((float)bounds.size.width > glyph_width) glyph_width = (float)bounds.size.width;
	if (bounds.origin.x < 0.0f && -bounds.origin.x > glyph_width) glyph_width = -bounds.origin.x;
	uint32_t cell_width = (uint32_t)ceilf(glyph_width) + (uint32_t)(2.0f * OVERLAY_GLYPH_PAD);
	if (cell_width <= (uint32_t)(2.0f * OVERLAY_GLYPH_PAD)) cell_width = (uint32_t)(2.0f * OVERLAY_GLYPH_PAD) + 1;
	uint32_t cell_height = (uint32_t)ceilf(atlas->cellHeight);
	if (atlas->cursorX + cell_width > OVERLAY_ATLAS_SIZE)
	{
		atlas->cursorX = 0;
		atlas->cursorY += cell_height;
	}
	if (atlas->cursorY + cell_height > OVERLAY_ATLAS_SIZE) return false;
	uint32_t cell_x = atlas->cursorX, cell_y = atlas->cursorY;
	atlas->cursorX += cell_width;
	CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
	CGContextRef context = CGBitmapContextCreate(NULL, cell_width, cell_height, 8, cell_width,
		gray, kCGImageAlphaNone);
	CGColorSpaceRelease(gray);
	if (!context) return false;
	CGContextSetGrayFillColor(context, 1.0, 1.0);
	CGPoint origin = CGPointMake(OVERLAY_GLYPH_PAD, OVERLAY_GLYPH_PAD + atlas->descent);
	CTFontDrawGlyphs(atlas->font, &glyph, &origin, 1, context);
	const uint8_t *coverage = (const uint8_t *)CGBitmapContextGetData(context);
	[atlas->texture replaceRegion:MTLRegionMake2D(cell_x, cell_y, cell_width, cell_height) mipmapLevel:0
		withBytes:coverage bytesPerRow:cell_width];
	CGContextRelease(context);
	BloodGlyphEntry entry = {
		glyph,
		(float)cell_x / OVERLAY_ATLAS_SIZE, (float)cell_y / OVERLAY_ATLAS_SIZE,
		(float)(cell_x + cell_width) / OVERLAY_ATLAS_SIZE,
		(float)(cell_y + cell_height) / OVERLAY_ATLAS_SIZE,
		(float)cell_width, (float)cell_height,
	};
	if (atlas->glyphCount == atlas->glyphCapacity)
	{
		uint32_t capacity = atlas->glyphCapacity ? atlas->glyphCapacity * 2 : 64;
		BloodGlyphEntry *grown = (BloodGlyphEntry *)realloc(atlas->glyphs, capacity * sizeof(*grown));
		if (!grown) return false;
		atlas->glyphs = grown;
		atlas->glyphCapacity = capacity;
	}
	atlas->glyphs[atlas->glyphCount++] = entry;
	*out = entry;
	return true;
}

static void overlay_append_text(BloodOverlay *ui, BloodOverlayGeometry *geometry,
	CTFontRef font, uint32_t x, uint32_t y, uint32_t rgba, NSString *text)
{
	if (!ui || !geometry || !font || !text.length) return;
	float r, g, b, a;
	overlay_rgba(rgba, &r, &g, &b, &a);
	if (a <= 0.0f) return;
	NSDictionary *attributes = @{
		(__bridge NSString *)kCTFontAttributeName: (__bridge id)font
	};
	NSAttributedString *attributed = [[NSAttributedString alloc] initWithString:text attributes:attributes];
	CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)attributed);
	if (!line) return;
	float primary_ascent = (float)CTFontGetAscent(font);
	CFArrayRef runs = CTLineGetGlyphRuns(line);
	CFIndex run_count = CFArrayGetCount(runs);
	for (CFIndex run_index = 0; run_index < run_count; run_index++)
	{
		CTRunRef run = (CTRunRef)CFArrayGetValueAtIndex(runs, run_index);
		CFIndex count = CTRunGetGlyphCount(run);
		if (count <= 0) continue;
		CFDictionaryRef attributes = CTRunGetAttributes(run);
		CTFontRef run_font = (CTFontRef)CFDictionaryGetValue(attributes, kCTFontAttributeName);
		if (!run_font) run_font = font;
		BloodFontAtlas *atlas = overlay_font_atlas(ui, run_font);
		if (!atlas) continue;
		CGGlyph *glyphs = (CGGlyph *)malloc((size_t)count * sizeof(*glyphs));
		CGPoint *positions = (CGPoint *)malloc((size_t)count * sizeof(*positions));
		CGSize *advances = (CGSize *)malloc((size_t)count * sizeof(*advances));
		if (!glyphs || !positions || !advances)
		{
			free(glyphs);
			free(positions);
			free(advances);
			continue;
		}
		CFRange range = CFRangeMake(0, count);
		CTRunGetGlyphs(run, range, glyphs);
		CTRunGetPositions(run, range, positions);
		CTRunGetAdvances(run, range, advances);
		for (CFIndex i = 0; i < count; i++)
		{
			BloodGlyphEntry glyph;
			if (!overlay_atlas_glyph(ui, atlas, glyphs[i], advances[i].width, &glyph)) continue;
			float gx = (float)x + (float)positions[i].x - OVERLAY_GLYPH_PAD;
			float gy = (float)y + primary_ascent - atlas->baselineFromTop - (float)positions[i].y;
			geometry_add_quad(geometry, OVERLAY_BATCH_ALPHA, atlas->texture,
				gx, gy, glyph.width, glyph.height,
				glyph.u0, glyph.v0, glyph.u1, glyph.v1, r, g, b, a);
		}
		free(glyphs);
		free(positions);
		free(advances);
	}
	CFRelease(line);
}

static void overlay_append_text_cstr(BloodOverlay *ui, BloodOverlayGeometry *geometry,
	CTFontRef font, uint32_t x, uint32_t y, uint32_t rgba, char const *text)
{
	if (!text) return;
	@autoreleasepool {
		NSString *string = [NSString stringWithUTF8String:text];
		if (string) overlay_append_text(ui, geometry, font, x, y, rgba, string);
	}
}

bool blood_ui_begin(uint64_t renderer)
{
	@autoreleasepool {
		if (!renderer || activeOverlay) return false;
		ChupaMetalRenderer *r = (__bridge ChupaMetalRenderer *)(void *)(uintptr_t)renderer;
		BloodOverlay *ui = renderer_overlay(r);
		if (!ui) return false;
		geometry_reset(ui->geometry);
		ui->hasContent = false;
		activeOverlay = ui;
		return true;
	}
}

void blood_ui_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t rgba)
{
	BloodOverlay *ui = activeOverlay;
	if (!ui || !ui->geometry || !w || !h) return;
	geometry_add_rect(ui->geometry, x, y, w, h, rgba);
}

void blood_ui_text(uint32_t x, uint32_t y, uint32_t size, uint32_t rgba, const uint8_t *utf8, size_t len)
{
	@autoreleasepool {
		BloodOverlay *ui = activeOverlay;
		if (!ui || !ui->geometry || !size || !utf8 || !len) return;
		NSString *text = [[NSString alloc] initWithBytes:utf8 length:len encoding:NSUTF8StringEncoding];
		if (!text) return;
		CTFontRef font = overlay_font(size, false);
		if (!font) return;
		overlay_append_text(ui, ui->geometry, font, x, y, rgba, text);
		CFRelease(font);
	}
}

bool blood_ui_image(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t *path, size_t len)
{
	@autoreleasepool {
		BloodOverlay *ui = activeOverlay;
		if (!ui || !ui->geometry || !w || !h) return false;
		BloodImageTexture *image = overlay_image(ui, path, len, false);
		if (!image) return false;
		return geometry_add_quad(ui->geometry, OVERLAY_BATCH_TEXTURE, image->texture,
			(float)x, (float)y, (float)w, (float)h, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f);
	}
}

bool blood_ui_mask(uint32_t x, uint32_t y, uint32_t w, uint32_t h,
	uint32_t sx, uint32_t sy, uint32_t sw, uint32_t sh, uint32_t rgba,
	const uint8_t *path, size_t len)
{
	@autoreleasepool {
		BloodOverlay *ui = activeOverlay;
		if (!ui || !ui->geometry || !w || !h || !sw || !sh) return false;
		bool tinted = rgba != 0;
		BloodImageTexture *image = overlay_image(ui, path, len, tinted);
		if (!image) return false;
		if (sx >= image->width || sy >= image->height) return false;
		if (sw > image->width - sx) sw = image->width - sx;
		if (sh > image->height - sy) sh = image->height - sy;
		if (!sw || !sh) return false;
		float u0 = (float)sx / (float)image->width;
		float v0 = (float)sy / (float)image->height;
		float u1 = (float)(sx + sw) / (float)image->width;
		float v1 = (float)(sy + sh) / (float)image->height;
		float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
		if (tinted) overlay_rgba(rgba, &r, &g, &b, &a);
		return geometry_add_quad(ui->geometry, tinted ? OVERLAY_BATCH_ALPHA : OVERLAY_BATCH_TEXTURE,
			image->texture, (float)x, (float)y, (float)w, (float)h,
			u0, v0, u1, v1, r, g, b, a);
	}
}

bool blood_ui_image_region(uint32_t x, uint32_t y, uint32_t w, uint32_t h,
	uint32_t sx, uint32_t sy, uint32_t sw, uint32_t sh, const uint8_t *path, size_t len)
{
	return blood_ui_mask(x, y, w, h, sx, sy, sw, sh, 0, path, len);
}

bool blood_ui_end(uint64_t renderer)
{
	@autoreleasepool {
		ChupaMetalRenderer *r = (__bridge ChupaMetalRenderer *)(void *)(uintptr_t)renderer;
		BloodOverlay *ui = activeOverlay;
		if (!r || !ui || ui != objc_getAssociatedObject(r, &overlayKey)) return false;
		activeOverlay = nil;
		ui->hasContent = ui->geometry->vertexCount > 0;
		return true;
	}
}

// ---------- optional debug HUD (F3, or CHUPA_DEBUG_HUD=1) ----------

__attribute__((visibility("hidden"))) @interface BloodDebugHud : NSObject
{
@public
	BloodOverlayGeometry *geometry;
	bool enabled;
	bool statsLog;
	bool keyWasDown;
	bool hasFrame;
	bool needsRedraw;
	bool layerConfigured;
	double lastFrameTime;
	double windowTime;
	uint32_t windowFrames;
	double fps;
	double frameMs;
	double logTime;
	uint32_t logFrames;
	double logMaxMs;
	double gpuSamples[600];
	uint32_t gpuIndex;
	uint32_t gpuCount;
}
@end

@implementation BloodDebugHud
@end

static char debugHudKey;

static BloodDebugHud *debug_hud_create(ChupaMetalRenderer *r)
{
	(void)r;
	BloodDebugHud *d = [BloodDebugHud new];
	const char *env = SDL_getenv("CHUPA_DEBUG_HUD");
	if (!env) env = SDL_getenv("HALO_DEBUG_HUD");
	if (env && env[0] && !(env[0] == '0' && env[1] == 0)) d->enabled = true;
	env = SDL_getenv("CHUPA_STATS_LOG");
	if (!env) env = SDL_getenv("HALO_STATS_LOG");
	if (env && env[0] && !(env[0] == '0' && env[1] == 0)) d->statsLog = true;
	d->needsRedraw = true;
	d->geometry = [BloodOverlayGeometry new];
	return d;
}

static double debug_hud_memory_mb(void)
{
	task_vm_info_data_t info;
	mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
	if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&info, &count) == KERN_SUCCESS)
	{
		if (info.phys_footprint)
			return (double)info.phys_footprint / (1024.0 * 1024.0);
		return (double)info.resident_size / (1024.0 * 1024.0);
	}
	return 0.0;
}

static void debug_hud_record_gpu(BloodDebugHud *d, double milliseconds)
{
	@synchronized (d)
	{
		d->gpuSamples[d->gpuIndex] = milliseconds;
		d->gpuIndex = (d->gpuIndex + 1) % 600;
		if (d->gpuCount < 600) d->gpuCount++;
	}
}

static int debug_hud_compare_double(void const *left, void const *right)
{
	double a = *(double const *)left, b = *(double const *)right;
	return (a > b) - (a < b);
}

static void debug_hud_gpu_percentiles(BloodDebugHud *d, double *median, double *p95)
{
	double samples[600];
	uint32_t count;
	@synchronized (d)
	{
		count = d->gpuCount;
		for (uint32_t i = 0; i < count; i++) samples[i] = d->gpuSamples[i];
	}
	*median = 0.0;
	*p95 = 0.0;
	if (!count) return;
	qsort(samples, count, sizeof(double), debug_hud_compare_double);
	*median = samples[count / 2];
	uint32_t index = (uint32_t)(0.95 * (double)(count - 1) + 0.5);
	*p95 = samples[index < count ? index : count - 1];
}

static void debug_hud_redraw(ChupaMetalRenderer *r, BloodDebugHud *d, id<MTLTexture> target)
{
	BloodOverlay *ui = renderer_overlay(r);
	if (!ui || !ui->geometry || !d->geometry) return;
	geometry_reset(d->geometry);
	double texture_mb = 0.0;
	for (id<MTLTexture> texture in r->textures)
		texture_mb += (double)texture.allocatedSize / (1024.0 * 1024.0);
	double buffer_mb = ((double)r->vertices.length + (double)r->indices.length +
		(double)r->influences.length) / (1024.0 * 1024.0);
	double memory_mb = debug_hud_memory_mb();
	double gpu_ms, gpu_p95_ms;
	debug_hud_gpu_percentiles(d, &gpu_ms, &gpu_p95_ms);
	struct chupa_render_stats stats = r->stats;
	char line1[160], line2[160], line3[160], line4[160], line5[160];
	snprintf(line1, sizeof(line1), "FPS %.1f   frame %.2f ms   GPU %.2f ms (p95 %.2f)",
		d->fps, d->frameMs, gpu_ms, gpu_p95_ms);
	snprintf(line2, sizeof(line2), "RAM %.0f MB   (process footprint)", memory_mb);
	snprintf(line3, sizeof(line3), "GPU  tex %.1f MB   buffers %.1f MB", texture_mb, buffer_mb);
	snprintf(line4, sizeof(line4), "DRAW %zu   tris %zu   skinned %zu",
		stats.draws, stats.triangles, stats.skinned_draws);
	snprintf(line5, sizeof(line5), "VIEW %lux%lu   [F3] debug hud",
		(unsigned long)target.width, (unsigned long)target.height);
	geometry_add_rect(d->geometry, 12, 12, 520, 124, 0x000000B8u);
	CTFontRef font = overlay_font(14, true);
	if (font)
	{
		overlay_append_text_cstr(ui, d->geometry, font, 22, 20, 0xFFFFFFFFu, line1);
		overlay_append_text_cstr(ui, d->geometry, font, 22, 40, 0xB8F5FFFFu, line2);
		overlay_append_text_cstr(ui, d->geometry, font, 22, 60, 0xB8F5FFFFu, line3);
		overlay_append_text_cstr(ui, d->geometry, font, 22, 80, 0xB8F5FFFFu, line4);
		overlay_append_text_cstr(ui, d->geometry, font, 22, 100, 0x9FD7FFFFu, line5);
		CFRelease(font);
	}
	d->needsRedraw = false;
}

static BloodDebugHud *debug_hud_update(ChupaMetalRenderer *r, id<MTLTexture> target)
{
	BloodDebugHud *d = objc_getAssociatedObject(r, &debugHudKey);
	if (!d)
	{
		d = debug_hud_create(r);
		objc_setAssociatedObject(r, &debugHudKey, d, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	if (!d) return nil;
	const bool *keys = SDL_GetKeyboardState(NULL);
	bool down = keys && keys[SDL_SCANCODE_F3];
	if (down && !d->keyWasDown)
	{
		d->enabled = !d->enabled;
		d->needsRedraw = true;
	}
	d->keyWasDown = down;
	if (!d->layerConfigured)
	{
		d->layerConfigured = true;
		const char *no_vsync = SDL_getenv("CHUPA_NO_VSYNC");
		if (!no_vsync) no_vsync = SDL_getenv("HALO_NO_VSYNC");
		if (no_vsync && no_vsync[0] && !(no_vsync[0] == '0' && no_vsync[1] == 0))
			r->layer.displaySyncEnabled = NO;
	}
	Uint64 frequency = SDL_GetPerformanceFrequency();
	double now = frequency ? (double)SDL_GetPerformanceCounter() / (double)frequency : 0.0;
	if (d->hasFrame)
	{
		double dt = now - d->lastFrameTime;
		if (dt > 0.0 && dt < 1.0)
		{
			if (d->enabled)
			{
				d->windowTime += dt;
				d->windowFrames++;
			}
			if (d->statsLog)
			{
				d->logTime += dt;
				d->logFrames++;
				if (dt * 1000.0 > d->logMaxMs) d->logMaxMs = dt * 1000.0;
			}
		}
		else if (dt >= 1.0)
		{
			d->windowTime = 0.0;
			d->windowFrames = 0;
			d->logTime = 0.0;
			d->logFrames = 0;
			d->logMaxMs = 0.0;
			d->needsRedraw = true;
		}
	}
	d->hasFrame = true;
	d->lastFrameTime = now;
	if (d->statsLog && d->logTime >= 1.0 && d->logFrames > 0)
	{
		double texture_mb = 0.0;
		for (id<MTLTexture> texture in r->textures)
			texture_mb += (double)texture.allocatedSize / (1024.0 * 1024.0);
		double buffer_mb = ((double)r->vertices.length + (double)r->indices.length +
			(double)r->influences.length) / (1024.0 * 1024.0);
		struct chupa_render_stats stats = r->stats;
		double gpu_ms, gpu_p95_ms;
		debug_hud_gpu_percentiles(d, &gpu_ms, &gpu_p95_ms);
		printf("BLOOD_STATS fps=%.1f frame_ms=%.2f max_ms=%.2f gpu_ms=%.2f gpu_p95_ms=%.2f ram_mb=%.1f gpu_tex_mb=%.1f gpu_buf_mb=%.1f draws=%zu tris=%zu skinned=%zu view=%lux%lu\n",
			(double)d->logFrames / d->logTime,
			d->logTime * 1000.0 / (double)d->logFrames,
			d->logMaxMs, gpu_ms, gpu_p95_ms, debug_hud_memory_mb(), texture_mb, buffer_mb,
			stats.draws, stats.triangles, stats.skinned_draws,
			(unsigned long)target.width, (unsigned long)target.height);
		fflush(stdout);
		d->logTime = 0.0;
		d->logFrames = 0;
		d->logMaxMs = 0.0;
	}
	if (d->enabled && d->windowFrames > 0 &&
		(d->windowTime >= 0.25 || (d->fps == 0.0 && d->windowFrames >= 2)))
	{
		d->fps = (double)d->windowFrames / d->windowTime;
		d->frameMs = d->windowTime * 1000.0 / (double)d->windowFrames;
		d->windowTime = 0.0;
		d->windowFrames = 0;
		d->needsRedraw = true;
	}
	if (!d->enabled) return d;
	if (d->needsRedraw || !d->geometry || !d->geometry->vertexCount)
		debug_hud_redraw(r, d, target);
	return d;
}

static bool overlay_upload_geometry(BloodOverlay *ui, BloodOverlayGeometry *g)
{
	if (!g || !g->vertexCount) return true;
	if (!g->dirty && g->vertexBuffer) return true;
	NSUInteger bytes = (NSUInteger)g->vertexCount * sizeof(BloodOverlayVertex);
	if (!g->vertexBuffer || g->vertexBuffer.length < bytes)
	{
		g->vertexBuffer = [ui->device newBufferWithLength:bytes options:MTLResourceStorageModeShared];
		if (!g->vertexBuffer) return false;
	}
	memcpy(g->vertexBuffer.contents, g->vertices, bytes);
	g->dirty = false;
	return true;
}

static void overlay_encode_geometry(BloodOverlay *ui, id<MTLRenderCommandEncoder> encoder,
	BloodOverlayGeometry *g)
{
	if (!g || !g->vertexCount || !g->vertexBuffer) return;
	[encoder setVertexBuffer:g->vertexBuffer offset:0 atIndex:0];
	id<MTLRenderPipelineState> previous_pipeline = nil;
	id<MTLTexture> previous_texture = nil;
	for (uint32_t i = 0; i < g->batchCount; i++)
	{
		BloodOverlayBatch *batch = &g->batches[i];
		id<MTLRenderPipelineState> pipeline = batch->kind == OVERLAY_BATCH_SOLID ? ui->solidPipeline :
			batch->kind == OVERLAY_BATCH_TEXTURE ? ui->texturePipeline : ui->alphaPipeline;
		if (pipeline != previous_pipeline)
		{
			[encoder setRenderPipelineState:pipeline];
			previous_pipeline = pipeline;
		}
		if (batch->kind != OVERLAY_BATCH_SOLID)
		{
			id<MTLTexture> texture = (__bridge id<MTLTexture>)batch->texture;
			if (texture != previous_texture)
			{
				[encoder setFragmentTexture:texture atIndex:0];
				previous_texture = texture;
			}
		}
		[encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:batch->first vertexCount:batch->count];
	}
}

static bool draw_overlay(ChupaMetalRenderer *r, id<MTLCommandBuffer> commands, id<MTLTexture> target)
{
	BloodOverlay *ui = objc_getAssociatedObject(r, &overlayKey);
	BloodDebugHud *debug = debug_hud_update(r, target);
	if (debug && (debug->statsLog || debug->enabled))
	{
		[commands addCompletedHandler:^(id<MTLCommandBuffer> completed) {
			double start = completed.GPUStartTime, end = completed.GPUEndTime;
			if (end > start && start > 0.0)
				debug_hud_record_gpu(debug, (end - start) * 1000.0);
		}];
	}
	bool has_ui = ui && ui->hasContent && ui->geometry && ui->geometry->vertexCount;
	bool has_debug = debug && debug->enabled && debug->geometry && debug->geometry->vertexCount;
	if (!has_ui && !has_debug) return true;
	if (has_ui && !overlay_upload_geometry(ui, ui->geometry))
		return SDL_SetError("Metal overlay vertex buffer allocation failed");
	if (has_debug && !overlay_upload_geometry(ui, debug->geometry))
		return SDL_SetError("Metal debug overlay vertex buffer allocation failed");
	MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
	pass.colorAttachments[0].texture = target;
	pass.colorAttachments[0].loadAction = MTLLoadActionLoad;
	pass.colorAttachments[0].storeAction = MTLStoreActionStore;
	id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
	if (!encoder) return SDL_SetError("Metal overlay encoder unavailable");
	if (has_ui) overlay_encode_geometry(ui, encoder, ui->geometry);
	if (has_debug) overlay_encode_geometry(ui, encoder, debug->geometry);
	[encoder endEncoding];
	return true;
}

extern void chupa_host_submission_set_particles(void *opaque,
    const float *sprites, size_t count);

void blood_fx_sprites(uint64_t renderer, const float *sprites, size_t count)
{
	@autoreleasepool {
		ChupaMetalRenderer *r = (__bridge ChupaMetalRenderer *)(void *)(uintptr_t)renderer;
		if (r && r->submission)
			chupa_host_submission_set_particles(r->submission, sprites, count);
	}
}
