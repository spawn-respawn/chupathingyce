#ifndef CHUPA_ANIMATION_POSE_H
#define CHUPA_ANIMATION_POSE_H

#include "quaternion_blend.h"
#include "../math/transform3.h"
#include "../math/matrix4.h"
#include <stdbool.h>
#include <stdint.h>

enum { CHUPA_JOINT_LIMIT = 60 };
struct chupa_local_pose
{
	struct chupa_vec3 translation;
	struct chupa_quaternion rotation;
	struct chupa_vec3 scale;
};
struct chupa_joint
{
	int parent; /* -1 for a root; otherwise an earlier joint. */
	struct chupa_local_pose rest;
	struct chupa_matrix4 inverse_bind;
};
struct chupa_key { float seconds; struct chupa_local_pose local; };
/* Channels can have different key times. Use either packed full-pose keys
 * or these three curves, not both. Empty channels inherit the rest value. */
enum chupa_channel { CHUPA_TRANSLATION, CHUPA_ROTATION, CHUPA_SCALE, CHUPA_CHANNELS };
struct chupa_curve_key { float seconds, value[4]; };
struct chupa_curve { const struct chupa_curve_key *keys; uint16_t count; bool step; };
struct chupa_track
{
	const struct chupa_key *keys;
	uint16_t count;
	struct chupa_curve curves[CHUPA_CHANNELS];
};
/* One track per joint. Empty tracks use rest; increasing times, in seconds. */
struct chupa_clip { const struct chupa_track *tracks; uint16_t count; float duration; };
struct chupa_rig { const struct chupa_joint *joints; uint16_t count; };
struct chupa_pose
{
	struct chupa_matrix4 model[CHUPA_JOINT_LIMIT];
	struct chupa_matrix4 skin[CHUPA_JOINT_LIMIT];
	uint16_t count;
};
struct chupa_player { const struct chupa_clip *clip; float seconds; bool loop; };

/* Validate immutable rig and clip data once before playback. */
bool chupa_clip_valid(struct chupa_rig rig, const struct chupa_clip *clip);
/* Interpolate in local space before traversing the hierarchy. A null clip selects rest.
 * Rotation curves use shortest-arc slerp. Full-pose keys and crossfades use
 * normalized shortest-hemisphere linear interpolation. No heap allocation. */
bool chupa_pose_sample(struct chupa_rig rig, struct chupa_player a, struct chupa_player b,
	float blend, struct chupa_pose *out);
/* entity world * animated joint model * socket offset, not the inverse-bind palette. */
bool chupa_pose_attachment(const struct chupa_pose *pose, uint16_t joint,
	const struct chupa_matrix4 *world, const struct chupa_matrix4 *offset, struct chupa_matrix4 *out);

#endif
