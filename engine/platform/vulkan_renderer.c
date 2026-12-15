/* SDL GPU handles Vulkan device selection, swapchain and resource retirement.
 * Require Vulkan explicitly: a successful smoke test must not be a fallback. */
#include <SDL3/SDL.h>
#include "../render/submission3.h"
#include <assert.h>
#include <string.h>
#include "scene_vert.h"
#include "skin_vert.h"
#include "scene_frag.h"
#include "shadow_frag.h"
#include "particle_vert.h"
#include "particle_frag.h"

extern SDL_Window *chupa_host_window(struct chupa_host *host);

struct chupa_renderer3
{
	SDL_GPUDevice *gpu;
	SDL_Window *window;
	struct chupa_submission3 *scene;
	SDL_GPUBuffer *vertices, *indices, *weights;
	SDL_GPUTexture **textures, *depth, *color, *shadow;
	size_t texture_count;
	SDL_GPUSampler *repeat, *clamp, *compare;
	SDL_GPUGraphicsPipeline *pipeline[CHUPA_BLEND_COUNT][2], *sky[2], *caster[2], *particles;
	SDL_GPUTextureFormat format;
	Uint32 width, height, shadow_size;
	Uint64 start;
	bool readback;
	struct chupa_render_stats stats;
};

struct vertex_uniform
{
	float clip[16], relative[16], color_sky[4];
	struct chupa_matrix4 palette[CHUPA_JOINT_LIMIT];
};
struct material_uniform
{
	struct chupa_lighting3 light;
	float params[20];
	struct chupa_surface3 surface;
	float padding[2], volume[12], program[CHUPA_PROGRAM_FLOATS];
};
static_assert(sizeof(struct vertex_uniform) == 3984, "scene.vert std140");
static_assert(sizeof(struct material_uniform) == (156+20+52+12+452)*4, "scene.frag std140");
static_assert(sizeof(struct chupa_vertex3) == 48 && sizeof(struct chupa_influence) == 20,
	"vertex layout");

void chupa_renderer3_close(struct chupa_renderer3 *r)
{
	if (!r) return;
	SDL_GPUDevice *gpu = r->gpu;
	if (gpu)
	{
		SDL_WaitForGPUIdle(gpu);
		for (size_t i = 0; i < r->texture_count; i++) SDL_ReleaseGPUTexture(gpu,r->textures[i]);
		for (int mode = 0; mode < CHUPA_BLEND_COUNT; mode++)
			for (int skin = 0; skin < 2; skin++)
				if (r->pipeline[mode][skin]) SDL_ReleaseGPUGraphicsPipeline(gpu,r->pipeline[mode][skin]);
		if (r->particles) SDL_ReleaseGPUGraphicsPipeline(gpu,r->particles);
		for (int skin = 0; skin < 2; skin++)
			if (r->caster[skin]) SDL_ReleaseGPUGraphicsPipeline(gpu,r->caster[skin]);
		for (int skin = 0; skin < 2; skin++)
			if (r->sky[skin]) SDL_ReleaseGPUGraphicsPipeline(gpu,r->sky[skin]);
		if (r->repeat) SDL_ReleaseGPUSampler(gpu,r->repeat);
		if (r->clamp) SDL_ReleaseGPUSampler(gpu,r->clamp);
		if (r->compare) SDL_ReleaseGPUSampler(gpu,r->compare);
		if (r->depth) SDL_ReleaseGPUTexture(gpu,r->depth);
		if (r->color) SDL_ReleaseGPUTexture(gpu,r->color);
		if (r->shadow) SDL_ReleaseGPUTexture(gpu,r->shadow);
		if (r->vertices) SDL_ReleaseGPUBuffer(gpu,r->vertices);
		if (r->indices) SDL_ReleaseGPUBuffer(gpu,r->indices);
		if (r->weights) SDL_ReleaseGPUBuffer(gpu,r->weights);
		if (r->window) SDL_ReleaseWindowFromGPUDevice(gpu,r->window);
		SDL_DestroyGPUDevice(gpu);
	}
	SDL_free(r->textures);
	chupa_submission3_destroy(r->scene);
	SDL_free(r);
}

