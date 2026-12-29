#include "render/frustum.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

/* Hex floats preserve the entire result, including untouched output on failure. */
static void project(void)
{
    const struct chupa_viewport viewport = {13, 27, 801, 451};
    const struct chupa_perspective_xy lenses[] = {{2, 0, 1, 0}, {1.25f, -0.5f, 2, 0.25f}};
    const struct chupa_vec3 points[] = {
        {0, 0, 0}, {1, 2, 1}, {0, 0, -2}, {-1, 2, -2}, {1, -2, -2},
        {1.001f, 0, -2}, {0, 3, -2}, {-7, -11, -3}, {1, 2, -7},
    };
    for (size_t i = 0; i < COUNT(lenses); ++i)
        for (size_t j = 0; j < COUNT(points); ++j) {
            struct chupa_render_point2 out = {123, -456};
            int status = chupa_view_project(lenses[i], viewport, points[j], &out);
            printf("project[%zu,%zu] %d %a %a\n", i, j, status, out.x, out.y);
        }
}

static void cull(void)
{
    const struct chupa_view_box box = {{-2, -3, -4}, {5, 6, 7}};
    const struct chupa_view_plane planes[CHUPA_VIEW_PLANES] = {
        {{-1, 0, 0}, 2}, {{1, 0, 0}, 5}, {{0, -1, 0}, 3},
        {{0, 1, 0}, 6}, {{0, 0, -1}, 4}, {{0, 0, 1}, 7},
    };
    const struct chupa_vec3 centers[] = {
        {0, 0, 0}, {-3, 0, 0}, {4, 0, 0}, {0, -3, 0}, {0, 7, 0},
        {0, 0, -5}, {0, 0, 7}, {6, 7, 8}, {-3.01f, 0, 0},
    };
    for (size_t i = 0; i < COUNT(centers); ++i)
        for (int radius = 0; radius <= 1; ++radius) {
            printf("cull[%zu,%d] %d", i, radius, chupa_view_box_overlaps_sphere(box, centers[i], radius));
            for (unsigned mask = 0; mask < (1u << CHUPA_VIEW_PLANES); ++mask)
                printf(" %d", chupa_view_classify_sphere(planes, mask, centers[i], radius));
            putchar('\n');
        }
}

static void crop(void)
{
    const struct { float width, height, tangent; struct chupa_view_crop crop; } cases[] = {
        {1920, 1080, 0.75f, {-1, -1, 1, 1}}, {800, 400, 1, {0, -1, 1, 1}},
        {640, 480, 1.2f, {-0.8f, -0.25f, 0.1f, 1}}, {0, 480, 1, {-1, -1, 1, 1}},
        {640, 480, NAN, {-1, -1, 1, 1}}, {640, 480, 1, {1, -1, 1, 1}},
        {640, 480, 1, {-1, 1, 1, -1}}, {640, 480, 1, {-1, -1, INFINITY, 1}},
    };
    for (size_t i = 0; i < COUNT(cases); ++i) {
        struct chupa_perspective_xy lens = {11, 22, 33, 44};
        bool ok = chupa_perspective_from_crop(cases[i].width, cases[i].height,
            cases[i].tangent, cases[i].crop, &lens);
        printf("crop[%zu] %d %a %a %a %a\n", i, ok, lens.xx, lens.xz, lens.yy, lens.yz);
    }
}

static void matrix(void)
{
    const struct chupa_perspective_xy lens = {2, 0.5f, 3, -0.25f};
    const struct chupa_view_plane planes[] = {
        {{0, 0, 1}, -2}, {{0.5f, -0.25f, 1}, -2}, {{-1, 2, -3}, 4},
        {{0, 0, 1}, 1}, {{1, 0, 0}, -2}, {{0, 0, 1}, -10}, {{0, NAN, 1}, 0},
    };
    for (size_t i = 0; i < COUNT(planes); ++i) {
        float out[4][4];
        memset(out, 0x5a, sizeof out);
        bool ok = chupa_perspective_matrix(lens, planes[i], 10, out);
        printf("matrix[%zu] %d", i, ok);
        for (size_t column = 0; column < 4; ++column)
            for (size_t row = 0; row < 4; ++row)
                printf(" %a", out[column][row]);
        putchar('\n');
    }
}

static void print_vector(struct chupa_vec3 v)
{
    printf(" %a %a %a", v.x, v.y, v.z);
}

static void frustum(void)
{
    const struct chupa_transform3 identity = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {0, 0, 0}, 1};
    const struct chupa_transform3 rotated = {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}, {3, -4, 5}, 1};
    const struct chupa_perspective_xy lens = {1.25f, 0.5f, 2, -0.25f};
    const struct {
        struct chupa_perspective_xy lens;
        float near_depth, far_depth;
        struct chupa_transform3 pose;
    } cases[] = {
        {{1, 0, 1, 0}, 0, 10, identity}, {lens, 0.125f, 100, rotated},
        {lens, 2, 2, identity}, {lens, -1, 10, rotated}, {lens, 0, INFINITY, identity},
        {{0, 0, 1, 0}, 1, 10, identity}, {{1, NAN, 1, 0}, 1, 10, rotated},
        {lens, 1, 10, {.basis = identity.basis, .scale = 2}},
        {{1e-38f, 0, 1, 0}, 1, 100, identity},
    };
    for (size_t i = 0; i < COUNT(cases); ++i) {
        struct chupa_frustum out;
        memset(&out, 0x5a, sizeof out);
        bool ok = chupa_frustum_build(cases[i].lens, cases[i].near_depth,
            cases[i].far_depth, cases[i].pose, &out);
        printf("frustum[%zu] %d", i, ok);
        for (size_t p = 0; p < COUNT(out.planes); ++p) {
            print_vector(out.planes[p].normal);
            printf(" %a", out.planes[p].distance);
        }
        for (size_t v = 0; v < COUNT(out.vertices); ++v)
            print_vector(out.vertices[v]);
        print_vector(out.midpoint);
        print_vector(out.bounds.min);
        print_vector(out.bounds.max);
        putchar('\n');
    }
}

int main(void)
{
    project();
    cull();
    crop();
    matrix();
    frustum();
    return 0;
}
