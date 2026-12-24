#ifdef CHUPA_BLOOD_ANIMATION
#include "pose.h"
#include <stddef.h>

extern bool chupa_blood_animation_clip_valid(const struct chupa_joint *, size_t,
    const struct chupa_clip *, size_t);
extern bool chupa_blood_animation_pose_sample(const struct chupa_joint *, size_t,
    const struct chupa_player *, const struct chupa_player *, float,
    struct chupa_pose *, size_t);
extern bool chupa_blood_animation_pose_attachment(const struct chupa_pose *, size_t,
    uint16_t, const struct chupa_matrix4 *, const struct chupa_matrix4 *,
    struct chupa_matrix4 *, size_t);

bool chupa_clip_valid(struct chupa_rig rig, const struct chupa_clip *clip)
{
    return chupa_blood_animation_clip_valid(rig.joints, rig.count,
        clip, clip ? 1 : 0);
}

bool chupa_pose_sample(struct chupa_rig rig, struct chupa_player a,
    struct chupa_player b, float blend, struct chupa_pose *out)
{
    if (!out) return false;
    return chupa_blood_animation_pose_sample(rig.joints, rig.count,
        &a, &b, blend, out, 1);
}

bool chupa_pose_attachment(const struct chupa_pose *pose, uint16_t joint,
    const struct chupa_matrix4 *world, const struct chupa_matrix4 *offset,
    struct chupa_matrix4 *out)
{
    if (!pose || !world || !offset || !out) return false;
    return chupa_blood_animation_pose_attachment(pose, 1, joint,
        world, offset, out, 1);
}

#else
#include "pose.h"
#include <math.h>

static bool finite_vec(struct chupa_vec3 v)
{
	return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

static float norm_squared(struct chupa_quaternion q)
{
	return q.x*q.x + q.y*q.y + q.z*q.z + q.w*q.w;
}

static bool valid_local(struct chupa_local_pose local)
{
	return finite_vec(local.translation) && finite_vec(local.scale) &&
		fabsf(norm_squared(local.rotation)-1.f) < .001f;
}

static bool curve_valid(const struct chupa_curve *curve, int channel, float duration)
{
	if (curve->count && !curve->keys)
		return false;
	for (int i = 0; i < curve->count; i++)
	{
		const struct chupa_curve_key *key = &curve->keys[i];
		if (!(key->seconds >= 0 && key->seconds <= duration) ||
			(i && key->seconds <= curve->keys[i-1].seconds))
			return false;
		const float *v = key->value;
		if (!isfinite(v[0]) || !isfinite(v[1]) || !isfinite(v[2]))
			return false;
		if (channel == CHUPA_ROTATION &&
			!(fabsf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]+v[3]*v[3]-1.f) < .001f))
			return false;
	}
	return true;
}

bool chupa_clip_valid(struct chupa_rig rig, const struct chupa_clip *clip)
{
	if (!rig.joints || !rig.count || rig.count > CHUPA_JOINT_LIMIT)
		return false;
	if (clip && (!clip->tracks || clip->count != rig.count || !isfinite(clip->duration) || clip->duration <= 0))
		return false;
	for (int i = 0; i < rig.count; i++)
	{
		const struct chupa_joint *joint = &rig.joints[i];
		if (joint->parent < -1 || joint->parent >= i || !valid_local(joint->rest))
			return false;
		for (int k = 0; k < 16; k++)
			if (!isfinite(joint->inverse_bind.m[k]))
				return false;
		if (!clip)
			continue;
		struct chupa_track track = clip->tracks[i];
		if (track.count && !track.keys)
			return false;
		for (int channel = 0; channel < CHUPA_CHANNELS; channel++)
			if ((track.count && track.curves[channel].count) ||
				!curve_valid(&track.curves[channel],channel,clip->duration))
				return false;
		for (int j = 0; j < track.count; j++)
		{
			float t = track.keys[j].seconds;
			if (!(t >= 0 && t <= clip->duration) || (j && t <= track.keys[j-1].seconds) ||
				!valid_local(track.keys[j].local))
				return false;
		}
	}
	return true;
}

static struct chupa_vec3 mix_vec(struct chupa_vec3 a, struct chupa_vec3 b, float t)
{
	return (struct chupa_vec3){a.x*(1-t)+b.x*t, a.y*(1-t)+b.y*t, a.z*(1-t)+b.z*t};
}

static struct chupa_local_pose mix_local(struct chupa_local_pose a, struct chupa_local_pose b, float t)
{
	struct chupa_quaternion q = chupa_quaternion_blend(a.rotation,b.rotation,t);
	float inv = 1.f / sqrtf(norm_squared(q));
	return (struct chupa_local_pose){mix_vec(a.translation,b.translation,t),
		{q.x*inv,q.y*inv,q.z*inv,q.w*inv}, mix_vec(a.scale,b.scale,t)};
}

static bool playback_time(struct chupa_player *player, uint16_t count)
{
	if (!player->clip)
		return true;
	float duration = player->clip->duration;
	if (!player->clip->tracks || player->clip->count != count || !isfinite(player->seconds) ||
		!isfinite(duration) || duration <= 0.f)
		return false;
	if (player->loop)
	{
		player->seconds = fmodf(player->seconds,duration);
		if (player->seconds < 0) player->seconds += duration;
	}
	return true;
}

