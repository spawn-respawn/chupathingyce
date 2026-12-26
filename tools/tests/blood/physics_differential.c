#include "../../../source/physics/bsp_query.h"
#include "../../../source/physics/ground.h"
#include "../../../source/physics/walker.h"
#include "../../../source/core/fixed_step.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool ref_bsp_open(struct bsp_view *, const unsigned char *, size_t);
bool ref_bsp_sweep(const struct bsp_view *, struct bsp_point, struct bsp_point,
                   double, double, struct bsp_hit *);
bool ref_bsp_raycast(const struct bsp_view *, struct bsp_point, struct bsp_point,
                     double, struct bsp_hit *);
bool ref_ground_query(const unsigned char *, size_t, struct ground_probe *);
bool ref_walker_step(const struct bsp_view *, const struct walker_config *,
                     struct walker *, double, double, bool, double);
uint32_t ref_chupa_fixed_step_ticks(struct chupa_fixed_step *, uint64_t, uint32_t, uint32_t);

enum { FIXTURE_BYTES = 458, RANDOM_SWEEPS = 500, RANDOM_RAYS = 300,
       RANDOM_GROUND = 300, RANDOM_WALKS = 60, WALK_TICKS = 45 };

static uint64_t rng = 0x9e3779b97f4a7c15ull;
static uint64_t next(void)
{
    rng = rng * 6364136223846793005ull + 1442695040888963407ull;
    return rng;
}
static double uniform(double lo, double hi)
{
    return lo + (hi - lo) * ((double)(next() >> 11) * 0x1.0p-53);
}

static bool close(double a, double b, double tolerance)
{
    return fabs(a - b) <= tolerance * (1.0 + fmax(fabs(a), fabs(b)));
}

static bool hit_equal(const struct bsp_hit *a, const struct bsp_hit *b)
{
    return a->hit == b->hit && a->surface == b->surface &&
        a->tested == b->tested && a->material == b->material &&
        close(a->fraction, b->fraction, 1e-10) &&
        close(a->normal.x, b->normal.x, 1e-10) &&
        close(a->normal.y, b->normal.y, 1e-10) &&
        close(a->normal.z, b->normal.z, 1e-10);
}

static bool probe_equal(const struct ground_probe *a, const struct ground_probe *b)
{
    return a->hit == b->hit && a->surface == b->surface && a->material == b->material &&
        close(a->height, b->height, 1e-10);
}

static bool walker_equal(const struct walker *a, const struct walker *b)
{
    return a->grounded == b->grounded && a->jump_held == b->jump_held &&
        close(a->center.x, b->center.x, 1e-9) &&
        close(a->center.y, b->center.y, 1e-9) &&
        close(a->center.z, b->center.z, 1e-9) &&
        close(a->vertical_speed, b->vertical_speed, 1e-9);
}

static int compare_sweep(const struct bsp_view *ref, const struct bsp_view *blood,
                         struct bsp_point center, struct bsp_point delta,
                         double radius, double axis)
{
    struct bsp_hit a = {0}, b = {0};
    bool oa = ref_bsp_sweep(ref, center, delta, radius, axis, &a);
    bool ob = bsp_sweep(blood, center, delta, radius, axis, &b);
    if (oa != ob || (oa && !hit_equal(&a, &b))) {
        fprintf(stderr, "sweep mismatch ok=%d/%d center=%g,%g,%g delta=%g,%g,%g r=%g a=%g "
                "hit=%d/%d frac=%.17g/%.17g tested=%u/%u surf=%u/%u mat=%d/%d\n",
                oa, ob, center.x, center.y, center.z, delta.x, delta.y, delta.z,
                radius, axis, a.hit, b.hit, a.fraction, b.fraction,
                a.tested, b.tested, a.surface, b.surface, a.material, b.material);
        return 0;
    }
    return 1;
}

static int compare_ray(const struct bsp_view *ref, const struct bsp_view *blood,
                       struct bsp_point start, struct bsp_point direction, double distance)
{
    struct bsp_hit a = {0}, b = {0};
    bool oa = ref_bsp_raycast(ref, start, direction, distance, &a);
    bool ob = bsp_raycast(blood, start, direction, distance, &b);
    if (oa != ob || (oa && !hit_equal(&a, &b))) {
        fprintf(stderr, "raycast mismatch ok=%d/%d\n", oa, ob);
        return 0;
    }
    return 1;
}

