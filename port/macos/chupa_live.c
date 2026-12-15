/* Opt-in, single-player view on the existing SDL window. The game owns input,
 * simulation, the fallback OpenGL frame and the window for its entire lifetime. */
#include "../../engine/platform/glb.h"
#include <math.h>
#include <SDL3/SDL.h>

extern SDL_Window *platform_sdl_window(void);
struct chupa_host { SDL_Window *window; };
SDL_Window *chupa_host_window(struct chupa_host *host) { return host->window; }

static struct chupa_renderer3 *renderer;
static struct chupa_host host;
static bool failed, opening;
static struct chupa_draw_pose *draws;
static size_t draw_count, slot_count, vehicle_count;
static struct vehicle_slot { int tag; size_t first, count, base, joints; } slots[256];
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
	const struct chupa_stream_data3 bindings = scene->streams[CHUPA_BINDINGS];
	if (!bindings.count) return true;
	if (bindings.count > SDL_arraysize(slots)) return SDL_SetError("Too many live bindings");
	draws = SDL_calloc(scene->instance_count,sizeof(*draws));
	if (!draws) return false;
	draw_count = scene->instance_count;
	for (size_t i = 0; i < draw_count; i++)
		SDL_memcpy(draws[i].world.m,scene->instances[i].world,sizeof(draws[i].world.m));
	size_t end = 0;
	for (size_t i = 0; i < bindings.count; i++)
	{
		const float *v = bindings.data + 3*i;
		/* GLB stream values are finite and bounded to +/- one million. */
		if (v[0] < 0 || v[0] > 65535 || v[1] < end || v[2] < 1 ||
			v[1]+v[2] > draw_count || floorf(v[0]) != v[0] ||
			floorf(v[1]) != v[1] || floorf(v[2]) != v[2])
			return SDL_SetError("Invalid live instance range");
		slots[i] = (struct vehicle_slot){.tag=(int)v[0], .first=(size_t)v[1], .count=(size_t)v[2]};
		end = slots[i].first + slots[i].count;
	}
	slot_count = bindings.count;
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
			if (slots[j].tag != (int)v[0]) continue;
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
			renderer = chupa_renderer3_scene(&host,&scene,false);
		else if (bind_rigs(&scene,&motion))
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
	vehicle_count = posed_count = 0;
	for (size_t i = 0; i < slot_count; i++)
		for (size_t j = 0; j < slots[i].count; j++)
			draws[slots[i].first+j].hidden = true;
	return 1;
}

void chupa_live_vehicle(int tag, float x, float y, float z, float a, float b, float c,
	float u, float v, float w, float scale, const float nodes[][16], int count)
{
	/* glTF local axes are forward, up, -left. In world space swap X and Y. */
	const float m[16] = {
		b*scale,a*scale,c*scale,0, v*scale,u*scale,w*scale,0,
		(u*c-w*a)*scale,(w*b-v*c)*scale,(v*a-u*b)*scale,0,
		y*3.048f,x*3.048f,z*3.048f,1};
	for (size_t i = 0; i < slot_count; i++)
	{
		struct vehicle_slot slot = slots[i];
		if (slot.tag != tag || !draws[slot.first].hidden) continue;
		struct chupa_pose *pose = NULL;
		if (poses && count > 0 && (size_t)count == slot.joints)
		{
			pose = &poses[i];
			for (size_t j = 0; j < slot.joints; j++)
			{
				size_t k = slot.base+j;
				chupa_matrix_product(nodes[j],inverse[k].m,pose->skin[k].m);
			}
			posed_count++;
		}
		/* Joint transforms already include orientation and scale. */
		const float origin[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, m[12],m[13],m[14],1};
		for (size_t j = 0; j < slot.count; j++)
		{
			struct chupa_draw_pose *draw = &draws[slot.first+j];
			draw->pose = pose;
			SDL_memcpy(draw->world.m,pose ? origin : m,sizeof(m));
			draw->hidden = false;
		}
		vehicle_count++;
		return;
	}
}

/* A successful draw queues presentation; only failures need a legacy frame. */
int chupa_live_view(float x, float y, float z,
	float i, float j, float k, float fov, float near_z, float far_z, int tick)
{
	/* The level exporter swaps X/Y and converts world units to metres. */
	struct chupa_camera3 camera = {{y*3.048f,x*3.048f,z*3.048f},atan2f(i,j),atan2f(k,hypotf(i,j)),
		fov,fmaxf(.01f,near_z*3.048f),far_z*3.048f};
	if (!chupa_renderer3_draw_at(renderer,camera,fmaxf(0,tick/30.f),draws,draw_count))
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
			tick,camera.eye.x,camera.eye.y,camera.eye.z,stats.draws,vehicle_count,posed_count,stats.skinned_draws);
	}
	return 1;
}
