#include "object_catalog.h"
#include "v5_tags.h"
#include <math.h>
#include <stdlib.h>

struct object_entry {
    uint32_t tag;
    struct chupa_object_info info;
};
static struct object_entry *entries;
static uint32_t count;

static int is_object(const unsigned char *entry)
{
    return !memcmp(entry,"ejbo",4) || !memcmp(entry+4,"ejbo",4) || !memcmp(entry+8,"ejbo",4);
}

/* Validate the full datum (including its identifier) before discarding the high bits. */
static int resource(const struct v5_tags *tags, uint32_t datum, const char *kind, uint32_t *slot)
{
    if (datum == UINT32_MAX) {
        *slot = UINT32_MAX;
        return 1;
    }
    uint32_t index = datum & UINT16_MAX;
    if (index >= tags->count) return 0;
    const unsigned char *entry = tags->data+V5_HEADER+index*V5_ENTRY;
    if (content_u32le(entry+12) != datum || memcmp(entry,kind,4)) return 0;
    *slot = index;
    return 1;
}

static int decode(const struct v5_tags *tags, const unsigned char *entry, struct chupa_object_info *out)
{
    const unsigned char *p = v5_resolve(tags,content_u32le(entry+20),144);
    if (!p) return 0;
    out->type = content_u16le(p);
    out->flags = content_u16le(p+2);
    out->radius = v5_f32le(p+4);
    if (!isfinite(out->radius) || out->radius < 0) return 0;
    for (unsigned i=0; i<3; i++) {
        out->center[i] = v5_f32le(p+8+4*i);
        out->origin[i] = v5_f32le(p+20+4*i);
        if (!isfinite(out->center[i]) || !isfinite(out->origin[i])) return 0;
    }
    return resource(tags,content_u32le(p+52),"edom",&out->model) &&
           resource(tags,content_u32le(p+68),"rtna",&out->animation_graph) &&
           resource(tags,content_u32le(p+124),"lloc",&out->collision_model) &&
           resource(tags,content_u32le(p+140),"syhp",&out->physics);
}

int object_catalog_open(const unsigned char *data, uint32_t bytes)
{
    struct v5_tags tags;
    if (entries || !v5_tags_open(&tags,data,bytes)) return 0;
    uint32_t objects = 0;
    for (uint32_t i=0; i<tags.count; i++) objects += is_object(data+V5_HEADER+i*V5_ENTRY);
    if (!objects) return 1;
    struct object_entry *next = calloc(objects,sizeof(*next));
    if (!next) return 0;
    uint32_t at = 0;
    for (uint32_t i=0; i<tags.count; i++) {
        const unsigned char *entry = data+V5_HEADER+i*V5_ENTRY;
        if (!is_object(entry)) continue;
        if (!decode(&tags,entry,&next[at].info)) {
            free(next);
            return 0;
        }
        next[at++].tag = i;
    }
    entries = next;
    count = objects;
    return 1;
}

void object_catalog_close(void)
{
    free(entries);
    entries = NULL;
    count = 0;
}

int chupa_object_info(uint32_t tag, struct chupa_object_info *out)
{
    if (!out) return 0;
    uint32_t lo = 0, hi = count;
    while (lo < hi) {
        uint32_t mid = lo+(hi-lo)/2;
        if (entries[mid].tag == tag) {
            *out = entries[mid].info;
            return 1;
        }
        if (entries[mid].tag < tag) lo = mid+1;
        else hi = mid;
    }
    return 0;
}
