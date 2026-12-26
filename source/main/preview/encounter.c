#include "encounter.h"
#include "../../serialization/json_lookup.h"
#ifdef CHUPA_BLOOD_SIMULATION
#include "../../simulation/blood_abi.h"
#include <string.h>
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct bsp_point point;

#ifndef CHUPA_BLOOD_SIMULATION
/* The JSON cursor is not NUL terminated. Isolate one numeric token for strtod. */
static bool scalar(struct json *j, double *out)
{
    skip_space(j);
    const char *start = j->at;
    if (!json_skip(j,0)) return false;
    size_t n = (size_t)(j->at-start);
    char token[64], *end;
    if (!n || n >= sizeof(token)) return false;
    memcpy(token,start,n);
    token[n] = 0;
    *out = strtod(token,&end);
    return end == token+n && isfinite(*out) && fabs(*out) <= 100000;
}

static bool positive(struct json obj, const char *key, double *out)
{
    struct json cursor;
    return chupa_json_member(obj,key,&cursor) && scalar(&cursor,out) && *out > 0;
}

static bool position(struct json obj, point *out)
{
    struct json j;
    return chupa_json_member(obj,"position",&j) && take(&j,'[') && scalar(&j,&out->x) &&
        take(&j,',') && scalar(&j,&out->y) && take(&j,',') && scalar(&j,&out->z) && take(&j,']');
}

static bool definitions(struct encounter *e, struct json root)
{
    struct json cursor = root, pickup, target, projectile, a, b;
    long long version, spawn, rounds;
    char ref[512], id[512];
    double rate;
    if (!json_skip(&cursor,0)) return false;
    skip_space(&cursor);
    if (cursor.at != cursor.end || !chupa_json_member(root,"version",&a) || !json_integer(&a,1,1,&version) ||
        !chupa_json_member(root,"spawn",&a) || !json_integer(&a,0,65535,&spawn) ||
        !chupa_json_member(root,"pickup",&pickup) || !chupa_json_member(root,"target",&target) ||
        !chupa_json_member(root,"projectile",&projectile)) return false;
    if (!position(pickup,&e->pickup) || !position(target,&e->target) ||
        !chupa_json_member(pickup,"projectile",&a) || !json_string(&a,ref,sizeof(ref)) ||
        !chupa_json_member(projectile,"id",&b) || !json_string(&b,id,sizeof(id)) || !*id || strcmp(id,ref) ||
        !chupa_json_member(pickup,"rounds",&a) || !json_integer(&a,1,65535,&rounds) ||
        !positive(pickup,"rate",&rate) || rate < .01 || rate > 60) return false;
    e->spawn = (unsigned)spawn;
    e->rounds = (unsigned)rounds;
    e->interval = (unsigned)ceil(60/rate);
    return positive(projectile,"damage",&e->damage) && positive(projectile,"range",&e->range) &&
        positive(projectile,"speed_per_tick",&e->speed) && e->speed >= e->range/256 &&
        positive(target,"radius",&e->radius) && positive(target,"height",&e->height) &&
        positive(target,"health",&e->health) && positive(target,"shield",&e->shield);
}

#endif

bool encounter_load(struct encounter *e, const unsigned char *data, size_t size, const struct chupa_scene3 *scene)
{
    struct chupa_stream_data3 slots = scene->streams[CHUPA_BINDINGS];
    if (e->active || slots.count != 3) return false;
#ifdef CHUPA_BLOOD_SIMULATION
    struct chupa_blood_sim_encounter parsed = chupa_blood_sim_load_encounter(data, size);
    if (!parsed.active) return false;
    e->equipped = parsed.equipped;
    e->spawn = parsed.spawn;
    e->rounds = parsed.rounds;
    e->delay = parsed.delay;
    e->interval = parsed.interval;
    e->pickup = (point){parsed.pickup.x, parsed.pickup.y, parsed.pickup.z};
    e->target = (point){parsed.target.x, parsed.target.y, parsed.target.z};
    e->radius = parsed.radius;
    e->height = parsed.height;
    e->health = parsed.health;
    e->shield = parsed.shield;
    e->speed = parsed.speed;
    e->range = parsed.range;
    e->damage = parsed.damage;
#else
    const char *bytes = (const char *)data;
    if (!definitions(e,(struct json){bytes,bytes+size})) return false;
#endif
    e->count = scene->instance_count;
    size_t end = 0;
    for (unsigned i=0; i<3; i++) {
        const float *slot = slots.data+3*i;
        if (slot[0] != i+1 || !(slot[1] >= end && slot[2] >= 1 && slot[1]+slot[2] <= e->count) ||
            floorf(slot[1]) != slot[1] || floorf(slot[2]) != slot[2]) return false;
        e->first[i] = (size_t)slot[1];
        e->length[i] = (size_t)slot[2];
        end = e->first[i]+e->length[i];
    }
    e->poses = calloc(e->count,sizeof(*e->poses));
    if (!e->poses) return false;
    for (size_t i=0; i<e->count; i++)
        memcpy(e->poses[i].world.m,scene->instances[i].world,sizeof(e->poses[i].world.m));
    e->active = true;
    return true;
}

