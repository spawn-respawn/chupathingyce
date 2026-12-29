#ifndef CHUPA_RENDER_RENDERER3_H
#define CHUPA_RENDER_RENDERER3_H

#include "static_scene.h"
#include "../animation/pose.h"

struct chupa_host;
struct chupa_renderer3;
struct chupa_render_stats { size_t draws, triangles, skinned_draws; };

/* One influence record per mesh vertex, including rigid ranges. Joint indices
 * must be in range even for zero-weight slots. Weights sum to one. */
struct chupa_influence { uint8_t joint[4]; float weight[4]; };
struct chupa_skin_stream
{
	const struct chupa_influence *vertices;
	size_t count;
	uint16_t joint_count;
};

/* Per-frame overrides in scene instance order. Null pose means rigid.
 * Hidden overrides suppress both color and shadow draws.
 * World matrices and palettes are borrowed only for the duration of draw. */
struct chupa_draw_pose { struct chupa_matrix4 world; const struct chupa_pose *pose; uint32_t primitive; bool hidden; };
struct chupa_renderer3 *chupa_renderer3_skinned(struct chupa_host *host,
	const struct chupa_scene3 *scene, struct chupa_skin_stream stream, bool readback);
bool chupa_renderer3_draw_poses(struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
	const struct chupa_draw_pose *poses, size_t count, uint8_t *probe);

/* Copies all geometry, sRGB textures and instance records. Bounds are local. */
struct chupa_renderer3 *chupa_renderer3_scene(struct chupa_host *host,
	const struct chupa_scene3 *scene, bool readback);
struct chupa_render_stats chupa_renderer3_stats(struct chupa_renderer3 *renderer);

/* Copies a two-sided triangle list and tightly packed RGBA8 texture at creation.
 * Close before destroying the host. Readback mode allows synchronous pixel tests. */
struct chupa_renderer3 *chupa_renderer3_open(struct chupa_host *host, const struct chupa_mesh3 *mesh,
	struct chupa_texture3 texture, bool readback);
enum { CHUPA_PROBE_WIDTH = 64 };
/* Optional probe receives the central horizontal strip in BGRA8 byte order. */
bool chupa_renderer3_draw(struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
	uint8_t *probe);
/* Use simulation time rather than the host clock for surface and world effects. */
bool chupa_renderer3_draw_at(struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
	float seconds, const struct chupa_draw_pose *poses, size_t count);
bool chupa_renderer3_capture_poses(struct chupa_renderer3 *renderer, struct chupa_camera3 camera,
    const struct chupa_draw_pose *poses, size_t count, const char *path);
/* Synchronous full-frame BMP for a fresh readback-enabled scene at t=0. */
bool chupa_renderer3_capture(struct chupa_renderer3 *renderer, struct chupa_camera3 camera, const char *path);
void chupa_renderer3_close(struct chupa_renderer3 *renderer);

#endif
