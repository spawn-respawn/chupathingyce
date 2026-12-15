/* Decode model skeletons and animation directories without mapping Xbox structs. */
#include "model_catalog.h"
#include "v5_tags.h"
#include "../../engine/assets/asset_source.h"
#include <assert.h> /* IWYU pragma: keep — C11 static_assert */
#include <math.h>
#include <stdlib.h>

enum { MODEL_NODE = 156, GRAPH_NODE = 64, CLIP = 180, MAX_JOINTS = 64, MAX_CLIPS = 256 };
struct clip_record {
    struct chupa_clip_info info;
    uint32_t offset[CHUPA_CLIP_STREAMS];
};
struct rig_record {
    struct chupa_rig_info info;
    struct chupa_joint_info *joints;
    struct clip_record *clips;
};
struct model_catalog {
    struct chupa_asset_source source;
    struct rig_record *rigs;
    uint32_t count;
};
static struct model_catalog active;

static void release(struct model_catalog *catalog)
{
    for (uint32_t i=0; i<catalog->count; i++) {
        free(catalog->rigs[i].joints);
        free(catalog->rigs[i].clips);
    }
    free(catalog->rigs);
    *catalog = (struct model_catalog){0};
}

void model_catalog_close(void)
{
    release(&active);
}

static float f32le(const unsigned char *data)
{
    uint32_t bits = content_u32le(data);
    float value;
    static_assert(sizeof(value) == sizeof(bits), "v5 requires 32-bit floats");
    memcpy(&value,&bits,sizeof(value));
    return value;
}

static int decode_joints(struct rig_record *rig, const unsigned char *nodes, uint32_t stride)
{
    uint32_t count = rig->info.joints;
    rig->joints = calloc(count,sizeof(*rig->joints));
    if (!rig->joints) return 0;
    for (uint32_t i=0; i<count; i++) {
        const unsigned char *node = nodes+i*stride;
        struct chupa_joint_info *joint = &rig->joints[i];
        memcpy(joint->name,node,32);
        uint16_t parent = content_u16le(node+36);
        /* Graph roots may refer to themselves instead of the model's -1. */
        if (!i && parent != UINT16_MAX && !(parent == 0 && stride == GRAPH_NODE)) return 0;
        if (i && parent >= count) return 0;
        joint->parent = i ? (int32_t)parent : -1;
        if (stride == GRAPH_NODE) continue;
        for (unsigned j=0; j<3; j++) {
            joint->translation[j] = f32le(node+40+4*j);
            if (!isfinite(joint->translation[j])) return 0;
        }
        float norm = 0;
        for (unsigned j=0; j<4; j++) {
            float q = f32le(node+52+4*j);
            joint->rotation[j] = q;
            norm += q*q;
        }
        if (!isfinite(norm) || norm <= 0) return 0;
    }
    /* Keep original indices even when parents follow their children. */
    for (uint32_t i=1; i<count; i++) {
        uint32_t at = i;
        for (uint32_t step=0; at && step<count; step++) at = (uint32_t)rig->joints[at].parent;
        if (at) return 0;
    }
    return 1;
}

static int decode_clips(struct rig_record *rig, const struct v5_tags *tags, const unsigned char *clips)
{
    static const unsigned fields[CHUPA_CLIP_STREAMS] = {72,140,160};
    rig->clips = calloc(rig->info.clips,sizeof(*rig->clips));
    if (!rig->clips) return 0;
    for (uint32_t i=0; i<rig->info.clips; i++) {
        const unsigned char *p = clips+i*CLIP;
        struct clip_record *record = &rig->clips[i];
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
        if (next != UINT16_MAX && next >= rig->info.clips) return 0;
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

int model_catalog_open(const unsigned char *data, uint32_t bytes)
{
    struct v5_tags tags;
    if (active.source.read_at || !v5_tags_open(&tags,data,bytes)) return 0;
    struct model_catalog catalog = {.source=chupa_asset_memory(data,bytes)};
    if (tags.count) {
        catalog.rigs = calloc(tags.count,sizeof(*catalog.rigs));
        if (!catalog.rigs) return 0;
    }
    catalog.count = tags.count;
    /* Bound total decoding even if several entries alias the same array. */
    uint32_t budget = bytes;
    for (uint32_t tag=0; tag<tags.count; tag++) {
        const unsigned char *entry = data+V5_HEADER+tag*V5_ENTRY;
        int model = !memcmp(entry,"edom",4);
        if (!model && memcmp(entry,"rtna",4)) continue;
        struct rig_record *rig = &catalog.rigs[tag];
        rig->info.kind = model ? CHUPA_MODEL_RIG : CHUPA_ANIMATION_GRAPH;
        const unsigned char *root = v5_resolve(&tags,content_u32le(entry+20),model ? 232 : 128);
        if (!root) goto invalid;
        const unsigned char *block = root+(model ? 184 : 104);
        uint32_t stride = model ? MODEL_NODE : GRAPH_NODE;
        rig->info.joints = content_u32le(block);
        rig->info.clips = model ? 0 : content_u32le(root+116);
        if (rig->info.joints > MAX_JOINTS || rig->info.clips > MAX_CLIPS) goto invalid;
        uint32_t joint_bytes = rig->info.joints*stride, clip_bytes = rig->info.clips*CLIP;
        if (joint_bytes+clip_bytes > budget) goto invalid;
        budget -= joint_bytes+clip_bytes;
        if (joint_bytes) {
            const unsigned char *nodes = v5_resolve(&tags,content_u32le(block+4),joint_bytes);
            if (!nodes || !decode_joints(rig,nodes,stride)) goto invalid;
        }
        if (clip_bytes) {
            const unsigned char *clips = v5_resolve(&tags,content_u32le(root+120),clip_bytes);
            if (!clips || !decode_clips(rig,&tags,clips)) goto invalid;
        }
    }
    active = catalog;
    return 1;
invalid:
    release(&catalog);
    return 0;
}

int chupa_rig_info(uint32_t tag, struct chupa_rig_info *out)
{
    if (!out || tag >= active.count || !active.rigs[tag].info.kind) return 0;
    *out = active.rigs[tag].info;
    return 1;
}

int chupa_joint_info(uint32_t tag, uint32_t joint, struct chupa_joint_info *out)
{
    if (!out || tag >= active.count || joint >= active.rigs[tag].info.joints) return 0;
    *out = active.rigs[tag].joints[joint];
    return 1;
}

int chupa_clip_info(uint32_t tag, uint32_t clip, struct chupa_clip_info *out)
{
    if (!out || tag >= active.count || clip >= active.rigs[tag].info.clips) return 0;
    *out = active.rigs[tag].clips[clip].info;
    return 1;
}

int chupa_clip_read(uint32_t tag, uint32_t clip, uint32_t stream, void *out, uint32_t capacity)
{
    if (tag >= active.count || clip >= active.rigs[tag].info.clips || stream >= CHUPA_CLIP_STREAMS) return 0;
    const struct clip_record *record = &active.rigs[tag].clips[clip];
    uint32_t bytes = record->info.bytes[stream];
    return bytes && capacity >= bytes && chupa_asset_read(&active.source,record->offset[stream],out,bytes);
}