#ifndef CHUPA_BLOOD_SIMULATION
/* Clip the game projectile to the target's upright cylinder, including its caps. */
static double target_entry(const struct encounter *e, point origin, point direction)
{
    double x = origin.x-e->target.x, y = origin.y-e->target.y, z = origin.z-e->target.z;
    double a = direction.x*direction.x+direction.y*direction.y;
    double b = x*direction.x+y*direction.y, c = x*x+y*y-e->radius*e->radius;
    double lo = 0, hi = e->range;
    if (a > 1e-12) {
        double disc = b*b-a*c;
        if (disc < 0) return INFINITY;
        lo = fmax(lo,(-b-sqrt(disc))/a);
        hi = fmin(hi,(-b+sqrt(disc))/a);
    } else if (c > 0) return INFINITY;
    if (fabs(direction.z) > 1e-12) {
        double bottom = -z/direction.z, top = (e->height-z)/direction.z;
        lo = fmax(lo,fmin(bottom,top));
        hi = fmin(hi,fmax(bottom,top));
    } else if (z < 0 || z > e->height) return INFINITY;
    return lo <= hi ? lo : INFINITY;
}
#endif

#ifdef CHUPA_BLOOD_SIMULATION
static struct chupa_blood_sim_encounter blood_encounter(const struct encounter *e)
{
    return (struct chupa_blood_sim_encounter){
        .active = e->active, .equipped = e->equipped, .spawn = e->spawn,
        .rounds = e->rounds, .delay = e->delay, .interval = e->interval,
        .pickup = {e->pickup.x, e->pickup.y, e->pickup.z},
        .target = {e->target.x, e->target.y, e->target.z},
        .radius = e->radius, .height = e->height, .health = e->health,
        .shield = e->shield, .speed = e->speed, .range = e->range,
        .damage = e->damage,
    };
}

static void store_encounter(struct encounter *e, const struct chupa_blood_sim_encounter *value)
{
    e->active = value->active;
    e->equipped = value->equipped;
    e->spawn = value->spawn;
    e->rounds = value->rounds;
    e->delay = value->delay;
    e->interval = value->interval;
    e->pickup = (point){value->pickup.x, value->pickup.y, value->pickup.z};
    e->target = (point){value->target.x, value->target.y, value->target.z};
    e->radius = value->radius;
    e->height = value->height;
    e->health = value->health;
    e->shield = value->shield;
    e->speed = value->speed;
    e->range = value->range;
    e->damage = value->damage;
}

