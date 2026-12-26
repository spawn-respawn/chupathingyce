#ifdef CHUPA_BLOOD_GLB_LOADER
#include "glb_internal.h"
#include "../assets/asset_source.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 8192
#include "../../port/third_party/stb/stb_image.h"
#define STB_IMAGE_IMPLEMENTATION
#include "../../port/third_party/stb/stb_image.h"

enum { FILE_LIMIT = 64 * 1024 * 1024 };

struct chupa_blood_glb_scene { unsigned char bytes[256]; };
struct chupa_blood_glb_motion { unsigned char bytes[6528]; };

bool chupa_host_glb_stb_measure(const unsigned char *bytes, size_t bytes_len,
                                uint64_t limit_pixels, uint64_t *meta, size_t meta_len)
{
    int width = 0, height = 0, channels = 0;
    if (!bytes || meta_len < 2 ||
        !stbi_info_from_memory(bytes, (int)bytes_len, &width, &height, &channels) ||
        width <= 0 || height <= 0 ||
        (uint64_t)width > limit_pixels / (uint64_t)height) return false;
    meta[0] = (uint64_t)width;
    meta[1] = (uint64_t)height;
    return true;
}

bool chupa_host_glb_stb_decode_into(const unsigned char *bytes, size_t bytes_len,
                                    uint64_t width, uint64_t height, uint64_t dest)
{
    int actual_width = 0, actual_height = 0, channels = 0;
    if (!bytes || !dest || width > 8192 || height > 8192) return false;
    unsigned char *pixels = stbi_load_from_memory(bytes, (int)bytes_len,
        &actual_width, &actual_height, &channels, 4);
    if (!pixels) return false;
    bool ok = (uint64_t)actual_width == width && (uint64_t)actual_height == height;
    if (ok) memcpy((void *)(uintptr_t)dest, pixels, (size_t)width * (size_t)height * 4);
    stbi_image_free(pixels);
    return ok;
}

bool chupa_host_glb_ktx2_decode(uint64_t token, uint32_t image, const unsigned char *bytes,
                                size_t bytes_len, uint64_t *meta, size_t meta_len)
{
    if (!token || !meta || meta_len < 5) return false;
    chupa_glb_ktx2 *decode = (chupa_glb_ktx2 *)(uintptr_t)token;
    size_t remaining = (size_t)meta[0];
    struct chupa_texture3 texture = {0};
    if (!decode(image, bytes, bytes_len, &remaining, &texture)) return false;
    meta[0] = remaining;
    meta[1] = (uint64_t)(uintptr_t)texture.rgba;
    meta[2] = texture.width;
    meta[3] = texture.height;
    meta[4] = texture.levels;
    return true;
}

void chupa_host_glb_ktx2_release(uint64_t pixels)
{
    free((void *)(uintptr_t)pixels);
}

extern uint32_t chupa_blood_glb_memory_images(const unsigned char *source, size_t source_len,
    struct chupa_blood_glb_scene *out, size_t out_len,
    struct chupa_blood_glb_motion *motion, size_t motion_len, uint64_t decode_addr);

static const char *glb_error_message(uint32_t code)
{
    if (code == 1) return "unreadable or oversized GLB (64 MiB maximum)";
    if (code == 2) return "expected a valid GLB with a scene and one embedded binary buffer";
    if (code == 3) return "animated GLB requires motion output and one skin";
    if (code == 4) return "cannot allocate GLB data";
    if (code == 5) return "invalid or oversized embedded image";
    if (code == 6) return "unsupported mesh or material (triangles, UV0 and optional lightmap UV1)";
    if (code == 7) return "empty or unsupported scene hierarchy";
    if (code == 8) return "invalid skin, animation or hierarchy";
    return "invalid GLB";
}

void chupa_glb_free(struct chupa_scene3 *scene)
{
    if (!scene) return;
    chupa_blood_glb_free_scene(scene, 1);
    *scene = (struct chupa_scene3){0};
}

const char *chupa_glb_load(const char *path, struct chupa_scene3 *out)
{
    return chupa_glb_load_motion(path, out, NULL);
}

const char *chupa_glb_load_motion(const char *path, struct chupa_scene3 *out,
                                  struct chupa_glb_motion *motion)
{
    return chupa_glb_load_images(path, out, motion, NULL);
}

