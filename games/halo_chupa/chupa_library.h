/* Boundary shared by the host ABI and the port's 32-bit game types. */
#ifndef CHUPA_LIBRARY_H
#define CHUPA_LIBRARY_H
#include <stdint.h> /* IWYU pragma: keep - fixed-width public ABI */
struct chupa_level {
    char build[32];
    unsigned int type, checksum, extent, tags_start, tags_size;
};
int chupa_level_info(const char *name, struct chupa_level *level);
int chupa_level_open(const char *name, struct chupa_level *level);
int chupa_level_read(int offset, int size, void *data);
void chupa_level_close(void);

/* Level-local keys, not Xbox datum handles. Offsets are relative to pixels.
 * Type, format and flags retain their v5 numeric meanings. */
struct chupa_bitmap {
    uint32_t tag, image, offset, bytes;
    uint16_t width, height, depth, type, format, flags, mipmaps;
};
int chupa_bitmap_info(uint32_t tag, uint32_t image, struct chupa_bitmap *out);
int chupa_bitmap_read(uint32_t tag, uint32_t image, void *out, uint32_t capacity);

/* One encoded permutation. Offset is relative to samples; compression is the
 * v5 codec number. next is local to this pitch range, or -1 at the end. */
struct chupa_sample {
    uint32_t tag, range, permutation, offset, bytes, rate_hz;
    uint16_t channels, compression;
    int32_t next;
};
int chupa_sample_info(uint32_t tag, uint32_t range, uint32_t permutation, struct chupa_sample *out);
int chupa_sample_read(uint32_t tag, uint32_t range, uint32_t permutation, void *out, uint32_t capacity);

/* Shared gameplay metadata, in source world units. Optional resources are
 * level-local tag slots or UINT32_MAX. The type and flags use v5 values. */
struct chupa_object_info {
    uint32_t model, animation_graph, collision_model, physics;
    float radius, center[3], origin[3];
    uint16_t type, flags;
};
int chupa_object_info(uint32_t tag, struct chupa_object_info *out);

/* Class-specific values in source units. Unavailable fields are never
 * synthesized for other classes. pickup_sound is a tag slot or UINT32_MAX. */
struct chupa_equipment_info {
    uint32_t powerup_type, pickup_sound;
    int32_t grenade_type;
    float duration_seconds;
};
struct chupa_device_info {
    uint32_t flags;
    float power_seconds, powered_seconds, depowered_seconds, delay_seconds, activation_radius;
};
struct chupa_machine_info {
    uint16_t type, flags;
    int32_t elevator_node, door_open_ticks;
    float activation_radius, depowered_velocity, powered_velocity;
};
int chupa_machine_for_datum(uint32_t datum, struct chupa_machine_info *out);
int chupa_equipment_info(uint32_t tag, struct chupa_equipment_info *out);
/* Simulation bridge: check the generation and preserve the full audio handle. */
int chupa_equipment_for_datum(uint32_t datum, struct chupa_equipment_info *out, uint32_t *sound_datum);
int chupa_device_info(uint32_t tag, struct chupa_device_info *out);

/* Keys are level-local tag slots and zero-based indices in source order.
 * Graphs may omit their skeleton. Only models carry rest transforms. */
enum { CHUPA_MODEL_RIG = 1, CHUPA_ANIMATION_GRAPH = 2 };
struct chupa_rig_info {
    uint32_t kind, joints, clips;
};
struct chupa_joint_info {
    char name[33];
    int32_t parent; /* -1 at the root */
    float translation[3], rotation[4]; /* native world units, quaternion xyzw */
};
enum { CHUPA_CLIP_INFO, CHUPA_CLIP_DEFAULTS, CHUPA_CLIP_FRAMES, CHUPA_CLIP_STREAMS };
struct chupa_clip_info {
    char name[33];
    uint32_t joints, frames, frame_bytes, checksum, bytes[CHUPA_CLIP_STREAMS];
    uint32_t translation_mask[2], rotation_mask[2], scale_mask[2];
    uint32_t compressed_offset; /* relative to frames when flags bit 0 is set */
    uint16_t type, flags, frame_info_type;
    int32_t next;
};
int chupa_rig_info(uint32_t tag, struct chupa_rig_info *out);
int chupa_joint_info(uint32_t tag, uint32_t joint, struct chupa_joint_info *out);
int chupa_clip_info(uint32_t tag, uint32_t clip, struct chupa_clip_info *out);
int chupa_clip_read(uint32_t tag, uint32_t clip, uint32_t stream, void *out, uint32_t capacity);

/* Scenario section order. bytes is the size of the portable CBSP v1 output,
 * or zero for a section without collision. Counts follow CBSP table order. */
struct chupa_bsp_info {
    uint32_t tag, bytes, nodes, planes, leaves, references, nodes2d, surfaces, edges, vertices, materials;
};
uint32_t chupa_bsp_count(void);
int chupa_bsp_info(uint32_t section, struct chupa_bsp_info *out);
int chupa_bsp_read(uint32_t section, void *out, uint32_t capacity);
#endif
