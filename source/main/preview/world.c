#include "world.h"
#include "../../../port/linux/game/bitmap_catalog.h"
#include "encounter.h"
#include "controls.h"
#include <SDL3/SDL.h>
#include "sound.h"
#include "../../../port/linux/game/content_bytes.h"
#include "../../core/fixed_step.h"
#include "../../physics/walker.h"
#include "../../platform/glb.h"
#include "../../platform/sdl_host.h"
#include "../../platform/world_catalog.h"
#ifdef CHUPA_BLOOD_SIMULATION
#include "../../simulation/blood_abi.h"
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* The viewer supports one static section. The renderer swaps X/Y and uses metres;
 * all simulation, including spawn facing and motion, stays in source space. */
struct level {
    bool section, geometry, start, trigger_held;
    struct chupa_scene3 scene;
    unsigned char *bytes;
    size_t bytes_size;
    struct bsp_view collision;
    struct walker player;
    struct encounter encounter;
    double facing, pitch;
    size_t waypoint;
};
static const struct walker_config config = {.12,.18,3.22,1.55,.70,.0003};

static float read_float(const unsigned char *p)
{
    uint32_t bits = content_u32le(p);
    float value;
    memcpy(&value,&bits,sizeof(bits));
    return value;
}

static bool import_resource(void *context, const struct world_resource *r)
{
    struct level *level = context;
    switch (r->kind) {
    case WORLD_SECTION:
        if (level->section) return false;
        level->section = true;
        return true;
    case WORLD_GLB: {
        if (level->geometry) return false;
        const char *error = chupa_glb_memory_images(r->data,r->size,&level->scene,NULL,halo_texture_ktx2);
        if (error) fprintf(stderr,"%s: %s\n",r->id,error);
        level->geometry = !error;
        return !error;
    }
    case WORLD_CBSP:
        if (level->bytes) return false;
        level->bytes = malloc(r->size);
        if (!level->bytes) return false;
        memcpy(level->bytes,r->data,r->size);
        level->bytes_size = r->size;
        return bsp_open(&level->collision,level->bytes,r->size);
    case WORLD_OBJECTS:
        return level->geometry && encounter_load(&level->encounter,r->data,r->size,&level->scene);
    case WORLD_HULLS:
        return true;
    case WORLD_SPAWNS: {
        unsigned index = level->encounter.spawn;
        if (index >= r->size/28) return false;
        const unsigned char *p = r->data + 28*index;
#ifdef CHUPA_BLOOD_SIMULATION
        const struct chupa_blood_sim_walker_config walker = {
            config.radius, config.half_axis, config.gravity,
            config.jump_speed, config.min_ground_z, config.skin,
        };
        struct chupa_blood_sim_spawn_result spawned = chupa_blood_sim_spawn(
            r->data, r->size, index, &walker);
        level->player.center = (struct bsp_point){spawned.center.x, spawned.center.y,
                                                  spawned.center.z};
        level->facing = spawned.facing;
        level->start = spawned.ok;
#else
        level->player.center = (struct bsp_point){read_float(p),read_float(p+4),
            read_float(p+8)+config.radius+config.half_axis+config.skin};
        level->facing = read_float(p+12);
        level->start = isfinite(level->facing);
#endif
        printf("%zu scenario starts; #%u at %.4f %.4f %.4f\n",r->size/28,index,
               level->player.center.x,level->player.center.y,read_float(p+8));
        return level->start;
    }
    }
    return false;
}

static struct chupa_camera3 camera(const struct level *level)
{
    struct bsp_point p = level->player.center;
    return (struct chupa_camera3){{p.y*3.048,p.x*3.048,(p.z+.23)*3.048},
        1.57079633-level->facing,level->pitch,1.0f,.03f,3121.f};
}