static const char *source_images(const struct chupa_asset_source *, uint64_t, size_t,
    struct chupa_scene3 *, struct chupa_glb_motion *, chupa_glb_ktx2 *);

const char *chupa_glb_load_images(const char *path, struct chupa_scene3 *out,
    struct chupa_glb_motion *motion, chupa_glb_ktx2 *decode)
{
    if (motion) *motion = (struct chupa_glb_motion){0};
    *out = (struct chupa_scene3){0};
    FILE *file = path ? fopen(path, "rb") : NULL;
    if (!file) return "cannot open GLB";
    struct chupa_asset_source source;
    const char *error = chupa_asset_file_source(file, &source) ?
        source_images(&source, 0, (size_t)source.bytes, out, motion, decode) : "cannot size GLB";
    if (fclose(file) && !error) {
        chupa_glb_free(out);
        if (motion) chupa_glb_motion_free(motion);
        return "cannot close GLB";
    }
    return error;
}

const char *chupa_glb_source(const struct chupa_asset_source *source, uint64_t offset, size_t bytes,
    struct chupa_scene3 *out, struct chupa_glb_motion *motion)
{
    return source_images(source, offset, bytes, out, motion, NULL);
}

static const char *source_images(const struct chupa_asset_source *source, uint64_t offset, size_t bytes,
    struct chupa_scene3 *out, struct chupa_glb_motion *motion, chupa_glb_ktx2 *decode)
{
    if (motion) *motion = (struct chupa_glb_motion){0};
    *out = (struct chupa_scene3){0};
    if (!source || !bytes || bytes > FILE_LIMIT || !chupa_asset_range_valid(source->bytes, offset, bytes))
        return "invalid GLB range (64 MiB maximum)";
    void *buffer = malloc(bytes);
    if (!buffer) return "cannot allocate GLB input";
    const char *error = chupa_asset_read(source, offset, buffer, bytes) ?
        chupa_glb_memory_images(buffer, bytes, out, motion, decode) : "cannot read GLB";
    free(buffer);
    return error;
}

const char *chupa_glb_memory(const void *source, size_t bytes, struct chupa_scene3 *out,
    struct chupa_glb_motion *motion)
{
    return chupa_glb_memory_images(source, bytes, out, motion, NULL);
}

const char *chupa_glb_memory_images(const void *source, size_t bytes, struct chupa_scene3 *out,
    struct chupa_glb_motion *motion, chupa_glb_ktx2 *decode)
{
    if (motion) *motion = (struct chupa_glb_motion){0};
    *out = (struct chupa_scene3){0};
    if (!source || !bytes || bytes > FILE_LIMIT)
        return "unreadable or oversized GLB (64 MiB maximum)";
    uint32_t code = chupa_blood_glb_memory_images((const unsigned char *)source, bytes,
        (struct chupa_blood_glb_scene *)out, 1,
        motion ? (struct chupa_blood_glb_motion *)motion : NULL, motion ? 1 : 0,
        decode ? (uint64_t)(uintptr_t)decode : 0);
    if (code == 0) return NULL;
    chupa_glb_free(out);
    if (motion) chupa_glb_motion_free(motion);
    return glb_error_message(code);
}
#else
#include "glb_internal.h"
#include "../assets/asset_source.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 8192
#include "../../port/third_party/stb/stb_image.h"

enum {
	FILE_LIMIT = 64 * 1024 * 1024, PIXEL_LIMIT = 32 * 1024 * 1024,
	VERTEX_LIMIT = 8000000, DRAW_LIMIT = 65536, IMAGE_LIMIT = 256, DEPTH_LIMIT = 64,
};

/* Cumulative parse budget, including temporary JSON tokens. */
static void *parse_allocate(void *user, cgltf_size size)
{
	size_t *remaining = user;
	if (size > *remaining)
		return NULL;
	*remaining -= size;
	return malloc(size);
}

static void parse_release(void *user, void *ptr)
{
	(void)user;
	free(ptr);
}

