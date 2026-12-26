#ifndef CHUPA_RENDER_SUBMISSION3_H
#define CHUPA_RENDER_SUBMISSION3_H

#include "renderer3.h"

/* Upload geometry, optional global uint32 indices, influences and textures separately.
 * Creation validates the upload and copies all remaining scene data. No device or
 * window is required. One submission per view (zone transitions retain history). */
struct chupa_submission3;
struct chupa_submission3 *chupa_submission3_create(const struct chupa_scene3 *scene,
	const struct chupa_skin_stream *skin);
void chupa_submission3_destroy(struct chupa_submission3 *submission);

struct chupa_lighting3
{
	float shadow[16], eye[4], sun[4], sunlight[4], points[16][8];
};

enum chupa_pass3 { CHUPA_PASS_SHADOW, CHUPA_PASS_SKY, CHUPA_PASS_OPAQUE, CHUPA_PASS_BLEND };
struct chupa_packet3
{
	enum chupa_pass3 pass;
	const struct chupa_primitive3 *primitive;
	const struct chupa_pose *pose;
	const float *program;
	float clip[16], relative[16];
	struct chupa_surface3 surface;
};

struct chupa_frame3
{
	float matrix[16], clear[3], volume[10];
	struct chupa_lighting3 light;
	struct chupa_render_stats stats;
	/* Private iteration state. */
	const struct chupa_submission3 *scene;
	const struct chupa_draw_pose *poses;
	float elapsed;
	size_t next, emitter;
	enum chupa_pass3 pass;
};

/* Poses and palettes are borrowed through iteration. Drain shadow (if sun.w > 0),
 * then color, then particles. Stats exclude sky, shadows and particles. Packets
 * borrow scene data. Begin the next frame only after finishing this one.
 * Upload matrices and visible overrides must be finite. Hidden overrides may
 * leave their world matrix unused; neither pass reads it. */
bool chupa_frame3_begin(struct chupa_frame3 *frame, struct chupa_submission3 *scene,
	struct chupa_camera3 camera, float aspect, float elapsed,
	const struct chupa_draw_pose *poses, size_t count);
bool chupa_frame3_shadow(struct chupa_frame3 *frame, struct chupa_packet3 *packet);
bool chupa_frame3_color(struct chupa_frame3 *frame, struct chupa_packet3 *packet);
bool chupa_frame3_particle(struct chupa_frame3 *frame, float emitter[12], size_t *index);

#endif
