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
#include <stdio.h>
#include <string.h>
#pragma GCC visibility push(hidden)
@class ChupaMetalRenderer;
static bool draw_overlay(ChupaMetalRenderer *r, id<MTLCommandBuffer> commands, id<MTLTexture> target);
#define CHUPA_METAL_OVERLAY draw_overlay
#include "../../../engine/platform/metal_renderer.m"

enum { UI_WIDTH = 1280, UI_HEIGHT = 720 };

__attribute__((visibility("hidden"))) @interface BloodOverlay : NSObject
{
@public
	CGContextRef canvas;
	id<MTLRenderPipelineState> pipeline;
	id<MTLTexture> texture;
	bool hasContent;
}
@end

@implementation BloodOverlay
- (void)dealloc
{
	if (canvas) CGContextRelease(canvas);
}
@end

// The renderer owns its overlay. Only the current begin/end pair is implicit.
static char overlayKey;
static __weak BloodOverlay *activeOverlay;

static BloodOverlay *create_overlay(ChupaMetalRenderer *r)
{
	static NSString *const source = @"#include <metal_stdlib>\n"
		"using namespace metal;\n"
		"struct Vertex { float4 position [[position]]; float2 uv; };\n"
		"vertex Vertex overlay_vertex(uint i [[vertex_id]]) {\n"
		"    float2 uv = float2((i << 1) & 2, i & 2);\n"
		"    return {float4(uv * float2(2,-2) + float2(-1,1), 0, 1), uv};\n"
		"}\n"
		"fragment float4 overlay_color(Vertex v [[stage_in]], texture2d<float> image [[texture(0)]]) {\n"
		"    constexpr sampler s(filter::linear, address::clamp_to_edge);\n"
		"    return image.sample(s, v.uv);\n"
		"}\n";
	BloodOverlay *ui = [BloodOverlay new];
	id<MTLDevice> device = r->layer.device;
	NSError *error = nil;
	id<MTLLibrary> library = [device newLibraryWithSource:source options:nil error:&error];
	if (library)
	{
		MTLRenderPipelineDescriptor *desc = [MTLRenderPipelineDescriptor new];
		desc.vertexFunction = [library newFunctionWithName:@"overlay_vertex"];
		desc.fragmentFunction = [library newFunctionWithName:@"overlay_color"];
		MTLRenderPipelineColorAttachmentDescriptor *color = desc.colorAttachments[0];
		color.pixelFormat = r->layer.pixelFormat;
		color.blendingEnabled = YES;
		color.sourceRGBBlendFactor = color.sourceAlphaBlendFactor = MTLBlendFactorOne;
		color.destinationRGBBlendFactor = color.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
		ui->pipeline = [device newRenderPipelineStateWithDescriptor:desc error:&error];
	}
	if (!ui->pipeline)
	{
		SDL_SetError("Metal overlay pipeline: %s",error.localizedDescription.UTF8String);
		return nil;
	}
	// Premultiply in the same space in which Metal blends into the drawable.
	CGColorSpaceRef space = CGColorSpaceCreateWithName(r->layer.pixelFormat == MTLPixelFormatBGRA8Unorm_sRGB
		? kCGColorSpaceLinearSRGB : kCGColorSpaceSRGB);
	ui->canvas = CGBitmapContextCreate(NULL,UI_WIDTH,UI_HEIGHT,8,UI_WIDTH*4,space,
		kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
	CGColorSpaceRelease(space);
	if (!ui->canvas)
	{
		SDL_SetError("Overlay canvas allocation failed");
		return nil;
	}
	objc_setAssociatedObject(r,&overlayKey,ui,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return ui;
}

bool blood_ui_begin(uint64_t renderer)
{
	@autoreleasepool {
		if (!renderer || activeOverlay) return false;
		ChupaMetalRenderer *r = (__bridge ChupaMetalRenderer *)(void *)(uintptr_t)renderer;
		BloodOverlay *ui = objc_getAssociatedObject(r,&overlayKey) ?: create_overlay(r);
		if (!ui) return false;
		CGContextClearRect(ui->canvas,CGRectMake(0,0,UI_WIDTH,UI_HEIGHT));
		ui->hasContent = false;
		activeOverlay = ui;
		return true;
	}
}

static void overlay_fill(CGContextRef canvas, uint32_t rgba)
{
	CGColorRef color = CGColorCreateSRGB((rgba >> 24)/255.,((rgba >> 16) & 255)/255.,
		((rgba >> 8) & 255)/255.,(rgba & 255)/255.);
	CGContextSetFillColorWithColor(canvas,color);
	CGColorRelease(color);
}

static CGRect overlay_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
	return CGRectMake(x,UI_HEIGHT - (CGFloat)y - h,w,h);
}

void blood_ui_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t rgba)
{
	BloodOverlay *ui = activeOverlay;
	if (!ui || !w || !h) return;
	overlay_fill(ui->canvas,rgba);
	CGContextFillRect(ui->canvas,overlay_rect(x,y,w,h));
	ui->hasContent = true;
}

