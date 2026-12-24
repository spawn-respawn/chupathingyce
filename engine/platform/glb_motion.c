#ifdef CHUPA_BLOOD_GLB_LOADER
#include "glb_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void chupa_glb_motion_free(struct chupa_glb_motion *motion)
{
    for (size_t i = 0; i < motion->clip_count; i++) {
        const struct chupa_clip *clip = &motion->clips[i];
        for (int j = 0; j < clip->count; j++)
            for (int k = 0; k < CHUPA_CHANNELS; k++)
                free((void *)clip->tracks[j].curves[k].keys);
        free((void *)clip->tracks);
    }
    free(motion->clips);
    free(motion->weights);
    free(motion->bindings);
    *motion = (struct chupa_glb_motion){0};
}

bool chupa_glb_sample(const struct chupa_glb_motion *motion, size_t clip, float seconds,
    struct chupa_pose *pose, struct chupa_draw_pose *draws)
{
    if (!motion || !draws || !motion->joint_count || !isfinite(seconds) ||
        (clip && clip >= motion->clip_count)) return false;
    struct chupa_player player = {motion->clip_count ? &motion->clips[clip] : NULL, seconds, true};
    struct chupa_rig rig = {motion->joints, motion->joint_count};
    if (!chupa_pose_sample(rig, player, (struct chupa_player){0}, 0, pose)) return false;
    for (size_t i = 0; i < motion->binding_count; i++) {
        const struct chupa_glb_binding *b = &motion->bindings[i];
        draws[i] = (struct chupa_draw_pose){.world = glb_basis, .pose = b->skinned ? pose : NULL};
        if (b->skinned) continue;
        if (b->parent < 0)
            chupa_matrix_product(glb_basis.m, b->local.m, draws[i].world.m);
        else if (!chupa_pose_attachment(pose, (uint16_t)b->parent, &glb_basis, &b->local, &draws[i].world))
            return false;
    }
    return true;
}
#else
#include "glb_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { CLIP_LIMIT = 256, KEY_LIMIT = 1000000 };
static const struct chupa_matrix4 identity = {{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}};

void chupa_glb_motion_free(struct chupa_glb_motion *motion)
{
	for (size_t i = 0; i < motion->clip_count; i++)
	{
		const struct chupa_clip *clip = &motion->clips[i];
		for (int j = 0; j < clip->count; j++)
			for (int k = 0; k < CHUPA_CHANNELS; k++)
				free((void *)clip->tracks[j].curves[k].keys);
		free((void *)clip->tracks);
	}
	free(motion->clips);
	free(motion->weights);
	free(motion->bindings);
	*motion = (struct chupa_glb_motion){0};
}

/* glTF skin order is arbitrary. Include non-deforming ancestors (e.g. a
 * Blender armature object) and build a separate parent-first runtime order. */
struct node_map { const cgltf_node *nodes[CHUPA_JOINT_LIMIT]; int count; };

static int find_node(const struct node_map *map, const cgltf_node *node)
{
	for (int i = 0; i < map->count; i++)
		if (map->nodes[i] == node) return i;
	return -1;
}

static bool add_path(struct node_map *map, const cgltf_node *node)
{
	const cgltf_node *path[CHUPA_JOINT_LIMIT];
	int depth = 0;
	while (node && find_node(map,node) < 0)
	{
		if (depth + map->count >= CHUPA_JOINT_LIMIT || node->has_matrix)
			return false;
		path[depth++] = node;
		node = node->parent;
	}
	while (depth)
		map->nodes[map->count++] = path[--depth];
	return true;
}

static bool float_accessor(const cgltf_accessor *a, cgltf_type type)
{
	return a && a->type == type && a->component_type == cgltf_component_type_r_32f && !a->normalized;
}

static bool load_rig(const cgltf_data *data, struct node_map *map, struct chupa_glb_motion *motion,
	uint8_t remap[CHUPA_JOINT_LIMIT])
{
	const cgltf_skin *skin = data->skins;
	const cgltf_accessor *inverse = skin->inverse_bind_matrices;
	if (!skin->joints_count || skin->joints_count > CHUPA_JOINT_LIMIT ||
		(inverse && (!float_accessor(inverse,cgltf_type_mat4) || inverse->count != skin->joints_count)))
		return false;
	for (size_t i = 0; i < skin->joints_count; i++)
		if (!skin->joints[i] || !add_path(map,skin->joints[i])) return false;
	for (size_t a = 0; a < data->animations_count; a++)
	{
		const cgltf_animation *animation = &data->animations[a];
		if (!animation->channels_count || animation->channels_count > CHUPA_JOINT_LIMIT*CHUPA_CHANNELS)
			return false;
		for (size_t c = 0; c < animation->channels_count; c++)
		{
			const cgltf_node *target = animation->channels[c].target_node;
			if (!target || !add_path(map,target)) return false;
		}
	}
	motion->joint_count = (uint16_t)map->count;
	for (int j = 0; j < map->count; j++)
	{
		const cgltf_node *n = map->nodes[j];
		struct chupa_joint *joint = &motion->joints[j];
		joint->parent = find_node(map,n->parent);
		joint->inverse_bind = identity;
		joint->rest = (struct chupa_local_pose){
			{n->translation[0],n->translation[1],n->translation[2]},
			{n->rotation[0],n->rotation[1],n->rotation[2],n->rotation[3]},
			{n->scale[0],n->scale[1],n->scale[2]}};
	}
	bool assigned[CHUPA_JOINT_LIMIT] = {0};
	for (size_t slot = 0; slot < skin->joints_count; slot++)
	{
		int joint = find_node(map,skin->joints[slot]);
		if (joint < 0 || assigned[joint]) return false;
		assigned[joint] = true;
		remap[slot] = (uint8_t)joint;
		if (inverse && !cgltf_accessor_read_float(inverse,slot,motion->joints[joint].inverse_bind.m,16))
			return false;
	}
	return chupa_clip_valid((struct chupa_rig){motion->joints,motion->joint_count},NULL);
}

