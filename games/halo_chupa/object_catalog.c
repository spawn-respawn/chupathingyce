#include "object_catalog.h"
#ifdef CHUPA_BLOOD_OBJECTS
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static_assert(sizeof(struct chupa_object_info) == 48, "Blood object info layout");
static_assert(sizeof(struct item_values) == 12, "Blood item values layout");
static_assert(sizeof(struct equipment_values) == 12, "Blood equipment values layout");
static_assert(sizeof(struct machine_values) == 24, "Blood machine values layout");

extern uint64_t chupa_blood_halo_object_catalog(
    const unsigned char *tags, size_t tags_bytes,
    unsigned char *out, size_t out_bytes);

static unsigned char *portal_blob;
static size_t portal_bytes;
static uint32_t portal_objects, portal_details, portal_tags;

static uint32_t word(const unsigned char *data, size_t at)
{
    return (uint32_t)data[at] | (uint32_t)data[at+1] << 8 |
           (uint32_t)data[at+2] << 16 | (uint32_t)data[at+3] << 24;
}

static uint16_t half(const unsigned char *data, size_t at)
{
    return (uint16_t)((uint16_t)data[at] | (uint16_t)data[at+1] << 8);
}

static const unsigned char *detail_at(uint32_t index)
{
    return portal_blob + 16 + (size_t)portal_objects * 56 +
           (size_t)portal_tags * 2 + (size_t)index * 80;
}

void object_catalog_close(void)
{
    free(portal_blob);
    portal_blob = NULL;
    portal_bytes = 0;
    portal_objects = portal_details = portal_tags = 0;
}

int object_catalog_open(const unsigned char *data, uint32_t bytes)
{
    if (portal_blob || !data) return 0;
    uint64_t required = chupa_blood_halo_object_catalog(data, bytes, NULL, 0);
    if (!required || required > SIZE_MAX) return 0;
    unsigned char *blob = malloc((size_t)required);
    if (!blob) return 0;
    if (chupa_blood_halo_object_catalog(data, bytes, blob, (size_t)required) != required ||
        required < 16) {
        free(blob);
        return 0;
    }
    uint32_t objects = word(blob, 0), details = word(blob, 4), tags = word(blob, 8);
    uint64_t end = 16 + (uint64_t)objects * 56 + (uint64_t)tags * 2 + (uint64_t)details * 80;
    if (end != required || objects > tags || details > objects) {
        free(blob);
        return 0;
    }
    portal_blob = blob;
    portal_bytes = (size_t)required;
    portal_objects = objects;
    portal_details = details;
    portal_tags = tags;
    return 1;
}

uint32_t object_catalog_bytes(void)
{
    return portal_objects ? (uint32_t)portal_bytes : 0;
}

static const unsigned char *find_object(uint32_t tag)
{
    if (tag >= portal_tags) return NULL;
    const unsigned char *slots = portal_blob + 16 + (size_t)portal_objects * 56;
    uint32_t index = half(slots, (size_t)tag * 2);
    if (!index || index > portal_objects) return NULL;
    return portal_blob + 16 + (size_t)(index - 1) * 56;
}

static const unsigned char *find_detail(uint32_t datum, uint32_t type)
{
    const unsigned char *entry = find_object(datum & UINT16_MAX);
    if (!entry || word(entry, 0) != datum || half(entry, 48) != type) return NULL;
    uint32_t index = word(entry, 52);
    return index != UINT32_MAX && index < portal_details ? detail_at(index) : NULL;
}

int chupa_object_info(uint32_t tag, struct chupa_object_info *out)
{
    const unsigned char *entry = find_object(tag);
    if (!entry || !out) return 0;
    memcpy(out, entry + 4, sizeof(*out));
    return 1;
}

int chupa_equipment_info(uint32_t tag, struct chupa_equipment_info *out)
{
    const unsigned char *entry = find_object(tag);
    if (!entry || !out || half(entry, 48) != 3) return 0;
    uint32_t index = word(entry, 52);
    if (index >= portal_details) return 0;
    const unsigned char *detail = detail_at(index);
    uint32_t sound = word(detail, 24);
    out->powerup_type = half(detail, 16);
    out->pickup_sound = sound == UINT32_MAX ? UINT32_MAX : sound & UINT16_MAX;
    out->grenade_type = (int16_t)half(detail, 18);
    memcpy(&out->duration_seconds, detail + 20, 4);
    return 1;
}

