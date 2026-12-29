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

// Read the desktop lists once, at startup. Like menu_files.c/menu_tags.c,
// resolve child references across files and add signed child offsets to the
// definition. The caller owns focus, actions, scaling and all rendering.
static NSInteger widget_number(NSXMLElement *node, NSString *key)
{
    return [[node attributeForName:key] stringValue].integerValue;
}

bool blood_ui_layout(uint32_t *rows, size_t count)
{
    @autoreleasepool {
        if (!rows || count != 14 * 6) return false;
        NSMutableDictionary<NSString *, NSXMLElement *> *widgets = [NSMutableDictionary dictionary];
        for (NSString *file in @[@"ce/main_menu.settings_select.player_setup.player_profile_edit",
                                 @"chupathingy/main_menu", @"chupathingy/settings", @"chupathingy/setup_entry"]) {
            NSString *path = [NSString stringWithFormat:@"port/assets/menus/%@.xml", file];
            NSData *data = [NSData dataWithContentsOfFile:path];
            if (!data) return false;
            NSXMLDocument *doc = [[NSXMLDocument alloc] initWithData:data
                options:NSXMLNodeLoadExternalEntitiesNever error:nil];
            if (!doc) return false;
            for (NSXMLElement *node in [doc.rootElement elementsForName:@"widget"]) {
                NSString *key = [node attributeForName:@"name"].stringValue;
                if (key.length) widgets[key] = node;
            }
        }
        // Only these action bindings are implemented. Reject incompatible
        // layouts instead of silently dispatching the wrong row's action.
        NSArray *bindings = @[@"main_menu_campaign", @"main_menu_multiplayer", @"main_menu_profiles",
            @"main_menu_settings", @"main_menu_quit", @"name_profile_item", @"color_profile_item",
            @"controls_item", @"display_item", @"audio_settings_item", @"online_item", @"setup_entry",
            @"about_item", @"save_item"];
        NSUInteger index = 0;
        for (NSString *list in @[@"chupathingy/main_menu_list", @"chupathingy/settings/list"]) {
            for (NSXMLElement *child in [widgets[list] elementsForName:@"child"]) {
                NSString *key = [child attributeForName:@"widget"].stringValue;
                if (index >= bindings.count || ![key.lastPathComponent isEqual:bindings[index]]) return false;
                NSXMLElement *item = widgets[key];
                NSInteger x = widget_number(item, @"left") + widget_number(child, @"x");
                NSInteger y = widget_number(item, @"top") + widget_number(child, @"y");
                NSInteger w = widget_number(item, @"width"), h = widget_number(item, @"height");
                NSInteger tx = widget_number(item, @"text_x"), ty = widget_number(item, @"text_y");
                if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > 640 || y + h > 480 ||
                    tx < 0 || ty < 0 || tx >= w || ty >= h) return false;
                uint32_t *out = rows + 6 * index++;
                out[0] = x; out[1] = y; out[2] = w; out[3] = h; out[4] = tx; out[5] = ty;
            }
        }
        return index == bindings.count;
    }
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

static bool draw_overlay(ChupaMetalRenderer *r, id<MTLCommandBuffer> commands, id<MTLTexture> target)
{
	BloodOverlay *ui = objc_getAssociatedObject(r,&overlayKey);
	if (!ui || !ui->texture) return true;
	MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
	pass.colorAttachments[0].texture = target;
	pass.colorAttachments[0].loadAction = MTLLoadActionLoad;
	pass.colorAttachments[0].storeAction = MTLStoreActionStore;
	id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
	if (!encoder) return SDL_SetError("Metal overlay encoder unavailable");
	[encoder setRenderPipelineState:ui->pipeline];
	[encoder setFragmentTexture:ui->texture atIndex:0];
	[encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
	[encoder endEncoding];
	return true;
}
