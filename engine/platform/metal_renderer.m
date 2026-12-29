#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <SDL3/SDL.h>
#include "../render/submission3.h"
#include <string.h>

extern SDL_Window *chupa_host_window(struct chupa_host *host);
_Static_assert(sizeof(struct chupa_vertex3) == 48 && offsetof(struct chupa_vertex3, rgb) == 20,
	"Metal packed vertex layout");

_Static_assert(sizeof(struct chupa_influence) == 20 && offsetof(struct chupa_influence,weight) == 4,
	"Metal influence layout");
_Static_assert(sizeof(struct chupa_matrix4)*CHUPA_JOINT_LIMIT < 4096, "inline Metal palette limit");

_Static_assert(sizeof(struct chupa_surface3) == 50*sizeof(float), "Metal surface layout");

#include "scene_msl.h"

__attribute__((visibility("hidden"))) @interface ChupaMetalRenderer : NSObject
{
@public
	SDL_MetalView view;
	CAMetalLayer *layer;
	id<MTLCommandQueue> queue;
	id<MTLRenderPipelineState> pipeline[CHUPA_BLEND_COUNT][2];
	id<MTLBuffer> influences;
	struct chupa_submission3 *submission;
	id<MTLDepthStencilState> depthState, transparentDepth;
	id<MTLTexture> depth, shadow;
	id<MTLRenderPipelineState> particlePipeline, shadowPipeline[2];
	NSMutableArray<id<MTLTexture>> *textures;
	struct chupa_render_stats stats;
	Uint64 startTime;
	id<MTLBuffer> vertices, indices, probeBuffer;
}
@end

@implementation ChupaMetalRenderer
- (void)dealloc
{
	chupa_submission3_destroy(submission);
	if (view)
		SDL_Metal_DestroyView(view);
}
@end

#include "metal_world.inc"

static bool create_pipeline(ChupaMetalRenderer *r, id<MTLDevice> device, bool shadows)
{
	NSError *error = nil;
	id<MTLLibrary> library = [device newLibraryWithSource:shaders options:nil error:&error];
	if (!library)
		return SDL_SetError("Metal shaders: %s", error.localizedDescription.UTF8String);
	MTLRenderPipelineDescriptor *desc = [MTLRenderPipelineDescriptor new];
	desc.vertexFunction = [library newFunctionWithName:@"project"];
	desc.fragmentFunction = [library newFunctionWithName:@"shade"];
	desc.colorAttachments[0].pixelFormat = r->layer.pixelFormat;
	desc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
	for (int mode = CHUPA_SOLID; mode < CHUPA_BLEND_COUNT; mode++)
	{
		MTLRenderPipelineColorAttachmentDescriptor *color = desc.colorAttachments[0];
		color.blendingEnabled = mode != CHUPA_SOLID;
		color.sourceRGBBlendFactor = mode == CHUPA_ADDITIVE ? MTLBlendFactorOne : MTLBlendFactorSourceAlpha;
		color.destinationRGBBlendFactor = (mode == CHUPA_ADDITIVE || mode == CHUPA_ALPHA_ADD)
			? MTLBlendFactorOne : MTLBlendFactorOneMinusSourceAlpha;
		color.rgbBlendOperation = mode == CHUPA_MAXIMUM ? MTLBlendOperationMax : MTLBlendOperationAdd;
		if (mode == CHUPA_MULTIPLY)
		{
			color.sourceRGBBlendFactor = MTLBlendFactorDestinationColor;
			color.destinationRGBBlendFactor = MTLBlendFactorZero;
		}
		for (int skin = 0; skin <= (r->influences != nil); skin++)
		{
			desc.vertexFunction = [library newFunctionWithName:skin ? @"skin" : @"project"];
			r->pipeline[mode][skin] = [device newRenderPipelineStateWithDescriptor:desc error:&error];
			if (!r->pipeline[mode][skin])
				return SDL_SetError("Metal pipeline: %s", error.localizedDescription.UTF8String);
		}
	}
	desc.vertexFunction = [library newFunctionWithName:@"particles"];
	desc.fragmentFunction = [library newFunctionWithName:@"particle_color"];
	desc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
	desc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
	r->particlePipeline = [device newRenderPipelineStateWithDescriptor:desc error:&error];
	if (!r->particlePipeline) return SDL_SetError("Metal particle pipeline: %s",error.localizedDescription.UTF8String);
	desc = [MTLRenderPipelineDescriptor new];
	desc.fragmentFunction = [library newFunctionWithName:@"shadow_cutout"];
	desc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
	for (int skin = 0; skin <= (r->influences != nil); skin++)
	{
		desc.vertexFunction = [library newFunctionWithName:skin ? @"shadow_skin" : @"shadow_vertex"];
		r->shadowPipeline[skin] = [device newRenderPipelineStateWithDescriptor:desc error:&error];
		if (!r->shadowPipeline[skin]) return SDL_SetError("Metal shadow pipeline: %s",error.localizedDescription.UTF8String);
	}
	NSUInteger side = shadows ? 2048 : 1;
	MTLTextureDescriptor *shadow = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
		width:side height:side mipmapped:NO];
	shadow.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
	shadow.storageMode = MTLStorageModePrivate;
	r->shadow = [device newTextureWithDescriptor:shadow];
	if (!r->shadow) return SDL_SetError("Shadow texture allocation failed");
	MTLDepthStencilDescriptor *state = [MTLDepthStencilDescriptor new];
	state.depthCompareFunction = MTLCompareFunctionLess;
	state.depthWriteEnabled = YES;
	r->depthState = [device newDepthStencilStateWithDescriptor:state];
	state.depthWriteEnabled = NO;
	r->transparentDepth = [device newDepthStencilStateWithDescriptor:state];
	return (r->depthState && r->transparentDepth) || SDL_SetError("Metal depth state unavailable");
}