static SDL_GPUTexture *texture(SDL_GPUDevice *gpu, SDL_GPUTextureFormat format,
	SDL_GPUTextureUsageFlags usage, Uint32 w, Uint32 h, Uint32 levels)
{
	return SDL_CreateGPUTexture(gpu,&(SDL_GPUTextureCreateInfo){
		.type=SDL_GPU_TEXTURETYPE_2D, .format=format, .usage=usage, .width=w, .height=h,
		.layer_count_or_depth=1, .num_levels=levels, .sample_count=SDL_GPU_SAMPLECOUNT_1});
}

static SDL_GPUTransferBuffer *stage(SDL_GPUDevice *gpu, const void *src, Uint32 bytes)
{
	SDL_GPUTransferBuffer *buffer = SDL_CreateGPUTransferBuffer(gpu,
		&(SDL_GPUTransferBufferCreateInfo){.usage=SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,.size=bytes});
	if (!buffer) return NULL;
	void *data = SDL_MapGPUTransferBuffer(gpu,buffer,false);
	if (!data)
	{
		SDL_ReleaseGPUTransferBuffer(gpu,buffer);
		return NULL;
	}
	memcpy(data,src,bytes);
	SDL_UnmapGPUTransferBuffer(gpu,buffer);
	return buffer;
}

static SDL_GPUBuffer *upload(SDL_GPUDevice *gpu, SDL_GPUCopyPass *copy,
	SDL_GPUBufferUsageFlags usage, const void *src, size_t bytes)
{
	if (bytes > UINT32_MAX) return NULL;
	SDL_GPUTransferBuffer *staging = stage(gpu,src,(Uint32)bytes);
	if (!staging) return NULL;
	SDL_GPUBuffer *buffer = SDL_CreateGPUBuffer(gpu,
		&(SDL_GPUBufferCreateInfo){.usage=usage,.size=(Uint32)bytes});
	if (buffer)
		SDL_UploadToGPUBuffer(copy,&(SDL_GPUTransferBufferLocation){staging,0},
			&(SDL_GPUBufferRegion){buffer,0,(Uint32)bytes},false);
	SDL_ReleaseGPUTransferBuffer(gpu,staging);
	return buffer;
}

static bool upload_images(struct chupa_renderer3 *r, const struct chupa_scene3 *scene,
	SDL_GPUCopyPass *copy, bool srgb)
{
	for (size_t i = 0; i < scene->texture_count; i++)
	{
		struct chupa_texture3 t = scene->textures[i];
		bool linear = !srgb;
		for (size_t j = 0; i && !linear && j < scene->primitive_count; j++)
			linear = scene->primitives[j].material.normal == i;
		SDL_GPUTextureFormat format = linear ? SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM :
			SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
		Uint32 levels = 1;
		for (Uint32 side = SDL_max(t.width,t.height); side > 1; side >>= 1) levels++;
		SDL_GPUTexture *image = texture(r->gpu,format,
			SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,t.width,t.height,levels);
		if (!image) return false;
		r->textures[r->texture_count++] = image;
		SDL_GPUTransferBuffer *staging = stage(r->gpu,t.rgba,t.width*t.height*4);
		if (!staging) return false;
		SDL_UploadToGPUTexture(copy,&(SDL_GPUTextureTransferInfo){.transfer_buffer=staging},
			&(SDL_GPUTextureRegion){.texture=image,.w=t.width,.h=t.height,.d=1},false);
		SDL_ReleaseGPUTransferBuffer(r->gpu,staging);
	}
	return true;
}