#ifndef CHUPA_BLOOD_SIMULATION
/* Optional demo steering changes input, never player position or inventory. */
static void guide(struct level *level, struct chupa_host_input *input)
{
    struct encounter *e = &level->encounter;
    struct bsp_point p = level->player.center;
    const double route[][2] = {{95.7,-153},{95.7,-156.8},{97.8,-157.2},{97.8,-158.5},
                               {95.66,-159.5},{e->pickup.x,e->pickup.y}};
    size_t count = sizeof(route)/sizeof(route[0]);
    input->x = input->y = input->turn = input->tilt = 0;
    level->pitch = 0;
    if (e->equipped) {
        level->facing = atan2(e->target.y-p.y,e->target.x-p.x);
        return;
    }
    while (level->waypoint < count) {
        double x = route[level->waypoint][0]-p.x, y = route[level->waypoint][1]-p.y;
        level->facing = atan2(y,x);
        bool last = level->waypoint+1 == count;
        if (last) level->pitch = -.83;
        if (hypot(x,y) > (last ? .4 : .03)) {
            input->y = -1;
            return;
        }
        if (last) return;
        level->waypoint++;
    }
}

#else
static const double blood_guide_route[][2] = {{95.7,-153},{95.7,-156.8},{97.8,-157.2},{97.8,-158.5},
                                               {95.66,-159.5},{0,0}};
#endif

#ifdef CHUPA_BLOOD_SIMULATION
static struct chupa_blood_sim_encounter blood_encounter_value(const struct encounter *e)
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

static void store_encounter_value(struct encounter *e, const struct chupa_blood_sim_encounter *value)
{
    e->active = value->active;
    e->equipped = value->equipped;
    e->spawn = value->spawn;
    e->rounds = value->rounds;
    e->delay = value->delay;
    e->interval = value->interval;
    e->pickup = (struct bsp_point){value->pickup.x, value->pickup.y, value->pickup.z};
    e->target = (struct bsp_point){value->target.x, value->target.y, value->target.z};
    e->radius = value->radius;
    e->height = value->height;
    e->health = value->health;
    e->shield = value->shield;
    e->speed = value->speed;
    e->range = value->range;
    e->damage = value->damage;
}