int chupa_device_info(uint32_t tag, struct chupa_device_info *out)
{
    const unsigned char *entry = find_object(tag);
    if (!entry || !out || half(entry, 48) < 7 || half(entry, 48) > 9) return 0;
    uint32_t index = word(entry, 52);
    if (index >= portal_details) return 0;
    memcpy(out, detail_at(index) + 32, sizeof(*out));
    return 1;
}

unsigned char item_read(int index, struct item_values *out)
{
    const unsigned char *entry = find_object((uint32_t)index & UINT16_MAX);
    if (!entry || !out || word(entry, 0) != (uint32_t)index ||
        half(entry, 48) < 2 || half(entry, 48) > 4) return 0;
    uint32_t detail = word(entry, 52);
    if (detail >= portal_details) return 0;
    memcpy(out, detail_at(detail), sizeof(*out));
    return 1;
}

unsigned char equipment_read(int index, struct equipment_values *out)
{
    const unsigned char *detail = find_detail((uint32_t)index, 3);
    if (!detail || !out) return 0;
    memcpy(out, detail + 16, sizeof(*out));
    return 1;
}

unsigned char machine_read(int index, struct machine_values *out)
{
    const unsigned char *detail = find_detail((uint32_t)index, 7);
    if (!detail || !out) return 0;
    memcpy(out, detail + 56, sizeof(*out));
    return 1;
}
#else
#include "../halo/assets/media/v5/v5_tags.h"
#include <math.h>
#include <stdlib.h>

struct object_entry {
    uint32_t datum;
    struct chupa_object_info info;
    uint16_t detail;
};
union detail {
    struct {
        struct item_values common;
        struct equipment_values equipment;
    } item;
    struct {
        struct chupa_device_info device;
        struct machine_values machine;
    } mechanism;
};

/* One level allocation. Slot zero in the index means "not an object". */
static struct {
    struct object_entry *entries;
    const union detail *details;
    const void *slots;
    uint32_t count, bytes;
    int wide;
} catalog;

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

static int decode_machine(const unsigned char *p, struct machine_values *out)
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
    if (out->type < 0 || out->type > 2 || (node != UINT16_MAX && node > INT16_MAX) ||
        ticks > INT32_MAX || !isfinite(out->depowered_velocity) ||
        !isfinite(out->powered_velocity)) return 0;
    out->elevator_node_index = node == UINT16_MAX ? -1 : (short)node;
    out->door_open_ticks = (int32_t)ticks;
    return 1;
}