static bool upload_scene(struct chupa_renderer3 *r, const struct chupa_scene3 *s,
	const struct chupa_skin_stream *skin, bool srgb)
{
	r->textures = SDL_calloc(s->texture_count,sizeof(*r->textures));
	if (!r->textures) return false;
	SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(r->gpu);
	if (!cmd) return false;
	SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
	r->vertices = upload(r->gpu,copy,SDL_GPU_BUFFERUSAGE_VERTEX,
		s->mesh.vertices,s->mesh.count*sizeof(*s->mesh.vertices));
	if (s->indices)
		r->indices = upload(r->gpu,copy,SDL_GPU_BUFFERUSAGE_INDEX,
			s->indices,s->index_count*sizeof(*s->indices));
	if (skin)
		r->weights = upload(r->gpu,copy,SDL_GPU_BUFFERUSAGE_VERTEX,
			skin->vertices,skin->count*sizeof(*skin->vertices));
	bool ok = r->vertices && (!skin || r->weights) && (!s->indices || r->indices) &&
		upload_images(r,s,copy,srgb);
	SDL_EndGPUCopyPass(copy);
	if (!ok)
	{
		SDL_CancelGPUCommandBuffer(cmd);
		return false;
	}
	for (size_t i = 0; i < r->texture_count; i++)
		if (s->textures[i].width > 1 || s->textures[i].height > 1)
			SDL_GenerateMipmapsForGPUTexture(cmd,r->textures[i]);
	return SDL_SubmitGPUCommandBuffer(cmd);
}

static SDL_GPUColorTargetBlendState blend(enum chupa_blend3 mode)
{
	SDL_GPUColorTargetBlendState b = {
		.enable_blend=mode != CHUPA_SOLID,
		.src_color_blendfactor=mode == CHUPA_ADDITIVE ? SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_SRC_ALPHA,
		.dst_color_blendfactor=mode == CHUPA_ADDITIVE || mode == CHUPA_ALPHA_ADD ?
			SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
		.color_blend_op=mode == CHUPA_MAXIMUM ? SDL_GPU_BLENDOP_MAX : SDL_GPU_BLENDOP_ADD,
		.src_alpha_blendfactor=SDL_GPU_BLENDFACTOR_ONE,
		.dst_alpha_blendfactor=SDL_GPU_BLENDFACTOR_ZERO, .alpha_blend_op=SDL_GPU_BLENDOP_ADD};
	if (mode == CHUPA_MULTIPLY)
	{
		b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_DST_COLOR;
		b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
	}
	return b;
}

static SDL_GPUGraphicsPipeline *pipeline(struct chupa_renderer3 *r, SDL_GPUShader *vs,
	SDL_GPUShader *fs, bool skinned, enum chupa_blend3 mode, enum chupa_pass3 pass)
{
	SDL_GPUVertexBufferDescription buffers[] = {
		{.slot=0,.pitch=sizeof(struct chupa_vertex3)}, {.slot=1,.pitch=sizeof(struct chupa_influence)}};
	SDL_GPUVertexAttribute attrs[] = {
		{0,0,SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,0}, {1,0,SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,12},
		{2,0,SDL_GPU_VERTEXELEMENTFORMAT_UINT,20}, {3,0,SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,24},
		{4,0,SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,32}, {5,0,SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM,44},
		{6,1,SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4,0}, {7,1,SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,4}};
	bool shadow = pass == CHUPA_PASS_SHADOW;
	SDL_GPUColorTargetDescription color = {.format=r->format,.blend_state=blend(mode)};
	SDL_GPUGraphicsPipelineCreateInfo info = {
		.vertex_shader=vs,.fragment_shader=fs,
		.primitive_type=SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
		.vertex_input_state={.vertex_buffer_descriptions=buffers,.num_vertex_buffers=skinned ? 2 : 1,
			.vertex_attributes=attrs,.num_vertex_attributes=skinned ? 8 : 6},
		.rasterizer_state={.enable_depth_clip=true,.enable_depth_bias=shadow,
			.depth_bias_constant_factor=1,.depth_bias_slope_factor=1},
		.depth_stencil_state={.enable_depth_test=true,.compare_op=SDL_GPU_COMPAREOP_LESS,
			.enable_depth_write=shadow || pass == CHUPA_PASS_OPAQUE},
		.target_info={.color_target_descriptions=shadow ? NULL : &color,.num_color_targets=shadow ? 0 : 1,
			.has_depth_stencil_target=true,.depth_stencil_format=SDL_GPU_TEXTUREFORMAT_D32_FLOAT}};
	return SDL_CreateGPUGraphicsPipeline(r->gpu,&info);
}

