/* Decode model skeletons and animation directories without mapping Xbox structs. */
#include "model_catalog.h"
#ifdef CHUPA_BLOOD_MODELS
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static_assert(sizeof(struct chupa_joint_info) == 68, "Blood joint record layout");
static_assert(sizeof(struct chupa_clip_info) == 104, "Blood clip info layout");
static_assert(sizeof(struct chupa_rig_info) == 12, "Blood rig info layout");

extern uint64_t chupa_blood_halo_model_catalog(
    const unsigned char *tags, size_t tags_bytes,
    unsigned char *out, size_t out_bytes);

static unsigned char *model_blob;
static const unsigned char *model_source;
static size_t model_source_bytes;
static uint32_t model_tag_count, model_rigs, model_joints, model_clips;

static uint32_t word(const unsigned char *data, size_t at)
{
    return (uint32_t)data[at] | (uint32_t)data[at+1] << 8 |
           (uint32_t)data[at+2] << 16 | (uint32_t)data[at+3] << 24;
}

static const unsigned char *rig_at(uint32_t index)
{
    return model_blob + 16 + (size_t)index * 20;
}

static const unsigned char *joint_at(uint32_t index)
{
    return model_blob + 16 + (size_t)model_rigs * 20 + (size_t)index * 68;
}

static const unsigned char *clip_at(uint32_t index)
{
    return model_blob + 16 + (size_t)model_rigs * 20 + (size_t)model_joints * 68 +
           (size_t)index * 116;
}

static const unsigned char *slot_at(uint32_t tag)
{
    return model_blob + 16 + (size_t)model_rigs * 20 + (size_t)model_joints * 68 +
           (size_t)model_clips * 116 + (size_t)tag * 2;
}

void model_catalog_close(void)
{
    free(model_blob);
    model_blob = NULL;
    model_source = NULL;
    model_source_bytes = 0;
    model_tag_count = model_rigs = model_joints = model_clips = 0;
}

int model_catalog_open(const unsigned char *data, uint32_t bytes)
{
    if (model_blob || !data) return 0;
    uint64_t required = chupa_blood_halo_model_catalog(data, bytes, NULL, 0);
    if (!required || required > SIZE_MAX) return 0;
    unsigned char *blob = malloc((size_t)required);
    if (!blob) return 0;
    if (chupa_blood_halo_model_catalog(data, bytes, blob, (size_t)required) != required ||
        required < 16) {
        free(blob);
        return 0;
    }
    uint32_t tags = word(blob, 0), rigs = word(blob, 4),
             joints = word(blob, 8), clips = word(blob, 12);
    uint64_t end = 16 + (uint64_t)rigs * 20 + (uint64_t)joints * 68 +
                   (uint64_t)clips * 116 + (uint64_t)tags * 2;
    if (end != required) {
        free(blob);
        return 0;
    }
    model_blob = blob;
    model_source = data;
    model_source_bytes = bytes;
    model_tag_count = tags;
    model_rigs = rigs;
    model_joints = joints;
    model_clips = clips;
    return 1;
}

static const unsigned char *find_rig(uint32_t tag)
{
    if (tag >= model_tag_count) return NULL;
    const unsigned char *slot = slot_at(tag);
    uint32_t index = (uint32_t)slot[0] | (uint32_t)slot[1] << 8;
    return index && index <= model_rigs ? rig_at(index - 1) : NULL;
}

static const unsigned char *find_clip(uint32_t tag, uint32_t clip)
{
    const unsigned char *rig = find_rig(tag);
    if (!rig || clip >= word(rig, 8)) return NULL;
    uint32_t first = word(rig, 16);
    if (clip > model_clips || first > model_clips - clip) return NULL;
    return clip_at(first + clip);
}

int chupa_rig_info(uint32_t tag, struct chupa_rig_info *out)
{
    const unsigned char *rig = find_rig(tag);
    if (!out || !rig) return 0;
    out->kind = word(rig, 0);
    out->joints = word(rig, 4);
    out->clips = word(rig, 8);
    return 1;
}

int chupa_joint_info(uint32_t tag, uint32_t joint, struct chupa_joint_info *out)
{
    const unsigned char *rig = find_rig(tag);
    if (!out || !rig || joint >= word(rig, 4)) return 0;
    uint32_t first = word(rig, 12);
    if (joint > model_joints || first > model_joints - joint) return 0;
    memcpy(out, joint_at(first + joint), sizeof(*out));
    return 1;
}

int chupa_clip_info(uint32_t tag, uint32_t clip, struct chupa_clip_info *out)
{
    const unsigned char *record = find_clip(tag, clip);
    if (!out || !record) return 0;
    memcpy(out, record, sizeof(*out));
    return 1;
}

