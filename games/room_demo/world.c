#include "world.h"
#include "encounter.h"
#include "assets/content_bytes.h"
#include "core/fixed_step.h"
#include "physics/walker.h"
#include "platform/glb.h"
#include "platform/sdl_host.h"
#include "platform/world_catalog.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* The viewer supports one static section. The renderer swaps X/Y and uses metres;
 * all simulation, including spawn facing and motion, stays in source space. */
struct level {
    bool section, geometry, start;
    struct chupa_scene3 scene;
    unsigned char *bytes;
    struct bsp_view collision;
    struct walker player;
    struct encounter encounter;
    double facing, pitch;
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
        const char *error = chupa_glb_memory(r->data,r->size,&level->scene,NULL);
        if (error) fprintf(stderr,"%s: %s\n",r->id,error);
        level->geometry = !error;
        return !error;
    }
    case WORLD_CBSP:
        if (level->bytes) return false;
        level->bytes = malloc(r->size);
        if (!level->bytes) return false;
        memcpy(level->bytes,r->data,r->size);
        return bsp_open(&level->collision,level->bytes,r->size);
    case WORLD_OBJECTS:
        return level->geometry && encounter_load(&level->encounter,r->data,r->size,&level->scene);
    case WORLD_SPAWNS: {
        unsigned index = level->encounter.spawn;
        if (index >= r->size/28) return false;
        const unsigned char *p = r->data + 28*index;
        level->player.center = (struct bsp_point){read_float(p),read_float(p+4),
            read_float(p+8)+config.radius+config.half_axis+config.skin};
        level->facing = read_float(p+12);
        level->start = isfinite(level->facing);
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

static bool tick(struct level *level, struct chupa_host_input input)
{
    level->facing -= input.turn*.035;
    level->pitch = fmax(-1.5,fmin(1.5,level->pitch+input.tilt*.03));
    double x = cos(level->facing), y = sin(level->facing);
    double speed = input.x && input.y ? 1.06 : 1.5;
    if (!walker_step(&level->collision,&config,&level->player,
        speed*(-input.y*x+input.x*y),speed*(-input.y*y-input.x*x),input.jump,1.0/60)) return false;
    struct bsp_point eye = level->player.center;
    eye.z += .23;
    return encounter_step(&level->encounter,&level->collision,eye,level->facing,level->pitch,
                          input.interact,input.fire);
}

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
    const double route[][2] = {{95.7,-153},{95.7,-156.8},{97.8,-157.2},{97.8,-158.5},
                               {95.66,-159.5},{e->pickup.x,e->pickup.y}};
    if (!tick(level,(struct chupa_host_input){.interact=true,.fire=true}) || e->equipped) return false;
    for (size_t i=0; i<sizeof(route)/sizeof(route[0]); i++) {
        for (int frame=0; ; frame++) {
            double dx = route[i][0]-level->player.center.x, dy = route[i][1]-level->player.center.y;
            if (hypot(dx,dy) < .03) break;
            if (frame == 360) return false;
            level->facing = atan2(dy,dx);
            if (!tick(level,(struct chupa_host_input){.y=-1})) return false;
        }
    }
    if (!render(level,renderer,NULL) || !tick(level,(struct chupa_host_input){.interact=true}) || !e->equipped)
        return false;
    level->facing = atan2(e->target.y-level->player.center.y,e->target.x-level->player.center.x);
    unsigned rounds = e->rounds;
    double before = e->shield+e->health;
    if (!tick(level,(struct chupa_host_input){.fire=true}) || e->rounds+1 != rounds ||
        e->shield+e->health >= before || !render(level,renderer,path)) return false;
    puts("world: scenario spawn, walk, pickup, fire and damage passed");
    return true;
}

static bool play(struct level *level, struct chupa_renderer3 *renderer, struct chupa_host *host, bool smoke)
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
    struct chupa_fixed_step timer = {0};
    uint64_t previous = chupa_host_now_ns();
    for (;;) {
        struct chupa_host_input input = chupa_host_poll();
        if (input.quit) return true;
        uint64_t now = chupa_host_now_ns();
        uint32_t ticks = chupa_fixed_step_ticks(&timer,now-previous,16666667u,4);
        previous = now;
        for (uint32_t i=0; i<ticks; i++) if (!tick(level,input)) return false;
        struct encounter *e = &level->encounter;
        if (e->active && ticks) {
            char title[192];
            if (e->equipped)
                snprintf(title,sizeof(title),"Assault rifle: %u | F fire | Target shield %.0f health %.0f",
                         e->rounds,e->shield,e->health);
            else {
                struct bsp_point p = level->player.center;
                double distance = hypot(e->pickup.x-p.x,e->pickup.y-p.y);
                snprintf(title,sizeof(title),"WASD walk | IJKL look | E pick up assault rifle | %.1f m",distance*3.048);
            }
            if (!chupa_host_title(host,title)) return false;
        }
        if (!render(level,renderer,NULL)) return false;
        chupa_host_yield();
    }
}

bool room_world(const char *directory, const char *id, bool smoke)
{
    struct level level = {0};
    bool loaded = world_load(directory,id,import_resource,&level) && level.geometry && level.start && level.bytes;
    if (!loaded) fprintf(stderr,"%s: expected one verified GLB, CBSP and spawn list\n",id);
    struct chupa_host *host = loaded ? chupa_host_open_3d("Chupa | WASD walk, IJKL look, Space jump",960,540) : NULL;
    struct chupa_renderer3 *renderer = host ? chupa_renderer3_scene(host,&level.scene,smoke) : NULL;
    chupa_glb_free(&level.scene);
    bool ok = renderer && play(&level,renderer,host,smoke);
    if (loaded && !ok) fprintf(stderr,"world simulation or render failed: %s\n",chupa_host_error());
    if (renderer) chupa_renderer3_close(renderer);
    if (host) chupa_host_close(host);
    free(level.encounter.poses);
    free(level.bytes);
    return ok;
}
