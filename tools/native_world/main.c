#include "../../engine/platform/world_catalog.h"
#include "../../engine/physics/ground.h"
#include "../../engine/physics/bsp_query.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static bool inspect(void *context, const struct world_resource *r)
{
    printf("%s: %zu bytes\n", r->id, r->size);
    if (r->kind != WORLD_CBSP) return true;
    struct bsp_view bsp;
    if (!bsp_open(&bsp, r->data, r->size)) return false;
    if (!context) return true;
    struct ground_probe *p = context;
    struct bsp_hit hit;
    struct bsp_point start = {p->x,p->y,p->z};
    if (!bsp_raycast(&bsp,start,(struct bsp_point){0,0,-1},4096,&hit)) return false;
    if (hit.hit) printf("ray z=%.6f candidates=%u\n",p->z-4096*hit.fraction,hit.tested);
    return ground_query(r->data, r->size, p);
}

int main(int argc, char **argv)
{
    if (argc != 3 && argc != 6) {
        fprintf(stderr, "usage: %s DIRECTORY WORLD_ID [X Y Z]\n", argv[0]);
        return 2;
    }
    struct ground_probe probe = {0};
    if (argc == 6) {
        double *coords[] = {&probe.x, &probe.y, &probe.z};
        for (int i = 0; i < 3; i++) {
            char *end;
            *coords[i] = strtod(argv[i+3], &end);
            if (end == argv[i+3] || *end || !isfinite(*coords[i])) return 2;
        }
    }
    if (!world_load(argv[1], argv[2], inspect, argc == 6 ? &probe : NULL)) {
        fprintf(stderr, "failed to load %s from %s\n", argv[2], argv[1]);
        return 1;
    }
    if (argc == 6) {
        if (!probe.hit) {
            fprintf(stderr, "no ground below point\n");
            return 3;
        }
        printf("ground z=%.6f surface=%u material=%d\n", probe.height, probe.surface, probe.material);
    }
    return 0;
}
