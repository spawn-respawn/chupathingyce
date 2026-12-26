#include "../../../games/halo/main/preview/encounter.h"
#include <assert.h>
#include <stdlib.h>
#include <math.h>

int main(void)
{
    static const char doc[] =
        "{\"version\":1,\"spawn\":22,"
        "\"pickup\":{\"position\":[1.25,-2.5,0.75],\"projectile\":\"rifle\",\"rounds\":60,\"rate\":15},"
        "\"target\":{\"position\":[4.5,5.5,6.5],\"radius\":0.2,\"height\":0.7,\"health\":75,\"shield\":50},"
        "\"projectile\":{\"id\":\"rifle\",\"damage\":10,\"range\":40,\"speed_per_tick\":10.8}}";
    float bindings[9] = {1,0,2, 2,2,2, 3,4,1};
    struct chupa_instance3 instances[5] = {0};
    struct chupa_scene3 scene = {0};
    scene.instance_count = 5;
    scene.instances = instances;
    scene.streams[CHUPA_BINDINGS] = (struct chupa_stream_data3){bindings, 3};
    for (size_t i = 0; i < 5; ++i)
        instances[i].world[15] = (float)i;

    struct encounter e = {0};
    assert(encounter_load(&e, (const unsigned char *)doc, sizeof(doc)-1, &scene));
    assert(e.active && !e.equipped);
    assert(e.spawn == 22 && e.rounds == 60 && e.interval == 4);
    assert(e.pickup.x == 1.25 && e.pickup.y == -2.5 && e.pickup.z == 0.75);
    assert(e.target.x == 4.5 && e.target.y == 5.5 && e.target.z == 6.5);
    assert(fabs(e.radius - 0.2) < 1e-6 && fabs(e.height - 0.7) < 1e-6);
    assert(e.health == 75 && e.shield == 50 && e.damage == 10 && e.range == 40);
    assert(fabs(e.speed - 10.8) < 1e-6);
    assert(e.count == 5 && e.first[0] == 0 && e.first[1] == 2 && e.first[2] == 4);
    assert(e.length[0] == 2 && e.length[1] == 2 && e.length[2] == 1);
    assert(e.poses && e.poses[0].world.m[15] == 0 && e.poses[4].world.m[15] == 4);
    free(e.poses);

    struct encounter bad = {0};
    static const char invalid[] =
        "{\"version\":1,\"spawn\":70000,\"pickup\":{\"position\":[0,0,0],\"projectile\":\"r\",\"rounds\":1,\"rate\":1},"
        "\"target\":{\"position\":[1,1,1],\"radius\":1,\"height\":1,\"health\":1,\"shield\":1},"
        "\"projectile\":{\"id\":\"r\",\"damage\":1,\"range\":1,\"speed_per_tick\":1}}";
    assert(!encounter_load(&bad, (const unsigned char *)invalid, sizeof(invalid)-1, &scene));
    assert(!bad.active && !bad.poses);
    return 0;
}