bool encounter_step(struct encounter *e, const struct bsp_view *bsp, point eye,
                    double yaw, double pitch, bool interact, bool fire)
{
    if (!e || !bsp || !bsp->data || !bsp->size) return false;
    const struct chupa_blood_sim_encounter value = blood_encounter(e);
    const struct chupa_blood_sim_point origin = {eye.x, eye.y, eye.z};
    struct chupa_blood_sim_encounter_result result = chupa_blood_sim_encounter_step(
        bsp->data, bsp->size, &value, &origin, yaw, pitch, interact, fire);
    store_encounter(e, &result.encounter);
    if (result.picked_up)
        printf("Picked up assault rifle: %u rounds\n", e->rounds);
    if (result.hit)
        printf("Hit: %.1f damage, target shield %.1f health %.1f\n",
               e->damage, e->shield, e->health);
    return result.ok;
}
#else
bool encounter_step(struct encounter *e, const struct bsp_view *bsp, point eye,
                    double yaw, double pitch, bool interact, bool fire)
{
    if (!e->active) return true;
    if (e->delay) e->delay--;
    if (!e->equipped && interact) {
        point delta = {e->pickup.x-eye.x,e->pickup.y-eye.y,e->pickup.z+.06-eye.z};
        if (hypot(delta.x,delta.y) <= .5 && fabs(delta.z) <= .75) {
            struct bsp_hit wall;
            if (!bsp_sweep(bsp,eye,delta,0,0,&wall)) return false;
            if (!wall.hit) {
                e->equipped = true;
                printf("Picked up assault rifle: %u rounds\n",e->rounds);
            }
        }
    }
    if (!e->equipped || !fire || !e->rounds || e->delay) return true;
    e->rounds--;
    e->delay = e->interval;
    if (e->health <= 0) return true;
    point dir = {cos(yaw)*cos(pitch),sin(yaw)*cos(pitch),sin(pitch)};
    double distance = target_entry(e,eye,dir);
    if (!isfinite(distance)) return true;
    /* Resolve this short static encounter synchronously, testing each source-tick segment. */
    for (unsigned i=0; i<256 && distance>0; i++) {
        double step = fmin(distance,e->speed);
        point delta = {step*dir.x,step*dir.y,step*dir.z};
        struct bsp_hit wall;
        if (!bsp_sweep(bsp,eye,delta,0,0,&wall)) return false;
        if (wall.hit) return true;
        eye.x += delta.x; eye.y += delta.y; eye.z += delta.z;
        distance -= step;
    }
    if (distance > 1e-6) return false;
    double absorbed = fmin(e->shield,e->damage);
    e->shield -= absorbed;
    e->health = fmax(0,e->health-(e->damage-absorbed));
    printf("Hit: %.1f damage, target shield %.1f health %.1f\n",e->damage,e->shield,e->health);
    return true;
}
#endif

#ifdef CHUPA_BLOOD_SIMULATION
bool encounter_blocks(const struct encounter *e, point center, double radius, double half_height)
{
    if (!e) return false;
    const struct chupa_blood_sim_encounter value = blood_encounter(e);
    const struct chupa_blood_sim_point origin = {center.x, center.y, center.z};
    return chupa_blood_sim_encounter_blocks(&value, &origin, radius, half_height);
}
#else
bool encounter_blocks(const struct encounter *e, point center, double radius, double half_height)
{
    if (!e->active || e->health <= 0 || center.z+half_height <= e->target.z ||
        center.z-half_height >= e->target.z+e->height) return false;
    return hypot(center.x-e->target.x,center.y-e->target.y) < radius+e->radius;
}
#endif

#ifdef CHUPA_BLOOD_SIMULATION
void encounter_pose(struct encounter *e, struct chupa_camera3 c)
{
    if (!e || !e->active) return;
    struct chupa_blood_sim_pose_snapshot snapshot = chupa_blood_sim_pose(
        true, e->equipped, e->health, e->delay, e->interval,
        c.yaw, c.pitch, c.eye.x, c.eye.y, c.eye.z);
    if (!snapshot.active) return;
    for (unsigned i=0; i<3; i++) for (size_t j=0; j<e->length[i]; j++) {
        struct chupa_draw_pose *pose = &e->poses[e->first[i]+j];
        pose->hidden = snapshot.hidden[i];
        if (i == 2) memcpy(pose->world.m, snapshot.held_world, sizeof(pose->world.m));
    }
}
#else
void encounter_pose(struct encounter *e, struct chupa_camera3 c)
{
    if (!e->active) return;
    float x = cosf(c.yaw), y = sinf(c.yaw), p = sinf(c.pitch), h = cosf(c.pitch);
    float recoil = .05f*e->delay/e->interval;
    float forward = .34f-recoil, right = .19f, up = -.32f;
    struct chupa_matrix4 held = {{x*h,y*h,p,0, -x*p,-y*p,h,0, -y,x,0,0,
        c.eye.x+x*h*forward-y*right-x*p*up,c.eye.y+y*h*forward+x*right-y*p*up,
        c.eye.z+p*forward+h*up,1}};
    bool hidden[] = {e->equipped,e->health <= 0,!e->equipped};
    for (unsigned i=0; i<3; i++) for (size_t j=0; j<e->length[i]; j++) {
        struct chupa_draw_pose *pose = &e->poses[e->first[i]+j];
        pose->hidden = hidden[i];
        if (i == 2) pose->world = held;
    }
}
#endif