static int compare_ground(const unsigned char *data, size_t size, struct ground_probe probe)
{
    struct ground_probe a = probe, b = probe;
    bool oa = ref_ground_query(data, size, &a);
    bool ob = ground_query(data, size, &b);
    if (oa != ob || (oa && !probe_equal(&a, &b))) {
        fprintf(stderr, "ground mismatch ok=%d/%d at %.6f %.6f %.6f: %d/%.9f/%d vs %d/%.9f/%d\n",
                oa, ob, probe.x, probe.y, probe.z, a.hit, a.height, a.material,
                b.hit, b.height, b.material);
        return 0;
    }
    return 1;
}

static int compare_walk(const struct bsp_view *ref, const struct bsp_view *blood,
                        const struct walker_config *config, struct walker start)
{
    struct walker a = start, b = start;
    for (int i = 0; i < WALK_TICKS; i++) {
        double vx = uniform(-3, 3), vy = uniform(-3, 3);
        bool jump = (next() & 15) == 0;
        double seconds = (next() & 3) ? 1.0 / 60.0 : 0.05;
        if ((next() & 63) == 0) seconds = 0;
        bool oa = ref_walker_step(ref, config, &a, vx, vy, jump, seconds);
        bool ob = walker_step(blood, config, &b, vx, vy, jump, seconds);
        if (oa != ob || (oa && !walker_equal(&a, &b))) {
            fprintf(stderr, "walker mismatch tick %d ok=%d/%d\n", i, oa, ob);
            return 0;
        }
    }
    return 1;
}

static int compare_fixed_step(void)
{
    for (int i = 0; i < 20000; i++) {
        uint64_t elapsed = next() >> (next() % 40);
        uint32_t max_ticks = (uint32_t)(next() % 9);
        uint32_t tick_ns = 1 + (uint32_t)(next() % 1000000);
        uint32_t remainder_ns = (uint32_t)(next() % tick_ns);
        struct chupa_fixed_step a = {remainder_ns}, b = {remainder_ns};
        uint32_t ta = ref_chupa_fixed_step_ticks(&a, elapsed, tick_ns, max_ticks);
        uint32_t tb = chupa_fixed_step_ticks(&b, elapsed, tick_ns, max_ticks);
        if (ta != tb || a.remainder_ns != b.remainder_ns) {
            fprintf(stderr, "fixed step mismatch ticks=%u/%u rem=%u/%u\n",
                    ta, tb, a.remainder_ns, b.remainder_ns);
            return 0;
        }
    }
    uint64_t extreme = UINT64_MAX;
    struct chupa_fixed_step a = {0}, b = {0};
    if (ref_chupa_fixed_step_ticks(&a, extreme, 1, 4) !=
        chupa_fixed_step_ticks(&b, extreme, 1, 4) || a.remainder_ns != b.remainder_ns)
        return 0;
    return 1;
}

