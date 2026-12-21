/* Synchronous render-only ray batches; no state survives end(). */
#ifndef PLASMA_COLLISION_H
#define PLASMA_COLLISION_H
#include <stdint.h>
union real_point3d;
union real_vector3d;
struct collision_model_instance;
enum { PLASMA_COLLISION_RAYS = 1536, PLASMA_COLLISION_WORDS = PLASMA_COLLISION_RAYS / 32 };
void plasma_collision_begin(uint32_t flags, union real_point3d const *point, int32_t ignore);
float plasma_collision_depth(uint32_t flags, union real_point3d const *point,
	union real_vector3d const *vector, int32_t ignore);
void plasma_collision_end(void);
void plasma_collision_depths(uint32_t flags, union real_point3d const *point,
	union real_vector3d const *vectors, int count, int32_t ignore, float *depths);
/* Internal model-major phase; all state and borrowed pointers are synchronous. */
void plasma_collision_model_depths(struct collision_model_instance const *instance,
	union real_point3d const *point, union real_vector3d const *vectors, int count,
	unsigned int const *pending, float *depths);
/* Value-only snapshots are bounded and reset with the occlusion fields. */
enum { PLASMA_COLLISION_SCENE_BYTES = 64 * 1024 };
struct plasma_collision_scene
{
	unsigned char bytes[PLASMA_COLLISION_SCENE_BYTES];
	uint32_t revision;
	int size;
};
uint32_t plasma_collision_scene_revision(struct plasma_collision_scene *scene,
	union real_point3d const *point, float extent, int vehicles);
#endif