static bool load_channel(const cgltf_animation_channel *channel, const struct node_map *map,
	struct chupa_track *tracks, float *duration, size_t *remaining)
{
	int node = find_node(map,channel->target_node), path;
	switch (channel->target_path)
	{
		case cgltf_animation_path_type_translation: path = CHUPA_TRANSLATION; break;
		case cgltf_animation_path_type_rotation: path = CHUPA_ROTATION; break;
		case cgltf_animation_path_type_scale: path = CHUPA_SCALE; break;
		default: return false;
	}
	const cgltf_animation_sampler *sampler = channel->sampler;
	if (node < 0 || !sampler || (sampler->interpolation != cgltf_interpolation_type_linear &&
		sampler->interpolation != cgltf_interpolation_type_step))
		return false;
	const cgltf_accessor *times = sampler->input, *values = sampler->output;
	struct chupa_curve *curve = &tracks[node].curves[path];
	if (curve->keys || !float_accessor(times,cgltf_type_scalar) ||
		!float_accessor(values,path == CHUPA_ROTATION ? cgltf_type_vec4 : cgltf_type_vec3) ||
		!times->count || times->count != values->count || times->count > UINT16_MAX || times->count > *remaining)
		return false;
	struct chupa_curve_key *keys = calloc(times->count,sizeof(*keys));
	if (!keys) return false;
	*remaining -= times->count;
	*curve = (struct chupa_curve){keys,(uint16_t)times->count,sampler->interpolation == cgltf_interpolation_type_step};
	for (size_t i = 0; i < times->count; i++)
		if (!cgltf_accessor_read_float(times,i,&keys[i].seconds,1) ||
			!cgltf_accessor_read_float(values,i,keys[i].value,4))
			return false;
	*duration = fmaxf(*duration,keys[times->count-1].seconds);
	return true;
}

static bool load_clips(const cgltf_data *data, const struct node_map *map, struct chupa_glb_motion *motion)
{
	if (!data->animations_count) return true;
	motion->clips = calloc(data->animations_count,sizeof(*motion->clips));
	if (!motion->clips) return false;
	size_t remaining = KEY_LIMIT;
	for (size_t i = 0; i < data->animations_count; i++)
	{
		const cgltf_animation *animation = &data->animations[i];
		struct chupa_track *tracks = calloc(motion->joint_count,sizeof(*tracks));
		if (!tracks) return false;
		struct chupa_clip *clip = &motion->clips[motion->clip_count++];
		clip->tracks = tracks;
		clip->count = motion->joint_count;
		for (size_t j = 0; j < animation->channels_count; j++)
			if (!load_channel(&animation->channels[j],map,tracks,&clip->duration,&remaining))
				return false;
		if (clip->duration == 0) clip->duration = 1; /* single-key pose */
		if (!chupa_clip_valid((struct chupa_rig){motion->joints,motion->joint_count},clip))
			return false;
	}
	return true;
}

static bool unsigned_attribute(const cgltf_accessor *a)
{
	return a->component_type == cgltf_component_type_r_8u || a->component_type == cgltf_component_type_r_16u;
}

