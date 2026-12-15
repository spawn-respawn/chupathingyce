/* Opt-in, single-player view on the existing SDL window. The game owns input,
 * simulation, the fallback OpenGL frame and the window for its entire lifetime. */
#include "../../engine/platform/glb.h"
#include "../../engine/entities/snapshot.h"
#ifdef CHUPA_SHELL
#include "../../games/halo_chupa/chupa_library.h"
#endif
#include <math.h>
#include <SDL3/SDL.h>

extern SDL_Window *platform_sdl_window(void);
struct chupa_host { SDL_Window *window; };
SDL_Window *chupa_host_window(struct chupa_host *host) { return host->window; }

static struct chupa_renderer3 *renderer;
static struct chupa_host host;
static bool failed, opening;
static struct chupa_draw_pose *draws;
static size_t draw_count, slot_count;
static uint32_t entity_count;
static struct chupa_entity_binding bindings[CHUPA_ENTITY_BATCH_LIMIT];
static struct chupa_entity_snapshot entities[CHUPA_ENTITY_BATCH_LIMIT];
static uint32_t joint_counts[CHUPA_ENTITY_BATCH_LIMIT];
static struct instance_slot { size_t first, count, base, joints; } slots[CHUPA_ENTITY_BATCH_LIMIT];
static struct chupa_pose *poses;
static struct chupa_matrix4 inverse[CHUPA_JOINT_LIMIT];
static size_t posed_count;

void chupa_live_close(void)
{
	if (renderer) chupa_renderer3_close(renderer);
	renderer = NULL;
	host.window = NULL;
	SDL_free(poses);
	poses = NULL;
	SDL_free(draws);
	draws = NULL;
	draw_count = slot_count = 0;
}

static bool bind_slots(const struct chupa_scene3 *scene)
{
	const struct chupa_stream_data3 stream = scene->streams[CHUPA_BINDINGS];
	if (!stream.count) return true;
	if (stream.count > SDL_arraysize(slots)) return SDL_SetError("Too many live bindings");
	draws = SDL_calloc(scene->instance_count,sizeof(*draws));
	if (!draws) return false;
	draw_count = scene->instance_count;
	for (size_t i = 0; i < draw_count; i++)
		SDL_memcpy(draws[i].world.m,scene->instances[i].world,sizeof(draws[i].world.m));
	size_t end = 0;
	for (size_t i = 0; i < stream.count; i++)
	{
		const float *v = stream.data + 3*i;
		/* GLB stream values are finite and bounded to +/- one million. */
		if (v[0] < 0 || v[0] > 65535 || v[1] < end || v[2] < 1 ||
			v[1]+v[2] > draw_count || floorf(v[0]) != v[0] ||
			floorf(v[1]) != v[1] || floorf(v[2]) != v[2])
			return SDL_SetError("Invalid live instance range");
		bindings[i] = (struct chupa_entity_binding){.definition=(uint32_t)v[0]};
		slots[i] = (struct instance_slot){.first=(size_t)v[1], .count=(size_t)v[2]};
		end = slots[i].first + slots[i].count;
	}
	slot_count = stream.count;
	return true;
}

static bool bind_rigs(const struct chupa_scene3 *scene, const struct chupa_glb_motion *motion)
{
	const struct chupa_stream_data3 rigs = scene->streams[CHUPA_RIGS];
	if (!rigs.count || !slot_count || !motion->joint_count) return SDL_SetError("Missing live rig");
	poses = SDL_calloc(slot_count,sizeof(*poses));
	if (!poses) return false;
	size_t end = 0;
	for (size_t i = 0; i < rigs.count; i++)
	{
		const float *v = rigs.data + 3*i;
		if (v[0] < 0 || v[0] > 65535 || floorf(v[0]) != v[0] || v[1] != end ||
			v[2] < 1 || floorf(v[2]) != v[2] || v[2] > motion->joint_count-end)
			return SDL_SetError("Invalid live joint range");
		for (size_t j = 0; j < slot_count; j++)
		{
			if (bindings[j].definition != (uint32_t)v[0]) continue;
			if (slots[j].joints) return SDL_SetError("Duplicate live rig");
			slots[j].base = end;
			slots[j].joints = (size_t)v[2];
			poses[j].count = motion->joint_count;
		}
		end += (size_t)v[2];
	}
	if (end != motion->joint_count) return SDL_SetError("Incomplete live palette");
	for (size_t j = 0; j < slot_count; j++)
	{
		if (!slots[j].joints) return SDL_SetError("Missing slot rig");
		for (size_t k = 0; k < slots[j].count; k++)
			if (!motion->bindings[slots[j].first+k].skinned) return SDL_SetError("Rigid live primitive");
	}
	for (size_t i = 0; i < end; i++) inverse[i] = motion->joints[i].inverse_bind;
	return true;
}

static bool definitions_match(void)
{
#ifdef CHUPA_SHELL
	for (size_t i = 0; i < slot_count; i++)
	{
		struct chupa_object_info object;
		struct chupa_rig_info rig;
		if (!chupa_object_info(bindings[i].definition,&object) ||
			!chupa_rig_info(object.model,&rig) || rig.kind != CHUPA_MODEL_RIG ||
			(slots[i].joints && slots[i].joints != rig.joints))
			return SDL_SetError("Live binding does not match converted object %u",bindings[i].definition);
	}
#endif
	return true;
}

