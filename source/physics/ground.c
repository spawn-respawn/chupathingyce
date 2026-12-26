#include "ground.h"
#include "../../port/linux/game/content_bytes.h"
#include <assert.h>
#include <math.h>
#ifdef CHUPA_BLOOD_PHYSICS
#include "blood_abi.h"

bool ground_query(const unsigned char *data, size_t size, struct ground_probe *probe)
{
    if (!data || !probe || !isfinite(probe->x) || !isfinite(probe->y) || !isfinite(probe->z))
        return false;
    struct chupa_blood_ground_result result = chupa_blood_physics_ground_query(
        data, size, probe->x, probe->y, probe->z, probe->hit, probe->height,
        probe->surface, probe->material);
    if (!result.ok) return false;
    probe->hit = result.hit;
    probe->height = result.height;
    probe->surface = result.surface;
    probe->material = result.material;
    return true;
}

#else
enum { NODES, PLANES, LEAVES, REFERENCES, NODES2D, SURFACES, EDGES, VERTICES, MATERIALS, TABLES };
struct table { const unsigned char *data; uint32_t count; };
static const size_t stride[TABLES] = {12, 16, 8, 8, 20, 12, 24, 16, 2};

static double number(const unsigned char *p)
{
    assert(p != NULL);
    uint32_t bits = content_u32le(p);
    float value;
    typedef char require_binary32[sizeof(value) == sizeof(bits) ? 1 : -1];
    (void)sizeof(require_binary32);
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static bool contains(const struct table *t, uint32_t face, uint32_t first,
                     const struct ground_probe *p, bool *inside)
{
    uint32_t index = first, start = 0, previous = 0;
    bool positive = false, negative = false;
    for (unsigned step = 0; step < 8; step++) {
        if (index >= t[EDGES].count) return false;
        const unsigned char *edge = t[EDGES].data + 24u * index;
        unsigned side = content_u32le(edge+16) == face ? 0 : 4;
        if (content_u32le(edge+16+side) != face) return false;
        uint32_t a = content_u32le(edge+side), b = content_u32le(edge+4-side);
        if (a >= t[VERTICES].count || b >= t[VERTICES].count) return false;
        if (step == 0) start = a;
        else if (previous != a) return false;
        previous = b;
        const unsigned char *u = t[VERTICES].data + 16u*a;
        const unsigned char *v = t[VERTICES].data + 16u*b;
        double ax = number(u), ay = number(u+4);
        double cross = (number(v)-ax)*(p->y-ay) - (number(v+4)-ay)*(p->x-ax);
        if (!isfinite(cross)) return false;
        positive |= cross > 1e-8;
        negative |= cross < -1e-8;
        index = content_u32le(edge+8+side);
        if (index == first) {
            *inside = positive != negative;
            return step >= 2 && previous == start;
        }
    }
    return false;
}

static bool sample(const struct table *t, uint32_t i, struct ground_probe *p)
{
    const unsigned char *face = t[SURFACES].data + 12u*i;
    uint32_t plane = content_u32le(face), index = plane & 0x7fffffff;
    uint16_t material = content_u16le(face+10);
    if (index >= t[PLANES].count || (material != UINT16_MAX && material >= t[MATERIALS].count))
        return false;
    const unsigned char *eq = t[PLANES].data + 16u*index;
    double nz = number(eq+8);
    if (!isfinite(nz)) return false;
    if ((plane == index ? nz : -nz) <= 1e-6) return true;
    double z = (number(eq+12) - number(eq)*p->x - number(eq+4)*p->y) / nz;
    if (!isfinite(z)) return false;
    if (z > p->z || (p->hit && z <= p->height)) return true;
    bool inside;
    if (!contains(t, i, content_u32le(face+4), p, &inside)) return false;
    if (inside) {
        p->hit = true;
        p->height = z;
        p->surface = i;
        p->material = -1;
        if (material != UINT16_MAX) {
            int value = content_u16le(t[MATERIALS].data + 2u*material);
            p->material = value > INT16_MAX ? value - 65536 : value;
        }
    }
    return true;
}

bool ground_query(const unsigned char *data, size_t size, struct ground_probe *probe)
{
    size_t offset = 8 + TABLES*4;
    if (!data || !probe || size < offset || size > UINT32_MAX || memcmp(data, "CBSP", 4) ||
        content_u32le(data+4) != 1 || !isfinite(probe->x) || !isfinite(probe->y) ||
        !isfinite(probe->z)) return false;
    struct table t[TABLES];
    for (size_t i = 0; i < TABLES; i++) {
        uint32_t count = content_u32le(data+8+4*i);
        if (count > (size-offset)/stride[i]) return false;
        t[i] = (struct table){data+offset, count};
        offset += stride[i]*count;
    }
    if (offset != size) return false;
    for (uint32_t surface = 0; surface < t[SURFACES].count; surface++) {
        if (!sample(t, surface, probe)) return false;
    }
    return true;
}
#endif