static SDL_GPUShader *shader(SDL_GPUDevice *gpu, const Uint32 *code, size_t bytes, Uint32 samplers)
{
	return SDL_CreateGPUShader(gpu,&(SDL_GPUShaderCreateInfo){
		.code=(const Uint8 *)code,.code_size=bytes,.entrypoint="main",.format=SDL_GPU_SHADERFORMAT_SPIRV,
		.stage=samplers ? SDL_GPU_SHADERSTAGE_FRAGMENT : SDL_GPU_SHADERSTAGE_VERTEX,
		.num_uniform_buffers=1,.num_samplers=samplers});
}

static bool create_particles(struct chupa_renderer3 *r)
{
	SDL_GPUShader *vs = shader(r->gpu,particle_vert,sizeof(particle_vert),0);
	SDL_GPUShader *fs = SDL_CreateGPUShader(r->gpu,&(SDL_GPUShaderCreateInfo){
		.code=(const Uint8 *)particle_frag,.code_size=sizeof(particle_frag),.entrypoint="main",
		.format=SDL_GPU_SHADERFORMAT_SPIRV,.stage=SDL_GPU_SHADERSTAGE_FRAGMENT,.num_samplers=1});
	SDL_GPUColorTargetDescription color = {.format=r->format,.blend_state=blend(CHUPA_ALPHA)};
	if (vs && fs)
		r->particles = SDL_CreateGPUGraphicsPipeline(r->gpu,&(SDL_GPUGraphicsPipelineCreateInfo){
			.vertex_shader=vs,.fragment_shader=fs,.primitive_type=SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
			.rasterizer_state={.enable_depth_clip=true},
			.depth_stencil_state={.enable_depth_test=true,.compare_op=SDL_GPU_COMPAREOP_LESS},
			.target_info={.color_target_descriptions=&color,.num_color_targets=1,
				.has_depth_stencil_target=true,.depth_stencil_format=SDL_GPU_TEXTUREFORMAT_D32_FLOAT}});
	if (vs) SDL_ReleaseGPUShader(r->gpu,vs);
	if (fs) SDL_ReleaseGPUShader(r->gpu,fs);
	return r->particles != NULL;
}

static bool create_pipelines(struct chupa_renderer3 *r)
{
	SDL_GPUDevice *gpu = r->gpu;
	SDL_GPUShader *vs = shader(gpu,scene_vert,sizeof(scene_vert),0);
	SDL_GPUShader *skin = r->weights ? shader(gpu,skin_vert,sizeof(skin_vert),0) : NULL;
	SDL_GPUShader *fs = shader(gpu,scene_frag,sizeof(scene_frag),13);
	SDL_GPUShader *depth = shader(gpu,shadow_frag,sizeof(shadow_frag),1);
	bool ok = vs && (!r->weights || skin) && fs && depth;
	if (ok)
	{
		r->caster[0] = pipeline(r,vs,depth,false,CHUPA_SOLID,CHUPA_PASS_SHADOW);
		if (skin) r->caster[1] = pipeline(r,skin,depth,true,CHUPA_SOLID,CHUPA_PASS_SHADOW);
		r->sky[0] = pipeline(r,vs,fs,false,CHUPA_SOLID,CHUPA_PASS_SKY);
		if (skin) r->sky[1] = pipeline(r,skin,fs,true,CHUPA_SOLID,CHUPA_PASS_SKY);
		ok = r->caster[0] && r->sky[0] && (!skin || (r->caster[1] && r->sky[1]));
	}
	for (int mode = 0; ok && mode < CHUPA_BLEND_COUNT; mode++)
	{
		enum chupa_pass3 pass = mode == CHUPA_SOLID ? CHUPA_PASS_OPAQUE : CHUPA_PASS_BLEND;
		r->pipeline[mode][0] = pipeline(r,vs,fs,false,mode,pass);
		if (skin) r->pipeline[mode][1] = pipeline(r,skin,fs,true,mode,pass);
		ok = r->pipeline[mode][0] && (!skin || r->pipeline[mode][1]);
	}
	if (vs) SDL_ReleaseGPUShader(gpu,vs);
	if (skin) SDL_ReleaseGPUShader(gpu,skin);
	if (fs) SDL_ReleaseGPUShader(gpu,fs);
	if (depth) SDL_ReleaseGPUShader(gpu,depth);
	return ok;
}