static struct chupa_renderer3 *open_scene(struct chupa_host *host, const struct chupa_scene3 *scene,
	bool srgb, bool readback, const struct chupa_skin_stream *stream)
{
	const struct chupa_mesh3 *mesh = &scene->mesh;
	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		if (!device || mesh->count > device.maxBufferLength / sizeof(*mesh->vertices) ||
			scene->index_count > device.maxBufferLength / sizeof(uint32_t))
		{
			SDL_SetError("Metal unavailable or geometry too large");
			return NULL;
		}
		ChupaMetalRenderer *r = [ChupaMetalRenderer new];
		r->submission = chupa_submission3_create(scene,stream);
		if (!r->submission)
		{
			SDL_SetError("Invalid scene, skin or submission allocation failure");
			return NULL;
		}
		r->startTime = SDL_GetTicks();
		r->view = SDL_Metal_CreateView(chupa_host_window(host));
		if (!r->view)
			return NULL;
		r->layer = (__bridge CAMetalLayer *)SDL_Metal_GetLayer(r->view);
		r->layer.device = device;
		srgb = srgb && !scene->display_space;
		r->layer.pixelFormat = srgb ? MTLPixelFormatBGRA8Unorm_sRGB : MTLPixelFormatBGRA8Unorm;
		r->layer.framebufferOnly = !readback;
		r->queue = [device newCommandQueue];
		if (stream)
		{
			r->influences = [device newBufferWithBytes:stream->vertices length:stream->count*sizeof(*stream->vertices)
				options:MTLResourceStorageModeShared];
			if (!r->influences)
			{
				SDL_SetError("Metal influence allocation failed");
				return NULL;
			}
		}
		if (scene->indices)
			r->indices = [device newBufferWithBytes:scene->indices
				length:scene->index_count*sizeof(uint32_t) options:MTLResourceStorageModeShared];
		r->vertices = [device newBufferWithBytes:mesh->vertices length:mesh->count * sizeof(*mesh->vertices)
			options:MTLResourceStorageModeShared];
		r->textures = [NSMutableArray arrayWithCapacity:scene->texture_count];
		MTLPixelFormat format = srgb ? MTLPixelFormatRGBA8Unorm_sRGB : MTLPixelFormatRGBA8Unorm;
		for (size_t index = 0; index < scene->texture_count; index++)
		{
			struct chupa_texture3 t = scene->textures[index];
			MTLTextureDescriptor *desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
				width:t.width height:t.height mipmapped:YES];
			for (size_t j=0;j<scene->primitive_count;j++)
				if (index && scene->primitives[j].material.normal==index)
				{
					desc.pixelFormat = MTLPixelFormatRGBA8Unorm;
					break;
				}
			if (t.levels > 1) desc.mipmapLevelCount = t.levels;
			desc.usage = MTLTextureUsageShaderRead;
			id<MTLTexture> texture = [device newTextureWithDescriptor:desc];
			if (!texture)
			{
				SDL_SetError("Metal texture allocation failed");
				return NULL;
			}
			const uint8_t *pixels = t.rgba;
			for (uint32_t level = 0; level < (t.levels ? t.levels : 1); level++)
			{
				uint32_t w = MAX(1u,t.width >> level), h = MAX(1u,t.height >> level);
				[texture replaceRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:level
					withBytes:pixels bytesPerRow:w*4];
				pixels += w*h*4;
			}
			[r->textures addObject:texture];
		}
		if (SDL_getenv("CHUPA_TEXTURE_TRACE"))
		{
			NSUInteger allocated = 0, uploaded = 0;
			for (size_t i = 0; i < scene->texture_count; i++)
			{
				allocated += r->textures[i].allocatedSize;
				uploaded += MAX(1u, scene->textures[i].levels);
			}
			SDL_Log("Metal textures: count=%zu uploaded_levels=%lu allocated_bytes=%lu",
				scene->texture_count, (unsigned long)uploaded, (unsigned long)allocated);
		}
		if (readback)
			r->probeBuffer = [device newBufferWithLength:CHUPA_PROBE_WIDTH*4 options:MTLResourceStorageModeShared];
		if (!r->layer || !r->queue || !r->vertices || (scene->indices && !r->indices) || !r->textures || (readback && !r->probeBuffer))
		{
			SDL_SetError("Metal resource allocation failed");
			return NULL;
		}
		id<MTLCommandBuffer> upload = [r->queue commandBuffer];
		id<MTLBlitCommandEncoder> mipmaps = [upload blitCommandEncoder];
		if (!mipmaps)
		{
			SDL_SetError("Metal mipmap encoder unavailable");
			return NULL;
		}
		for (size_t i = 0; i < scene->texture_count; i++)
			if (scene->textures[i].levels <= 1 && r->textures[i].mipmapLevelCount > 1)
				[mipmaps generateMipmapsForTexture:r->textures[i]];
		[mipmaps endEncoding];
		[upload commit];
		if (!create_pipeline(r, device, scene->streams[CHUPA_PLANES].count != 0))
			return NULL;
		return (__bridge_retained struct chupa_renderer3 *)r;
	}
}

