#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <SDL3/SDL.h>
#include "../render/renderer3.h"
#include <string.h>

extern SDL_Window *chupa_host_window(struct chupa_host *host);
_Static_assert(sizeof(struct chupa_vertex3) == 24 && offsetof(struct chupa_vertex3, rgb) == 20,
	"Metal packed vertex layout");

_Static_assert(sizeof(struct chupa_influence) == 20 && offsetof(struct chupa_influence,weight) == 4,
	"Metal influence layout");
_Static_assert(sizeof(struct chupa_matrix4)*CHUPA_JOINT_LIMIT < 4096, "inline Metal palette limit");

static NSString *const shaders =
	@"#include <metal_stdlib>\nusing namespace metal;\n"
	"struct Vertex { packed_float3 position; float u,v; uint rgb; };\n"
	"struct Raster { float4 position [[position]]; float2 uv; float3 tint; };\n"
	"struct Influence { uchar4 joint; float weight[4]; };\n"
	"Raster emit_vertex(Vertex v, float4 position, float3 color) {\n"
	" uint c = v.rgb; float3 tint = float3((c>>16)&255, (c>>8)&255, c&255) / 255.0;\n"
	" return {position, float2(v.u,v.v), tint * color}; }\n"
	"vertex Raster project(uint index [[vertex_id]], const device Vertex *vertices [[buffer(0)]],"
	" constant float4x4 &matrix [[buffer(1)]], constant packed_float3 &color [[buffer(2)]]) {\n"
	" Vertex v = vertices[index]; return emit_vertex(v,matrix*float4(float3(v.position),1),float3(color)); }\n"
	"vertex Raster skin(uint index [[vertex_id]], const device Vertex *vertices [[buffer(0)]],"
	" constant float4x4 &matrix [[buffer(1)]], constant packed_float3 &color [[buffer(2)]],"
	" const device Influence *weights [[buffer(3)]], constant float4x4 *palette [[buffer(4)]]) {\n"
	" Vertex v = vertices[index]; Influence w = weights[index]; float4 p = float4(float3(v.position),1);\n"
	" float4 deformed = 0; for (uint i=0; i<4; ++i) deformed += w.weight[i]*(palette[w.joint[i]]*p);\n"
	" return emit_vertex(v,matrix*deformed,float3(color)); }\n"
	"fragment float4 shade(Raster in [[stage_in]], texture2d<float> tiles [[texture(0)]]) {\n"
	" constexpr sampler s(address::repeat, filter::linear);\n"
	" return tiles.sample(s,in.uv) * float4(in.tint,1); }";

@interface ChupaMetalRenderer : NSObject
{
@public
	SDL_MetalView view;
	CAMetalLayer *layer;
	id<MTLCommandQueue> queue;
	id<MTLRenderPipelineState> pipeline, skinPipeline;
	id<MTLBuffer> influences;
	uint16_t jointCount;
	id<MTLDepthStencilState> depthState;
	id<MTLTexture> depth;
	NSMutableArray<id<MTLTexture>> *textures;
	NSData *primitives, *instances;
	struct chupa_render_stats stats;
	id<MTLBuffer> vertices, probeBuffer;
}
@end

@implementation ChupaMetalRenderer
- (void)dealloc
{
	if (view)
		SDL_Metal_DestroyView(view);
}
@end

static bool create_pipeline(ChupaMetalRenderer *r, id<MTLDevice> device)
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
	r->pipeline = [device newRenderPipelineStateWithDescriptor:desc error:&error];
	if (!r->pipeline)
		return SDL_SetError("Metal pipeline: %s", error.localizedDescription.UTF8String);
	if (r->influences)
	{
		desc.vertexFunction = [library newFunctionWithName:@"skin"];
		r->skinPipeline = [device newRenderPipelineStateWithDescriptor:desc error:&error];
		if (!r->skinPipeline)
			return SDL_SetError("Metal skin pipeline: %s",error.localizedDescription.UTF8String);
	}
	MTLDepthStencilDescriptor *state = [MTLDepthStencilDescriptor new];
	state.depthCompareFunction = MTLCompareFunctionLess;
	state.depthWriteEnabled = YES;
	r->depthState = [device newDepthStencilStateWithDescriptor:state];
	return r->depthState != nil || SDL_SetError("Metal depth state unavailable");
}