static bool setup(struct chupa_renderer3 *r, SDL_Window *window, bool srgb)
{
	r->gpu = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV,SDL_getenv("CHUPA_GPU_DEBUG") != NULL,"vulkan");
	if (!r->gpu || !SDL_ClaimWindowForGPUDevice(r->gpu,window)) return false;
	r->window = window;
	if (srgb && !SDL_SetGPUSwapchainParameters(r->gpu,window,
		SDL_GPU_SWAPCHAINCOMPOSITION_SDR_LINEAR,SDL_GPU_PRESENTMODE_VSYNC)) return false;
	r->format = SDL_GetGPUSwapchainTextureFormat(r->gpu,window);
	SDL_GPUSamplerCreateInfo info = {
		.min_filter=SDL_GPU_FILTER_LINEAR,.mag_filter=SDL_GPU_FILTER_LINEAR,
		.mipmap_mode=SDL_GPU_SAMPLERMIPMAPMODE_LINEAR,.max_lod=16,
		.address_mode_u=SDL_GPU_SAMPLERADDRESSMODE_REPEAT,.address_mode_v=SDL_GPU_SAMPLERADDRESSMODE_REPEAT};
	r->repeat = SDL_CreateGPUSampler(r->gpu,&info);
	info.address_mode_u = info.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
	r->clamp = SDL_CreateGPUSampler(r->gpu,&info);
	info.enable_compare = true;
	info.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
	r->compare = SDL_CreateGPUSampler(r->gpu,&info);
	r->shadow = texture(r->gpu,SDL_GPU_TEXTUREFORMAT_D32_FLOAT,
		SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
		r->shadow_size,r->shadow_size,1);
	return r->repeat && r->clamp && r->compare && r->shadow;
}

static struct chupa_renderer3 *open_scene(struct chupa_host *host, const struct chupa_scene3 *scene,
	bool srgb, bool readback, const struct chupa_skin_stream *skin)
{
	struct chupa_renderer3 *r = SDL_calloc(1,sizeof(*r));
	if (!r) return NULL;
	r->scene = chupa_submission3_create(scene,skin);
	if (!r->scene) SDL_SetError("Invalid scene or submission allocation failure");
	r->readback = readback;
	r->shadow_size = scene->streams[CHUPA_PLANES].count ? 2048 : 1;
	srgb = srgb && !scene->display_space;
	if (!r->scene || !setup(r,chupa_host_window(host),srgb) ||
		!upload_scene(r,scene,skin,srgb) || !create_pipelines(r) ||
		(scene->streams[CHUPA_PARTICLES].count && !create_particles(r)))
	{
		chupa_renderer3_close(r);
		return NULL;
	}
	r->start = SDL_GetTicks();
	return r;
}

#include "renderer_open.inc"

struct chupa_render_stats chupa_renderer3_stats(struct chupa_renderer3 *r)
{
	return r->stats;
}

