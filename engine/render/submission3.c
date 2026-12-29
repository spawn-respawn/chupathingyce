#ifdef CHUPA_BLOOD_RENDER
#include "submission3.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <assert.h>

struct chupa_submission3
{
	struct chupa_instance3 *instances;
	struct chupa_primitive3 *primitives;
	size_t instance_count;
	size_t primitive_count;
	uint16_t joints;
	struct chupa_stream_data3 streams[CHUPA_STREAM_COUNT];
	struct chupa_bounds3 bounds;
	float clear[3], zone[8], volume[10], lastTime;
	bool zoneSet;
};

struct chupa_blood_sub_counts {
	uint64_t instance_count, primitive_count;
	uint16_t joints;
};
struct chupa_blood_sub_packet {
	uint32_t ok, pass;
	uint64_t primitive_index;
	uint64_t pose;
	int64_t program_index;
	float clip[16], relative[16];
	struct chupa_surface3 surface;
};
struct chupa_blood_sub_particle {
	uint32_t ok;
	uint64_t index;
	float v[12];
};
static_assert(sizeof(struct chupa_blood_sub_counts) == 24, "counts ABI");
static_assert(sizeof(struct chupa_blood_sub_packet) == 360, "packet ABI");
static_assert(sizeof(struct chupa_blood_sub_particle) == 64, "particle ABI");
static_assert(sizeof(struct chupa_submission3) == 320, "submission ABI");

extern bool chupa_blood_render_submission_validate(const void *scene, const void *skin,
	size_t has_skin, struct chupa_blood_sub_counts *counts, size_t counts_len);
extern bool chupa_blood_render_submission_populate(const void *scene, const void *skin,
	size_t has_skin, void *submission, size_t submission_len,
	void *instances, size_t instances_len, void *primitives, size_t primitives_len);
extern bool chupa_blood_render_frame_begin(uint64_t scene_addr, void *frame, size_t frame_len,
	const void *camera, float aspect, float elapsed, uint64_t poses_addr, uint64_t pose_count);
extern bool chupa_blood_render_frame_shadow(void *frame, size_t frame_len,
	struct chupa_blood_sub_packet *packet, size_t packet_len);
extern bool chupa_blood_render_frame_color(void *frame, size_t frame_len,
	struct chupa_blood_sub_packet *packet, size_t packet_len);
extern struct chupa_blood_sub_particle chupa_blood_render_frame_particle(
	void *frame, size_t frame_len);

void chupa_submission3_destroy(struct chupa_submission3 *r)
{
	if (!r) return;
	for (size_t k = 0; k < CHUPA_STREAM_COUNT; k++) free(r->streams[k].data);
	free(r->instances);
	free(r->primitives);
	free(r);
}

struct chupa_submission3 *chupa_submission3_create(const struct chupa_scene3 *scene,
	const struct chupa_skin_stream *skin)
{
	if (!scene) return NULL;
	const struct chupa_skin_stream empty_skin = {0};
	const struct chupa_skin_stream *skin_arg = skin ? skin : &empty_skin;
	struct chupa_blood_sub_counts counts = {0};
	if (!chupa_blood_render_submission_validate(scene, skin_arg, skin ? 1 : 0,
		&counts, 1)) return NULL;
	struct chupa_submission3 *r = calloc(1, sizeof(*r));
	if (!r) return NULL;
	r->instances = counts.instance_count ?
		malloc((size_t)counts.instance_count * sizeof(*r->instances)) : NULL;
	r->primitives = counts.primitive_count ?
		malloc((size_t)counts.primitive_count * sizeof(*r->primitives)) : NULL;
	if ((counts.instance_count && !r->instances) ||
		(counts.primitive_count && !r->primitives)) {
		chupa_submission3_destroy(r);
		return NULL;
	}
	for (size_t k = 0; k < CHUPA_STREAM_COUNT; k++) {
		uint64_t count = scene->streams[k].count;
		if (count) {
			size_t bytes = (size_t)count * chupa_stream_width[k] * sizeof(float);
			r->streams[k].data = malloc(bytes);
			if (!r->streams[k].data) {
				chupa_submission3_destroy(r);
				return NULL;
			}
		}
	}
	r->instance_count = counts.instance_count;
	r->primitive_count = (size_t)counts.primitive_count;
	r->joints = counts.joints;
	if (!chupa_blood_render_submission_populate(scene, skin_arg, skin ? 1 : 0,
		r, 1, r->instances, (size_t)counts.instance_count,
		r->primitives, (size_t)counts.primitive_count)) {
		chupa_submission3_destroy(r);
		return NULL;
	}
	return r;
}