static struct chupa_renderer3 *open_scene(struct chupa_host *host, const struct chupa_scene3 *scene,
	bool srgb, bool readback, const struct chupa_skin_stream *stream)
{
	const struct chupa_mesh3 *mesh = &scene->mesh;
	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		if (!device || !mesh->vertices || !mesh->count || mesh->count % 3 ||
			mesh->count > mesh->capacity || mesh->count > device.maxBufferLength / sizeof(*mesh->vertices) ||
			!scene->textures || !scene->texture_count || scene->texture_count > 1024 ||
			!scene->instances || !scene->instance_count || scene->instance_count > 65536 ||
			!scene->primitives || !scene->primitive_count || scene->primitive_count > 65536)
		{
			SDL_SetError("Metal unavailable or invalid mesh/texture");
			return NULL;
		}
		for (size_t i = 0; i < scene->primitive_count; i++)
		{
			const struct chupa_primitive3 *p = &scene->primitives[i];
			if (p->first > mesh->count || p->count > mesh->count-p->first ||
				!p->count || p->count%3 || p->material.texture >= scene->texture_count)
			{
				SDL_SetError("Invalid primitive range or material");
				return NULL;
			}
		}
		for (size_t j = 0; j < scene->instance_count; j++)
			if (scene->instances[j].primitive >= scene->primitive_count)
			{
				SDL_SetError("Invalid primitive reference");
				return NULL;
			}
		ChupaMetalRenderer *r = [ChupaMetalRenderer new];
		r->view = SDL_Metal_CreateView(chupa_host_window(host));
		if (!r->view)
			return NULL;
		r->layer = (__bridge CAMetalLayer *)SDL_Metal_GetLayer(r->view);
		r->layer.device = device;
		r->layer.pixelFormat = srgb ? MTLPixelFormatBGRA8Unorm_sRGB : MTLPixelFormatBGRA8Unorm;
		r->layer.framebufferOnly = !readback;
		r->queue = [device newCommandQueue];
		if (stream)
		{
			r->jointCount = stream->joint_count;
			r->influences = [device newBufferWithBytes:stream->vertices length:stream->count*sizeof(*stream->vertices)
				options:MTLResourceStorageModeShared];
			if (!r->influences)
			{
				SDL_SetError("Metal influence allocation failed");
				return NULL;
			}
		}
		r->primitives = [NSData dataWithBytes:scene->primitives length:scene->primitive_count*sizeof(*scene->primitives)];
		r->instances = [NSData dataWithBytes:scene->instances length:scene->instance_count*sizeof(*scene->instances)];
		r->vertices = [device newBufferWithBytes:mesh->vertices length:mesh->count * sizeof(*mesh->vertices)
			options:MTLResourceStorageModeShared];
		r->textures = [NSMutableArray arrayWithCapacity:scene->texture_count];
		MTLPixelFormat format = srgb ? MTLPixelFormatRGBA8Unorm_sRGB : MTLPixelFormatRGBA8Unorm;
		for (size_t index = 0; index < scene->texture_count; index++)
		{
			struct chupa_texture3 t = scene->textures[index];
			if (!t.rgba || !t.width || !t.height || t.width > 16384 || t.height > 16384)
			{
				SDL_SetError("Invalid RGBA texture");
				return NULL;
			}
			MTLTextureDescriptor *desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
				width:t.width height:t.height mipmapped:NO];
			desc.usage = MTLTextureUsageShaderRead;
			id<MTLTexture> texture = [device newTextureWithDescriptor:desc];
			if (!texture)
			{
				SDL_SetError("Metal texture allocation failed");
				return NULL;
			}
			[texture replaceRegion:MTLRegionMake2D(0,0,t.width,t.height) mipmapLevel:0
				withBytes:t.rgba bytesPerRow:t.width*4];
			[r->textures addObject:texture];
		}
		if (readback)
			r->probeBuffer = [device newBufferWithLength:CHUPA_PROBE_WIDTH*4 options:MTLResourceStorageModeShared];
		if (!r->layer || !r->queue || !r->vertices || !r->instances || !r->primitives || !r->textures || (readback && !r->probeBuffer))
		{
			SDL_SetError("Metal resource allocation failed");
			return NULL;
		}
		if (!create_pipeline(r, device))
			return NULL;
		return (__bridge_retained struct chupa_renderer3 *)r;
	}
}

struct chupa_renderer3 *chupa_renderer3_skinned(struct chupa_host *host,
	const struct chupa_scene3 *scene, struct chupa_skin_stream stream, bool readback)
{
	if (!scene || !stream.vertices || stream.count != scene->mesh.count ||
		stream.count > scene->mesh.capacity || !stream.joint_count || stream.joint_count > CHUPA_JOINT_LIMIT)
	{
		SDL_SetError("Invalid skin stream");
		return NULL;
	}
	for (size_t i = 0; i < stream.count; i++)
	{
		const struct chupa_influence *v = &stream.vertices[i];
		float total = 0;
		for (int k = 0; k < 4; k++)
		{
			if (v->joint[k] >= stream.joint_count || !(v->weight[k] >= 0 && v->weight[k] <= 1))
			{
				SDL_SetError("Invalid skin influence");
				return NULL;
			}
			total += v->weight[k];
		}
		if (fabsf(total-1.f) > .0001f)
		{
			SDL_SetError("Unnormalized skin weights");
			return NULL;
		}
	}
	return open_scene(host,scene,true,readback,&stream);
}

struct chupa_renderer3 *chupa_renderer3_scene(struct chupa_host *host, const struct chupa_scene3 *scene, bool readback)
{
	return scene ? open_scene(host, scene, true, readback, NULL) : NULL;
}

