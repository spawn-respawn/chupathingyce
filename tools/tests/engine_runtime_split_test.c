#include "../../engine/core/frame_pacing.h"
#include "../../engine/physics/convex_edge2.h"

#include <assert.h>

static void test_pacing(void)
{
    uint16_t phase = 0;
    uint32_t blanks = 0;
    const uint16_t pal[] = {2, 2, 1};

    for (unsigned i = 0; i < 30; ++i) {
        uint16_t interval = chupa_vblank_cadence(&phase, 50, 30);
        assert(interval == pal[i % 3]);
        blanks += interval;
    }
    assert(blanks == 50 && phase == 0);
    assert(chupa_vblank_cadence(&phase, 50, 30) == 2 && phase == 1);
    assert(chupa_vblank_cadence(&phase, 60, 30) == 2 && phase == 1);
    assert(chupa_vblank_cadence(&phase, 60, 0) == 1 && phase == 1);
    phase = UINT16_MAX;
    assert(chupa_vblank_cadence(&phase, UINT16_MAX, UINT16_MAX - 1) == 1);
    assert(phase == 2);

    assert(chupa_vblank_until_tick(50, 30, 0.0f, 0.6f, 1.0001f) == 2);
    assert(chupa_vblank_until_tick(50, 30, 0.4f, 0.6f, 1.0001f) == 2);
    assert(chupa_vblank_until_tick(50, 30, 0.5f, 0.6f, 1.0001f) == 1);
    assert(chupa_vblank_until_tick(50, 30, 0.0f, 0.0f, 1.0001f) == 2);
    assert(chupa_vblank_until_tick(UINT16_MAX, 1, 0.0f, 1.0f, 32768.0f) == 32768);

    assert(chupa_counter_seconds(0, 400, 100) == 0.0f);
    assert(chupa_counter_seconds(300, 400, 0) == 0.0f);
    assert(chupa_counter_seconds(300, 400, 200) == 0.5f);
    assert(chupa_counter_seconds(400, 300, 200) == -0.5f);
    assert(chupa_counter_seconds(INT64_MAX - 100, INT64_MAX, 200) == 0.5f);
}

static void test_convex_edge(void)
{
    const struct chupa_point2 start = {0, 0}, end = {4, 0};
    const struct chupa_point2 below = {2, -2}, above = {2, 2};
    const struct chupa_point2 up = {0, 1}, along = {1, 0};
    struct chupa_point2 projected = {99, 99};
    float t = 99.0f;

    assert(chupa_convex_edge_region(start, end, above, &projected) == CHUPA_EDGE_INSIDE);
    assert(chupa_convex_edge_region(start, end, start, &projected) == CHUPA_EDGE_INSIDE);
    assert(chupa_convex_edge_region(start, start, below, &projected) == CHUPA_EDGE_INSIDE);
    assert(chupa_convex_edge_region(start, end, (struct chupa_point2){-1, -2}, &projected) == CHUPA_EDGE_BEFORE);
    assert(chupa_convex_edge_region(start, end, (struct chupa_point2){5, -2}, &projected) == CHUPA_EDGE_AFTER);
    assert(projected.x == 99 && projected.y == 99);
    assert(chupa_convex_edge_region(start, end, below, &projected) == CHUPA_EDGE_PROJECTED);
    assert(projected.x == 2 && projected.y == 0);

    assert(chupa_convex_line_edge(start, end, above, along, false, &t) == CHUPA_LINE_EDGE_NONE);
    assert(chupa_convex_line_edge(start, end, below, along, false, &t) == CHUPA_LINE_EDGE_REJECT);
    assert(chupa_convex_line_edge(start, end, above, along, true, &t) == CHUPA_LINE_EDGE_REJECT);
    assert(t == 99.0f);
    assert(chupa_convex_line_edge(start, end, below, up, false, &t) == CHUPA_LINE_EDGE_ENTER);
    assert(t == 2.0f);
    assert(chupa_convex_line_edge(start, end, below, up, true, &t) == CHUPA_LINE_EDGE_EXIT);
    assert(t == 2.0f);
}

int main(void)
{
    test_pacing();
    test_convex_edge();
    return 0;
}