void chupa_glb_free(struct chupa_scene3 *scene)
{
	for (size_t i = 0; i < scene->texture_count; i++)
		stbi_image_free((void *)scene->textures[i].rgba);
	for (size_t i = 0; i < CHUPA_STREAM_COUNT; i++) free(scene->streams[i].data);
	free(scene->textures);
	free(scene->mesh.vertices);
	free(scene->indices);
	free(scene->primitives);
	free(scene->instances);
	*scene = (struct chupa_scene3){0};
}

/* Bound all byte ranges before cgltf_validate can inspect index data. */
static bool valid_layout(const cgltf_data *data)
{
	if (data->file_type != cgltf_file_type_glb || data->buffers_count != 1 || data->buffers[0].uri ||
		!data->bin || data->buffers[0].size > data->bin_size || data->images_count > IMAGE_LIMIT ||
		data->nodes_count > DRAW_LIMIT || data->meshes_count > DRAW_LIMIT ||
		data->extensions_required_count || !data->scenes_count)
		return false;
	for (size_t i = 0; i < data->buffer_views_count; i++)
	{
		const cgltf_buffer_view *v = &data->buffer_views[i];
		if (v->buffer != data->buffers || v->has_meshopt_compression || v->offset > v->buffer->size ||
			v->size > v->buffer->size-v->offset)
			return false;
	}
	for (size_t index = 0; index < data->accessors_count; index++)
	{
		const cgltf_accessor *a = &data->accessors[index];
		const cgltf_buffer_view *v = a->buffer_view;
		size_t component = cgltf_component_size(a->component_type);
		size_t size = cgltf_calc_size(a->type, a->component_type);
		if (!v || !component || !size || !a->count || a->is_sparse || a->stride < size ||
			a->offset > v->size || size > v->size-a->offset || (v->offset+a->offset)%component ||
			a->stride%component || a->count-1 > (v->size-a->offset-size)/a->stride)
			return false;
	}
	return true;
}

static bool load_streams(const cgltf_data *data, struct chupa_scene3 *scene)
{
	static const char *const names[CHUPA_STREAM_COUNT] = {"CHUPA_planes_1","CHUPA_zones_1","CHUPA_lights_1",
		"CHUPA_particles_1","CHUPA_rotation_1","CHUPA_programs_1","CHUPA_suns_1",
		"CHUPA_volumes_1","CHUPA_bindings_1","CHUPA_rigs_1"};
	for (size_t i = 0; i < data->buffer_views_count; i++)
	{
		const cgltf_buffer_view *view = &data->buffer_views[i];
		if (!view->name) continue;
		for (size_t k = 0; k < CHUPA_STREAM_COUNT; k++)
		{
			if (strcmp(view->name,names[k])) continue;
			struct chupa_stream_data3 *s = &scene->streams[k];
			size_t stride = chupa_stream_width[k]*sizeof(float);
			if (s->data || !view->size || view->size%stride || view->size/stride > chupa_stream_limit[k])
				return false;
			s->count = view->size/stride;
			s->data = malloc(view->size);
			if (!s->data) return false;
			memcpy(s->data,cgltf_buffer_view_data(view),view->size);
			for (size_t j = 0; j < view->size/sizeof(float); j++)
				if (!isfinite(s->data[j]) || fabsf(s->data[j]) > 1000000) return false;
		}
	}
	if (scene->streams[CHUPA_VOLUMES].count &&
		scene->streams[CHUPA_VOLUMES].count != scene->streams[CHUPA_ZONES].count) return false;
	struct chupa_stream_data3 planes = scene->streams[CHUPA_PLANES];
	for (size_t i = 0; i < planes.count; i++)
		for (int j = 4; j < 6; j++)
		{
			float v = planes.data[6*i+j];
			if (floorf(v) != v || v >= planes.count || v < -1.f-(float)scene->streams[CHUPA_ZONES].count)
				return false;
		}
	return true;
}