static void bind_material(struct chupa_renderer3 *r, SDL_GPUCommandBuffer *cmd,
	SDL_GPURenderPass *pass, const struct chupa_frame3 *frame, const struct chupa_packet3 *packet)
{
	const struct chupa_material3 *m = &packet->primitive->material;
	assert(m->texture < r->texture_count);
	if (packet->pass == CHUPA_PASS_SHADOW)
	{
		float cutoff[4] = {m->cutoff};
		SDL_PushGPUFragmentUniformData(cmd,0,cutoff,sizeof(cutoff));
		SDL_BindGPUFragmentSamplers(pass,0,&(SDL_GPUTextureSamplerBinding){r->textures[m->texture],r->repeat},1);
		return;
	}
	struct material_uniform u = {
		.light=frame->light, .surface=packet->surface,
		.params={m->emissive[0],m->emissive[1],m->emissive[2],m->opacity,
			m->cutoff,m->blend!=CHUPA_SOLID,m->lightmap!=0,frame->elapsed,m->reflection!=0,
			m->layers[0]!=0,m->layers[1]!=0,m->blend==CHUPA_ADDITIVE,
			m->program,m->normal!=0,m->bump_scale[0],m->bump_scale[1],
			frame->matrix[3],frame->matrix[7],frame->matrix[11]}};
	memcpy(u.volume,frame->volume,sizeof(frame->volume));
	memcpy(u.program,packet->program,sizeof(u.program));
	SDL_PushGPUFragmentUniformData(cmd,0,&u,sizeof(u));
	size_t slots[] = {m->texture,m->lightmap,m->glow_mask ? m->glow_mask : m->emission,
		m->reflection,m->layers[0],m->layers[1],m->specular,m->normal};
	SDL_GPUTextureSamplerBinding bindings[13];
	for (size_t i = 0; i < 8; i++)
		bindings[i] = (SDL_GPUTextureSamplerBinding){r->textures[slots[i]],i==1 || i==3 ? r->clamp : r->repeat};
	bindings[8] = (SDL_GPUTextureSamplerBinding){r->shadow,r->compare};
	for (size_t i = 0; i < 4; i++)
		bindings[i+9] = (SDL_GPUTextureSamplerBinding){r->textures[(size_t)u.program[4+24*i]],r->repeat};
	SDL_BindGPUFragmentSamplers(pass,0,bindings,13);
}

static void particles(struct chupa_renderer3 *r, SDL_GPUCommandBuffer *cmd,
	SDL_GPURenderPass *pass, struct chupa_frame3 *frame)
{
	float params[32] = {0};
	memcpy(params,frame->matrix,sizeof(frame->matrix));
	float *v = params+16;
	size_t i;
	SDL_BindGPUGraphicsPipeline(pass,r->particles);
	while (chupa_frame3_particle(frame,v,&i))
	{
		v[12] = frame->elapsed;
		v[13] = (float)i * 318.17f;
		v[14] = (float)r->height / r->width;
		SDL_PushGPUVertexUniformData(cmd,0,params,sizeof(params));
		SDL_GPUTextureSamplerBinding sprite = {r->textures[(size_t)v[10]+1],r->clamp};
		SDL_BindGPUFragmentSamplers(pass,0,&sprite,1);
		SDL_DrawGPUPrimitives(pass,6*(Uint32)v[9],1,0,0);
	}
}