static const float empty_program[CHUPA_PROGRAM_FLOATS] = {0};

static void fill_packet(struct chupa_packet3 *packet,
	const struct chupa_blood_sub_packet *result,
	const struct chupa_submission3 *r)
{
	*packet = (struct chupa_packet3){0};
	packet->pass = (enum chupa_pass3)result->pass;
	packet->primitive = &r->primitives[result->primitive_index];
	packet->pose = (const struct chupa_pose *)(uintptr_t)result->pose;
	memcpy(packet->clip, result->clip, sizeof(packet->clip));
	memcpy(packet->relative, result->relative, sizeof(packet->relative));
	packet->surface = result->surface;
	if (result->pass == CHUPA_PASS_SHADOW) {
		packet->program = NULL;
	} else if (result->program_index >= 1) {
		packet->program = r->streams[CHUPA_PROGRAMS].data +
			((size_t)result->program_index - 1) * CHUPA_PROGRAM_FLOATS;
	} else {
		packet->program = empty_program;
	}
}

bool chupa_frame3_begin(struct chupa_frame3 *frame, struct chupa_submission3 *scene,
	struct chupa_camera3 camera, float aspect, float elapsed,
	const struct chupa_draw_pose *poses, size_t count)
{
	if (!frame || !scene) return false;
	return chupa_blood_render_frame_begin((uint64_t)(uintptr_t)scene, frame, 1,
		&camera, aspect, elapsed, (uint64_t)(uintptr_t)poses, (uint64_t)count);
}

bool chupa_frame3_shadow(struct chupa_frame3 *frame, struct chupa_packet3 *packet)
{
	if (!frame || !packet) return false;
	struct chupa_blood_sub_packet result = {0};
	if (!chupa_blood_render_frame_shadow(frame, 1, &result, 1)) return false;
	fill_packet(packet, &result, frame->scene);
	return true;
}

bool chupa_frame3_color(struct chupa_frame3 *frame, struct chupa_packet3 *packet)
{
	if (!frame || !packet) return false;
	struct chupa_blood_sub_packet result = {0};
	if (!chupa_blood_render_frame_color(frame, 1, &result, 1)) return false;
	fill_packet(packet, &result, frame->scene);
	return true;
}

bool chupa_frame3_particle(struct chupa_frame3 *frame, float v[12], size_t *index)
{
	if (!frame || !v || !index) return false;
	struct chupa_blood_sub_particle result =
		chupa_blood_render_frame_particle(frame, 1);
	if (!result.ok) return false;
	*index = (size_t)result.index;
	memcpy(v, result.v, 12 * sizeof(float));
	return true;
}
#else
#include "submission3.h"
#include <stdlib.h>
#include <string.h>

struct chupa_submission3
{
	struct chupa_instance3 *instances;
	struct chupa_primitive3 *primitives;
	size_t instance_count;
	size_t primitive_count;
	uint16_t joints;
	struct chupa_stream_data3 streams[CHUPA_STREAM_COUNT];
	struct chupa_bounds3 bounds;
	float clear[3], zone[8], volume[10], lastTime;
	bool zoneSet;
};

static bool valid_skin(const struct chupa_skin_stream *skin, size_t count)
{
	if (!skin) return true;
	if (!skin->vertices || skin->count != count || !skin->joint_count ||
		skin->joint_count > CHUPA_JOINT_LIMIT) return false;
	for (size_t i = 0; i < count; i++)
	{
		const struct chupa_influence *v = &skin->vertices[i];
		float total = 0;
		for (int k = 0; k < 4; k++)
		{
			if (v->joint[k] >= skin->joint_count || !(v->weight[k] >= 0 && v->weight[k] <= 1))
				return false;
			total += v->weight[k];
		}
		if (fabsf(total-1.f) > .0001f) return false;
	}
	return true;
}

static bool finite_world(const float world[16])
{
	for (size_t i = 0; i < 16; i++)
		if (!isfinite(world[i])) return false;
	return true;
}