static bool load_images(const cgltf_data *data, struct chupa_scene3 *scene, chupa_glb_ktx2 *decode)
{
	scene->textures = calloc(data->images_count+1, sizeof(*scene->textures));
	uint8_t *white = malloc(4);
	if (!white || !scene->textures)
	{
		free(white);
		return false;
	}
	memset(white, 255, 4);
	scene->textures[scene->texture_count++] = (struct chupa_texture3){white,1,1,1};
	size_t remaining = PIXEL_LIMIT;
	for (size_t i = 0; i < data->images_count; i++)
	{
		const cgltf_image *image = &data->images[i];
		const cgltf_buffer_view *v = image->buffer_view;
		if (image->uri || !v || !image->mime_type) return false;
		const uint8_t *bytes = cgltf_buffer_view_data(v);
		if (decode && !strcmp(image->mime_type,"image/ktx2"))
		{
			if (!decode((uint32_t)i,bytes,v->size,&remaining,&scene->textures[scene->texture_count]))
				return false;
			scene->texture_count++;
			continue;
		}
		if (strcmp(image->mime_type,"image/png") && strcmp(image->mime_type,"image/jpeg"))
			return false;
		int width, height, channels;
		if (!stbi_info_from_memory(bytes, (int)v->size, &width, &height, &channels) ||
			width <= 0 || height <= 0 || (size_t)width > remaining/(size_t)height)
			return false;
		uint8_t *pixels = stbi_load_from_memory(bytes, (int)v->size, &width, &height, &channels, 4);
		if (!pixels || (size_t)width > remaining/(size_t)height)
		{
			stbi_image_free(pixels);
			return false;
		}
		remaining -= (size_t)width*height;
		scene->textures[scene->texture_count++] = (struct chupa_texture3){pixels, width, height, 1};
	}
	return true;
}

static bool texture_slot(const cgltf_data *data, const cgltf_texture_view *view, int uv, size_t *slot)
{
	if (!view->texture)
		return true;
	if (!view->texture->image || view->texcoord != uv || view->has_transform)
		return false;
	*slot = 1 + cgltf_image_index(data, view->texture->image);
	return true;
}

static bool load_surface(const char *json, size_t images, struct chupa_material3 *out);

static bool material(const cgltf_data *data, const cgltf_material *src, struct chupa_material3 *out)
{
	*out = (struct chupa_material3){.base_color={1,1,1}, .opacity=1, .bump_scale={1,1}};
	if (!src)
		return true;
	if (src->alpha_mode == cgltf_alpha_mode_blend)
		out->blend = CHUPA_ALPHA;
	if (src->alpha_mode == cgltf_alpha_mode_mask)
	{
		if (!(src->alpha_cutoff >= 0 && src->alpha_cutoff <= 1))
			return false;
		out->cutoff = src->alpha_cutoff;
	}
	/* Only opt-in assets use the occlusion slot as a full RGB lightmap. */
	for (size_t i = 0; i < src->extensions_count; i++)
	{
		const char *name = src->extensions[i].name;
		if (!strcmp(name,"CHUPA_surface") && !load_surface(src->extensions[i].data,data->images_count,out))
			return false;
		if (!strcmp(name,"CHUPA_lightmap") &&
			(!src->occlusion_texture.texture || !texture_slot(data,&src->occlusion_texture,1,&out->lightmap)))
			return false;
		if (out->blend == CHUPA_ALPHA)
		{
			if (!strcmp(name,"CHUPA_additive")) out->blend=CHUPA_ADDITIVE;
			if (!strcmp(name,"CHUPA_multiply")) out->blend=CHUPA_MULTIPLY;
			if (!strcmp(name,"CHUPA_maximum")) out->blend=CHUPA_MAXIMUM;
			if (!strcmp(name,"CHUPA_alpha_add")) out->blend=CHUPA_ALPHA_ADD;
		}
	}
	if (out->reflection && src->has_specular &&
		!texture_slot(data,&src->specular.specular_texture,0,&out->specular))
		return false;
	if (src->normal_texture.texture && !src->normal_texture.has_transform && src->normal_texture.texcoord == 0 &&
		!texture_slot(data,&src->normal_texture,0,&out->normal))
		return false;
	if (!texture_slot(data,&src->emissive_texture,0,&out->emission))
		return false;
	for (int i = 0; i < 3; i++)
	{
		float value = src->emissive_factor[i];
		if (!(value >= 0 && value <= 1))
			return false;
		out->emissive[i] = value;
	}
	if (!src->has_pbr_metallic_roughness)
		return true;
	const cgltf_pbr_metallic_roughness *pbr = &src->pbr_metallic_roughness;
	if (!texture_slot(data,&pbr->base_color_texture,0,&out->texture))
		return false;
	if (!(pbr->base_color_factor[3] >= 0 && pbr->base_color_factor[3] <= 1))
		return false;
	out->opacity = pbr->base_color_factor[3];
	for (int i = 0; i < 3; i++)
	{
		float value = pbr->base_color_factor[i];
		if (!(value >= 0 && value <= 1))
			return false;
		out->base_color[i] = value;
	}
	return true;
}