int main(void)
{
    static unsigned char fixtures[3][FIXTURE_BYTES];
    for (int f = 0; f < 3; f++) {
        if (fread(fixtures[f], 1, FIXTURE_BYTES, stdin) != FIXTURE_BYTES) return 2;
    }
    struct walker_config config = {.12, .18, 3.22, 1.55, .70, .0003};
    for (int fixture_index = 0; fixture_index < 3; fixture_index++) {
        unsigned char *data = fixtures[fixture_index];
        struct bsp_view ref = {0}, blood = {0};
        if (!ref_bsp_open(&ref, data, FIXTURE_BYTES) || !bsp_open(&blood, data, FIXTURE_BYTES)) {
            fprintf(stderr, "valid fixture %d rejected\n", fixture_index);
            return 1;
        }
        for (int sweep_index = 0; sweep_index < RANDOM_SWEEPS; sweep_index++) {
            struct bsp_point center = {uniform(-4, 4), uniform(-4, 4), uniform(-1, 4)};
            struct bsp_point delta = {uniform(-6, 6), uniform(-6, 6), uniform(-6, 6)};
            static const double radii[] = {0, .12, .2, -.1, 1};
            static const double axes[] = {0, .18, -.1, .3};
            if (!compare_sweep(&ref, &blood, center, delta,
                               radii[next() % 5], axes[next() % 4])) return 1;
        }
        for (int ray_index = 0; ray_index < RANDOM_RAYS; ray_index++) {
            struct bsp_point start = {uniform(-4, 4), uniform(-4, 4), uniform(0, 4)};
            struct bsp_point direction = {uniform(-1, 1), uniform(-1, 1), uniform(-1, 1)};
            double distance = (next() & 7) ? uniform(0, 12) : (next() & 1 ? 0 : -1);
            if (!compare_ray(&ref, &blood, start, direction, distance)) return 1;
        }
        for (int ground_index = 0; ground_index < RANDOM_GROUND; ground_index++) {
            struct ground_probe probe = {
                uniform(-10, 10), uniform(-10, 10), uniform(-2, 5),
                (next() & 3) == 0, uniform(-1, 1),
                (uint32_t)(next() % 8), (int)(next() % 12) - 2,
            };
            if (!compare_ground(data, FIXTURE_BYTES, probe)) return 1;
        }
        for (int walk_index = 0; walk_index < RANDOM_WALKS; walk_index++) {
            struct walker start = {
                {uniform(-2, 2), uniform(-2, 2), uniform(.3, 3)},
                uniform(-1, 1), (next() & 1) != 0, false,
            };
            if (!compare_walk(&ref, &blood, &config, start)) return 1;
        }
        /* Malformed variants reject through both the reference and Blood. */
        unsigned char bad[FIXTURE_BYTES + 1];
        memcpy(bad, data, FIXTURE_BYTES);
        struct bsp_view tmp;
        if (ref_bsp_open(&tmp, bad, FIXTURE_BYTES - 1) || bsp_open(&tmp, bad, FIXTURE_BYTES - 1)) {
            fprintf(stderr, "truncation accepted\n");
            return 1;
        }
        memcpy(bad, data, FIXTURE_BYTES);
        bad[FIXTURE_BYTES] = 0;
        if (ref_bsp_open(&tmp, bad, FIXTURE_BYTES + 1) || bsp_open(&tmp, bad, FIXTURE_BYTES + 1)) {
            fprintf(stderr, "trailing byte accepted\n");
            return 1;
        }
        static const size_t corrupt[] = {0, 4, 8, 12, 44, 44 + 12, 44 + 12 + 32 + 2, 200};
        for (size_t k = 0; k < sizeof(corrupt) / sizeof(corrupt[0]); k++) {
            memcpy(bad, data, FIXTURE_BYTES);
            bad[corrupt[k]] ^= 0xff;
            bool a = ref_bsp_open(&tmp, bad, FIXTURE_BYTES);
            bool b = bsp_open(&tmp, bad, FIXTURE_BYTES);
            if (a != b) {
                fprintf(stderr, "malformed open mismatch at %zu: %d/%d\n", corrupt[k], a, b);
                return 1;
            }
        }
        /* A mutated backing buffer is rejected by both open views. */
        memcpy(bad, data, FIXTURE_BYTES);
        if (!ref_bsp_open(&ref, bad, FIXTURE_BYTES) || !bsp_open(&blood, bad, FIXTURE_BYTES))
            return 1;
        memset(bad + 52, 0xff, 4);
        struct bsp_hit ha = {0}, hb = {0};
        bool sa = ref_bsp_sweep(&ref, (struct bsp_point){0, 0, 1},
                                (struct bsp_point){0, 0, -2}, 0, 0, &ha);
        bool sb = bsp_sweep(&blood, (struct bsp_point){0, 0, 1},
                            (struct bsp_point){0, 0, -2}, 0, 0, &hb);
        if (sa != sb) {
            fprintf(stderr, "mutated view mismatch\n");
            return 1;
        }
    }
    if (!compare_fixed_step()) return 1;
    puts("physics differential: sweep, raycast, ground, walker and fixed-step matched");
    return 0;
}
