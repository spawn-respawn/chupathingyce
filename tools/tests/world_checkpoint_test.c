#include "../../games/halo_chupa/world_checkpoint.h"
#include "../../engine/assets/content_bytes.h"
#include "../../engine/serialization/crc32.h"
#include "../../engine/serialization/schema.h"
#include <assert.h>

struct backing {
    struct halo_object_header headers[4];
    struct chupa_block blocks[4];
    unsigned char bytes[64];
};

static void seal(unsigned char *wire, size_t length)
{
    uint32_t crc = chupa_crc32_update(chupa_crc32_begin(), wire, length - 4) ^ UINT32_MAX;
    for (unsigned i = 0; i < 4; ++i) wire[length - 4 + i] = (unsigned char)(crc >> (i * 8));
}

int main(void)
{
    struct device_group_store groups = {0};
    struct halo_checkpoint checkpoint = {0};
    struct halo_object_store live, candidate;
    struct backing a, b;
    unsigned char scratch[8192], wire[12000], again[12000];
    assert(device_group_store_open(&groups, 0xe564));
    assert(halo_objects_init(&live, a.headers, a.blocks, 4, a.bytes, sizeof(a.bytes)));
    assert(halo_objects_init(&candidate, b.headers, b.blocks, 4, b.bytes, sizeof(b.bytes)));
    assert(!halo_checkpoint_init(&checkpoint, &groups, &live, &live, scratch, sizeof(scratch)));
    assert(halo_checkpoint_init(&checkpoint, &groups, &live, &candidate, scratch, sizeof(scratch)));
    struct chupa_state *state = &checkpoint.state;
    uint32_t group = chupa_datum_new(&groups.pool);
    groups.rows[0].actual_value = 0.75f;
    groups.rows[0].flags = 3;
    uint32_t first = halo_object_new(&live, 4, 6);
    uint32_t hole = halo_object_new(&live, 5, 6);
    uint32_t last = halo_object_new(&live, 6, 5);
    assert(halo_object_delete(&live, hole));
    memcpy(chupa_block_get(&live.blocks, first, NULL), "first", 6);
    memcpy(chupa_block_get(&live.blocks, last, NULL), "last", 5);
    size_t length = chupa_state_save(state, wire, sizeof(wire));
    assert(length > 32 && !chupa_state_save(state, again, length - 1));
    assert(!memcmp(wire, "CST1", 4));
    assert(!chupa_state_restore(state, wire, length - 1));
    groups.rows[0].actual_value = 0.125f;
    assert(halo_object_delete(&live, last));
    /* A correct outer checksum must not mask a mismatched last owner. */
    wire[length - 4 - 5 - 4] ^= 1;
    assert(!chupa_state_restore(state, wire, length));
    seal(wire, length);
    assert(!chupa_state_restore(state, wire, length));
    assert(!chupa_state_publish(state));
    assert(groups.rows[0].actual_value == 0.125f && live.headers.live == 1);
    assert(live.blocks.bytes == a.bytes && !chupa_block_get(&live.blocks, last, NULL));
    wire[length - 4 - 5 - 4] ^= 1;
    seal(wire, length);
    assert(chupa_state_restore(state, wire, length));
    assert(!chupa_state_publish(state));
    assert(live.blocks.bytes == b.bytes && live.blocks.end == 16);
    assert(device_group_handle(&groups, 0) == group && groups.rows[0].actual_value == 0.75f);
    assert(groups.rows[0].flags == 3 && live.headers.live == 2);
    assert(!memcmp(chupa_block_get(&live.blocks, first, NULL), "first", 6));
    assert(!memcmp(chupa_block_get(&live.blocks, last, NULL), "last", 5));
    assert(b.headers[2].cluster == -1 && b.headers[2].type == 6);
    assert(chupa_state_save(state, again, sizeof(again)) == length && !memcmp(wire, again, length));
    assert(chupa_entity_slot(halo_object_new(&live, 7, 8)) == chupa_entity_slot(hole));
    assert(!chupa_datum_get(&live.headers, hole));
    size_t second = 16 + content_u32le(wire + 12);
    struct chupa_region_view views[] = {
        {2, 1, wire + second + 12, content_u32le(wire + second + 8)},
        {1, 1, wire + 16, content_u32le(wire + 12)}
    };
    assert(chupa_state_stage(state, views, 2));
    views[0].version = 2;
    assert(!chupa_state_stage(state, views, 2) && !chupa_state_publish(state));
    views[0] = views[1];
    assert(!chupa_state_stage(state, views, 2) && !chupa_state_stage(state, views, 1));
    assert(live.headers.live == 3);
    assert(chupa_state_restore(state, wire, length) && live.blocks.bytes == a.bytes);
    struct chupa_region duplicates[] = {checkpoint.regions[0], checkpoint.regions[0]};
    assert(!chupa_state_init(state, duplicates, 2));
    struct chupa_field bad = {1, 4};
    struct chupa_schema schema = {&bad, 1, 4, 4};
    assert(!chupa_schema_encode(&schema, again, wire));
    return 0;
}
