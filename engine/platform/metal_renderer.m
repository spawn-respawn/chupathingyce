#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <SDL3/SDL.h>
#include "../render/renderer3.h"
#include <string.h>

extern SDL_Window *chupa_host_window(struct chupa_host *host);
_Static_assert(sizeof(struct chupa_vertex3) == 48 && offsetof(struct chupa_vertex3, rgb) == 20,
	"Metal packed vertex layout");

_Static_assert(sizeof(struct chupa_influence) == 20 && offsetof(struct chupa_influence,weight) == 4,
	"Metal influence layout");
_Static_assert(sizeof(struct chupa_matrix4)*CHUPA_JOINT_LIMIT < 4096, "inline Metal palette limit");

_Static_assert(sizeof(struct chupa_surface3) == 50*sizeof(float), "Metal surface layout");

#define CHUPA_MSL(...) #__VA_ARGS__ "\n"
static NSString *const shaders =
	@"#include <metal_stdlib>\n"
	"using namespace metal;\n"
	"struct Vertex { packed_float3 position; float u,v; uint rgb; float lu,lv; packed_float3 normal; uchar4 incident; };\n"
#include "world_shader.inc"
	CHUPA_MSL(
	struct DepthSample { float4 position [[position]]; float2 uv; };
	vertex DepthSample shadow_vertex(uint id [[vertex_id]],const device Vertex *vertices [[buffer(0)]],
	    constant float4x4 &clip [[buffer(1)]]) {
	    Vertex v=vertices[id];
	    return {clip*float4(float3(v.position),1),float2(v.u,v.v)};
	}
	fragment void shadow_cutout(DepthSample in [[stage_in]],texture2d<float> map [[texture(0)]],
	    constant float &cutoff [[buffer(0)]]) {
	    constexpr sampler s(address::repeat,filter::linear);
	    if (map.sample(s,in.uv).a<cutoff) discard_fragment();
	}
	)
	"struct Raster { float4 position [[position]]; float2 uv; float3 tint; float2 lm; float3 ray, normal; float4 incident; };\n"
	"struct Influence { uchar4 joint; float weight[4]; };\n"
	"struct Surface { float fog[6], motion[3], reflection[7], layers[2][6], sky, highlight[3], glow[15], curve[3]; };\n"
	"Raster emit_vertex(Vertex v, float4 position, float3 normal, float3 color,\n"
	"                   float4x4 clip, float4x4 relative, float sky) {\n"
	"    uint c = v.rgb;\n"
	"    float3 tint = float3((c>>16)&255, (c>>8)&255, c&255) / 255.0;\n"
	"    float4 projected = clip * position;\n"
	"    if (sky > 0) projected.z = projected.w * 0.99999;\n"
	"    float3 a = relative[0].xyz, b = relative[1].xyz, d = relative[2].xyz;\n"
	"    float3x3 cofactor(cross(b,d),cross(d,a),cross(a,b));\n"
	"    return {projected, float2(v.u,v.v), tint*color, float2(v.lu,v.lv),\n"
	"            (relative*position).xyz, sign(dot(a,cross(b,d)))*(cofactor*normal),float4(v.incident)/255.0};\n"
	"}\n"
	"vertex Raster project(uint index [[vertex_id]], const device Vertex *vertices [[buffer(0)]],\n"
	"    constant float4x4 &clip [[buffer(1)]], constant packed_float3 &color [[buffer(2)]],\n"
	"    constant float4x4 &relative [[buffer(5)]], constant float &sky [[buffer(6)]]) {\n"
	"    Vertex v = vertices[index];\n"
	"    return emit_vertex(v,float4(float3(v.position),1),float3(v.normal),float3(color),clip,relative,sky);\n"
	"}\n"
	"vertex Raster skin(uint index [[vertex_id]], const device Vertex *vertices [[buffer(0)]],\n"
	"    constant float4x4 &clip [[buffer(1)]], constant packed_float3 &color [[buffer(2)]],\n"
	"    const device Influence *weights [[buffer(3)]], constant float4x4 *palette [[buffer(4)]],\n"
	"    constant float4x4 &relative [[buffer(5)]], constant float &sky [[buffer(6)]]) {\n"
	"    Vertex v = vertices[index]; Influence w = weights[index];\n"
	"    float4 p = float4(float3(v.position),1), n = float4(float3(v.normal),0);\n"
	"    float4 deformed = 0; float3 normal = 0;\n"
	"    for (uint i=0; i<4; ++i) {\n"
	"        deformed += w.weight[i]*(palette[w.joint[i]]*p);\n"
	"        normal += w.weight[i]*(palette[w.joint[i]]*n).xyz;\n"
	"    }\n"
	"    return emit_vertex(v,deformed,normal,float3(color),clip,relative,sky);\n"
	"}\n"
	"float2 atlas_uv(float3 r, float width) {\n"
	"    float3 a = abs(r); float2 uv; uint face;\n"
	"    if (a.x >= max(a.y,a.z)) {\n"
	"        face = r.x>0 ? 0 : 1;\n"
	"        uv = float2(r.x>0 ? -r.z : r.z,-r.y)/a.x;\n"
	"    } else if (a.y >= a.z) {\n"
	"        face = r.y>0 ? 2 : 3;\n"
	"        uv = float2(r.x,r.y>0 ? r.z : -r.z)/a.y;\n"
	"    } else {\n"
	"        face = r.z>0 ? 4 : 5;\n"
	"        uv = float2(r.z>0 ? r.x : -r.x,-r.y)/a.z;\n"
	"    }\n"
	"    float pad = 1.5/width;\n"
	"    return (float2(face%3,face/3)+clamp(uv*.5+.5,pad,1.0-pad))/float2(3,2);\n"
	"}\n"
	"float4 layer(float4 base, float2 uv, float time, texture2d<float> map, constant float *p) {\n"
	"    constexpr sampler s(address::repeat, filter::linear, mip_filter::linear);\n"
	"    float4 sample = map.sample(s,uv*float2(p[0],p[1])+time*float2(p[2],p[3]));\n"
	"    return float4(p[4]>0 ? base.rgb+sample.rgb : base.rgb*sample.rgb, p[5]>0 ? base.a*sample.a : base.a);\n"
	"}\n"
	"fragment float4 shade(Raster in [[stage_in]], texture2d<float> tiles [[texture(0)]],\n"
	"    texture2d<float> light [[texture(1)]], texture2d<float> emission [[texture(2)]],\n"
	"    texture2d<float> atlas [[texture(3)]], texture2d<float> first [[texture(4)]],\n"
	"    texture2d<float> second [[texture(5)]], texture2d<float> specular [[texture(6)]], constant float *p [[buffer(0)]],\n"
	"    texture2d<float> bump [[texture(7)]], depth2d<float> shadow [[texture(8)]],\n"
	"    array<texture2d<float>,4> maps [[texture(9)]], constant float *program [[buffer(2)]],\n"
	"    constant Lighting &lightData [[buffer(3)]], constant float *volume [[buffer(4)]], constant Surface &fx [[buffer(1)]]) {\n"
	"    constexpr sampler s(address::repeat, filter::linear, mip_filter::linear);\n"
	"    constexpr sampler clampUV(address::clamp_to_edge, filter::linear, mip_filter::linear);\n"
	"    float time = p[7], angle = fx.motion[2]*time;\n"
	"    float2 uv = in.uv;\n"
	"    if (angle != 0) uv = float2x2(cos(angle),sin(angle),-sin(angle),cos(angle))*(uv-.5)+.5;\n"
	"    uv += time*float2(fx.motion[0],fx.motion[1]);\n"
	"    float4 base = tiles.sample(s,uv);\n"
	"    if (p[9]>0) base = layer(base,in.uv,time,first,fx.layers[0]);\n"
	"    if (p[10]>0) base = layer(base,in.uv,time,second,fx.layers[1]);\n"
	CHUPA_MSL(
	    if (program[2]==2) {
	        float4 samples[4];
	        for (int i=0;i<4;i++) {
	            constant float *slot=program+4+i*24;
	            samples[i]=maps[i].sample(s,in.uv*float2(slot[1],slot[2]));
	        }
	        base=samples[0];
	        if (program[28]>0 || program[52]>0) {
	            float4 detail = program[28]>0 ? samples[1] : samples[2];
	            if (program[28]>0 && program[52]>0)
	                detail=mix(samples[2],samples[1],program[3]>0 ? samples[2].a : base.a);
	            base.rgb=detail_color(base.rgb,detail.rgb,program[7]);
	        }
	        if (program[76]>0) base.rgb=detail_color(base.rgb,samples[3].rgb,program[79]);
	    } else if (p[12]>0) {
	        float4 samples[4];
	        for (int i=0;i<4;i++) samples[i]=sample_map(maps[i],in.uv,time,program+4+24*i);
	        base=combine_maps(samples,program,time,in.tint);
	    }
	    float3 n = dot(in.normal,in.normal)>1e-10 ? normalize(in.normal) : float3(0,0,1);
	    if (program[2]!=2 && program[3]>0) {
	        float facing=saturate(abs(dot(n,in.ray))/max(length(in.ray),1e-6f));
	        float fade=program[3]==2 ? facing : 1-facing;
	        if (p[11]>0) base.rgb*=fade; else base.a*=fade;
	    }
	    float3 geometric=n;
	    float3 tangentNormal=float3(0,0,1);
	    if (p[13]>0) {
	        float2 st=uv*float2(p[14],p[15]);
	        tangentNormal=bump.sample(s,st).xyz*2-1;
	        n=perturb(n,in.ray,st,tangentNormal);
	    }
	)
	"    float alpha = base.a*p[3];\n"
	"    float3 rgb = base.rgb*in.tint;\n"
	"    float3 baked = p[6]>0 ? light.sample(clampUV,in.lm).rgb : float3(1);\n"
	CHUPA_MSL(
	    float3 irradiance=baked;
	    if (p[6]>0 && in.incident.w>0) {
	        float3 direction=in.incident.xyz*2-1;
	        direction*=rsqrt(max(dot(direction,direction),1e-12f));
	        baked*=mix(1.f,saturate(dot(tangentNormal,direction)),in.incident.w);
	    }
	    if (fx.glow[1]>0) {
	        constant float *g=fx.glow;
	        float4 channels=emission.sample(s,uv*g[0]);
	        float phase=fract(time/g[1]+g[2]);
	        float rising=phase+.5f-channels.b;
	        float ramp=rising>=.5f ? channels.a+.5f-phase : rising;
	        float intensity=saturate(8*ramp*ramp-1);
	        float3 pulse=saturate(float3(g[9],g[10],g[11])*intensity*intensity+float3(g[12],g[13],g[14]));
	        baked=saturate(baked+channels.r*float3(g[3],g[4],g[5])+channels.g*float3(g[6],g[7],g[8])+channels.b*pulse);
	    }
	)
	"    rgb *= baked;\n"
	"    if (fx.sky==0 && p[5]==0) rgb+=base.rgb*lit(in.ray+lightData.eye.xyz,n,lightData,shadow,time,p[6]>0);\n"
	"    if (fx.glow[1]==0) rgb += emission.sample(s,uv).rgb*float3(p[0],p[1],p[2]);\n"
	"    if (alpha < p[4]) discard_fragment();\n"
	"    if (p[8]>0 && dot(in.normal,in.normal)>1e-10 && dot(in.ray,in.ray)>1e-10) {\n"
	"        float3 normal = n, ray = normalize(in.ray);\n"
	"        float3 r = reflect(ray,normal);\n"
	"        float3 env = atlas.sample(clampUV,atlas_uv(r,float(atlas.get_width())),level(0)).rgb;\n"
	"        constant float *c = fx.reflection;\n"
	CHUPA_MSL(
	        float facing=abs(dot(normal,ray));
	        float3 head=float3(c[0],c[1],c[2]), edge=float3(c[3],c[4],c[5]);
	        float mask=c[6]>0 ? base.a : specular.sample(s,uv,level(0)).a;
	        if (fx.curve[0]>0 || fx.curve[1]>0) {
	            float incidence=saturate(-dot(normal,float3(p[16],p[17],p[18])));
	            float t=incidence*incidence;
	            float strength=mix(fx.curve[1],fx.curve[0],t);
	            if (fx.highlight[0]>0 && p[6]>0 && in.incident.w>0) {
	                float3 incident=in.incident.xyz*2-1;
	                float3 incoming=perturb(geometric,in.ray,uv,incident);
	                float lobe=pow(saturate(dot(r,incoming)),fx.highlight[1]>0 ? 32.f : 8.f);
	                float eyeZ=dot(geometric,ray);
	                float edgeWeight=saturate(8.f*eyeZ*eyeZ)*saturate(8.f*incident.z*incident.z);
	                float energy=saturate(dot(irradiance,float3(128.f/255.f)));
	                float3 hue=saturate(mix(edge,head,facing)*energy*(fx.highlight[2]>0 ? 4.f : 2.f));
	                rgb+=hue*(.5f*mask*lobe*edgeWeight*fx.highlight[0]);
	            }
	            float luminance=saturate(dot(irradiance,float3(128,176,80)/255.f));
	            mask*=mix(fx.curve[2],1.f,luminance);
	            rgb+=mix(env*env*env*env,env,mix(edge,head,t))*strength*mask;
	        } else {
	            rgb+=baked*env*mix(edge,head,facing)*mask;
	        }
	)
	"    }\n"
	"    constant float *f = fx.fog;\n"
	"    if (f[5]>0) {\n"
	"        float density = f[5]*saturate((length(in.ray)-f[3])/(f[4]-f[3]));\n"
	"        rgb = mix(rgb,p[11]>0 ? float3(0) : float3(f[0],f[1],f[2]),density);\n"
	"    }\n"
	CHUPA_MSL(
	    if (volume[7]>0 && fx.sky==0) {
	        float3 axis=float3(volume[0],volume[1],volume[2]);
	        float start=volume[3]-dot(axis,lightData.eye.xyz);
	        float end=start-dot(axis,in.ray);
	        float depth=max(start,end);
	        float portion=saturate(depth/max(abs(start-end),.00001f));
	        float distance=length(in.ray)*portion;
	        float density=volume[7]*saturate(distance/max(volume[8],.001f));
	        if (volume[9]>0) density*=saturate(depth/volume[9]);
	        float3 color=float3(volume[4],volume[5],volume[6]);
	        rgb=mix(rgb,p[11]>0 ? float3(0) : color,saturate(density));
	    }
	)
	"    return float4(rgb,p[5]>0 ? alpha : 1.0);\n"
	"}\n";

