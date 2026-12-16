#include "object_catalog.h"
#include "v5_tags.h"
#include <math.h>
#include <stdlib.h>

struct object_entry {
    uint32_t tag, datum, sound_datum;
    struct chupa_object_info info;
    union {
        struct chupa_equipment_info equipment;
        struct {
            struct chupa_device_info device;
            struct chupa_machine_info machine;
        } mechanism;
    } detail;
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

static int decode_machine(const unsigned char *p, struct chupa_machine_info *out)
{
    /* v5: 380-byte object + 276-byte device + 148-byte machine. Use
     * precomputed per-tick speeds and ticks, not rounded authoring times. */
    out->activation_radius = v5_f32le(p+540);
    out->depowered_velocity = v5_f32le(p+640);
    out->powered_velocity = v5_f32le(p+648);
    out->type = content_u16le(p+656);
    out->flags = content_u16le(p+658);
    uint32_t node = content_u16le(p+746);
    uint32_t ticks = content_u32le(p+800);
    if (out->type > 2 || (node != UINT16_MAX && node > INT16_MAX) ||
        ticks > INT32_MAX || !isfinite(out->depowered_velocity) ||
        !isfinite(out->powered_velocity)) return 0;
    out->elevator_node = node == UINT16_MAX ? -1 : (int32_t)node;
    out->door_open_ticks = (int32_t)ticks;
    return 1;
}

static int decode_detail(const struct v5_tags *tags, const unsigned char *entry, struct object_entry *record)
{
    uint32_t address = content_u32le(entry+20);
    uint16_t type = record->info.type;
    if (type == 3) {
        /* Common object (380 bytes), item (396), then the equipment block. */
        const unsigned char *p = v5_resolve(tags,address,800);
        if (!p || memcmp(entry,"piqe",4)) return 0;
        struct chupa_equipment_info *out = &record->detail.equipment;
        out->powerup_type = content_u16le(p+776);
        uint32_t kind = content_u16le(p+778);
        out->grenade_type = kind <= INT16_MAX ? (int32_t)kind : (int32_t)kind - 65536;
        record->sound_datum = content_u32le(p+796);
        out->duration_seconds = v5_f32le(p+780);
        return out->powerup_type < 7 && isfinite(out->duration_seconds) &&
               resource(tags,record->sound_datum,"!dns",&out->pickup_sound);
    }
    if (type >= 7 && type <= 9) {
        static const char *const classes[] = {"hcam","lrtc","ifil"};
        const unsigned char *p = v5_resolve(tags,address,type == 7 ? 804 : 544);
        if (!p || memcmp(entry,classes[type-7],4)) return 0;
        if (type == 7 && !decode_machine(p,&record->detail.mechanism.machine)) return 0;
        p += 380;
        struct chupa_device_info *out = &record->detail.mechanism.device;
        out->flags = content_u32le(p);
        out->power_seconds = v5_f32le(p+4);
        out->powered_seconds = v5_f32le(p+12);
        out->depowered_seconds = v5_f32le(p+20);
        out->delay_seconds = v5_f32le(p+132);
        out->activation_radius = v5_f32le(p+160);
        return isfinite(out->power_seconds) && isfinite(out->powered_seconds) &&
               isfinite(out->depowered_seconds) && isfinite(out->delay_seconds) &&
               isfinite(out->activation_radius);
    }
    return 1;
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
        if (!decode(&tags,entry,&next[at].info) || !decode_detail(&tags,entry,&next[at])) {
            free(next);
            return 0;
        }
        next[at].datum = content_u32le(entry+12);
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

static const struct object_entry *find_object(uint32_t tag)
{
    uint32_t lo = 0, hi = count;
    while (lo < hi) {
        uint32_t mid = lo+(hi-lo)/2;
        if (entries[mid].tag == tag) return &entries[mid];
        if (entries[mid].tag < tag) lo = mid+1;
        else hi = mid;
    }
    return NULL;
}

int chupa_object_info(uint32_t tag, struct chupa_object_info *out)
{
    const struct object_entry *entry = find_object(tag);
    if (!entry || !out) return 0;
    *out = entry->info;
    return 1;
}

int chupa_equipment_info(uint32_t tag, struct chupa_equipment_info *out)
{
    const struct object_entry *entry = find_object(tag);
    if (!entry || !out || entry->info.type != 3) return 0;
    *out = entry->detail.equipment;
    return 1;
}

int chupa_equipment_for_datum(uint32_t datum, struct chupa_equipment_info *out, uint32_t *sound_datum)
{
    const struct object_entry *entry = find_object(datum & UINT16_MAX);
    if (!entry || !out || !sound_datum || entry->info.type != 3 ||
        entry->datum != datum) return 0;
    *out = entry->detail.equipment;
    *sound_datum = entry->sound_datum;
    return 1;
}

int chupa_machine_for_datum(uint32_t datum, struct chupa_machine_info *out)
{
    const struct object_entry *entry = find_object(datum & UINT16_MAX);
    if (!entry || !out || entry->info.type != 7 || entry->datum != datum) return 0;
    *out = entry->detail.mechanism.machine;
    return 1;
}

int chupa_device_info(uint32_t tag, struct chupa_device_info *out)
{
    const struct object_entry *entry = find_object(tag);
    if (!entry || !out || entry->info.type < 7 || entry->info.type > 9) return 0;
    *out = entry->detail.mechanism.device;
    return 1;
}