static bool append_primitive(const cgltf_data *data, const cgltf_primitive *src, struct chupa_scene3 *scene)
{
	const cgltf_accessor *pos = cgltf_find_accessor(src,cgltf_attribute_type_position,0);
	const cgltf_accessor *uv = cgltf_find_accessor(src,cgltf_attribute_type_texcoord,0);
	const cgltf_accessor *normal = cgltf_find_accessor(src,cgltf_attribute_type_normal,0);
	const cgltf_accessor *light = cgltf_find_accessor(src,cgltf_attribute_type_texcoord,1);
	const cgltf_accessor *incident = NULL;
	for (size_t i=0; i<src->attributes_count; i++)
		if (!strcmp(src->attributes[i].name,"_CHUPA_INCIDENT"))
			incident = src->attributes[i].data;
	struct chupa_primitive3 *p = &scene->primitives[scene->primitive_count];
	if (!pos || pos->type != cgltf_type_vec3 || pos->component_type != cgltf_component_type_r_32f ||
		(incident && (incident->type != cgltf_type_vec4 || incident->count != pos->count)) ||
		(normal && (normal->type != cgltf_type_vec3 || normal->count != pos->count)) ||
		(uv && (uv->type != cgltf_type_vec2 || uv->count != pos->count)) ||
		!material(data, src->material, &p->material) || (p->material.reflection && !normal) || ((p->material.texture || p->material.emission || p->material.specular ||
		p->material.layers[0] || p->material.layers[1]) && !uv) ||
		(p->material.lightmap && (!light || light->type != cgltf_type_vec2 || light->count != pos->count)))
		return false;
	if (p->material.program < 0 || p->material.program > scene->streams[CHUPA_PROGRAMS].count ||
		floorf(p->material.program) != p->material.program) return false;
	size_t base = scene->mesh.count;
	p->first = scene->index_count;
	p->count = src->indices ? src->indices->count : pos->count;
	for (size_t index = 0; index < pos->count; index++)
	{
		float xyz[3], st[2] = {0}, lm[2] = {0}, n[3] = {0};
		if (normal && !cgltf_accessor_read_float(normal,index,n,3))
			return false;
		if (p->material.lightmap && (!cgltf_accessor_read_float(light,index,lm,2) ||
			!isfinite(lm[0]) || !isfinite(lm[1])))
			return false;
		if (!cgltf_accessor_read_float(pos,index,xyz,3) ||
			(uv && !cgltf_accessor_read_float(uv,index,st,2)) || !isfinite(st[0]) || !isfinite(st[1]))
			return false;
		for (int axis = 0; axis < 3; axis++)
		{
			if (!isfinite(xyz[axis]) || !isfinite(n[axis]))
				return false;
		}
		scene->mesh.vertices[scene->mesh.count++] = (struct chupa_vertex3){
			{xyz[0],xyz[1],xyz[2]}, st[0], st[1], 0xffffff, lm[0], lm[1], {n[0],n[1],n[2]}, {0}};
		if (incident)
		{
			float v[4];
			if (!cgltf_accessor_read_float(incident,index,v,4)) return false;
			uint8_t *packed = scene->mesh.vertices[scene->mesh.count-1].incident;
			for (size_t j=0; j<4; j++)
			{
				if (!isfinite(v[j]) || fabsf(v[j])>2) return false;
				float value = j==3 ? v[j] : .5f+.5f*v[j];
				packed[j] = (uint8_t)roundf(255*fminf(1,fmaxf(0,value)));
			}
		}
	}
	/* Rebase primitive-local indices. Only referenced points affect culling. */
	for (size_t i = 0; i < p->count; i++)
	{
		size_t index = src->indices ? cgltf_accessor_read_index(src->indices,i) : i;
		if (index >= pos->count) return false;
		scene->indices[scene->index_count++] = (uint32_t)(base + index);
		struct chupa_vec3 v = scene->mesh.vertices[base + index].position;
		float xyz[] = {v.x,v.y,v.z};
		for (int axis = 0; axis < 3; axis++)
		{
			if (!i || xyz[axis] < p->bounds.min[axis]) p->bounds.min[axis] = xyz[axis];
			if (!i || xyz[axis] > p->bounds.max[axis]) p->bounds.max[axis] = xyz[axis];
		}
	}
	scene->primitive_count++;
	return true;
}

