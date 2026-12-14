#include "world.h"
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
    case WORLD_SPAWNS:
        if (r->size < 28) return false;
        level->player.center = (struct bsp_point){read_float(r->data),read_float(r->data+4),
            read_float(r->data+8)+config.radius+config.half_axis+config.skin};
        level->facing = read_float(r->data+12);
        level->start = isfinite(level->facing);
        printf("%zu scenario starts; first at %.4f %.4f %.4f\n",r->size/28,
               level->player.center.x,level->player.center.y,read_float(r->data+8));
        return level->start;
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
    return walker_step(&level->collision,&config,&level->player,
        speed*(-input.y*x+input.x*y),speed*(-input.y*y-input.x*x),input.jump,1.0/60);
}

static bool play(struct level *level, struct chupa_renderer3 *renderer, bool smoke)
{
    for (int i=0; i<30 && !level->player.grounded; i++)
        if (!tick(level,(struct chupa_host_input){0})) return false;
    if (!level->player.grounded) return false;
    if (smoke) {
        const char *capture = getenv("CHUPA_CAPTURE");
        struct chupa_camera3 view = camera(level);
        if (capture && !chupa_renderer3_capture(renderer,view,capture)) return false;
        if (!capture && !chupa_renderer3_draw(renderer,view,NULL)) return false;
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
        if (!chupa_renderer3_draw(renderer,camera(level),NULL)) return false;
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
    bool ok = renderer && play(&level,renderer,smoke);
    if (loaded && !ok) fprintf(stderr,"world simulation or render failed: %s\n",chupa_host_error());
    if (renderer) chupa_renderer3_close(renderer);
    if (host) chupa_host_close(host);
    free(level.bytes);
    return ok;
}