static CTFontRef overlay_font(uint32_t size)
{
	static CGFontRef gothic;
	static bool tried;
	if (!tried) {
		tried = true;
		CGDataProviderRef provider = CGDataProviderCreateWithFilename("port/assets/fonts/CyborgInterfaceGothic-Regular.ttf");
		if (provider) {
			gothic = CGFontCreateWithDataProvider(provider);
			CGDataProviderRelease(provider);
		}
	}
	if (gothic) return CTFontCreateWithGraphicsFont(gothic, size, NULL, NULL);
	return CTFontCreateWithName(CFSTR("HelveticaNeue-Medium"),size,NULL);
}

void blood_ui_text(uint32_t x, uint32_t y, uint32_t size, uint32_t rgba, const uint8_t *utf8, size_t len)
{
	@autoreleasepool {
		BloodOverlay *ui = activeOverlay;
		if (!ui || !size || !utf8 || !len) return;
		NSString *text = [[NSString alloc] initWithBytes:utf8 length:len encoding:NSUTF8StringEncoding];
		if (!text) return;
		CTFontRef font = overlay_font(size);
		NSDictionary *attributes = @{
			(__bridge NSString *)kCTFontAttributeName: (__bridge id)font,
			(__bridge NSString *)kCTForegroundColorFromContextAttributeName: @YES
		};
		NSAttributedString *string = [[NSAttributedString alloc] initWithString:text attributes:attributes];
		CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)string);
		overlay_fill(ui->canvas,rgba);
		CGContextSetTextPosition(ui->canvas,x,UI_HEIGHT - (CGFloat)y - CTFontGetAscent(font));
		CTLineDraw(line,ui->canvas);
		CFRelease(line);
		CFRelease(font);
		ui->hasContent = true;
	}
}

bool blood_ui_image(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t *path, size_t len)
{
	@autoreleasepool {
		BloodOverlay *ui = activeOverlay;
		if (!ui || !w || !h || !path || !len || len > PATH_MAX || memchr(path,0,len)) return false;
		CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL,path,len,false);
		if (!url) return false;
		CGImageSourceRef source = CGImageSourceCreateWithURL(url,NULL);
		CFRelease(url);
		if (!source) return false;
		CGImageRef image = CGImageSourceCreateImageAtIndex(source,0,NULL);
		CFRelease(source);
		if (!image) return false;
		CGContextDrawImage(ui->canvas,overlay_rect(x,y,w,h),image);
		CGImageRelease(image);
		ui->hasContent = true;
		return true;
	}
}