static bool tick(struct level *level, struct chupa_host_input input)
{
    if (!level->bytes || !level->bytes_size || level->waypoint > UINT32_MAX) return false;
    struct chupa_blood_sim_config sim = {
        .walker = {config.radius, config.half_axis, config.gravity,
                   config.jump_speed, config.min_ground_z, config.skin},
        .guide_count = 0,
    };
    const size_t route_count = sizeof(blood_guide_route) / sizeof(blood_guide_route[0]);
    if (route_count > 8) return false;
    sim.guide_count = (uint32_t)route_count;
    for (size_t i = 0; i < route_count; i++)
        sim.guide_route[i] = (struct chupa_blood_sim_point){
            blood_guide_route[i][0], blood_guide_route[i][1], 0.0,
        };
    if (level->encounter.active && !level->encounter.equipped) {
        /* The final waypoint is the pickup position, filled from the encounter below. */
        sim.guide_route[route_count - 1] = (struct chupa_blood_sim_point){
            level->encounter.pickup.x, level->encounter.pickup.y, 0.0,
        };
    }
    struct chupa_blood_sim_state state = {
        .player = {
            .walker = {
                .center = {level->player.center.x, level->player.center.y, level->player.center.z},
                .vertical_speed = level->player.vertical_speed,
                .grounded = level->player.grounded,
                .jump_held = level->player.jump_held,
            },
            .facing = level->facing,
            .pitch = level->pitch,
            .trigger_held = level->trigger_held,
        },
        .encounter = blood_encounter_value(&level->encounter),
        .waypoint = (uint32_t)level->waypoint,
    };
    struct chupa_blood_sim_input frame = {
        .x = input.x, .y = input.y, .turn = input.turn, .tilt = input.tilt,
        .rise = input.rise, .jump = input.jump, .interact = input.interact,
        .fire = input.fire, .guide = input.guide, .walk = input.walk,
    };
    struct chupa_blood_sim_tick_result result = chupa_blood_sim_tick(
        level->bytes, level->bytes_size, &sim, &state, &frame);
    level->player.center = (struct bsp_point){result.state.player.walker.center.x,
        result.state.player.walker.center.y, result.state.player.walker.center.z};
    level->player.vertical_speed = result.state.player.walker.vertical_speed;
    level->player.grounded = result.state.player.walker.grounded;
    level->player.jump_held = result.state.player.walker.jump_held;
    level->facing = result.state.player.facing;
    level->pitch = result.state.player.pitch;
    level->trigger_held = result.state.player.trigger_held;
    level->waypoint = result.state.waypoint;
    store_encounter_value(&level->encounter, &result.state.encounter);
    if (!result.ok) return false;
    struct encounter *e = &level->encounter;
    if (result.effects.picked_up) {
        printf("Picked up assault rifle: %u rounds\n", e->rounds);
        sound_play(GAME_PICKUP);
    }
    if (result.effects.shot) sound_play(GAME_SHOT);
    if (result.effects.empty) sound_play(GAME_EMPTY);
    if (result.effects.hit) {
        printf("Hit: %.1f damage, target shield %.1f health %.1f\n",
               e->damage, e->shield, e->health);
        sound_play(GAME_HIT);
    }
    return true;
}
#else
static bool tick(struct level *level, struct chupa_host_input input)
{
    if (level->encounter.active && input.guide) guide(level,&input);
    level->facing -= input.turn*.035;
    level->pitch = fmax(-1.5,fmin(1.5,level->pitch+input.tilt*.03));
    double x = cos(level->facing), y = sin(level->facing);
    double speed = input.x && input.y ? 1.06 : 1.5;
    if (input.walk) speed *= .5;
    struct walker next = level->player;
    if (!walker_step(&level->collision,&config,&next,
        speed*(-input.y*x+input.x*y),speed*(-input.y*y-input.x*x),input.jump,1.0/60)) return false;
    if (encounter_blocks(&level->encounter,next.center,config.radius,config.half_axis+config.radius)) {
        if (!walker_step(&level->collision,&config,&level->player,0,0,input.jump,1.0/60)) return false;
    } else level->player = next;
    struct bsp_point eye = level->player.center;
    eye.z += .23;
    struct encounter *e = &level->encounter;
    unsigned rounds = e->rounds;
    bool equipped = e->equipped;
    double vitality = e->shield+e->health;
    if (!encounter_step(e,&level->collision,eye,level->facing,level->pitch,input.interact,input.fire))
        return false;
    if (e->equipped && !equipped) sound_play(GAME_PICKUP);
    if (e->rounds < rounds) sound_play(GAME_SHOT);
    if (equipped && !rounds && input.fire && !level->trigger_held) sound_play(GAME_EMPTY);
    level->trigger_held = input.fire;
    if (e->health+e->shield < vitality) sound_play(GAME_HIT);
    return true;
}

#endif

static bool render(struct level *level, struct chupa_renderer3 *renderer, const char *path)
{
    struct chupa_camera3 view = camera(level);
    struct encounter *e = &level->encounter;
    encounter_pose(e,view);
    return path ? chupa_renderer3_capture_poses(renderer,view,e->poses,e->count,path) :
        chupa_renderer3_draw_poses(renderer,view,e->poses,e->count,NULL);
}

/* Smoke input follows the entrance around the interior partition, never writing position. */
static bool encounter_smoke(struct level *level, struct chupa_renderer3 *renderer, const char *path)
{
    struct encounter *e = &level->encounter;
    if (!tick(level,(struct chupa_host_input){.interact=true,.fire=true}) || e->equipped) return false;
    for (unsigned frame=0; frame<900; frame++) {
        if (!tick(level,(struct chupa_host_input){.guide=true})) return false;
        if (hypot(level->player.center.x-e->pickup.x,level->player.center.y-e->pickup.y) <= .4) break;
    }
    if (!render(level,renderer,NULL) || !tick(level,(struct chupa_host_input){.interact=true}) || !e->equipped)
        return false;
    unsigned rounds = e->rounds;
    double before = e->shield+e->health;
    if (!tick(level,(struct chupa_host_input){.guide=true,.fire=true}) || e->rounds+1 != rounds ||
        e->shield+e->health >= before || !render(level,renderer,path)) return false;
    puts("world: scenario spawn, walk, pickup, fire and damage passed");
    return true;
}