static int decode_detail(const struct v5_tags *tags, const unsigned char *entry, uint16_t type, union detail *detail)
{
    uint32_t address = content_u32le(entry+20);
    if (type >= 2 && type <= 4) {
        static const char *const classes[] = {"paew","piqe","brag"};
        const unsigned char *p = v5_resolve(tags,address,type == 2 ? 780 : 396);
        if (!p || memcmp(entry,classes[type-2],4)) return 0;
        struct item_values *item = &detail->item.common;
        item->hud_message_index = (int16_t)content_u16le(p+384);
        item->scale = v5_f32le(p+388);
        item->hud_message_value_scale = (int16_t)content_u16le(p+392);
        if (!isfinite(item->scale)) return 0;
        if (type == 2) item->weapon_flags = content_u32le(p+776);
    }
    if (type == 3) {
        /* Common object (380 bytes), item (396), then the equipment block. */
        const unsigned char *p = v5_resolve(tags,address,800);
        if (!p) return 0;
        struct equipment_values *out = &detail->item.equipment;
        uint32_t sound = content_u32le(p+796), slot;
        if (!resource(tags,sound,"!dns",&slot)) return 0;
        out->powerup_type = content_u16le(p+776);
        uint32_t kind = content_u16le(p+778);
        out->grenade_type = kind <= INT16_MAX ? (int32_t)kind : (int32_t)kind - 65536;
        out->pickup_sound = (int32_t)sound;
        out->powerup_time = v5_f32le(p+780);
        return out->powerup_type >= 0 && out->powerup_type < 7 && isfinite(out->powerup_time);
    }
    if (type >= 7 && type <= 9) {
        static const char *const classes[] = {"hcam","lrtc","ifil"};
        const unsigned char *p = v5_resolve(tags,address,type == 7 ? 804 : 544);
        if (!p || memcmp(entry,classes[type-7],4)) return 0;
        if (type == 7 && !decode_machine(p,&detail->mechanism.machine)) return 0;
        p += 380;
        struct chupa_device_info *out = &detail->mechanism.device;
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
    if (catalog.entries || !v5_tags_open(&tags,data,bytes)) return 0;
    uint32_t objects = 0, details = 0;
    for (uint32_t i=0; i<tags.count; i++) {
        const unsigned char *entry = data+V5_HEADER+i*V5_ENTRY;
        if (!is_object(entry)) continue;
        objects++;
        details += !memcmp(entry+4,"meti",4) || !memcmp(entry,"hcam",4) ||
                   !memcmp(entry,"lrtc",4) || !memcmp(entry,"ifil",4);
    }
    if (!objects) return 1;
    /* v5_tags_open caps every count at UINT16_MAX. Both record arrays
     * have 4-byte alignment. The trailing index uses one-based offsets. */
    int wide = objects > UINT8_MAX;
    size_t bytes_needed = objects*sizeof(struct object_entry) + details*sizeof(union detail) +
                          tags.count*(wide ? sizeof(uint16_t) : sizeof(uint8_t));
    struct object_entry *next = calloc(1,bytes_needed);
    if (!next) return 0;
    union detail *values = (union detail *)(next+objects);
    void *slots = values+details;
    uint32_t at = 0, used = 0;
    for (uint32_t i=0; i<tags.count; i++) {
        const unsigned char *entry = data+V5_HEADER+i*V5_ENTRY;
        if (!is_object(entry)) continue;
        struct object_entry *object = &next[at];
        object->datum = content_u32le(entry+12);
        if ((object->datum & UINT16_MAX) != i || !decode(&tags,entry,&object->info)) goto invalid;
        uint16_t type = object->info.type;
        if ((type >= 2 && type <= 4) || (type >= 7 && type <= 9)) {
            if (used >= details || !decode_detail(&tags,entry,type,&values[used])) goto invalid;
            object->detail = (uint16_t)used++;
        }
        at++;
        if (wide) ((uint16_t *)slots)[i] = (uint16_t)at;
        else ((uint8_t *)slots)[i] = (uint8_t)at;
    }
    if (used != details) goto invalid;
    catalog.entries = next;
    catalog.details = values;
    catalog.slots = slots;
    catalog.count = tags.count;
    catalog.bytes = (uint32_t)bytes_needed;
    catalog.wide = wide;
    return 1;
invalid:
    free(next);
    return 0;
}

uint32_t object_catalog_bytes(void) { return catalog.bytes; }

void object_catalog_close(void)
{
    free(catalog.entries);
    memset(&catalog,0,sizeof(catalog));
}

static const struct object_entry *find_object(uint32_t tag)
{
    if (tag >= catalog.count) return NULL;
    uint32_t offset = catalog.wide ? ((const uint16_t *)catalog.slots)[tag] :
                                     ((const uint8_t *)catalog.slots)[tag];
    return offset ? &catalog.entries[offset-1] : NULL;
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
    const struct equipment_values *values = &catalog.details[entry->detail].item.equipment;
    out->powerup_type = values->powerup_type;
    out->grenade_type = values->grenade_type;
    out->duration_seconds = values->powerup_time;
    out->pickup_sound = values->pickup_sound == -1 ? UINT32_MAX : (uint32_t)values->pickup_sound & UINT16_MAX;
    return 1;
}

static const union detail *find_detail(uint32_t datum, uint16_t type)
{
    const struct object_entry *entry = find_object(datum & UINT16_MAX);
    if (!entry || entry->datum != datum || entry->info.type != type) return NULL;
    return &catalog.details[entry->detail];
}

unsigned char item_read(int index, struct item_values *out)
{
    const struct object_entry *entry = find_object((uint32_t)index & UINT16_MAX);
    if (!entry || !out || entry->datum != (uint32_t)index ||
        entry->info.type < 2 || entry->info.type > 4) return 0;
    *out = catalog.details[entry->detail].item.common;
    return 1;
}

unsigned char equipment_read(int index, struct equipment_values *out)
{
    const union detail *detail = find_detail(index,3);
    if (!out || !detail) return 0;
    *out = detail->item.equipment;
    return 1;
}

unsigned char machine_read(int index, struct machine_values *out)
{
    const union detail *detail = find_detail(index,7);
    if (!out || !detail) return 0;
    *out = detail->mechanism.machine;
    return 1;
}

int chupa_device_info(uint32_t tag, struct chupa_device_info *out)
{
    const struct object_entry *entry = find_object(tag);
    if (!entry || !out || entry->info.type < 7 || entry->info.type > 9) return 0;
    *out = catalog.details[entry->detail].mechanism.device;
    return 1;
}
#endif