bool blood_ui_mask(uint32_t x, uint32_t y, uint32_t w, uint32_t h,
	uint32_t sx, uint32_t sy, uint32_t sw, uint32_t sh, uint32_t rgba,
	const uint8_t *path, size_t len)
{
	@autoreleasepool {
		BloodOverlay *ui = activeOverlay;
		if (!ui || !w || !h || !sw || !sh || !path || !len || len > PATH_MAX || memchr(path,0,len)) return false;
		CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL,path,len,false);
		if (!url) return false;
		CGImageSourceRef source = CGImageSourceCreateWithURL(url,NULL);
		CFRelease(url);
		if (!source) return false;
		CGImageRef image = CGImageSourceCreateImageAtIndex(source,0,NULL);
		CFRelease(source);
		if (!image) return false;
		size_t iw = CGImageGetWidth(image), ih = CGImageGetHeight(image);
		if (sx >= iw || sy >= ih) { CGImageRelease(image); return false; }
		if (sx + sw > iw) sw = (uint32_t)(iw - sx);
		if (sy + sh > ih) sh = (uint32_t)(ih - sy);
		CGImageRef crop = CGImageCreateWithImageInRect(image,
			CGRectMake(sx, sy, sw, sh));
		CGImageRelease(image);
		if (!crop) return false;
		CGRect rect = overlay_rect(x,y,w,h);
		if (rgba) {
			CGContextSaveGState(ui->canvas);
			CGContextClipToMask(ui->canvas, rect, crop);
			overlay_fill(ui->canvas, rgba);
			CGContextFillRect(ui->canvas, rect);
			CGContextRestoreGState(ui->canvas);
		} else {
			CGContextDrawImage(ui->canvas, rect, crop);
		}
		CGImageRelease(crop);
		ui->hasContent = true;
		return true;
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
		if (!r || !ui || ui != objc_getAssociatedObject(r,&overlayKey)) return false;
		activeOverlay = nil;
		if (!ui->hasContent)
		{
			ui->texture = nil;
			return true;
		}
		// Prior frames may still be sampling the previous texture.
		MTLTextureDescriptor *desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
			width:UI_WIDTH height:UI_HEIGHT mipmapped:NO];
		desc.usage = MTLTextureUsageShaderRead;
		id<MTLTexture> texture = [r->layer.device newTextureWithDescriptor:desc];
		if (!texture) return SDL_SetError("Metal overlay allocation failed");
		[texture replaceRegion:MTLRegionMake2D(0,0,UI_WIDTH,UI_HEIGHT) mipmapLevel:0
			withBytes:CGBitmapContextGetData(ui->canvas) bytesPerRow:UI_WIDTH*4];
		ui->texture = texture;
		return true;
	}
}


// ---------- optional debug HUD (F3, or CHUPA_DEBUG_HUD=1) ----------

__attribute__((visibility("hidden"))) @interface BloodDebugHud : NSObject
{
@public
	CGContextRef canvas;
	id<MTLRenderPipelineState> pipeline;
	id<MTLTexture> texture;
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
}
@end

@implementation BloodDebugHud
- (void)dealloc
{
	if (canvas) CGContextRelease(canvas);
}
@end

static char debugHudKey;

