#include "catalog.h"
#include <stdio.h>

static bool inspect(void *context, const struct world_resource *r)
{
    (void)context;
    printf("%s: %zu bytes\n", r->id, r->size);
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s DIRECTORY WORLD_ID\n", argv[0]);
        return 2;
    }
    if (!world_load(argv[1], argv[2], inspect, NULL)) {
        fprintf(stderr, "failed to load %s from %s\n", argv[2], argv[1]);
        return 1;
    }
    return 0;
}