static bool open_level(const char *root, const char *map)
{
	char path[4096];
	int length = SDL_snprintf(path,sizeof(path),"%s/%s-00.glb",root,map);
	if (length < 0 || (size_t)length >= sizeof(path)) return SDL_SetError("Level path too long");
	struct chupa_scene3 scene;
	struct chupa_glb_motion motion;
	const char *error = chupa_glb_load_motion(path,&scene,&motion);
	if (error) return SDL_SetError("%s: %s",path,error);
	host.window = platform_sdl_window();
	if (host.window && bind_slots(&scene))
	{
		if (!motion.joint_count && !scene.streams[CHUPA_RIGS].count)
		{
			if (definitions_match()) renderer = chupa_renderer3_scene(&host,&scene,false);
		}
		else if (bind_rigs(&scene,&motion) && definitions_match())
		{
			struct chupa_skin_stream skin = {motion.weights,scene.mesh.count,motion.joint_count};
			renderer = chupa_renderer3_skinned(&host,&scene,skin,false);
		}
	}
	chupa_glb_motion_free(&motion);
	chupa_glb_free(&scene);
	return renderer != NULL;
}

int chupa_live_begin(const char *map)
{
	const char *root = SDL_getenv("CHUPA_LIVE_LEVELS");
	if (failed || !root || !*root) return 0;
	if (!map || SDL_strcasecmp(map,"bloodgulch"))
	{
		chupa_live_close();
		return 0;
	}
	if (host.window != platform_sdl_window()) chupa_live_close();
	opening = !renderer;
	if (opening && !open_level(root,"bloodgulch"))
	{
		SDL_Log("Chupa live disabled: %s",SDL_GetError());
		chupa_live_close();
		failed = true;
		return 0;
	}
	entity_count = 0;
	posed_count = 0;
	for (size_t i = 0; i < slot_count; i++)
		for (size_t j = 0; j < slots[i].count; j++)
			draws[slots[i].first+j].hidden = true;
	return 1;
}

/* Copy the snapshot and its optional pose before the game reuses its storage. */
void chupa_live_entity(const struct chupa_entity_snapshot *entity, const float nodes[][16], uint32_t count)
{
	if (entity_count >= slot_count || count > CHUPA_JOINT_LIMIT || (count && !nodes))
	{
		entity_count = (uint32_t)slot_count+1; /* Reject the entire frame, never a partial scene. */
		return;
	}
	uint32_t source = entity_count++;
	entities[source] = *entity;
	joint_counts[source] = count;
	if (poses && count) SDL_memcpy(poses[source].model,nodes,count*sizeof(*nodes));
}

static bool apply_entities(void)
{
	if (!chupa_entity_bind(bindings,(uint32_t)slot_count,entities,entity_count))
		return SDL_SetError("Invalid or unbound live entity frame");
	for (size_t i = 0; i < slot_count; i++)
	{
		if (!bindings[i].source) continue;
		uint32_t source = bindings[i].source-1;
		const float *m = entities[source].world;
		struct instance_slot slot = slots[i];
		struct chupa_pose *pose = NULL;
		if (poses && joint_counts[source] == slot.joints)
		{
			pose = &poses[source];
			for (size_t j = 0; j < slot.joints; j++)
			{
				size_t k = slot.base+j;
				chupa_matrix_product(pose->model[j].m,inverse[k].m,pose->skin[k].m);
				for (size_t n = 0; n < 16; n++)
					if (!isfinite(pose->skin[k].m[n])) return SDL_SetError("Invalid live joint");
			}
			posed_count++;
		}
		/* Joint transforms already include orientation and scale. */
		const float origin[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, m[12],m[13],m[14],1};
		for (size_t j = 0; j < slot.count; j++)
		{
			struct chupa_draw_pose *draw = &draws[slot.first+j];
			draw->pose = pose;
			SDL_memcpy(draw->world.m,pose ? origin : m,sizeof(draw->world.m));
			draw->hidden = false;
		}
	}
	return true;
}

/* A successful draw queues presentation; only failures need a legacy frame. */
int chupa_live_view(float x, float y, float z,
	float i, float j, float k, float fov, float near_z, float far_z, int tick)
{
	/* The level exporter swaps X/Y and converts world units to metres. */
	struct chupa_camera3 camera = {{y*3.048f,x*3.048f,z*3.048f},atan2f(i,j),atan2f(k,hypotf(i,j)),
		fov,fmaxf(.01f,near_z*3.048f),far_z*3.048f};
	if (!apply_entities() || !chupa_renderer3_draw_at(renderer,camera,fmaxf(0,tick/30.f),draws,draw_count))
	{
		SDL_Log("Chupa live disabled: %s",SDL_GetError());
		chupa_live_close();
		failed = true;
		return 0;
	}
	if (opening || SDL_getenv("CHUPA_LIVE_TRACE"))
	{
		struct chupa_render_stats stats = chupa_renderer3_stats(renderer);
		SDL_Log("Chupa live: bloodgulch tick=%d eye=%.3f,%.3f,%.3f draws=%zu vehicles=%zu posed=%zu skinned=%zu",
			tick,camera.eye.x,camera.eye.y,camera.eye.z,stats.draws,(size_t)entity_count,posed_count,stats.skinned_draws);
	}
	return 1;
}