static void render(struct chupa_renderer3 *r, SDL_GPUCommandBuffer *cmd,
	struct chupa_frame3 *frame, SDL_GPUTexture *target)
{
	bool shadow = target == NULL;
	SDL_GPUDepthStencilTargetInfo depth = {.texture=shadow ? r->shadow : r->depth,.clear_depth=1,
		.load_op=SDL_GPU_LOADOP_CLEAR,.store_op=shadow ? SDL_GPU_STOREOP_STORE : SDL_GPU_STOREOP_DONT_CARE};
	SDL_GPUColorTargetInfo color = {.texture=target,.load_op=SDL_GPU_LOADOP_CLEAR,
		.store_op=SDL_GPU_STOREOP_STORE,.clear_color={frame->clear[0],frame->clear[1],frame->clear[2],1}};
	SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd,shadow ? NULL : &color,shadow ? 0 : 1,&depth);
	struct chupa_packet3 packet;
	SDL_GPUBufferBinding bindings[] = {{r->vertices,0},{r->weights,0}};
	SDL_BindGPUVertexBuffers(pass,0,bindings,r->weights ? 2 : 1);
	if (r->indices)
		SDL_BindGPUIndexBuffer(pass,&(SDL_GPUBufferBinding){r->indices,0},SDL_GPU_INDEXELEMENTSIZE_32BIT);
	while (shadow ? chupa_frame3_shadow(frame,&packet) : chupa_frame3_color(frame,&packet))
	{
		const struct chupa_primitive3 *p = packet.primitive;
		SDL_GPUGraphicsPipeline *pipeline = r->pipeline[p->material.blend][packet.pose != NULL];
		if (shadow) pipeline = r->caster[packet.pose != NULL];
		/* Blended sky layers keep their material blend and already have depth writes off. */
		if (packet.pass == CHUPA_PASS_SKY && p->material.blend == CHUPA_SOLID)
			pipeline = r->sky[packet.pose != NULL];
		SDL_BindGPUGraphicsPipeline(pass,pipeline);
		struct vertex_uniform v;
		memcpy(v.clip,packet.clip,sizeof(v.clip));
		memcpy(v.relative,packet.relative,sizeof(v.relative));
		memcpy(v.color_sky,p->material.base_color,3*sizeof(float));
		v.color_sky[3] = packet.surface.sky;
		Uint32 bytes = offsetof(struct vertex_uniform,palette);
		if (packet.pose)
		{
			Uint32 palette_bytes = packet.pose->count*sizeof(v.palette[0]);
			memcpy(v.palette,packet.pose->skin,palette_bytes);
			bytes += palette_bytes;
		}
		SDL_PushGPUVertexUniformData(cmd,0,&v,bytes);
		bind_material(r,cmd,pass,frame,&packet);
		if (r->indices)
			SDL_DrawGPUIndexedPrimitives(pass,(Uint32)p->count,1,(Uint32)p->first,0,0);
		else
			SDL_DrawGPUPrimitives(pass,(Uint32)p->count,1,(Uint32)p->first,0);
	}
	if (!shadow && r->particles) particles(r,cmd,pass,frame);
	SDL_EndGPURenderPass(pass);
}

static bool resize(struct chupa_renderer3 *r, Uint32 w, Uint32 h)
{
	if (r->width == w && r->height == h && r->depth && (!r->readback || r->color)) return true;
	if (!w || !h || w > UINT32_MAX/4/h) return SDL_SetError("Invalid drawable size");
	if (r->depth) SDL_ReleaseGPUTexture(r->gpu,r->depth);
	if (r->color) SDL_ReleaseGPUTexture(r->gpu,r->color);
	r->width = w;
	r->height = h;
	r->depth = texture(r->gpu,SDL_GPU_TEXTUREFORMAT_D32_FLOAT,SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET,w,h,1);
	if (r->readback)
		r->color = texture(r->gpu,r->format,SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,w,h,1);
	return r->depth && (!r->readback || r->color);
}

static bool read_pixels(struct chupa_renderer3 *r, SDL_GPUCommandBuffer *cmd, Uint8 *probe, const char *path)
{
	Uint32 w = probe ? CHUPA_PROBE_WIDTH : r->width, h = probe ? 1 : r->height;
	SDL_GPUTransferBuffer *buffer = SDL_CreateGPUTransferBuffer(r->gpu,
		&(SDL_GPUTransferBufferCreateInfo){.usage=SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,.size=w*h*4});
	if (!buffer)
	{
		SDL_SubmitGPUCommandBuffer(cmd);
		return false;
	}
	SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
	SDL_DownloadFromGPUTexture(copy,&(SDL_GPUTextureRegion){.texture=r->color,
		.x=(r->width-w)/2,.y=probe ? r->height/2 : 0,.w=w,.h=h,.d=1},
		&(SDL_GPUTextureTransferInfo){.transfer_buffer=buffer});
	SDL_EndGPUCopyPass(copy);
	SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
	bool ok = fence && SDL_WaitForGPUFences(r->gpu,true,&fence,1);
	if (fence) SDL_ReleaseGPUFence(r->gpu,fence);
	Uint8 *data = ok ? SDL_MapGPUTransferBuffer(r->gpu,buffer,false) : NULL;
	if (!data) ok = false;
	else
	{
		bool rgba = r->format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM ||
			r->format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
		if (probe)
		{
			memcpy(probe,data,w*4);
			if (rgba)
				for (Uint32 i = 0; i < w*4; i += 4)
				{
					probe[i] = data[i+2];
					probe[i+2] = data[i];
				}
		}
		else
		{
			SDL_Surface *image = SDL_CreateSurfaceFrom((int)w,(int)h,
				rgba ? SDL_PIXELFORMAT_RGBA32 : SDL_PIXELFORMAT_BGRA32,data,(int)w*4);
			ok = image && SDL_SaveBMP(image,path);
			if (image) SDL_DestroySurface(image);
		}
		SDL_UnmapGPUTransferBuffer(r->gpu,buffer);
	}
	SDL_ReleaseGPUTransferBuffer(r->gpu,buffer);
	return ok;
}