@interface ChupaMetalRenderer : NSObject
{
@public
	SDL_MetalView view;
	CAMetalLayer *layer;
	id<MTLCommandQueue> queue;
	id<MTLRenderPipelineState> pipeline[CHUPA_BLEND_COUNT][2];
	id<MTLBuffer> influences;
	uint16_t jointCount;
	id<MTLDepthStencilState> depthState, transparentDepth;
	id<MTLTexture> depth, shadow;
	id<MTLRenderPipelineState> particlePipeline, shadowPipeline;
	NSData *records[CHUPA_STREAM_COUNT];
	struct chupa_stream_data3 streams[CHUPA_STREAM_COUNT];
	struct chupa_bounds3 bounds;
	float zone[8], volume[10], lastTime;
	bool zoneSet;
	NSMutableArray<id<MTLTexture>> *textures;
	NSData *primitives, *instances;
	struct chupa_render_stats stats;
	Uint64 startTime;
	MTLClearColor clearColor;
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

#include "metal_world.inc"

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
	desc.vertexFunction = [library newFunctionWithName:@"shadow_vertex"];
	desc.fragmentFunction = [library newFunctionWithName:@"shadow_cutout"];
	desc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
	r->shadowPipeline = [device newRenderPipelineStateWithDescriptor:desc error:&error];
	if (!r->shadowPipeline) return SDL_SetError("Metal shadow pipeline: %s",error.localizedDescription.UTF8String);
	NSUInteger side = r->streams[CHUPA_PLANES].count ? 2048 : 1;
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
				!p->count || p->count%3 || p->material.texture >= scene->texture_count ||
				p->material.normal >= scene->texture_count || p->material.glow_mask >= scene->texture_count ||
				!(p->material.program >= 0 && p->material.program <= scene->streams[CHUPA_PROGRAMS].count) ||
				p->material.reflection >= scene->texture_count || p->material.specular >= scene->texture_count ||
				p->material.layers[0] >= scene->texture_count || p->material.layers[1] >= scene->texture_count ||
				p->material.lightmap >= scene->texture_count || p->material.emission >= scene->texture_count ||
				(unsigned)p->material.blend >= CHUPA_BLEND_COUNT)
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
		if (!copy_world(r,scene)) return NULL;
		r->startTime = SDL_GetTicks();
		r->clearColor = MTLClearColorMake(.08,.12,.19,1);
		for (size_t i = 0; i < scene->primitive_count; i++)
		{
			const float *fog = scene->primitives[i].material.surface.fog;
			if (fog[5] > 0)
			{
				r->clearColor = MTLClearColorMake(fog[0],fog[1],fog[2],1);
				break;
			}
		}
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
				width:t.width height:t.height mipmapped:YES];
			for (size_t j=0;j<scene->primitive_count;j++)
				if (index && scene->primitives[j].material.normal==index)
				{
					desc.pixelFormat = MTLPixelFormatRGBA8Unorm;
					break;
				}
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
		id<MTLCommandBuffer> upload = [r->queue commandBuffer];
		id<MTLBlitCommandEncoder> mipmaps = [upload blitCommandEncoder];
		if (!mipmaps)
		{
			SDL_SetError("Metal mipmap encoder unavailable");
			return NULL;
		}
		for (id<MTLTexture> texture in r->textures)
			if (texture.mipmapLevelCount > 1)
				[mipmaps generateMipmapsForTexture:texture];
		[mipmaps endEncoding];
		[upload commit];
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
	struct chupa_primitive3 p = {.count = mesh->count, .material = {.base_color={1,1,1}, .opacity=1}};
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
	struct chupa_scene3 scene = {*mesh, &texture, &p, &instance, 1, 1, 1, {{0}}, false};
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