static bool load_meshes(const cgltf_data *data, size_t *first, struct chupa_scene3 *scene)
{
	size_t total = 0, elements = 0, primitives = 0;
	for (size_t i = 0; i < data->meshes_count; i++)
	{
		const cgltf_mesh *mesh = &data->meshes[i];
		first[i] = primitives;
		for (size_t j = 0; j < mesh->primitives_count; j++)
		{
			const cgltf_primitive *p = &mesh->primitives[j];
			const cgltf_accessor *pos = cgltf_find_accessor(p,cgltf_attribute_type_position,0);
			if (!pos || p->type != cgltf_primitive_type_triangles || p->targets_count || p->has_draco_mesh_compression)
				return false;
			size_t count = p->indices ? p->indices->count : pos->count;
			if (!count || count%3 || count > VERTEX_LIMIT-elements ||
				pos->count > VERTEX_LIMIT-total || ++primitives > DRAW_LIMIT)
				return false;
			total += pos->count;
			elements += count;
		}
	}
	if (!total)
		return false;
	scene->mesh.vertices = calloc(total,sizeof(*scene->mesh.vertices));
	scene->mesh.capacity = total;
	scene->indices = calloc(elements,sizeof(*scene->indices));
	scene->primitives = calloc(primitives,sizeof(*scene->primitives));
	if (!scene->mesh.vertices || !scene->indices || !scene->primitives)
		return false;
	for (size_t m = 0; m < data->meshes_count; m++)
		for (size_t j = 0; j < data->meshes[m].primitives_count; j++)
			if (!append_primitive(data, &data->meshes[m].primitives[j], scene))
				return false;
	return true;
}

static bool load_nodes(const cgltf_data *data, const size_t *first, struct chupa_scene3 *scene,
	const cgltf_node **nodes)
{
	const cgltf_scene *active = data->scene ? data->scene : data->scenes;
	bool *roots = calloc(data->nodes_count, sizeof(*roots));
	if (!roots)
		return false;
	for (size_t r = 0; r < active->nodes_count; r++)
		roots[cgltf_node_index(data, active->nodes[r])] = true;
	bool ok = false;
	size_t capacity = 0;
	for (size_t i = 0; i < data->nodes_count; i++)
	{
		const cgltf_node *node = &data->nodes[i], *root = node;
		if (!node->mesh)
			continue;
		for (unsigned depth = 0; root->parent; depth++)
		{
			if (depth >= DEPTH_LIMIT)
				goto done;
			root = root->parent;
		}
		if (!roots[cgltf_node_index(data,root)])
			continue;
		size_t count = node->mesh->primitives_count;
		if (count > DRAW_LIMIT-scene->instance_count || node->has_mesh_gpu_instancing)
			goto done;
		if (scene->instance_count+count > capacity)
		{
			capacity = scene->instance_count+count;
			if (capacity <= DRAW_LIMIT/2) capacity *= 2;
			else capacity = DRAW_LIMIT;
			void *memory = realloc(scene->instances,capacity*sizeof(*scene->instances));
			if (!memory)
				goto done;
			scene->instances = memory;
		}
		float world[16], converted[16];
		cgltf_node_transform_world(node,world);
		chupa_matrix_product(glb_basis.m,world,converted);
		for (int k = 0; k < 16; k++)
			if (!isfinite(converted[k]))
				goto done;
		for (size_t j = 0; j < count; j++)
		{
			if (nodes) nodes[scene->instance_count] = node;
			struct chupa_instance3 *instance = &scene->instances[scene->instance_count++];
			instance->primitive = first[cgltf_mesh_index(data,node->mesh)]+j;
			memcpy(instance->world,converted,sizeof(converted));
		}
	}
	ok = scene->instance_count != 0;
done:
	free(roots);
	return ok;
}