static bool valid_scene(const struct chupa_scene3 *scene)
{
	const struct chupa_mesh3 *mesh = &scene->mesh;
	size_t elements = scene->indices ? scene->index_count : mesh->count;
	if (!mesh->vertices || !mesh->count || mesh->count > mesh->capacity ||
		mesh->count > UINT32_MAX || mesh->count > SIZE_MAX / sizeof(*mesh->vertices) ||
		(scene->indices != NULL) != (scene->index_count != 0) || elements%3 ||
		elements > UINT32_MAX || elements > SIZE_MAX / sizeof(uint32_t) ||
		!scene->textures || !scene->texture_count || scene->texture_count > 1024 ||
		!scene->instances || !scene->instance_count || scene->instance_count > 65536 ||
		!scene->primitives || !scene->primitive_count || scene->primitive_count > 65536)
		return false;
	for (size_t element = 0; element < scene->index_count; element++)
		if (scene->indices[element] >= mesh->count) return false;
	for (size_t texture = 0; texture < scene->texture_count; texture++)
	{
		struct chupa_texture3 t = scene->textures[texture];
		if (!t.rgba || !t.width || !t.height || t.width > 16384 || t.height > 16384)
			return false;
		uint32_t extent = t.width > t.height ? t.width : t.height;
		if (t.levels > 15 || (t.levels && !(extent >> (t.levels-1)))) return false;
	}
	for (size_t i = 0; i < scene->primitive_count; i++)
	{
		const struct chupa_primitive3 *p = &scene->primitives[i];
		if (p->first > elements || p->count > elements-p->first ||
			!p->count || p->count%3 || p->material.texture >= scene->texture_count ||
			floorf(p->material.program) != p->material.program ||
			p->material.normal >= scene->texture_count || p->material.glow_mask >= scene->texture_count ||
			!(p->material.program >= 0 && p->material.program <= scene->streams[CHUPA_PROGRAMS].count) ||
			p->material.reflection >= scene->texture_count || p->material.specular >= scene->texture_count ||
			p->material.layers[0] >= scene->texture_count || p->material.layers[1] >= scene->texture_count ||
			p->material.lightmap >= scene->texture_count || p->material.emission >= scene->texture_count ||
			(unsigned)p->material.blend >= CHUPA_BLEND_COUNT)
			return false;
	}
	for (size_t instance = 0; instance < scene->instance_count; instance++)
		if (scene->instances[instance].primitive >= scene->primitive_count ||
			!finite_world(scene->instances[instance].world)) return false;
	return true;
}

static bool copy_world(struct chupa_submission3 *r, const struct chupa_scene3 *scene)
{
	for (size_t k = 0; k < CHUPA_STREAM_COUNT; k++)
	{
		struct chupa_stream_data3 stream = scene->streams[k];
		if (!stream.count) continue;
		if (!stream.data || stream.count > chupa_stream_limit[k]) return false;
		size_t bytes = stream.count * chupa_stream_width[k] * sizeof(float);
		r->streams[k].data = malloc(bytes);
		if (!r->streams[k].data) return false;
		memcpy(r->streams[k].data,stream.data,bytes);
		r->streams[k].count = stream.count;
	}
	const struct chupa_stream_data3 effects = r->streams[CHUPA_PARTICLES];
	for (size_t emitter=0; emitter<effects.count; emitter++)
	{
		const float *v = effects.data+12*emitter;
		if (!(v[9]>=1 && v[9]<=2048 && v[10]>=0 && v[10]+1<scene->texture_count))
			return false;
	}
	const struct chupa_stream_data3 programs = r->streams[CHUPA_PROGRAMS];
	for (size_t program=0; program<programs.count; program++)
	{
		const float *v = programs.data+CHUPA_PROGRAM_FLOATS*program;
		for (size_t j=0; j<4; j++)
			if (!(v[4+24*j]>=0 && v[4+24*j]<scene->texture_count))
				return false;
	}
	bool first = true;
	for (size_t i=0; i<scene->instance_count; i++)
	{
		const struct chupa_instance3 *instance = &scene->instances[i];
		const struct chupa_primitive3 *p = &scene->primitives[instance->primitive];
		if (p->material.surface.sky) continue;
		struct chupa_bounds3 box = chupa_world_bounds(p->bounds,instance->world);
		for (int j=0; j<3; j++)
		{
			if (first || box.min[j]<r->bounds.min[j]) r->bounds.min[j]=box.min[j];
			if (first || box.max[j]>r->bounds.max[j]) r->bounds.max[j]=box.max[j];
		}
		first=false;
	}
	return true;
}