int chupa_clip_read(uint32_t tag, uint32_t clip, uint32_t stream, void *out, uint32_t capacity)
{
    const unsigned char *record = find_clip(tag, clip);
    if (!record || stream >= CHUPA_CLIP_STREAMS) return 0;
    uint32_t bytes = word(record, 52 + stream * 4);
    uint32_t offset = word(record, 104 + stream * 4);
    if (!bytes || capacity < bytes || offset > model_source_bytes ||
        bytes > model_source_bytes - offset) return 0;
    memcpy(out, model_source + offset, bytes);
    return 1;
}
#else
#include "../halo/assets/media/v5/v5_tags.h"
#include "../../engine/assets/asset_source.h"
#include <math.h>
#include <stdlib.h>

enum { MODEL_NODE = 156, GRAPH_NODE = 64, CLIP = 180, MAX_JOINTS = 64, MAX_CLIPS = 256 };
struct clip_record {
    struct chupa_clip_info info;
    uint32_t offset[CHUPA_CLIP_STREAMS];
};
struct rig_record {
    struct chupa_rig_info info;
    uint32_t first_joint, first_clip;
};
struct model_catalog {
    struct chupa_asset_source source;
    struct rig_record *rigs;
    struct chupa_joint_info *joints;
    struct clip_record *clips;
    uint16_t *slots;
    uint32_t count;
};
static struct model_catalog active;

void model_catalog_close(void)
{
    free(active.rigs);
    active = (struct model_catalog){0};
}

static int decode_joints(struct chupa_joint_info *joints, uint32_t count, const unsigned char *nodes, uint32_t stride)
{
    for (uint32_t i=0; i<count; i++) {
        const unsigned char *node = nodes+i*stride;
        struct chupa_joint_info *joint = &joints[i];
        memcpy(joint->name,node,32);
        uint16_t parent = content_u16le(node+36);
        /* Graph roots may refer to themselves instead of the model's -1. */
        if (!i && parent != UINT16_MAX && !(parent == 0 && stride == GRAPH_NODE)) return 0;
        if (i && parent >= count) return 0;
        joint->parent = i ? (int32_t)parent : -1;
        if (stride == GRAPH_NODE) continue;
        for (unsigned j=0; j<3; j++) {
            joint->translation[j] = v5_f32le(node+40+4*j);
            if (!isfinite(joint->translation[j])) return 0;
        }
        float norm = 0;
        for (unsigned j=0; j<4; j++) {
            float q = v5_f32le(node+52+4*j);
            joint->rotation[j] = q;
            norm += q*q;
        }
        if (!isfinite(norm) || norm <= 0) return 0;
    }
    /* Keep original indices even when parents follow their children. */
    for (uint32_t i=1; i<count; i++) {
        uint32_t at = i;
        for (uint32_t step=0; at && step<count; step++) at = (uint32_t)joints[at].parent;
        if (at) return 0;
    }
    return 1;
}

static int decode_clips(struct clip_record *records, uint32_t count, const struct v5_tags *tags, const unsigned char *clips)
{
    static const unsigned fields[CHUPA_CLIP_STREAMS] = {72,140,160};
    for (uint32_t i=0; i<count; i++) {
        const unsigned char *p = clips+i*CLIP;
        struct clip_record *record = &records[i];
        struct chupa_clip_info *clip = &record->info;
        memcpy(clip->name,p,32);
        clip->type = content_u16le(p+32);
        clip->frames = content_u16le(p+34);
        clip->frame_bytes = content_u16le(p+36);
        clip->frame_info_type = content_u16le(p+38);
        clip->checksum = content_u32le(p+40);
        clip->joints = content_u16le(p+44);
        clip->flags = content_u16le(p+58);
        for (unsigned word=0; word<2; word++) {
            clip->translation_mask[word] = content_u32le(p+92+word*4);
            clip->rotation_mask[word] = content_u32le(p+108+word*4);
            clip->scale_mask[word] = content_u32le(p+124+word*4);
        }
        uint16_t next = content_u16le(p+56);
        if (next != UINT16_MAX && next >= count) return 0;
        clip->next = next == UINT16_MAX ? -1 : (int32_t)next;
        if (clip->joints > MAX_JOINTS || clip->frames > 2048 || clip->frame_bytes > INT16_MAX) return 0;
        for (unsigned j=0; j<CHUPA_CLIP_STREAMS; j++) {
            const unsigned char *field = p+fields[j];
            uint32_t length = content_u32le(field);
            if (!length) continue;
            const unsigned char *data = v5_resolve(tags,content_u32le(field+12),length);
            if (!data) return 0;
            record->offset[j] = (uint32_t)(data-tags->data);
            clip->bytes[j] = length;
        }
        uint32_t bytes = clip->bytes[CHUPA_CLIP_FRAMES];
        if (clip->flags & 1) {
            clip->compressed_offset = content_u32le(p+136);
            /* The v5 compressed header has eleven 32-bit offsets. */
            if (!chupa_asset_range_valid(bytes,clip->compressed_offset,44)) return 0;
        } else if (clip->frames*clip->frame_bytes > bytes) return 0;
    }
    return 1;
}

/* Size and fill use the same checks. The bank stays immutable during open.
 * Slot zero is absent; v5 limits the directory to UINT16_MAX entries. */