const char *chupa_glb_load(const char *path, struct chupa_scene3 *out)
{
	return chupa_glb_load_motion(path,out,NULL);
}

const char *chupa_glb_load_motion(const char *path, struct chupa_scene3 *out, struct chupa_glb_motion *motion)
{
	return chupa_glb_load_images(path,out,motion,NULL);
}

static const char *source_images(const struct chupa_asset_source *, uint64_t, size_t,
	struct chupa_scene3 *, struct chupa_glb_motion *, chupa_glb_ktx2 *);

const char *chupa_glb_load_images(const char *path, struct chupa_scene3 *out,
	struct chupa_glb_motion *motion, chupa_glb_ktx2 *decode)
{
	if (motion) *motion = (struct chupa_glb_motion){0};
	*out = (struct chupa_scene3){0};
	/* Resolve host paths here, outside any game-specific stdio redirects. */
	FILE *file = path ? fopen(path,"rb") : NULL;
	if (!file) return "cannot open GLB";
	struct chupa_asset_source source;
	const char *error = chupa_asset_file_source(file,&source) ?
		source_images(&source,0,(size_t)source.bytes,out,motion,decode) : "cannot size GLB";
	if (fclose(file) && !error)
	{
		chupa_glb_free(out);
		if (motion) chupa_glb_motion_free(motion);
		return "cannot close GLB";
	}
	return error;
}

const char *chupa_glb_source(const struct chupa_asset_source *source, uint64_t offset, size_t bytes,
	struct chupa_scene3 *out, struct chupa_glb_motion *motion)
{
	return source_images(source,offset,bytes,out,motion,NULL);
}

static const char *source_images(const struct chupa_asset_source *source, uint64_t offset, size_t bytes,
	struct chupa_scene3 *out, struct chupa_glb_motion *motion, chupa_glb_ktx2 *decode)
{
	if (motion) *motion = (struct chupa_glb_motion){0};
	*out = (struct chupa_scene3){0};
	if (!source || !bytes || bytes > FILE_LIMIT || !chupa_asset_range_valid(source->bytes,offset,bytes))
		return "invalid GLB range (64 MiB maximum)";
	void *buffer = malloc(bytes);
	if (!buffer) return "cannot allocate GLB input";
	const char *error = chupa_asset_read(source,offset,buffer,bytes) ?
		chupa_glb_memory_images(buffer,bytes,out,motion,decode) : "cannot read GLB";
	free(buffer);
	return error;
}

const char *chupa_glb_memory(const void *source, size_t bytes, struct chupa_scene3 *out,
	struct chupa_glb_motion *motion)
{
	return chupa_glb_memory_images(source,bytes,out,motion,NULL);
}

const char *chupa_glb_memory_images(const void *source, size_t bytes, struct chupa_scene3 *out,
	struct chupa_glb_motion *motion, chupa_glb_ktx2 *decode)
{
	if (motion) *motion = (struct chupa_glb_motion){0};
	*out = (struct chupa_scene3){0};
	cgltf_data *data = NULL;
	size_t budget = 128 * 1024 * 1024;
	cgltf_options options = {.type = cgltf_file_type_glb, .memory = {parse_allocate, parse_release, &budget}};
	size_t *first = NULL;
	const cgltf_node **nodes = NULL;
	const char *error = "unreadable or oversized GLB (64 MiB maximum)";
	if (!source || !bytes || bytes > FILE_LIMIT)
		goto done;
	error = "expected a valid GLB with a scene and one embedded binary buffer";
	if (cgltf_parse(&options,source,(size_t)bytes,&data) != cgltf_result_success || !valid_layout(data) ||
		cgltf_load_buffers(&options,data,NULL) != cgltf_result_success || cgltf_validate(data) != cgltf_result_success)
		goto done;
	if (data->skins_count || data->animations_count)
	{
		error = "animated GLB requires motion output and one skin";
		if (!motion || data->skins_count != 1)
			goto done;
		nodes = calloc(DRAW_LIMIT,sizeof(*nodes));
		if (!nodes)
		{
			error = "cannot allocate instance node map";
			goto done;
		}
	}
	error = "invalid or oversized embedded image";
	for (size_t i=0; i<data->data_extensions_count; i++)
		if (!strcmp(data->data_extensions[i].name,"CHUPA_display_space"))
			out->display_space = true;
	if (!load_images(data,out,decode) || !load_streams(data,out))
		goto done;
	error = "unsupported mesh or material (triangles, UV0 and optional lightmap UV1)";
	first = calloc(data->meshes_count,sizeof(*first));
	if (!first || !load_meshes(data,first,out))
		goto done;
	error = "empty or unsupported scene hierarchy";
	if (load_nodes(data,first,out,nodes))
		error = nodes ? chupa_glb_import_motion(data,nodes,out,motion) : NULL;
done:
	free(nodes);
	free(first);
	cgltf_free(data);
	if (error)
	{
		chupa_glb_free(out);
		if (motion) chupa_glb_motion_free(motion);
	}
	return error;
}

