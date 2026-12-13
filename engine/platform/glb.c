#include "glb_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 8192
#include <stb_image.h>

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
	free(scene->textures);
	free(scene->mesh.vertices);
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

static bool load_images(const cgltf_data *data, struct chupa_scene3 *scene)
{
	scene->textures = calloc(data->images_count+1, sizeof(*scene->textures));
	uint8_t *white = malloc(4);
	if (!white || !scene->textures)
	{
		free(white);
		return false;
	}
	memset(white, 255, 4);
	scene->textures[scene->texture_count++] = (struct chupa_texture3){white,1,1};
	size_t remaining = PIXEL_LIMIT;
	for (size_t i = 0; i < data->images_count; i++)
	{
		const cgltf_image *image = &data->images[i];
		const cgltf_buffer_view *v = image->buffer_view;
		if (image->uri || !v || !image->mime_type ||
			(strcmp(image->mime_type,"image/png") && strcmp(image->mime_type,"image/jpeg")))
			return false;
		const uint8_t *bytes = cgltf_buffer_view_data(v);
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
		scene->textures[scene->texture_count++] = (struct chupa_texture3){pixels, width, height};
	}
	return true;
}

static bool material(const cgltf_data *data, const cgltf_material *src, struct chupa_material3 *out)
{
	*out = (struct chupa_material3){0,{1,1,1}};
	if (!src)
		return true;
	if (src->alpha_mode != cgltf_alpha_mode_opaque)
		return false;
	if (!src->has_pbr_metallic_roughness)
		return true;
	const cgltf_pbr_metallic_roughness *pbr = &src->pbr_metallic_roughness;
	const cgltf_texture_view *view = &pbr->base_color_texture;
	if (view->texture)
	{
		if (!view->texture->image || view->texcoord != 0 || view->has_transform)
			return false;
		out->texture = 1 + cgltf_image_index(data, view->texture->image);
	}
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
	struct chupa_primitive3 *p = &scene->primitives[scene->primitive_count];
	if (!pos || pos->type != cgltf_type_vec3 || pos->component_type != cgltf_component_type_r_32f ||
		(uv && (uv->type != cgltf_type_vec2 || uv->count != pos->count)) ||
		!material(data, src->material, &p->material) || (p->material.texture && !uv))
		return false;
	p->first = scene->mesh.count;
	p->count = src->indices ? src->indices->count : pos->count;
	for (size_t i = 0; i < p->count; i++)
	{
		size_t index = src->indices ? cgltf_accessor_read_index(src->indices,i) : i;
		float xyz[3], st[2] = {0};
		if (index >= pos->count || !cgltf_accessor_read_float(pos,index,xyz,3) ||
			(uv && !cgltf_accessor_read_float(uv,index,st,2)) || !isfinite(st[0]) || !isfinite(st[1]))
			return false;
		for (int axis = 0; axis < 3; axis++)
		{
			if (!isfinite(xyz[axis]))
				return false;
			if (!i || xyz[axis] < p->bounds.min[axis]) p->bounds.min[axis] = xyz[axis];
			if (!i || xyz[axis] > p->bounds.max[axis]) p->bounds.max[axis] = xyz[axis];
		}
		scene->mesh.vertices[scene->mesh.count++] = (struct chupa_vertex3){
			{xyz[0],xyz[1],xyz[2]}, st[0], st[1], 0xffffff};
	}
	scene->primitive_count++;
	return true;
}

static bool load_meshes(const cgltf_data *data, size_t *first, struct chupa_scene3 *scene)
{
	size_t total = 0, primitives = 0;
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
			if (count%3 || count > VERTEX_LIMIT-total || ++primitives > DRAW_LIMIT)
				return false;
			total += count;
		}
	}
	if (!total)
		return false;
	scene->mesh.vertices = calloc(total,sizeof(*scene->mesh.vertices));
	scene->mesh.capacity = total;
	scene->primitives = calloc(primitives,sizeof(*scene->primitives));
	if (!scene->mesh.vertices || !scene->primitives)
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
	if (motion) *motion = (struct chupa_glb_motion){0};
	*out = (struct chupa_scene3){0};
	FILE *file = fopen(path,"rb");
	if (!file)
		return "cannot open GLB";
	long bytes = fseek(file,0,SEEK_END) == 0 ? ftell(file) : -1;
	void *source = bytes > 0 && bytes <= FILE_LIMIT ? malloc((size_t)bytes) : NULL;
	bool read = source && fseek(file,0,SEEK_SET) == 0 && fread(source,1,(size_t)bytes,file) == (size_t)bytes;
	cgltf_data *data = NULL;
	size_t budget = 128 * 1024 * 1024;
	cgltf_options options = {.type = cgltf_file_type_glb, .memory = {parse_allocate, parse_release, &budget}};
	size_t *first = NULL;
	const cgltf_node **nodes = NULL;
	const char *error = "unreadable or oversized GLB (64 MiB maximum)";
	if (fclose(file) || !read)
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
	error = "invalid or oversized image (embedded PNG/JPEG only)";
	if (!load_images(data,out))
		goto done;
	error = "unsupported mesh or material (opaque triangles, UV0 only)";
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
	free(source);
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
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