struct totals { uint32_t rigs, joints, clips; };

static int scan(const struct v5_tags *tags, struct model_catalog *out, struct totals *total)
{
    uint32_t budget = tags->bytes;
    *total = (struct totals){0};
    for (uint32_t tag=0; tag<tags->count; tag++) {
        const unsigned char *entry = tags->data+V5_HEADER+tag*V5_ENTRY;
        int model = !memcmp(entry,"edom",4);
        if (!model && memcmp(entry,"rtna",4)) continue;
        const unsigned char *root = v5_resolve(tags,content_u32le(entry+20),model ? 232 : 128);
        if (!root) return 0;
        const unsigned char *block = root+(model ? 184 : 104);
        uint32_t stride = model ? MODEL_NODE : GRAPH_NODE;
        uint32_t joints = content_u32le(block), clips = model ? 0 : content_u32le(root+116);
        if (joints > MAX_JOINTS || clips > MAX_CLIPS) return 0;
        uint32_t length = joints*stride + clips*CLIP;
        if (length > budget) return 0;
        budget -= length;
        if (out) {
            struct rig_record *rig = &out->rigs[total->rigs];
            out->slots[tag] = (uint16_t)(total->rigs+1);
            rig->info = (struct chupa_rig_info){model ? CHUPA_MODEL_RIG : CHUPA_ANIMATION_GRAPH,joints,clips};
            rig->first_joint = total->joints;
            rig->first_clip = total->clips;
            if (joints) {
                const unsigned char *p = v5_resolve(tags,content_u32le(block+4),joints*stride);
                if (!p || !decode_joints(out->joints+rig->first_joint,joints,p,stride)) return 0;
            }
            if (clips) {
                const unsigned char *p = v5_resolve(tags,content_u32le(root+120),clips*CLIP);
                if (!p || !decode_clips(out->clips+rig->first_clip,clips,tags,p)) return 0;
            }
        }
        total->rigs++;
        total->joints += joints;
        total->clips += clips;
    }
    return 1;
}

int model_catalog_open(const unsigned char *data, uint32_t bytes)
{
    struct v5_tags tags;
    struct totals n;
    if (active.source.read_at || !v5_tags_open(&tags,data,bytes) || !scan(&tags,NULL,&n)) return 0;
    struct model_catalog catalog = {.source=chupa_asset_memory(data,bytes), .count=tags.count};
    /* The three record arrays are 4-byte aligned; the slot index comes last. */
    uint64_t size = (uint64_t)n.rigs*sizeof(*catalog.rigs) + (uint64_t)n.joints*sizeof(*catalog.joints) +
                    (uint64_t)n.clips*sizeof(*catalog.clips) + tags.count*sizeof(*catalog.slots);
    if (size > SIZE_MAX) return 0;
    if (size) {
        catalog.rigs = calloc(1,(size_t)size);
        if (!catalog.rigs) return 0;
        catalog.joints = (struct chupa_joint_info *)(catalog.rigs+n.rigs);
        catalog.clips = (struct clip_record *)(catalog.joints+n.joints);
        catalog.slots = (uint16_t *)(catalog.clips+n.clips);
        if (!scan(&tags,&catalog,&n)) {
            free(catalog.rigs);
            return 0;
        }
    }
    active = catalog;
    return 1;
}

static const struct rig_record *find_rig(uint32_t tag)
{
    if (tag >= active.count || !active.slots[tag]) return NULL;
    return &active.rigs[active.slots[tag]-1];
}

static const struct clip_record *find_clip(uint32_t tag, uint32_t clip)
{
    const struct rig_record *rig = find_rig(tag);
    return rig && clip < rig->info.clips ? &active.clips[rig->first_clip+clip] : NULL;
}

int chupa_rig_info(uint32_t tag, struct chupa_rig_info *out)
{
    const struct rig_record *rig = find_rig(tag);
    if (!out || !rig) return 0;
    *out = rig->info;
    return 1;
}

int chupa_joint_info(uint32_t tag, uint32_t joint, struct chupa_joint_info *out)
{
    const struct rig_record *rig = find_rig(tag);
    if (!out || !rig || joint >= rig->info.joints) return 0;
    *out = active.joints[rig->first_joint+joint];
    return 1;
}

int chupa_clip_info(uint32_t tag, uint32_t clip, struct chupa_clip_info *out)
{
    const struct clip_record *record = find_clip(tag,clip);
    if (!out || !record) return 0;
    *out = record->info;
    return 1;
}

int chupa_clip_read(uint32_t tag, uint32_t clip, uint32_t stream, void *out, uint32_t capacity)
{
    const struct clip_record *record = find_clip(tag,clip);
    if (!record || stream >= CHUPA_CLIP_STREAMS) return 0;
    uint32_t bytes = record->info.bytes[stream];
    return bytes && capacity >= bytes && chupa_asset_read(&active.source,record->offset[stream],out,bytes);
}
#endif