static bool draw_frame(struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
	const struct chupa_draw_pose *poses, size_t count, uint8_t *probe, const char *path)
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
			return (!probe && !path) || SDL_SetError("Metal drawable unavailable");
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
		pass.colorAttachments[0].clearColor = r->clearColor;
		pass.colorAttachments[0].storeAction = MTLStoreActionStore;
		pass.depthAttachment.texture = r->depth;
		pass.depthAttachment.loadAction = MTLLoadActionClear;
		pass.depthAttachment.clearDepth = 1;
		pass.depthAttachment.storeAction = MTLStoreActionDontCare;
		id<MTLCommandBuffer> commands = [r->queue commandBuffer];
		float elapsed = path ? 0.f : (float)(SDL_GetTicks()-r->startTime)*.001f;
		update_zone(r,camera.eye,elapsed);
		if (r->zoneSet && r->zone[5]>0)
			pass.colorAttachments[0].clearColor=MTLClearColorMake(r->zone[0],r->zone[1],r->zone[2],1);
		struct world_lighting light = lighting(r,camera.eye,elapsed);
		if (light.sun[3]>0 && !render_shadow(r,commands,&light,poses)) return false;
		id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
		if (!encoder)
			return SDL_SetError("Metal render encoder unavailable");
		if (r->influences)
			[encoder setVertexBuffer:r->influences offset:0 atIndex:3];
		[encoder setVertexBuffer:r->vertices offset:0 atIndex:0];
		const struct chupa_instance3 *instances = r->instances.bytes;
		const struct chupa_primitive3 *primitives = r->primitives.bytes;
		r->stats = (struct chupa_render_stats){0};
		[encoder setFragmentTexture:r->shadow atIndex:8];
		[encoder setFragmentBytes:&light length:sizeof(light) atIndex:3];
		[encoder setFragmentBytes:r->volume length:sizeof(r->volume) atIndex:4];
		/* Camera-locked sky first, then opaque surfaces and translucent layers. */
		for (int phase = -1; phase <= 1; phase++)
		{
			[encoder setDepthStencilState:phase ? r->transparentDepth : r->depthState];
			for (size_t i = 0; i < r->instances.length / sizeof(*instances); i++)
			{
				const struct chupa_primitive3 *p = &primitives[instances[i].primitive];
				const struct chupa_material3 *mat = &p->material;
				struct chupa_surface3 fx = mat->surface;
				bool sky = fx.sky != 0;
				if (sky && r->zoneSet && r->zone[6]!=fx.sky) continue;
				if (!sky && r->zoneSet) memcpy(fx.fog,r->zone,sizeof(fx.fog));
				bool transparent = mat->blend != CHUPA_SOLID;
				if ((sky ? -1 : (int)transparent) != phase)
					continue;
				float clip[16];
				const struct chupa_pose *pose = poses ? poses[i].pose : NULL;
				float world[16];
				memcpy(world,poses ? poses[i].world.m : instances[i].world,sizeof(world));
				if (sky)
				{
					rotate_sky(r,fx.sky,elapsed,world);
					world[12] = camera.eye.x;
					world[13] = camera.eye.y;
					world[14] = camera.eye.z;
				}
				chupa_matrix_product(matrix,world,clip);
				world[12] -= camera.eye.x;
				world[13] -= camera.eye.y;
				world[14] -= camera.eye.z;
				/* Rest bounds are not conservative for deformed geometry. */
				if (!sky && !pose && !chupa_bounds_visible(p->bounds,clip))
					continue;
				[encoder setRenderPipelineState:r->pipeline[mat->blend][pose != NULL]];
				if (pose)
					[encoder setVertexBytes:pose->skin length:pose->count*sizeof(*pose->skin) atIndex:4];
				[encoder setVertexBytes:clip length:sizeof(clip) atIndex:1];
				[encoder setVertexBytes:p->material.base_color length:sizeof(p->material.base_color) atIndex:2];
				[encoder setVertexBytes:world length:sizeof(world) atIndex:5];
				[encoder setVertexBytes:&mat->surface.sky length:sizeof(float) atIndex:6];
				float params[] = {mat->emissive[0],mat->emissive[1],mat->emissive[2],mat->opacity,
					mat->cutoff,transparent,mat->lightmap != 0,elapsed,mat->reflection != 0,
					mat->layers[0] != 0,mat->layers[1] != 0,mat->blend == CHUPA_ADDITIVE,
						mat->program,mat->normal!=0,mat->bump_scale[0],mat->bump_scale[1],
					matrix[3],matrix[7],matrix[11]}; /* clip W row is camera forward */
				[encoder setFragmentBytes:&fx length:sizeof(fx) atIndex:1];
				static const float empty[CHUPA_PROGRAM_FLOATS]={0};
				const float *program=mat->program>=1 ? r->streams[CHUPA_PROGRAMS].data+
					((size_t)mat->program-1)*CHUPA_PROGRAM_FLOATS : empty;
				[encoder setFragmentBytes:program length:sizeof(empty) atIndex:2];
				for (size_t slot=0;slot<4;slot++)
					[encoder setFragmentTexture:r->textures[(size_t)program[4+24*slot]] atIndex:9+slot];
				[encoder setFragmentTexture:r->textures[mat->normal] atIndex:7];
				[encoder setFragmentBytes:params length:sizeof(params) atIndex:0];
				[encoder setFragmentTexture:r->textures[mat->texture] atIndex:0];
				[encoder setFragmentTexture:r->textures[mat->lightmap] atIndex:1];
				[encoder setFragmentTexture:r->textures[mat->glow_mask ? mat->glow_mask : mat->emission] atIndex:2];
				[encoder setFragmentTexture:r->textures[mat->reflection] atIndex:3];
				[encoder setFragmentTexture:r->textures[mat->layers[0]] atIndex:4];
				[encoder setFragmentTexture:r->textures[mat->layers[1]] atIndex:5];
				[encoder setFragmentTexture:r->textures[mat->specular] atIndex:6];
				[encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:p->first vertexCount:p->count];
				if (sky) continue; /* stats track visible world geometry */
				r->stats.draws++;
				r->stats.triangles += p->count/3;
			}
		}
		draw_particles(r,encoder,matrix,camera.eye,elapsed,(float)width/height);
		[encoder endEncoding];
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
				SDL_Surface *image = SDL_CreateSurfaceFrom((int)width,(int)height,SDL_PIXELFORMAT_BGRA32,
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
	return draw_frame(renderer,camera,poses,count,probe,NULL);
}

bool chupa_renderer3_capture(struct chupa_renderer3 *renderer, struct chupa_camera3 camera, const char *path)
{
	return path && draw_frame(renderer,camera,NULL,0,NULL,path);
}
