#include "../../engine/platform/world_catalog.h"
#include "../../engine/physics/ground.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static bool inspect(void *context, const struct world_resource *r)
{
    printf("%s: %zu bytes\n", r->id, r->size);
    return r->kind != WORLD_CBSP || !context || ground_query(r->data, r->size, context);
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
