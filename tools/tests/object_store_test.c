#include "../../games/halo_chupa/object_store.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    struct halo_object_store s;
    struct halo_object_header headers[4];
    struct chupa_block blocks[4];
    unsigned char bytes[40];
    assert(halo_objects_init(&s, headers, blocks, 4, bytes, sizeof(bytes)));
    assert(halo_object_new(&s, 1, 0) == UINT32_MAX);
    uint32_t a = halo_object_new(&s, 1, 5);
    uint32_t b = halo_object_new(&s, 2, 8);
    uint32_t c = halo_object_new(&s, 3, 8);
    assert(!chupa_block_allocate(&s.blocks, a, 4));
    assert(!chupa_block_allocate(&s.blocks, a + 65536u, 4));
    assert(s.blocks.free_bytes == 16 && s.blocks.end == 24);
    memcpy(chupa_block_get(&s.blocks, a, NULL), "alpha", 5);
    memcpy(chupa_block_get(&s.blocks, c, NULL), "charlie", 8);
    assert(halo_object_resize(&s, a, 13));
    assert(s.blocks.end == 40 && s.blocks.free_bytes == 8);
    assert(!halo_object_resize(&s, b, 9));
    assert(headers[1].size == 8 && headers[0].size == 13);
    assert(!memcmp(chupa_block_get(&s.blocks, a, NULL), "alpha\0\0\0", 8));
    assert(halo_object_delete(&s, b));
    assert(!halo_object_delete(&s, b) && !chupa_block_get(&s.blocks, b, NULL));
    assert(halo_object_new(&s, 4, 1) == UINT32_MAX);
    assert(s.blocks.free_bytes == 16 && s.blocks.end == 40);
    chupa_blocks_compact(&s.blocks);
    assert(s.blocks.end == 24 && s.blocks.free_bytes == 16);
    assert(!memcmp(chupa_block_get(&s.blocks, c, NULL), "charlie", 8));
    assert(!memcmp(chupa_block_get(&s.blocks, a, NULL), "alpha", 5));
    assert(halo_object_resize(&s, a, 3) && s.blocks.end == 12);
    uint32_t d = halo_object_new(&s, 4, 28);
    assert(chupa_entity_slot(d) == chupa_entity_slot(b) && d != b);
    assert(!halo_object_resize(&s, b, 1) && !chupa_block_free(&s.blocks, b));
    assert(!s.blocks.free_bytes && s.blocks.end == 40);
    assert(halo_object_delete(&s, c) && halo_object_delete(&s, a) && halo_object_delete(&s, d));
    assert(s.blocks.free_bytes == 40 && s.blocks.end == 0 && !s.headers.live);
    return 0;
}
