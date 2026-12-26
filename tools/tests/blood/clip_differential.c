#include "../../../source/math/convex_clip.h"
#include "../../../source/animation/quaternion_blend.h"
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <string.h> // IWYU pragma: keep (memcmp, memcpy, memset)

int reference_clip(const void *, size_t, struct chupa_clip_plane3, void *, size_t, float, bool, bool *);
static uint32_t state = 42;
static unsigned sample(void)
{
    state = state * 1664525u + 1013904223u;
    return state >> 8;
}

static void check_blend(unsigned trial)
{
    struct chupa_quaternion a = {1, -2, 3, -4};
    struct chupa_quaternion b = {(int)(sample()%17)-8, (int)(sample()%17)-8,
                                 (int)(sample()%17)-8, (int)(sample()%17)-8};
    float t = trial % 3 == 0 ? (float)(trial%2) : (float)sample() / 16777216.f;
    float s = 1.f - t;
    struct chupa_quaternion actual = chupa_quaternion_blend(a, b, t);
    if (a.x*b.x + a.y*b.y + a.z*b.z + a.w*b.w < 0.f) t = -t;
    struct chupa_quaternion expected = {a.x*s+b.x*t, a.y*s+b.y*t, a.z*s+b.z*t, a.w*s+b.w*t};
    assert(memcmp(&actual, &expected, sizeof(actual)) == 0);
}

int main(void)
{
    typedef float vertex[3];
    vertex points[512], a[512], b[512];
    for (unsigned trial = 0; trial < 12000; ++trial) {
        check_blend(trial);
        size_t n = trial % 100 == 0 ? 512 : 3 + sample() % 30;
        size_t capacity = trial % 3 ? n + (n < 512) : sample() % (n + 1);
        struct chupa_clip_plane3 plane = {1, (float)(sample()%40)/20, 0, (int)(sample()%5)-2};
        if (trial % 11 == 0) plane = (struct chupa_clip_plane3){0,0,1,0};
        float epsilon = trial % 5 ? 0.0001f : 0;
        for (size_t i = 0; i < n; ++i) {
            float angle = 6.2831853f * i / n;
            points[i][0] = cosf(angle);
            points[i][1] = sinf(angle);
            points[i][2] = 0;
            if (i && trial % 7 == 0) memcpy(points[i], points[0], sizeof(vertex));
        }
        for (unsigned inplace = 0; inplace < 2; ++inplace) {
            memset(a, 0xa5, sizeof(a));
            if (inplace) memcpy(a, points, n * sizeof(vertex));
            memcpy(b, a, sizeof(a));
            bool ca = true, cb = true;
            int x = reference_clip(inplace ? a : points, n, plane, a, capacity, epsilon, trial%2, &ca);
            int y = chupa_convex_clip3(inplace ? b : points, n, plane, b, capacity, epsilon, trial%2, &cb);
            assert(x == y && ca == cb && memcmp(a, b, sizeof(a)) == 0);
        }
    }
}