static struct chupa_quaternion slerp(const float *a, const float *b, float t)
{
	float dot = a[0]*b[0]+a[1]*b[1]+a[2]*b[2]+a[3]*b[3];
	float sign = dot < 0 ? -1.f : 1.f;
	float left = 1-t, right = t;
	if (fabsf(dot) < .9995f)
	{
		float angle = acosf(fabsf(dot));
		left = sinf((1-t)*angle)/sinf(angle);
		right = sinf(t*angle)/sinf(angle);
	}
	right *= sign;
	struct chupa_quaternion q = {left*a[0]+right*b[0], left*a[1]+right*b[1],
		left*a[2]+right*b[2], left*a[3]+right*b[3]};
	float inv = 1.f/sqrtf(norm_squared(q));
	return (struct chupa_quaternion){q.x*inv,q.y*inv,q.z*inv,q.w*inv};
}

static void sample_curve(const struct chupa_curve *curve, int channel, float seconds,
	struct chupa_local_pose *local)
{
	if (!curve->count)
		return;
	const struct chupa_curve_key *keys = curve->keys;
	int lo = 0, hi = curve->count-1;
	if (seconds <= keys[lo].seconds) hi = lo;
	else if (seconds >= keys[hi].seconds) lo = hi;
	while (hi-lo > 1)
	{
		int mid = lo+(hi-lo)/2;
		if (seconds < keys[mid].seconds) hi = mid;
		else lo = mid;
	}
	float t = lo == hi || curve->step ? 0 : (seconds-keys[lo].seconds)/(keys[hi].seconds-keys[lo].seconds);
	const float *a = keys[lo].value, *b = keys[hi].value;
	if (channel == CHUPA_ROTATION)
		local->rotation = slerp(a,b,t);
	else
	{
		struct chupa_vec3 v = mix_vec((struct chupa_vec3){a[0],a[1],a[2]},
			(struct chupa_vec3){b[0],b[1],b[2]},t);
		if (channel == CHUPA_TRANSLATION) local->translation = v;
		else local->scale = v;
	}
}

static struct chupa_local_pose sample_track(struct chupa_player player, int index, struct chupa_local_pose rest)
{
	if (!player.clip)
		return rest;
	struct chupa_track track = player.clip->tracks[index];
	if (!track.count)
	{
		for (int channel = 0; channel < CHUPA_CHANNELS; channel++)
			sample_curve(&track.curves[channel],channel,player.seconds,&rest);
		return rest;
	}
	const struct chupa_key *keys = track.keys;
	int lo = 0, hi = track.count-1;
	float seconds = player.seconds;
	if (seconds <= keys[lo].seconds) return keys[lo].local;
	if (seconds >= keys[hi].seconds) return keys[hi].local;
	while (hi-lo > 1)
	{
		int mid = lo + (hi-lo)/2;
		if (seconds < keys[mid].seconds) hi = mid;
		else lo = mid;
	}
	float t = (seconds-keys[lo].seconds)/(keys[hi].seconds-keys[lo].seconds);
	return mix_local(keys[lo].local,keys[hi].local,t);
}

static struct chupa_matrix4 local_matrix(struct chupa_local_pose local)
{
	struct chupa_quaternion q = local.rotation;
	struct chupa_vec3 s = local.scale, p = local.translation;
	float x = q.x, y = q.y, z = q.z, w = q.w;
	return (struct chupa_matrix4){{
		s.x*(1-2*(y*y+z*z)), s.x*2*(x*y+w*z), s.x*2*(x*z-w*y), 0,
		s.y*2*(x*y-w*z), s.y*(1-2*(x*x+z*z)), s.y*2*(y*z+w*x), 0,
		s.z*2*(x*z+w*y), s.z*2*(y*z-w*x), s.z*(1-2*(x*x+y*y)), 0,
		p.x,p.y,p.z,1}};
}

bool chupa_pose_sample(struct chupa_rig rig, struct chupa_player a, struct chupa_player b,
	float blend, struct chupa_pose *out)
{
	if (!out || !rig.joints || !rig.count || rig.count > CHUPA_JOINT_LIMIT ||
		!(blend >= 0 && blend <= 1) || !playback_time(&a,rig.count) || !playback_time(&b,rig.count))
		return false;
	out->count = 0;
	for (int i = 0; i < rig.count; i++)
	{
		const struct chupa_joint *joint = &rig.joints[i];
		if (joint->parent < -1 || joint->parent >= i)
			return false;
		struct chupa_local_pose first = sample_track(a,i,joint->rest);
		struct chupa_local_pose second = sample_track(b,i,joint->rest);
		struct chupa_matrix4 local = local_matrix(mix_local(first,second,blend));
		if (joint->parent < 0)
			out->model[i] = local;
		else
			chupa_matrix_product(out->model[joint->parent].m,local.m,out->model[i].m);
		chupa_matrix_product(out->model[i].m,joint->inverse_bind.m,out->skin[i].m);
	}
	out->count = rig.count;
	return true;
}

bool chupa_pose_attachment(const struct chupa_pose *pose, uint16_t joint,
	const struct chupa_matrix4 *world, const struct chupa_matrix4 *offset, struct chupa_matrix4 *out)
{
	if (!pose || joint >= pose->count || joint >= CHUPA_JOINT_LIMIT || !world || !offset || !out)
		return false;
	struct chupa_matrix4 model, result;
	chupa_matrix_product(world->m,pose->model[joint].m,model.m);
	chupa_matrix_product(model.m,offset->m,result.m);
	*out = result;
	return true;
}
#endif
