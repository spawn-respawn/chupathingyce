#ifndef CHUPA_GLB_H
#define CHUPA_GLB_H

#include "../render/renderer3.h"

struct chupa_glb_motion;
struct chupa_asset_source;

/* Optional host adapter for static, self-contained glTF 2 binary scenes.
 * On success the caller owns out; on failure out is empty and the returned
 * string is a static error description. Pass an empty output. */
const char *chupa_glb_load(const char *path, struct chupa_scene3 *out);
/* Read one complete GLB from a bounded catalog range. The source remains
 * caller-owned and may be released as soon as this function returns. */
const char *chupa_glb_source(const struct chupa_asset_source *source, uint64_t offset, size_t bytes,
    struct chupa_scene3 *out, struct chupa_glb_motion *motion);
/* Borrow verified file bytes only for the duration of import. */
const char *chupa_glb_memory(const void *source, size_t bytes, struct chupa_scene3 *out,
    struct chupa_glb_motion *motion);
/* Optional embedded image/ktx2 decoder. On success transfer one malloc'd
 * packed RGBA chain to the scene and debit every level from remaining_pixels.
 * No external paths are resolved. */
typedef bool chupa_glb_ktx2(uint32_t image, const void *bytes, size_t size,
    size_t *remaining_pixels, struct chupa_texture3 *out);
const char *chupa_glb_memory_images(const void *source, size_t bytes, struct chupa_scene3 *out,
    struct chupa_glb_motion *motion, chupa_glb_ktx2 *decode);
const char *chupa_glb_load_images(const char *path, struct chupa_scene3 *out,
    struct chupa_glb_motion *motion, chupa_glb_ktx2 *decode);
void chupa_glb_free(struct chupa_scene3 *scene);

/* Optional animation output. All arrays survive parser teardown. A rigid
 * asset has a zero joint count. Each binding parallels one scene instance. */
struct chupa_glb_binding
{
	bool skinned;
	int parent;
	struct chupa_matrix4 local;
};
struct chupa_glb_motion
{
	struct chupa_joint joints[CHUPA_JOINT_LIMIT];
	uint16_t joint_count;
	struct chupa_clip *clips;
	size_t clip_count;
	struct chupa_influence *weights;
	struct chupa_glb_binding *bindings;
	size_t binding_count;
};

const char *chupa_glb_load_motion(const char *path, struct chupa_scene3 *out, struct chupa_glb_motion *motion);
void chupa_glb_motion_free(struct chupa_glb_motion *motion);
/* Supply binding_count draw records and keep pose alive through submission. */
bool chupa_glb_sample(const struct chupa_glb_motion *motion, size_t clip, float seconds,
	struct chupa_pose *pose, struct chupa_draw_pose *draws);

#endif