static bool load_weights(const cgltf_primitive *src, const struct chupa_primitive3 *range,
	const uint32_t *indices, struct chupa_influence *weights, const uint8_t *remap, size_t slots)
{
	const cgltf_accessor *joints = cgltf_find_accessor(src,cgltf_attribute_type_joints,0);
	const cgltf_accessor *values = cgltf_find_accessor(src,cgltf_attribute_type_weights,0);
	if (!joints || !values || joints->type != cgltf_type_vec4 || values->type != cgltf_type_vec4 ||
		!unsigned_attribute(joints) || joints->normalized || joints->count != values->count ||
		!(float_accessor(values,cgltf_type_vec4) || (unsigned_attribute(values) && values->normalized)) ||
		cgltf_find_accessor(src,cgltf_attribute_type_joints,1) || cgltf_find_accessor(src,cgltf_attribute_type_weights,1))
		return false;
	for (size_t i = 0; i < range->count; i++)
	{
		size_t index = src->indices ? cgltf_accessor_read_index(src->indices,i) : i;
		struct chupa_influence *out = &weights[indices[range->first+i]];
		cgltf_uint ids[4];
		if (index >= joints->count || !cgltf_accessor_read_uint(joints,index,ids,4) ||
			!cgltf_accessor_read_float(values,index,out->weight,4)) return false;
		float total = 0;
		for (int k = 0; k < 4; k++)
		{
			if (ids[k] >= slots || !(out->weight[k] >= 0 && out->weight[k] <= 1)) return false;
			out->joint[k] = remap[ids[k]];
			total += out->weight[k];
		}
		if (!(total > 0)) return false;
		for (int w = 0; w < 4; w++) out->weight[w] /= total;
	}
	return true;
}

/* Rigid children follow their nearest animated ancestor with a fixed offset. */
static void bind_rigid(const struct node_map *map, const cgltf_node *node, struct chupa_glb_binding *binding)
{
	binding->local = identity;
	binding->parent = -1;
	/* The scene loader already bounded the ancestry of each visible mesh. */
	while (node)
	{
		binding->parent = find_node(map,node);
		if (binding->parent >= 0) break;
		struct chupa_matrix4 local, product;
		cgltf_node_transform_local(node,local.m);
		chupa_matrix_product(local.m,binding->local.m,product.m);
		binding->local = product;
		node = node->parent;
	}
}

const char *chupa_glb_import_motion(const cgltf_data *data, const cgltf_node *const *nodes,
	const struct chupa_scene3 *scene, struct chupa_glb_motion *motion)
{
	struct node_map map = {0};
	uint8_t remap[CHUPA_JOINT_LIMIT];
	if (data->animations_count > CLIP_LIMIT || !load_rig(data,&map,motion,remap))
		return "invalid skin or hierarchy (up to 60 TRS nodes including parents)";
	if (!load_clips(data,&map,motion))
		return "invalid animation (expected LINEAR or STEP translation, rotation or scale channels)";
	motion->weights = calloc(scene->mesh.count,sizeof(*motion->weights));
	motion->bindings = calloc(scene->instance_count,sizeof(*motion->bindings));
	if (!motion->weights || !motion->bindings) return "cannot allocate skin data";
	motion->binding_count = scene->instance_count;
	for (size_t v = 0; v < scene->mesh.count; v++) motion->weights[v].weight[0] = 1;
	bool *loaded = calloc(scene->primitive_count,sizeof(*loaded));
	if (!loaded) return "cannot allocate skin map";
	bool used = false;
	size_t primitive = 0;
	for (size_t i = 0; i < scene->instance_count; i++)
	{
		const cgltf_node *node = nodes[i];
		primitive = i && nodes[i-1] == node ? primitive+1 : 0;
		if (!node->skin)
		{
			bind_rigid(&map,node,&motion->bindings[i]);
			continue;
		}
		used = true;
		motion->bindings[i].skinned = true;
		size_t range = scene->instances[i].primitive;
		if (!loaded[range] && !load_weights(&node->mesh->primitives[primitive],&scene->primitives[range],
			scene->indices,motion->weights,remap,node->skin->joints_count))
		{
			free(loaded);
			return "invalid skin influences (expected JOINTS_0 and WEIGHTS_0 only)";
		}
		loaded[range] = true;
	}
	free(loaded);
	return used ? NULL : "no skinned mesh in the active scene";
}

bool chupa_glb_sample(const struct chupa_glb_motion *motion, size_t clip, float seconds,
	struct chupa_pose *pose, struct chupa_draw_pose *draws)
{
	if (!motion || !draws || !motion->joint_count || !isfinite(seconds) ||
		(clip && clip >= motion->clip_count)) return false;
	struct chupa_player player = {motion->clip_count ? &motion->clips[clip] : NULL,seconds,true};
	struct chupa_rig rig = {motion->joints,motion->joint_count};
	if (!chupa_pose_sample(rig,player,(struct chupa_player){0},0,pose)) return false;
	for (size_t i = 0; i < motion->binding_count; i++)
	{
		const struct chupa_glb_binding *b = &motion->bindings[i];
		/* Joint model matrices already include the armature's world transform.
		 * glTF cancels the skinned mesh node transform; apply only our basis. */
		draws[i] = (struct chupa_draw_pose){.world=glb_basis, .pose=b->skinned ? pose : NULL};
		if (b->skinned) continue;
		if (b->parent < 0)
			chupa_matrix_product(glb_basis.m,b->local.m,draws[i].world.m);
		else if (!chupa_pose_attachment(pose,(uint16_t)b->parent,&glb_basis,&b->local,&draws[i].world))
			return false;
	}
	return true;
}
#endif