static bool draw(struct chupa_renderer3 *r, struct chupa_camera3 camera, float seconds,
	const struct chupa_draw_pose *poses, size_t count, Uint8 *probe, const char *path)
{
	if ((probe || path) && !r->readback) return SDL_SetError("Readback not enabled");
	SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(r->gpu);
	if (!cmd) return false;
	SDL_GPUTexture *swap;
	Uint32 w,h;
	if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd,r->window,&swap,&w,&h))
	{
		SDL_CancelGPUCommandBuffer(cmd);
		return false;
	}
	if (!swap) return SDL_SubmitGPUCommandBuffer(cmd) && !probe && !path;
	Uint32 swap_w = w, swap_h = h;
	/* Match the 1080p reference renders independently of desktop DPI. */
	if (path)
	{
		w = 1920;
		h = 1080;
	}
	struct chupa_frame3 frame;
	if (!resize(r,w,h) || (probe && w < CHUPA_PROBE_WIDTH) ||
		!chupa_frame3_begin(&frame,r->scene,camera,(float)w/h,seconds,poses,count))
	{
		SDL_SubmitGPUCommandBuffer(cmd);
		return SDL_SetError("Invalid frame or failed Vulkan target allocation");
	}
	render(r,cmd,&frame,NULL);
	render(r,cmd,&frame,r->readback ? r->color : swap);
	r->stats = frame.stats;
	if (r->readback)
		SDL_BlitGPUTexture(cmd,&(SDL_GPUBlitInfo){
			.source={.texture=r->color,.w=w,.h=h},.destination={.texture=swap,.w=swap_w,.h=swap_h},
			.load_op=SDL_GPU_LOADOP_DONT_CARE,.filter=SDL_GPU_FILTER_NEAREST});
	if (probe || path) return read_pixels(r,cmd,probe,path);
	return SDL_SubmitGPUCommandBuffer(cmd);
}

bool chupa_renderer3_draw_poses(struct chupa_renderer3 *r, struct chupa_camera3 camera,
	const struct chupa_draw_pose *poses, size_t count, Uint8 *probe)
{
	return draw(r,camera,(float)(SDL_GetTicks()-r->start)*.001f,poses,count,probe,NULL);
}

bool chupa_renderer3_draw(struct chupa_renderer3 *r, struct chupa_camera3 camera, Uint8 *probe)
{
	return chupa_renderer3_draw_poses(r,camera,NULL,0,probe);
}

bool chupa_renderer3_draw_at(struct chupa_renderer3 *r, struct chupa_camera3 camera,
	float seconds, const struct chupa_draw_pose *poses, size_t count)
{
	return draw(r,camera,seconds,poses,count,NULL,NULL);
}

bool chupa_renderer3_capture_poses(struct chupa_renderer3 *r, struct chupa_camera3 camera,
    const struct chupa_draw_pose *poses, size_t count, const char *path)
{
    return path && draw(r,camera,0,poses,count,NULL,path);
}

bool chupa_renderer3_capture(struct chupa_renderer3 *r, struct chupa_camera3 camera, const char *path)
{
	return chupa_renderer3_capture_poses(r,camera,NULL,0,path);
}