#include "renderer_open.inc"

struct chupa_render_stats chupa_renderer3_stats(struct chupa_renderer3 *renderer)
{
	ChupaMetalRenderer *r = (__bridge ChupaMetalRenderer *)renderer;
	return r->stats;
}

void chupa_renderer3_close(struct chupa_renderer3 *renderer)
{
	@autoreleasepool {
		ChupaMetalRenderer *r = (__bridge_transfer ChupaMetalRenderer *)renderer;
		(void)r;
	}
}

bool chupa_renderer3_draw(struct chupa_renderer3 *renderer, struct chupa_camera3 camera, uint8_t *probe)
{
	return chupa_renderer3_draw_poses(renderer,camera,NULL,0,probe);
}

static bool draw_frame(struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
	const struct chupa_draw_pose *poses, size_t count, uint8_t *probe, const char *path, const float *seconds)
{
	@autoreleasepool {
		ChupaMetalRenderer *r = (__bridge ChupaMetalRenderer *)renderer;
		id<CAMetalDrawable> drawable = [r->layer nextDrawable];
		if (!drawable)
			return (!probe && !path) || SDL_SetError("Metal drawable unavailable");
		NSUInteger width = drawable.texture.width, height = drawable.texture.height;
		float elapsed = seconds ? *seconds : path ? 0.f : (float)(SDL_GetTicks()-r->startTime)*.001f;
		struct chupa_frame3 frame;
		if (!chupa_frame3_begin(&frame,r->submission,camera,(float)width/height,elapsed,poses,count))
			return SDL_SetError("Invalid camera or pose stream");
		if (probe && (!r->probeBuffer || width < CHUPA_PROBE_WIDTH))
			return SDL_SetError("Invalid readback target");
		if (r->depth.width != width || r->depth.height != height)
		{
			MTLTextureDescriptor *desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
				width:width height:height mipmapped:NO];
			desc.storageMode = MTLStorageModePrivate;
			desc.usage = MTLTextureUsageRenderTarget;
			r->depth = [r->layer.device newTextureWithDescriptor:desc];
			if (!r->depth)
				return SDL_SetError("Metal depth allocation failed");
		}
		MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
		pass.colorAttachments[0].texture = drawable.texture;
		pass.colorAttachments[0].loadAction = MTLLoadActionClear;
		pass.colorAttachments[0].clearColor = MTLClearColorMake(frame.clear[0],frame.clear[1],frame.clear[2],1);
		pass.colorAttachments[0].storeAction = MTLStoreActionStore;
		pass.depthAttachment.texture = r->depth;
		pass.depthAttachment.loadAction = MTLLoadActionClear;
		pass.depthAttachment.clearDepth = 1;
		pass.depthAttachment.storeAction = MTLStoreActionDontCare;
		id<MTLCommandBuffer> commands = [r->queue commandBuffer];
		if (frame.light.sun[3]>0 && !render_shadow(r,commands,&frame)) return false;
		id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
		if (!encoder)
			return SDL_SetError("Metal render encoder unavailable");
		if (r->influences)
			[encoder setVertexBuffer:r->influences offset:0 atIndex:3];
		[encoder setVertexBuffer:r->vertices offset:0 atIndex:0];
		render_color(r,encoder,&frame);
		draw_particles(r,encoder,&frame,(float)width/height);
		r->stats = frame.stats;
		[encoder endEncoding];
#ifdef CHUPA_METAL_OVERLAY
		if (!CHUPA_METAL_OVERLAY(r,commands,drawable.texture)) return false;
#endif
		id<MTLBuffer> readback = r->probeBuffer;
		NSUInteger pitch = path ? (width*4+255)&~(NSUInteger)255 : CHUPA_PROBE_WIDTH*4;
		if (path)
		{
			if (!readback) return SDL_SetError("Capture requires readback");
			readback = [r->layer.device newBufferWithLength:pitch*height options:MTLResourceStorageModeShared];
			if (!readback) return SDL_SetError("Capture allocation failed");
		}
		if (probe || path)
		{
			id<MTLBlitCommandEncoder> blit = [commands blitCommandEncoder];
			if (!blit)
				return SDL_SetError("Metal readback encoder unavailable");
			[blit copyFromTexture:drawable.texture sourceSlice:0 sourceLevel:0
				sourceOrigin:(path ? MTLOriginMake(0,0,0) : MTLOriginMake((width-CHUPA_PROBE_WIDTH)/2,height/2,0))
				sourceSize:MTLSizeMake(path ? width : CHUPA_PROBE_WIDTH,path ? height : 1,1) toBuffer:readback
				destinationOffset:0 destinationBytesPerRow:pitch destinationBytesPerImage:0];
			[blit endEncoding];
		}
		[commands presentDrawable:drawable];
		[commands commit];
		if (probe || path)
		{
			[commands waitUntilCompleted];
			if (commands.status != MTLCommandBufferStatusCompleted)
				return SDL_SetError("Metal draw: %s", commands.error.localizedDescription.UTF8String);
			if (path)
			{
				/* Capture the displayed RGB, not intermediate sky/material opacity. */
				SDL_Surface *image = SDL_CreateSurfaceFrom((int)width,(int)height,SDL_PIXELFORMAT_BGRX32,
					readback.contents,(int)pitch);
				if (!image) return false;
				bool ok = SDL_SaveBMP(image,path);
				SDL_DestroySurface(image);
				return ok;
			}
			memcpy(probe, readback.contents, CHUPA_PROBE_WIDTH*4);
		}
		return true;
	}
}

bool chupa_renderer3_draw_poses(struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
	const struct chupa_draw_pose *poses, size_t count, uint8_t *probe)
{
	return draw_frame(renderer,camera,poses,count,probe,NULL,NULL);
}

bool chupa_renderer3_draw_at(struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
	float seconds, const struct chupa_draw_pose *poses, size_t count)
{
	return draw_frame(renderer,camera,poses,count,NULL,NULL,&seconds);
}

bool chupa_renderer3_capture_poses(struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
    const struct chupa_draw_pose *poses, size_t count, const char *path)
{
    return path && draw_frame(renderer,camera,poses,count,NULL,path,NULL);
}

bool chupa_renderer3_capture(struct chupa_renderer3 *renderer, struct chupa_camera3 camera, const char *path)
{
	return chupa_renderer3_capture_poses(renderer,camera,NULL,0,path);
}
