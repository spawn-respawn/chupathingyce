#include "bsp_query.h"
#include "../../port/linux/game/content_bytes.h"
#include <math.h>
#ifdef CHUPA_BLOOD_PHYSICS
#include "blood_abi.h"
#endif

typedef struct bsp_point vec;
enum { NODE, PLANE, LEAF, REF, TREE, FACE, EDGE, VERT, MAT };
static const size_t stride[BSP_TABLE_COUNT] = {12,16,8,8,20,12,24,16,2};
#define EMPTY UINT32_MAX
#define TERMINAL UINT32_C(0x80000000)

#ifndef CHUPA_BLOOD_PHYSICS
static vec add(vec a, vec b) { return (vec){a.x+b.x,a.y+b.y,a.z+b.z}; }
static vec mul(vec a, double s) { return (vec){a.x*s,a.y*s,a.z*s}; }
static vec sub(vec a, vec b) { return add(a,mul(b,-1)); }
static double dot(vec a, vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
static vec cross(vec a, vec b)
{
    return (vec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
static double length(vec a) { return sqrt(dot(a,a)); }
#endif
static double scalar(const unsigned char *p)
{
    uint32_t bits = content_u32le(p);
    float value;
    memcpy(&value,&bits,sizeof(bits));
    return value;
}
#ifndef CHUPA_BLOOD_PHYSICS
static vec point(const unsigned char *p) { return (vec){scalar(p),scalar(p+4),scalar(p+8)}; }
#endif
static const unsigned char *row(const struct bsp_view *v, unsigned table, uint32_t i)
{
    return i < v->table[table].count ? v->table[table].bytes + i*stride[table] : NULL;
}

size_t bsp_table_stride(unsigned table)
{
    return table < BSP_TABLE_COUNT ? stride[table] : 0;
}

static bool branch_valid(uint32_t branch, uint32_t nodes, uint32_t leaves)
{
    if (branch == EMPTY) return true;
    return branch & TERMINAL ? (branch & ~TERMINAL) < leaves : branch < nodes;
}

bool bsp_tables_valid(const struct bsp_view *v)
{
    if (!v) return false;
#ifdef CHUPA_BLOOD_PHYSICS
    if (v->data && v->size) return chupa_blood_physics_bsp_valid(v->data, v->size);
#endif
    const struct bsp_table *t = v->table;
    uint32_t i;
    for (i=0; i<BSP_TABLE_COUNT; i++) {
        if (t[i].count && (!t[i].bytes || t[i].count > UINT32_MAX/stride[i])) return false;
    }
    for (i=0; i<t[NODE].count; i++) {
        const unsigned char *p = row(v,NODE,i);
        if (content_u32le(p) >= t[PLANE].count ||
            !branch_valid(content_u32le(p+4),t[NODE].count,t[LEAF].count) ||
            !branch_valid(content_u32le(p+8),t[NODE].count,t[LEAF].count)) return false;
    }
    for (i=0; i<t[LEAF].count; i++) {
        const unsigned char *p = row(v,LEAF,i);
        uint32_t count = content_u16le(p+2);
        if (count > INT16_MAX || (count && !chupa_asset_range_valid(t[REF].count,content_u32le(p+4),count)))
            return false;
    }
    for (i=0; i<t[REF].count; i++) {
        const unsigned char *p = row(v,REF,i);
        if ((content_u32le(p) & ~TERMINAL) >= t[PLANE].count ||
            !branch_valid(content_u32le(p+4),t[TREE].count,t[FACE].count)) return false;
    }
    for (i=0; i<t[TREE].count; i++) {
        const unsigned char *p = row(v,TREE,i);
        if (!branch_valid(content_u32le(p+12),t[TREE].count,t[FACE].count) ||
            !branch_valid(content_u32le(p+16),t[TREE].count,t[FACE].count)) return false;
    }
    for (i=0; i<t[FACE].count; i++) {
        const unsigned char *p = row(v,FACE,i);
        uint16_t material = content_u16le(p+10);
        if ((content_u32le(p) & ~TERMINAL) >= t[PLANE].count || content_u32le(p+4) >= t[EDGE].count ||
            (material != UINT16_MAX && (material > INT16_MAX || material >= t[MAT].count))) return false;
    }
    for (i=0; i<t[EDGE].count; i++) {
        const unsigned char *p = row(v,EDGE,i);
        for (unsigned side=0; side<2; side++, p+=4) {
            uint32_t face = content_u32le(p+16);
            if (content_u32le(p) >= t[VERT].count ||
                (face != EMPTY && (face >= t[FACE].count || content_u32le(p+8) >= t[EDGE].count))) return false;
        }
    }
    for (i=0; i<t[VERT].count; i++) {
        uint32_t edge = content_u32le(row(v,VERT,i)+12);
        if (edge != EMPTY && edge >= t[EDGE].count) return false;
    }
    const unsigned vectors[] = {PLANE,TREE,VERT};
    for (unsigned j=0; j<3; j++) {
        unsigned table = vectors[j];
        for (uint32_t i=0; i<t[table].count; i++) {
            const unsigned char *p = row(v,table,i);
            for (unsigned k=0; k<(table == PLANE ? 4u : 3u); k++)
                if (!isfinite(scalar(p+4*k))) return false;
        }
    }
    return true;
}

bool bsp_open(struct bsp_view *view, const unsigned char *data, size_t size)
{
#ifdef CHUPA_BLOOD_PHYSICS
    size_t offset = BSP_HEADER_BYTES;
    if (!view || !data || size < offset || size > UINT32_MAX || memcmp(data,"CBSP",4) ||
        content_u32le(data+4) != 1 || !chupa_blood_physics_bsp_valid(data,size)) return false;
    struct bsp_view tmp = {.data = data, .size = size};
    for (unsigned i=0; i<BSP_TABLE_COUNT; i++) {
        uint32_t count = content_u32le(data+8+i*4);
        tmp.table[i] = (struct bsp_table){data+offset,count};
        offset += (size_t)count*stride[i];
    }
    if (offset != size) return false;
    *view = tmp;
    return true;
#else
    size_t offset = BSP_HEADER_BYTES;
    if (!view || !data || size < offset || size > UINT32_MAX || memcmp(data,"CBSP",4) ||
        content_u32le(data+4) != 1) return false;
    struct bsp_view tmp = {.data = data, .size = size};
    for (unsigned i=0; i<BSP_TABLE_COUNT; i++) {
        uint32_t count = content_u32le(data+8+i*4);
        if (count > (size-offset)/stride[i]) return false;
        tmp.table[i] = (struct bsp_table){data+offset,count};
        offset += count*stride[i];
    }
    if (offset != size || !bsp_tables_valid(&tmp)) return false;
    *view = tmp;
    return true;
#endif
}

#ifdef CHUPA_BLOOD_PHYSICS

bool bsp_sweep(const struct bsp_view *v, struct bsp_point center, struct bsp_point delta,
               double radius, double axis, struct bsp_hit *hit)
{
    if (!v || !hit || !v->data || !v->size) return false;
    const struct chupa_blood_bsp_point c = {center.x, center.y, center.z};
    const struct chupa_blood_bsp_point d = {delta.x, delta.y, delta.z};
    struct chupa_blood_bsp_result result = chupa_blood_physics_bsp_sweep(
        v->data, v->size, &c, &d, radius, axis);
    if (!result.ok) return false;
    hit->hit = result.hit.hit;
    hit->fraction = result.hit.fraction;
    hit->normal = (struct bsp_point){result.hit.normal.x, result.hit.normal.y, result.hit.normal.z};
    hit->surface = result.hit.surface;
    hit->tested = result.hit.tested;
    hit->material = result.hit.material;
    return true;
}

bool bsp_raycast(const struct bsp_view *v, struct bsp_point start, struct bsp_point direction,
                 double distance, struct bsp_hit *hit)
{
    if (!v || !hit || !v->data || !v->size) return false;
    const struct chupa_blood_bsp_point s = {start.x, start.y, start.z};
    const struct chupa_blood_bsp_point d = {direction.x, direction.y, direction.z};
    struct chupa_blood_bsp_result result = chupa_blood_physics_bsp_raycast(
        v->data, v->size, &s, &d, distance);
    if (!result.ok) return false;
    hit->hit = result.hit.hit;
    hit->fraction = result.hit.fraction;
    hit->normal = (struct bsp_point){result.hit.normal.x, result.hit.normal.y, result.hit.normal.z};
    hit->surface = result.hit.surface;
    hit->tested = result.hit.tested;
    hit->material = result.hit.material;
    return true;
}

#else
struct sweep {
    const struct bsp_view *view;
    vec start, delta;
    double radius, axis;
    struct bsp_hit best;
    uint32_t budget;
};

static void contact(struct sweep *s, double t, vec normal)
{
    if (t < 0 || t > s->best.fraction || dot(normal,s->delta) >= -1e-10) return;
    if (s->best.hit && t == s->best.fraction) return;
    s->best.hit = true;
    s->best.fraction = t;
    s->best.normal = normal;
}

/* Quadratic intersection with a vertex or the lateral surface of a finite edge.
 * Remove the velocity component parallel to the edge before solving. */
static void rounded(struct sweep *s, vec a, vec edge)
{
    vec offset = sub(s->start,a), speed = s->delta;
    double square = dot(edge,edge), along = 0, rate = 0;
    if (square > 0) {
        along = dot(offset,edge)/square;
        rate = dot(speed,edge)/square;
        offset = sub(offset,mul(edge,along));
        speed = sub(speed,mul(edge,rate));
    }
    double aa = dot(speed,speed), b = dot(offset,speed);
    double c = dot(offset,offset)-s->radius*s->radius;
    double discriminant = b*b-aa*c;
    if (b >= 0 || aa <= 0 || discriminant < 0) return;
    double t = c <= 0 ? 0 : c/(-b+sqrt(discriminant));
    if (t > s->best.fraction || along+t*rate < 0 || along+t*rate > 1) return;
    vec normal = add(offset,mul(speed,t));
    double norm = length(normal);
    if (norm > 1e-12) contact(s,t,mul(normal,1/norm));
}

static void flat(struct sweep *s, const vec *points, unsigned count, vec normal, double distance)
{
    double speed = dot(normal,s->delta);
    if (fabs(speed) < 1e-12) return;
    double gap = dot(normal,s->start)-distance;
    if (speed > 0) {
        normal = mul(normal,-1);
        speed = -speed;
        gap = -gap;
    }
    if (gap < -1e-7) return;
    double t = fmax(0,(gap-s->radius)/-speed);
    if (t > s->best.fraction) return;
    vec center = add(s->start,mul(s->delta,t));
    bool positive = false, negative = false;
    for (unsigned i=0; i<count; i++) {
        vec a = points[i], b = points[(i+1)%count];
        double sign = dot(cross(sub(b,a),sub(center,a)),normal);
        positive |= sign > 1e-8;
        negative |= sign < -1e-8;
    }
    if (positive != negative) contact(s,t,normal);
}

/* Sweep a sphere against the polygon extruded by the vertical capsule axis.
 * Its boundary consists of translated faces, edge quads and rounded features. */
static void polygon(struct sweep *s, const vec *vertices, unsigned count, vec normal, double d)
{
    vec axis = {0,0,s->axis};
    double sign = dot(normal,s->delta) < 0 ? 1 : -1;
    vec shift = mul(axis, normal.z*sign >= 0 ? 1 : -1);
    vec cap[8];
    for (unsigned j=0; j<count; j++) cap[j] = add(vertices[j],shift);
    flat(s,cap,count,normal,d+dot(shift,normal));
    if (s->radius == 0) return;
    for (unsigned i=0; i<count; i++) {
        vec a = vertices[i], b = vertices[(i+1)%count], edge = sub(b,a);
        vec quad[] = {add(a,axis),add(b,axis),sub(b,axis),sub(a,axis)};
        rounded(s,quad[0],(vec){0});
        rounded(s,quad[0],edge);
        if (s->axis == 0) continue;
        rounded(s,quad[3],(vec){0});
        rounded(s,quad[3],edge);
        rounded(s,quad[3],mul(axis,2));
        vec side = cross(edge,axis);
        double norm = length(side);
        if (norm > 1e-12) {
            side = mul(side,1/norm);
            flat(s,quad,4,side,dot(side,a));
        }
    }
}

static bool surface(struct sweep *s, uint32_t index)
{
    const struct bsp_view *v = s->view;
    const unsigned char *face = row(v,FACE,index);
    if (!face) return false;
    const unsigned char *plane = row(v,PLANE,content_u32le(face) & ~TERMINAL);
    if (!plane) return false;
    vec normal = point(plane);
    double norm = length(normal), d = scalar(plane+12);
    if (!isfinite(norm) || norm < 1e-8 || !isfinite(d)) return false;
    normal = mul(normal,1/norm);
    d /= norm;
    double gap = dot(normal,s->start)-d, reach = s->radius+s->axis*fabs(normal.z);
    double end = gap + dot(normal,s->delta)*s->best.fraction;
    if (fmin(gap,end) > reach+1e-5 || fmax(gap,end) < -reach-1e-5) return true;
    uint32_t first = content_u32le(face+4), e = first, start = 0, previous = 0;
    vec vertices[8];
    unsigned count = 0;
    do {
        const unsigned char *edge = row(v,EDGE,e);
        if (!edge || count == 8) return false;
        unsigned side = content_u32le(edge+16) == index ? 0 : 4;
        if (content_u32le(edge+16+side) != index) return false;
        uint32_t vertex = content_u32le(edge+side);
        const unsigned char *p = row(v,VERT,vertex);
        if (!p || (count && previous != vertex)) return false;
        if (!count) start = vertex;
        previous = content_u32le(edge+4-side);
        vertices[count] = point(p);
        if (!isfinite(length(vertices[count]))) return false;
        count++;
        e = content_u32le(edge+8+side);
    } while (e != first);
    if (count < 3 || previous != start) return false;
    bool had = s->best.hit;
    double before = s->best.fraction;
    s->best.tested++;
    polygon(s,vertices,count,normal,d);
    if (s->best.hit && (!had || before > s->best.fraction)) {
        s->best.surface = index;
        uint16_t material = content_u16le(face+10);
        const unsigned char *m = row(v,MAT,material);
        if (!m && material != UINT16_MAX) return false;
        int value = m ? content_u16le(m) : -1;
        s->best.material = value > INT16_MAX ? value-65536 : value;
    }
    return true;
}

/* A leaf's coplanar 2-D tree may contain several polygons. Visit all of them:
 * a finite radius can cross a split even when its center never does. */
static bool leaf(struct sweep *s, uint32_t index)
{
    const unsigned char *p = row(s->view,LEAF,index);
    if (!p) return false;
    uint32_t count = content_u16le(p+2), first = content_u32le(p+4);
    if (count && !chupa_asset_range_valid(s->view->table[REF].count,first,count)) return false;
    for (uint32_t i=0; i<count; i++) {
        uint32_t stack[128] = {content_u32le(row(s->view,REF,first+i)+4)};
        unsigned n = 1;
        while (n) {
            if (!s->budget) return false;
            s->budget--;
            uint32_t ref = stack[--n];
            if (ref == EMPTY) continue;
            if (ref & TERMINAL) {
                if (!surface(s,ref & ~TERMINAL)) return false;
            } else {
                const unsigned char *node = row(s->view,TREE,ref);
                if (!node || n > 126) return false;
                stack[n++] = content_u32le(node+12);
                stack[n++] = content_u32le(node+16);
            }
        }
    }
    return true;
}

bool bsp_sweep(const struct bsp_view *v, vec center, vec delta, double radius, double axis,
               struct bsp_hit *hit)
{
    if (!v || !hit || !isfinite(length(center)) || !isfinite(length(delta)) ||
        !isfinite(radius+axis) || radius < 0 || axis < 0 || (!radius && axis)) return false;
    struct sweep s = {v,center,delta,radius,axis,{.fraction=1},1000000};
    uint32_t stack[256] = {0};
    unsigned n = v->table[NODE].count ? 1 : 0;
    while (n) {
        if (!s.budget) return false;
        s.budget--;
        uint32_t ref = stack[--n];
        if (ref == EMPTY) continue;
        if (ref & TERMINAL) {
            if (!leaf(&s,ref & ~TERMINAL)) return false;
            continue;
        }
        const unsigned char *node = row(v,NODE,ref);
        if (!node || n > 254) return false;
        const unsigned char *plane = row(v,PLANE,content_u32le(node));
        if (!plane) return false;
        vec normal = point(plane);
        double start = dot(normal,center)-scalar(plane+12);
        double end = start+dot(normal,delta)*s.best.fraction;
        double pad = radius*length(normal)+axis*fabs(normal.z)+1e-5;
        if (!isfinite(start) || !isfinite(end) || !isfinite(pad)) return false;
        /* LIFO: visit the start side first so a nearby hit prunes later branches. */
        unsigned near_side = start >= 0 ? 8 : 4;
        if (fmin(start,end) <= pad && fmax(start,end) >= -pad)
            stack[n++] = content_u32le(node+12-near_side);
        stack[n++] = content_u32le(node+near_side);
    }
    *hit = s.best;
    return true;
}

bool bsp_raycast(const struct bsp_view *v, vec start, vec direction, double distance, struct bsp_hit *hit)
{
    double norm = length(direction);
    if (!isfinite(norm) || !norm || !isfinite(distance) || distance < 0) return false;
    return bsp_sweep(v,start,mul(direction,distance/norm),0,0,hit);
}

#endif