void chupa_submission3_destroy(struct chupa_submission3 *r)
{
	if (!r) return;
	for (size_t k = 0; k < CHUPA_STREAM_COUNT; k++) free(r->streams[k].data);
	free(r->instances);
	free(r->primitives);
	free(r);
}

struct chupa_submission3 *chupa_submission3_create(const struct chupa_scene3 *scene,
	const struct chupa_skin_stream *skin)
{
	if (!scene || !valid_scene(scene) || !valid_skin(skin,scene->mesh.count)) return NULL;
	struct chupa_submission3 *r = calloc(1,sizeof(*r));
	if (!r) return NULL;
	size_t instances = scene->instance_count * sizeof(*r->instances);
	size_t primitives = scene->primitive_count * sizeof(*r->primitives);
	r->instances = malloc(instances);
	r->primitives = malloc(primitives);
	if (!r->instances || !r->primitives || !copy_world(r,scene))
	{
		chupa_submission3_destroy(r);
		return NULL;
	}
	r->joints = skin ? skin->joint_count : 0;
	r->instance_count = scene->instance_count;
	r->primitive_count = scene->primitive_count;
	memcpy(r->instances,scene->instances,instances);
	memcpy(r->primitives,scene->primitives,primitives);
	r->clear[0] = .08f;
	r->clear[1] = .12f;
	r->clear[2] = .19f;
	for (size_t i = 0; i < scene->primitive_count; i++)
	{
		const float *fog = scene->primitives[i].material.surface.fog;
		if (fog[5] > 0)
		{
			memcpy(r->clear,fog,sizeof(r->clear));
			break;
		}
	}
	return r;
}

static const float *zone_at(struct chupa_submission3 *r, struct chupa_vec3 eye)
{
	struct chupa_stream_data3 planes = r->streams[CHUPA_PLANES], zones = r->streams[CHUPA_ZONES];
	size_t node=0;
	for (int depth=0; depth<512 && node<planes.count; depth++)
	{
		const float *p = planes.data+node*6;
		float child = p[eye.x*p[0]+eye.y*p[1]+eye.z*p[2]>=p[3] ? 5 : 4];
		if (child<=-2 && -child-2<zones.count) return zones.data+8*(size_t)(-child-2);
		if (!(child>=0 && child<planes.count)) return NULL;
		node=(size_t)child;
	}
	return NULL;
}

static void update_zone(struct chupa_submission3 *r, struct chupa_vec3 eye, float elapsed)
{
	const float *zone = zone_at(r,eye);
	if (!zone) return;
	float blend = r->zoneSet ? 1.f-expf(-5.f*(elapsed-r->lastTime)) : 1.f;
	for (int i=0; i<6; i++) r->zone[i] += (zone[i]-r->zone[i])*blend;
	size_t index = (size_t)(zone-r->streams[CHUPA_ZONES].data)/8;
	if (index < r->streams[CHUPA_VOLUMES].count)
		memcpy(r->volume,r->streams[CHUPA_VOLUMES].data+index*10,sizeof(r->volume));
	r->zone[6]=zone[6];
	r->zone[7]=zone[7];
	r->zoneSet=true;
	r->lastTime=elapsed;
}

static void rotate_sky(const struct chupa_submission3 *r, float id, float elapsed, float world[16])
{
	struct chupa_stream_data3 keys = r->streams[CHUPA_SKY_ROTATION];
	if (keys.count<2 || keys.data[0]!=id) return;
	float frame=fmodf(elapsed*30.f,(float)(keys.count-1));
	size_t i=(size_t)frame;
	if (i+1>=keys.count) return;
	const float *a=keys.data+5*i+1;
	float q[4], length=0;
	for (int j=0;j<4;j++)
	{
		q[j]=a[j]+(frame-i)*(a[5+j]-a[j]);
		length+=q[j]*q[j];
	}
	if (!(length>1e-10f)) return;
	float x=q[0],y=q[1],z=q[2],w=q[3],s=2.f/length;
	float rotation[16]={1-s*(y*y+z*z),s*(x*y+w*z),s*(x*z-w*y),0,
		s*(x*y-w*z),1-s*(x*x+z*z),s*(y*z+w*x),0,
		s*(x*z+w*y),s*(y*z-w*x),1-s*(x*x+y*y),0,0,0,0,1};
	float result[16];
	chupa_matrix_product(rotation,world,result);
	memcpy(world,result,sizeof(result));
}