struct chupa_renderer3 *chupa_renderer3_open(struct chupa_host *host, const struct chupa_mesh3 *mesh,
	struct chupa_texture3 texture, bool readback)
{
	if (!mesh || !mesh->vertices || !mesh->count || mesh->count > mesh->capacity)
		return NULL;
	struct chupa_primitive3 p = {.count = mesh->count, .material = {0,{1,1,1}}};
	for (size_t i = 0; i < mesh->count; i++)
	{
		struct chupa_vec3 v = mesh->vertices[i].position;
		float xyz[] = {v.x,v.y,v.z};
		for (int axis = 0; axis < 3; axis++)
		{
			if (!i || xyz[axis] < p.bounds.min[axis]) p.bounds.min[axis] = xyz[axis];
			if (!i || xyz[axis] > p.bounds.max[axis]) p.bounds.max[axis] = xyz[axis];
		}
	}
	struct chupa_instance3 instance = {0,{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}};
	struct chupa_scene3 scene = {*mesh, &texture, &p, &instance, 1, 1, 1};
	return open_scene(host, &scene, false, readback, NULL);
}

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

bool chupa_renderer3_draw_poses(struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
	const struct chupa_draw_pose *poses, size_t count, uint8_t *probe)
{
	@autoreleasepool {
		ChupaMetalRenderer *r = (__bridge ChupaMetalRenderer *)renderer;
		if (count != (poses ? r->instances.length/sizeof(struct chupa_instance3) : 0))
			return SDL_SetError("Pose count must match instances");
		for (size_t index = 0; index < count; index++)
			if (poses[index].pose && (!r->influences || poses[index].pose->count != r->jointCount))
				return SDL_SetError("Pose does not match skin");
		id<CAMetalDrawable> drawable = [r->layer nextDrawable];
		if (!drawable)
			return !probe || SDL_SetError("Metal drawable unavailable");
		NSUInteger width = drawable.texture.width, height = drawable.texture.height;
		float matrix[16];
		if (!chupa_camera_matrix(camera, (float)width / height, matrix))
			return SDL_SetError("Invalid camera");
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
		pass.colorAttachments[0].clearColor = MTLClearColorMake(.08,.12,.19,1);
		pass.colorAttachments[0].storeAction = MTLStoreActionStore;
		pass.depthAttachment.texture = r->depth;
		pass.depthAttachment.loadAction = MTLLoadActionClear;
		pass.depthAttachment.clearDepth = 1;
		pass.depthAttachment.storeAction = MTLStoreActionDontCare;
		id<MTLCommandBuffer> commands = [r->queue commandBuffer];
		id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
		if (!encoder)
			return SDL_SetError("Metal render encoder unavailable");
		if (r->influences)
			[encoder setVertexBuffer:r->influences offset:0 atIndex:3];
		[encoder setDepthStencilState:r->depthState];
		[encoder setVertexBuffer:r->vertices offset:0 atIndex:0];
		const struct chupa_instance3 *instances = r->instances.bytes;
		const struct chupa_primitive3 *primitives = r->primitives.bytes;
		r->stats = (struct chupa_render_stats){0};
		for (size_t i = 0; i < r->instances.length / sizeof(*instances); i++)
		{
			const struct chupa_primitive3 *p = &primitives[instances[i].primitive];
			float clip[16];
			const struct chupa_pose *pose = poses ? poses[i].pose : NULL;
			chupa_matrix_product(matrix, poses ? poses[i].world.m : instances[i].world, clip);
			/* Rest bounds are not conservative for deformed geometry. */
			if (!pose && !chupa_bounds_visible(p->bounds,clip))
				continue;
			[encoder setRenderPipelineState:pose ? r->skinPipeline : r->pipeline];
			if (pose)
				[encoder setVertexBytes:pose->skin length:pose->count*sizeof(*pose->skin) atIndex:4];
			[encoder setVertexBytes:clip length:sizeof(clip) atIndex:1];
			[encoder setVertexBytes:p->material.base_color length:sizeof(p->material.base_color) atIndex:2];
			[encoder setFragmentTexture:r->textures[p->material.texture] atIndex:0];
			[encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:p->first vertexCount:p->count];
			r->stats.draws++;
			r->stats.triangles += p->count/3;
		}
		[encoder endEncoding];
		if (probe)
		{
			id<MTLBlitCommandEncoder> blit = [commands blitCommandEncoder];
			if (!blit)
				return SDL_SetError("Metal readback encoder unavailable");
			[blit copyFromTexture:drawable.texture sourceSlice:0 sourceLevel:0
				sourceOrigin:MTLOriginMake((width-CHUPA_PROBE_WIDTH)/2,height/2,0)
				sourceSize:MTLSizeMake(CHUPA_PROBE_WIDTH,1,1) toBuffer:r->probeBuffer
				destinationOffset:0 destinationBytesPerRow:CHUPA_PROBE_WIDTH*4 destinationBytesPerImage:0];
			[blit endEncoding];
		}
		[commands presentDrawable:drawable];
		[commands commit];
		if (probe)
		{
			[commands waitUntilCompleted];
			if (commands.status != MTLCommandBufferStatusCompleted)
				return SDL_SetError("Metal draw: %s", commands.error.localizedDescription.UTF8String);
			memcpy(probe, r->probeBuffer.contents, CHUPA_PROBE_WIDTH*4);
		}
		return true;
	}
}
