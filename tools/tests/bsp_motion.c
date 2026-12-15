#include "../../engine/physics/walker.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct bsp_point vec;
static const struct walker_config config = {.12,.18,3.22,1.55,.70,.0003};

static void run(const struct bsp_view *v, struct walker *w, double vx, double vy, unsigned ticks)
{
    for (unsigned i=0; i<ticks; i++)
        assert(walker_step(v,&config,w,vx,vy,false,1.0/60));
}

int main(void)
{
    enum { SIZE = 44+12+32+8+16+24+8*24+8*16+2 };
    unsigned char data[SIZE];
    struct bsp_view view;
    struct bsp_hit hit;
    assert(fread(data,1,SIZE,stdin) == SIZE);
    assert(!bsp_open(&view,data,SIZE-1));
    unsigned char damaged[SIZE];
    memcpy(damaged,data,SIZE);
    memset(damaged+BSP_HEADER_BYTES,0xff,4); /* invalid node plane */
    assert(!bsp_open(&view,damaged,SIZE));
    memcpy(damaged,data,SIZE);
    memset(damaged+BSP_HEADER_BYTES+12,0xff,4); /* nonfinite plane normal */
    assert(!bsp_open(&view,damaged,SIZE));
    memcpy(damaged,data,SIZE);
    memset(damaged+BSP_HEADER_BYTES+12+32+2,0xff,2); /* negative leaf count */
    assert(!bsp_open(&view,damaged,SIZE));
    assert(bsp_open(&view,data,SIZE));
    vec start = {0,0,1}, down = {0,0,-2};
    assert(bsp_sweep(&view,start,down,0,0,&hit) && hit.hit && hit.material == 7);
    assert(fabs(hit.fraction-.5) < 1e-7);
    assert(bsp_sweep(&view,start,down,.2,0,&hit) && hit.hit);
    assert(fabs(hit.fraction-.4) < 1e-7);
    assert(bsp_sweep(&view,start,down,.2,.25,&hit) && hit.hit);
    assert(fabs(hit.fraction-.275) < 1e-7);
    assert(bsp_sweep(&view,(vec){0,8.1,1},down,.2,0,&hit) && hit.hit);
    assert(fabs(hit.fraction-(1-sqrt(.03))/2) < 1e-7);
    assert(bsp_sweep(&view,start,(vec){100,0,0},.2,.25,&hit) && hit.hit);
    assert(fabs(hit.fraction-.018) < 1e-7 && hit.normal.x < -.99);
    assert(bsp_sweep(&view,start,(vec){-1,0,0},.2,.25,&hit) && !hit.hit);
    assert(!bsp_sweep(&view,start,down,-1,0,&hit));
    struct walker player = {.center=start};
    run(&view,&player,0,0,90);
    assert(player.grounded && fabs(player.center.z-.3) < .001);
    run(&view,&player,2,1,120);
    assert(player.grounded && fabs(player.center.x-1.88) < .002 && player.center.y > 1.99);
    assert(walker_step(&view,&config,&player,0,0,true,1.0/60));
    assert(!player.grounded && player.vertical_speed > 0);
    run(&view,&player,0,0,120);
    assert(player.grounded);
    /* Self-referential root must fail rather than looping or walking off the stack. */
    memset(data+52,0,4);
    assert(!bsp_sweep(&view,start,down,0,0,&hit));
    for (unsigned steep=0; steep<2; steep++) {
        assert(fread(data,1,SIZE,stdin) == SIZE && bsp_open(&view,data,SIZE));
        player = (struct walker){.center=start};
        run(&view,&player,0,0,60);
        if (steep) assert(!player.grounded);
        else {
            assert(player.grounded);
            run(&view,&player,1,0,60);
            assert(player.grounded && player.center.x > .95 && player.center.z > .53);
        }
    }
    return 0;
}