/* Keep the single-header implementations out of the editor's C preamble. */
#define CGLTF_IMPLEMENTATION
#include "vendor/cgltf/cgltf.h"

/* The optional surface extension is a flat object of bounded numerical arrays.
 * Use the tokenizer bundled with cgltf, with no extra allocations. */
static bool load_surface(const char *json, size_t images, struct chupa_material3 *out)
{
	struct chupa_surface3 *surface = &out->surface;
	struct field { const char *name; float *values; int count; size_t *texture; } fields[] = {
		{"fog",surface->fog,6,NULL}, {"motion",surface->motion,3,NULL},
		{"bump",out->bump_scale,2,NULL}, {"program",&out->program,1,NULL},
		{"bakedHighlight",surface->baked_highlight,3,NULL},
		{"glowMask",surface->glow,15,&out->glow_mask},
		{"reflectionCurve",surface->reflection_curve,3,NULL},
		{"sky",&surface->sky,1,NULL}, {"reflection",surface->reflection,7,&out->reflection},
		{"layer1",surface->layers[0],6,&out->layers[0]}, {"layer2",surface->layers[1],6,&out->layers[1]},
	};
	if (!json || strlen(json) > 2048)
		return false;
	jsmn_parser parser;
	jsmntok_t tokens[96];
	jsmn_init(&parser);
	int count = jsmn_parse(&parser,json,strlen(json),tokens,96);
	if (count < 1 || tokens[0].type != JSMN_OBJECT)
		return false;
	unsigned seen = 0;
	for (int t = 1; t < count;)
	{
		if (t+1 >= count || tokens[t].type != JSMN_STRING || tokens[t+1].type != JSMN_ARRAY)
			return false;
		size_t k = 0;
		const size_t limit = sizeof(fields)/sizeof(fields[0]);
		while (k < limit && cgltf_json_strcmp(&tokens[t],(const uint8_t *)json,fields[k].name))
			k++;
		if (k == limit || (seen & (1u << k)))
			return false;
		seen |= 1u << k;
		struct field field = fields[k];
		int length = field.count + (field.texture != NULL);
		if (tokens[t+1].size != length || t+2+length > count)
			return false;
		t += 2;
		for (int i = 0; i < length; i++, t++)
		{
			if (tokens[t].type != JSMN_PRIMITIVE)
				return false;
			char *end = NULL;
			float value = strtof(json+tokens[t].start,&end);
			if (end != json+tokens[t].end || !isfinite(value) || fabsf(value) > 1000000)
				return false;
			if (field.texture && !i)
			{
				if (value < 0 || value >= images || floorf(value) != value)
					return false;
				*field.texture = 1 + (size_t)value;
			}
			else
				field.values[i-(field.texture != NULL)] = value;
		}
	}
	return (!out->glow_mask || surface->glow[1]>0) && (surface->sky >= 0 && surface->sky <= 8 && floorf(surface->sky) == surface->sky) && surface->fog[5] >= 0 &&
		surface->fog[5] <= 1 && (!surface->fog[5] || surface->fog[4] > surface->fog[3]);
}
#define STB_IMAGE_IMPLEMENTATION
#include "../../port/third_party/stb/stb_image.h"
#endif