static struct chupa_lighting3 lighting(struct chupa_submission3 *r, struct chupa_vec3 eye, float elapsed)
{
	struct chupa_lighting3 result = {.eye={eye.x,eye.y,eye.z,0}};
	/* A bounded nearest-light list keeps fragment cost independent of level size. */
	float distances[16];
	size_t count=0;
	struct chupa_stream_data3 lights = r->streams[CHUPA_LIGHTS];
	for (size_t i=0;i<lights.count;i++)
	{
		const float *p=lights.data+i*8;
		float x=p[0]-eye.x,y=p[1]-eye.y,z=p[2]-eye.z;
		float d=x*x+y*y+z*z;
		size_t at=0;
		while (at<count && distances[at]<=d) at++;
		if (at==16) continue;
		if (count<16) count++;
		for (size_t j=count-1;j>at;j--)
		{
			distances[j]=distances[j-1];
			memcpy(result.points[j],result.points[j-1],sizeof(result.points[j]));
		}
		distances[at]=d;
		memcpy(result.points[at],p,sizeof(result.points[at]));
	}
	result.eye[3]=(float)count;
	if (!r->streams[CHUPA_PLANES].count) return result;
	/* Orthographic depth, Z in [0,1]. The sun is supplemental to baked light. */
	float angle=.7f+.08f*sinf(elapsed*.05f), pitch=asinf(.8f);
	result.sun[3]=.35f;
	for (int channel=0;channel<3;channel++) result.sunlight[channel]=1.f;
	struct chupa_stream_data3 suns = r->streams[CHUPA_SUNS];
	for (size_t sun=0;sun<suns.count;sun++)
	{
		const float *s=suns.data+7*sun;
		if (r->zoneSet && s[0]!=r->zone[6]) continue;
		angle=1.57079633f-s[1];
		pitch=s[2];
		memcpy(result.sunlight,s+3,3*sizeof(float));
		result.sun[3]=fminf(.6f,.2f*s[6]);
		break;
	}
	float x=cosf(angle), y=sinf(angle), z=sinf(pitch), h=cosf(pitch);
	float axis[3][3]={{-y,x,0},{-z*x,-z*y,h},{-h*x,-h*y,-z}};
	float center[3], extent=1;
	for (int j=0;j<3;j++)
	{
		center[j]=.5f*(r->bounds.min[j]+r->bounds.max[j]);
		extent=fmaxf(extent,r->bounds.max[j]-r->bounds.min[j]);
		result.sun[j]=-axis[2][j];
	}
	result.shadow[15]=1;
	result.shadow[14]=.5f;
	for (int row=0;row<3;row++)
		for (int column=0;column<3;column++)
		{
			float v=axis[row][column]*(row==2?.5f:1.f)/extent;
			result.shadow[4*column+row]=v;
			result.shadow[12+row]-=center[column]*v;
		}
	return result;
}

bool chupa_frame3_begin(struct chupa_frame3 *frame, struct chupa_submission3 *r,
	struct chupa_camera3 camera, float aspect, float elapsed,
	const struct chupa_draw_pose *poses, size_t count)
{
	if (!frame || !r || !isfinite(elapsed) || elapsed < 0 ||
		count != (poses ? r->instance_count : 0)) return false;
	for (size_t i = 0; i < count; i++)
	{
		if (poses[i].pose && (!r->joints || poses[i].pose->count != r->joints)) return false;
		if (poses[i].primitive && poses[i].primitive > r->primitive_count) return false;
		if (!poses[i].hidden && !finite_world(poses[i].world.m)) return false;
	}
	*frame = (struct chupa_frame3){.scene=r, .poses=poses, .elapsed=elapsed};
	if (!chupa_camera_matrix(camera,aspect,frame->matrix)) return false;
	if (elapsed < r->lastTime) r->zoneSet = false;
	update_zone(r,camera.eye,elapsed);
	frame->light = lighting(r,camera.eye,elapsed);
	memcpy(frame->clear,r->zoneSet && r->zone[5]>0 ? r->zone : r->clear,sizeof(frame->clear));
	memcpy(frame->volume,r->volume,sizeof(frame->volume));
	frame->pass = frame->light.sun[3]>0 ? CHUPA_PASS_SHADOW : CHUPA_PASS_SKY;
	return true;
}