static bool play(struct level *level, struct chupa_renderer3 *renderer, struct chupa_host *host, bool smoke, bool *closed)
{
    for (int i=0; i<30 && !level->player.grounded; i++)
        if (!tick(level,(struct chupa_host_input){0})) return false;
    if (!level->player.grounded) return false;
    if (smoke) {
        const char *capture = getenv("CHUPA_CAPTURE");
        if (level->encounter.active) return encounter_smoke(level,renderer,capture);
        if (!render(level,renderer,capture)) return false;
        double initial = level->player.center.z;
        if (!tick(level,(struct chupa_host_input){.jump=true}) || level->player.center.z <= initial) return false;
        for (int i=0; i<120; i++) if (!tick(level,(struct chupa_host_input){0})) return false;
        if (!level->player.grounded || fabs(level->player.center.z-initial) > .01) return false;
        struct bsp_point start = level->player.center;
        for (int i=0; i<12; i++)
            if (!tick(level,(struct chupa_host_input){.y=-1})) return false;
        struct bsp_point end = level->player.center;
        if (hypot(end.x-start.x,end.y-start.y) < .2) return false;
        puts("world: spawn, render, jump, landing and walk passed");
        return true;
    }
    if (!SDL_SetWindowRelativeMouseMode(chupa_host_window(host),true)) return false;
    struct chupa_fixed_step timer = {0};
    bool jump = false, fire = false, interact = false;
    uint64_t previous = chupa_host_now_ns();
    for (;;) {
        struct chupa_host_input input = controls_poll(&level->facing,&level->pitch,closed);
        jump |= input.jump;
        fire |= input.fire;
        interact |= input.interact;
        if (input.quit) return true;
        uint64_t now = chupa_host_now_ns();
        uint32_t ticks = chupa_fixed_step_ticks(&timer,now-previous,16666667u,4);
        previous = now;
        for (uint32_t i=0; i<ticks; i++) {
            struct chupa_host_input frame = input;
            frame.jump |= jump;
            frame.fire |= fire;
            frame.interact |= interact;
            if (!tick(level,frame)) return false;
            jump = fire = interact = false;
        }
        struct encounter *e = &level->encounter;
        if (e->active && ticks) {
            char title[192];
            if (e->equipped)
                snprintf(title,sizeof(title),"Assault rifle: %u | %s face target | %s fire | Target shield %.0f health %.0f",
                         e->rounds,"F9",binding_name(prefs.bind[HALO_KEYBOARD_FIRE][0]),e->shield,e->health);
            else {
                struct bsp_point p = level->player.center;
                double distance = hypot(e->pickup.x-p.x,e->pickup.y-p.y);
                snprintf(title,sizeof(title),"Mouse look | Hold %s guide | %s pick up assault rifle | %.1f m",
                         "F9",binding_name(prefs.bind[HALO_KEYBOARD_ACTION][0]),distance*3.048);
            }
            if (!chupa_host_title(host,title)) return false;
        }
        if (!render(level,renderer,NULL)) return false;
        chupa_host_yield();
    }
}

bool room_world(const char *directory, const char *id, bool smoke, bool *closed)
{
    struct level level = {0};
    bool loaded = world_load(directory,id,import_resource,&level) && level.geometry && level.start && level.bytes;
    if (!loaded) fprintf(stderr,"%s: expected one verified GLB, CBSP and spawn list\n",id);
    struct chupa_host *host = loaded ? chupa_host_open_3d("Chupa | Mouse look",960,540) : NULL;
    struct chupa_renderer3 *renderer = host ? chupa_renderer3_scene(host,&level.scene,smoke) : NULL;
    chupa_glb_free(&level.scene);
    if (renderer && !smoke) {
        controls_load();
        sound_open(directory,false);
    }
    bool ok = renderer && play(&level,renderer,host,smoke,closed);
    sound_close();
    if (loaded && !ok) fprintf(stderr,"world simulation or render failed: %s\n",chupa_host_error());
    if (renderer) chupa_renderer3_close(renderer);
    if (host) chupa_host_close(host);
    free(level.encounter.poses);
    free(level.bytes);
    return ok;
}