static BloodDebugHud *debug_hud_create(ChupaMetalRenderer *r)
{
	static NSString *const source = @"#include <metal_stdlib>\n"
		"using namespace metal;\n"
		"struct Vertex { float4 position [[position]]; float2 uv; };\n"
		"vertex Vertex overlay_vertex(uint i [[vertex_id]]) {\n"
		"    float2 uv = float2((i << 1) & 2, i & 2);\n"
		"    return {float4(uv * float2(2,-2) + float2(-1,1), 0, 1), uv};\n"
		"}\n"
		"fragment float4 overlay_color(Vertex v [[stage_in]], texture2d<float> image [[texture(0)]]) {\n"
		"    constexpr sampler s(filter::linear, address::clamp_to_edge);\n"
		"    return image.sample(s, v.uv);\n"
		"}\n";
	BloodDebugHud *d = [BloodDebugHud new];
	const char *env = SDL_getenv("CHUPA_DEBUG_HUD");
	if (!env) env = SDL_getenv("HALO_DEBUG_HUD");
	if (env && env[0] && !(env[0] == '0' && env[1] == 0)) d->enabled = true;
	env = SDL_getenv("CHUPA_STATS_LOG");
	if (!env) env = SDL_getenv("HALO_STATS_LOG");
	if (env && env[0] && !(env[0] == '0' && env[1] == 0)) d->statsLog = true;
	d->needsRedraw = true;
	id<MTLDevice> device = r->layer.device;
	NSError *error = nil;
	id<MTLLibrary> library = [device newLibraryWithSource:source options:nil error:&error];
	if (library)
	{
		MTLRenderPipelineDescriptor *desc = [MTLRenderPipelineDescriptor new];
		desc.vertexFunction = [library newFunctionWithName:@"overlay_vertex"];
		desc.fragmentFunction = [library newFunctionWithName:@"overlay_color"];
		MTLRenderPipelineColorAttachmentDescriptor *color = desc.colorAttachments[0];
		color.pixelFormat = r->layer.pixelFormat;
		color.blendingEnabled = YES;
		color.sourceRGBBlendFactor = color.sourceAlphaBlendFactor = MTLBlendFactorOne;
		color.destinationRGBBlendFactor = color.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
		d->pipeline = [device newRenderPipelineStateWithDescriptor:desc error:&error];
	}
	if (!d->pipeline)
	{
		SDL_Log("Chupathingy debug HUD unavailable: %s", error.localizedDescription.UTF8String);
		d->enabled = false;
		return d;
	}
	CGColorSpaceRef space = CGColorSpaceCreateWithName(r->layer.pixelFormat == MTLPixelFormatBGRA8Unorm_sRGB
		? kCGColorSpaceLinearSRGB : kCGColorSpaceSRGB);
	d->canvas = CGBitmapContextCreate(NULL,UI_WIDTH,UI_HEIGHT,8,UI_WIDTH*4,space,
		kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
	CGColorSpaceRelease(space);
	if (!d->canvas)
	{
		SDL_Log("Chupathingy debug HUD canvas allocation failed");
		d->enabled = false;
	}
	return d;
}

static double debug_hud_memory_mb(void)
{
	task_vm_info_data_t info;
	mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
	if (task_info(mach_task_self(),TASK_VM_INFO,(task_info_t)&info,&count) == KERN_SUCCESS)
	{
		if (info.phys_footprint)
			return (double)info.phys_footprint / (1024.0 * 1024.0);
		return (double)info.resident_size / (1024.0 * 1024.0);
	}
	return 0.0;
}

static void debug_hud_line(CGContextRef canvas, CGFloat x, CGFloat y, uint32_t rgba, char const *text)
{
	static CTFontRef font;
	if (!font)
	{
		font = CTFontCreateWithName(CFSTR("Menlo-Regular"),14,NULL);
		if (!font) font = CTFontCreateWithName(CFSTR("Helvetica"),14,NULL);
	}
	if (!font || !text) return;
	@autoreleasepool {
		NSString *string = [NSString stringWithUTF8String:text];
		if (!string) return;
		NSDictionary *attributes = @{
			(__bridge NSString *)kCTFontAttributeName: (__bridge id)font,
			(__bridge NSString *)kCTForegroundColorFromContextAttributeName: @YES
		};
		NSAttributedString *attributed = [[NSAttributedString alloc] initWithString:string attributes:attributes];
		CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)attributed);
		if (!line) return;
		overlay_fill(canvas,rgba);
		CGContextSetTextPosition(canvas,x,UI_HEIGHT - y - CTFontGetAscent(font));
		CTLineDraw(line,canvas);
		CFRelease(line);
	}
}