bool chupa_frame3_shadow(struct chupa_frame3 *frame, struct chupa_packet3 *packet)
{
	const struct chupa_submission3 *r = frame->scene;
	if (frame->pass != CHUPA_PASS_SHADOW) return false;
	while (frame->next < r->instance_count)
	{
		size_t i = frame->next++;
		const struct chupa_instance3 *instance = &r->instances[i];
		const struct chupa_draw_pose *draw = frame->poses ? &frame->poses[i] : NULL;
		if (draw && draw->hidden) continue;
		size_t primitive = draw && draw->primitive ? draw->primitive - 1 : instance->primitive;
		const struct chupa_primitive3 *p = &r->primitives[primitive];
		if (p->material.surface.sky || p->material.blend != CHUPA_SOLID)
			continue;
		*packet = (struct chupa_packet3){.pass=CHUPA_PASS_SHADOW, .primitive=p,
			.pose=draw ? draw->pose : NULL};
		chupa_matrix_product(frame->light.shadow,draw ? draw->world.m : instance->world,packet->clip);
		return true;
	}
	frame->pass = CHUPA_PASS_SKY;
	frame->next = 0;
	return false;
}

bool chupa_frame3_color(struct chupa_frame3 *frame, struct chupa_packet3 *packet)
{
	static const float empty[CHUPA_PROGRAM_FLOATS] = {0};
	const struct chupa_submission3 *r = frame->scene;
	if (frame->pass == CHUPA_PASS_SHADOW) return false;
	for (;;)
	{
		if (frame->next == r->instance_count)
		{
			if (frame->pass == CHUPA_PASS_BLEND) return false;
			frame->pass++;
			frame->next = 0;
		}
		size_t i = frame->next++;
		const struct chupa_instance3 *instance = &r->instances[i];
		const struct chupa_draw_pose *draw = frame->poses ? &frame->poses[i] : NULL;
		if (draw && draw->hidden) continue;
		size_t primitive = draw && draw->primitive ? draw->primitive - 1 : instance->primitive;
		const struct chupa_primitive3 *p = &r->primitives[primitive];
		const struct chupa_material3 *mat = &p->material;
		bool sky = mat->surface.sky != 0;
		enum chupa_pass3 pass = sky ? CHUPA_PASS_SKY :
			(mat->blend == CHUPA_SOLID ? CHUPA_PASS_OPAQUE : CHUPA_PASS_BLEND);
		if (pass != frame->pass || (sky && r->zoneSet && r->zone[6] != mat->surface.sky))
			continue;
		float *world = packet->relative;
		memcpy(world,draw ? draw->world.m : instance->world,sizeof(packet->relative));
		if (sky)
		{
			rotate_sky(r,mat->surface.sky,frame->elapsed,world);
			memcpy(world+12,frame->light.eye,3*sizeof(float));
		}
		chupa_matrix_product(frame->matrix,world,packet->clip);
		packet->pose = draw ? draw->pose : NULL;
		/* Rest bounds are not conservative for deformed geometry. */
		if (!sky && !packet->pose && !chupa_bounds_visible(p->bounds,packet->clip)) continue;
		for (int j = 0; j < 3; j++) world[12+j] -= frame->light.eye[j];
		packet->pass = pass;
		packet->primitive = p;
		packet->surface = mat->surface;
		if (!sky && r->zoneSet) memcpy(packet->surface.fog,r->zone,sizeof(packet->surface.fog));
		packet->program = mat->program >= 1 ? r->streams[CHUPA_PROGRAMS].data +
			((size_t)mat->program-1)*CHUPA_PROGRAM_FLOATS : empty;
		if (!sky)
		{
			frame->stats.draws++;
			if (packet->pose) frame->stats.skinned_draws++;
			frame->stats.triangles += p->count/3;
		}
		return true;
	}
}

bool chupa_frame3_particle(struct chupa_frame3 *frame, float v[12], size_t *index)
{
	const struct chupa_submission3 *r = frame->scene;
	struct chupa_stream_data3 effects = r->streams[CHUPA_PARTICLES];
	while (frame->emitter < effects.count)
	{
		*index = frame->emitter++;
		memcpy(v,effects.data + *index*12,12*sizeof(float));
		if (v[11] > 0)
		{
			if (!r->zoneSet || v[11] != r->zone[7]) continue;
			memcpy(v,frame->light.eye,3*sizeof(float));
		}
		return true;
	}
	return false;
}
#endif
