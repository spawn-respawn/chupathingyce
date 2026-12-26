#include "../../../source/math/random_lcg.h"
#include "../../../source/math/integer_bits.h"
#include "../../../source/math/transform3.h"
#include "../../../source/math/matrix4.h"
#include "../../../source/math/sphere_query.h"
#include "../../../source/math/convex_clip.h"
#include "../../../source/animation/quaternion_blend.h"
#include <stdio.h>
#include <stdlib.h>
#include <mach/mach_time.h>

// Keep the complete output observable, including aggregate returns. The single
// path crosses one non-inlined C boundary per operation on both backends.
enum { N = 256, rounds = 2048 };
struct input {
    uint32_t seed;
    struct chupa_transform3 a, b;
    float m[16], n[16], quad[12];
    struct chupa_quaternion q, r;
};
struct output {
    uint32_t u;
    float f;
    struct chupa_vec3 v;
    struct chupa_mat3 m;
    struct chupa_transform3 t;
    float array[18];
    struct chupa_quaternion q;
};
static struct input inputs[N];
static struct output outputs[N];
static uint32_t state = 17;
static float random_float(void)
{
    state = 1664525u * state + 1013904223u;
    return (int32_t)state * 0x1p-31f;
}
static void initialize(void)
{
    for (int i = 0; i < N; ++i) {
        struct input *p = &inputs[i];
        p->seed = state;
        p->a = (struct chupa_transform3){
            {{1,0,0},{0,0,1},{0,-1,0}}, {random_float(), random_float(), random_float()}, 1.5f};
        p->b = (struct chupa_transform3){
            {{0,1,0},{-1,0,0},{0,0,1}}, {random_float(), random_float(), random_float()}, 0.5f};
        p->q = (struct chupa_quaternion){0,random_float(),0,random_float()};
        p->r = (struct chupa_quaternion){0,random_float(),0,random_float()};
        for (int j = 0; j < 16; ++j) {
            p->m[j] = random_float();
            p->n[j] = random_float();
        }
        for (int k = 0; k < 4; ++k) {
            p->quad[3*k] = (k < 2 ? -1 : 1) + p->a.translation.x;
            p->quad[3*k+1] = k == 1 || k == 2 ? 1 : -1;
        }
    }
}

#define OP(name, ...) \
    static inline void op_##name(struct input *p, struct output *o) { __VA_ARGS__; } \
    __attribute__((noinline)) void single_##name(struct input *p, struct output *o) \
    { op_##name(p, o); } \
    __attribute__((noinline)) void batch_##name(void) \
    { for (int i = 0; i < N; ++i) op_##name(&inputs[i], &outputs[i]); } \
    __attribute__((noinline)) void calls_##name(void) \
    { for (int i = 0; i < N; ++i) single_##name(&inputs[i], &outputs[i]); }

// Match a non-inlined scalar C ABI call to Blood's exported recurrence.
// Compare with advance to separate lost inlining from export bookkeeping.
#ifdef CHUPA_BLOOD_MATH
#define advance_abi chupa_blood_math_lcg32_advance
#else
__attribute__((noinline)) uint32_t advance_abi(uint32_t seed)
{
    return chupa_lcg32_advance(seed);
}
#endif
OP(copy, o->u = p->seed)
OP(external, o->u = advance_abi(p->seed))
OP(advance, o->u = chupa_lcg32_advance(p->seed))
OP(next, uint32_t s = p->seed; o->u = chupa_lcg32_next_u16(&s); o->f = (float)s)
OP(floor_log, o->u = chupa_floor_log2_u32(p->seed))
OP(ceil_log, o->u = chupa_ceil_log2_u32(p->seed))
OP(isqrt, o->u = chupa_isqrt_nearest_u32(p->seed))
OP(det, o->f = chupa_mat3_determinant(p->a.basis))
OP(apply, o->v = chupa_mat3_apply(p->a.basis, p->b.translation))
OP(transpose, o->m = chupa_mat3_transpose(p->a.basis))
OP(inverse3, o->m = chupa_mat3_inverse(p->a.basis, p->m[0]+2))
OP(vector, o->v = chupa_transform3_vector(p->a, p->b.translation))
OP(point, o->v = chupa_transform3_point(p->a, p->b.translation))
OP(inv_vector, o->v = chupa_transform3_inverse_vector(p->a, p->b.translation))
OP(inv_point, o->v = chupa_transform3_inverse_point(p->a, p->b.translation))
OP(inverse, o->t = chupa_transform3_inverse(p->a))
OP(compose, o->t = chupa_transform3_compose(p->a, p->b))
OP(matrix4, chupa_matrix_product(p->m, p->n, o->array))
OP(ray, o->u = chupa_sphere_query(p->a.translation, p->b.translation, .7f, &o->f))
OP(segment, o->u = chupa_sphere_query(p->a.translation, p->b.translation, .7f, NULL))
OP(clip, o->u = chupa_convex_clip3(p->quad, 4, (struct chupa_clip_plane3){1,0,0,0},
                                   o->array, 6, .0001f, false, NULL))
OP(blend, o->q = chupa_quaternion_blend(p->q, p->r, .25f))
OP(scene, struct chupa_transform3 world = chupa_transform3_compose(p->a, p->b);
          struct chupa_vec3 center = chupa_transform3_point(world, p->b.translation);
          o->u = chupa_sphere_query(center, p->a.translation, .7f, &o->f))

// Optional interposer is used only in a separate, untimed process.
#include <dlfcn.h>
static uint64_t (*allocation_count)(void);
static void measure(const char *name, void (*run)(void))
{
    run();
    uint64_t before = allocation_count ? allocation_count() : 0;
    mach_timebase_info_data_t timebase;
    mach_timebase_info(&timebase);
    uint64_t start = mach_absolute_time();
    for (int r = 0; r < rounds; ++r) {
        run();
        __asm__ volatile("" : : "r"(outputs), "r"(inputs) : "memory");
    }
    uint64_t elapsed = (mach_absolute_time() - start) * timebase.numer / timebase.denom;
    uint64_t allocations = allocation_count ? allocation_count() - before : 0;
    printf("%s %.4f %llu\n", name, (double)elapsed / (N * rounds), allocations);
}
#define RUN(name) measure("single_" #name, calls_##name); measure("batch_" #name, batch_##name)
int main(void)
{
    allocation_count = dlsym(RTLD_DEFAULT, "benchmark_allocation_count");
    if (getenv("DYLD_INSERT_LIBRARIES") && !allocation_count) return 1;
    if (allocation_count) {
        uint64_t before = allocation_count();
        void *volatile probe = malloc(32);
        if (!probe || allocation_count() == before) return 2;
        free(probe);
    }
    initialize();
    RUN(copy); RUN(external); RUN(advance); RUN(next); RUN(floor_log); RUN(ceil_log); RUN(isqrt);
    RUN(det); RUN(apply); RUN(transpose); RUN(inverse3); RUN(vector); RUN(point);
    RUN(inv_vector); RUN(inv_point); RUN(inverse); RUN(compose); RUN(matrix4);
    RUN(ray); RUN(segment); RUN(clip); RUN(blend); RUN(scene);
}