static void debug_hud_redraw(ChupaMetalRenderer *r, BloodDebugHud *d, id<MTLTexture> target)
{
	double texture_mb = 0.0;
	for (id<MTLTexture> texture in r->textures)
		texture_mb += (double)texture.allocatedSize / (1024.0 * 1024.0);
	double buffer_mb = ((double)r->vertices.length + (double)r->indices.length +
		(double)r->influences.length) / (1024.0 * 1024.0);
	double memory_mb = debug_hud_memory_mb();
	struct chupa_render_stats stats = r->stats;
	char line1[128], line2[128], line3[128], line4[128], line5[128];
	snprintf(line1,sizeof(line1),"FPS %.1f   frame %.2f ms",d->fps,d->frameMs);
	snprintf(line2,sizeof(line2),"RAM %.0f MB   (process footprint)",memory_mb);
	snprintf(line3,sizeof(line3),"GPU  tex %.1f MB   buffers %.1f MB",texture_mb,buffer_mb);
	snprintf(line4,sizeof(line4),"DRAW %zu   tris %zu   skinned %zu",
		stats.draws,stats.triangles,stats.skinned_draws);
	snprintf(line5,sizeof(line5),"VIEW %lux%lu   [F3] debug hud",
		(unsigned long)target.width,(unsigned long)target.height);
	CGContextClearRect(d->canvas,CGRectMake(0,0,UI_WIDTH,UI_HEIGHT));
	overlay_fill(d->canvas,0x000000B8u);
	CGContextFillRect(d->canvas,CGRectMake(12,UI_HEIGHT - 12 - 124,410,124));
	debug_hud_line(d->canvas,22,20,0xFFFFFFFFu,line1);
	debug_hud_line(d->canvas,22,40,0xB8F5FFu,line2);
	debug_hud_line(d->canvas,22,60,0xB8F5FFu,line3);
	debug_hud_line(d->canvas,22,80,0xB8F5FFu,line4);
	debug_hud_line(d->canvas,22,100,0x9FD7FFu,line5);
	MTLTextureDescriptor *desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
		width:UI_WIDTH height:UI_HEIGHT mipmapped:NO];
	desc.usage = MTLTextureUsageShaderRead;
	id<MTLTexture> texture = [r->layer.device newTextureWithDescriptor:desc];
	if (!texture) return;
	[texture replaceRegion:MTLRegionMake2D(0,0,UI_WIDTH,UI_HEIGHT) mipmapLevel:0
		withBytes:CGBitmapContextGetData(d->canvas) bytesPerRow:UI_WIDTH*4];
	d->texture = texture;
	d->needsRedraw = false;
}

static BloodDebugHud *debug_hud_update(ChupaMetalRenderer *r, id<MTLTexture> target)
{
	BloodDebugHud *d = objc_getAssociatedObject(r,&debugHudKey);
	if (!d)
	{
		d = debug_hud_create(r);
		objc_setAssociatedObject(r,&debugHudKey,d,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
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
		printf("BLOOD_STATS fps=%.1f frame_ms=%.2f max_ms=%.2f ram_mb=%.1f gpu_tex_mb=%.1f gpu_buf_mb=%.1f draws=%zu tris=%zu skinned=%zu view=%lux%lu\n",
			(double)d->logFrames / d->logTime,
			d->logTime * 1000.0 / (double)d->logFrames,
			d->logMaxMs, debug_hud_memory_mb(), texture_mb, buffer_mb,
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
	if (!d->enabled || !d->pipeline || !d->canvas)
		return d;
	if (d->needsRedraw || !d->texture)
		debug_hud_redraw(r,d,target);
	return d;
}

static bool overlay_draw_texture(id<MTLCommandBuffer> commands, id<MTLTexture> target,
	id<MTLRenderPipelineState> pipeline, id<MTLTexture> texture)
{
	MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
	pass.colorAttachments[0].texture = target;
	pass.colorAttachments[0].loadAction = MTLLoadActionLoad;
	pass.colorAttachments[0].storeAction = MTLStoreActionStore;
	id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
	if (!encoder) return SDL_SetError("Metal overlay encoder unavailable");
	[encoder setRenderPipelineState:pipeline];
	[encoder setFragmentTexture:texture atIndex:0];
	[encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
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

static bool draw_overlay(ChupaMetalRenderer *r, id<MTLCommandBuffer> commands, id<MTLTexture> target)
{
	BloodOverlay *ui = objc_getAssociatedObject(r,&overlayKey);
	if (ui && ui->texture && ui->pipeline)
	{
		if (!overlay_draw_texture(commands,target,ui->pipeline,ui->texture)) return false;
	}
	BloodDebugHud *debug = debug_hud_update(r,target);
	if (debug && debug->enabled && debug->pipeline && debug->texture)
	{
		if (!overlay_draw_texture(commands,target,debug->pipeline,debug->texture)) return false;
	}
	return true;
}
