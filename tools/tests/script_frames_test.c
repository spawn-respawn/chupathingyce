#include "../../source/game/state/script_frames.h"
#include <assert.h>
#include <string.h>

static void put(unsigned char *p, uint64_t value) { memcpy(p, &value, 8); }
static uint64_t get(const unsigned char *p) { uint64_t v; memcpy(&v, p, 8); return v; }

static void checkpoint(void)
{
    struct chupa_datum_pool live, moved, stage, globals, relocated;
    unsigned char rows[3*HS_ROW], target[sizeof(rows)], scratch[sizeof(rows)];
    unsigned char original[16], other[16], wire[256], again[256];
    assert(chupa_datum_init(&live, rows, sizeof(rows), 3, HS_ROW, 7));
    assert(chupa_datum_init(&moved, target, sizeof(target), 3, HS_ROW, 8));
    assert(chupa_datum_init(&stage, scratch, sizeof(scratch), 3, HS_ROW, 9));
    assert(chupa_datum_init(&globals, original, 16, 2, 8, 1));
    assert(chupa_datum_init(&relocated, other, 16, 2, 8, 1));
    assert(chupa_datum_new_at(&globals, 0xaced0001) == 0xaced0001);
    assert(chupa_datum_new_at(&relocated, 0xaced0001) == 0xaced0001);
    uint32_t id = chupa_datum_new_at(&live, 0x12340002);
    unsigned char *row = chupa_datum_get(&live, id);
    enum { parent = HS_STACK+HS_FRAME, leaf = parent+HS_FRAME+5 };
    put(row+HS_TOP, (uintptr_t)row+leaf);
    put(row+HS_STACK+HS_DEST, (uintptr_t)original+12);
    put(row+parent, (uintptr_t)row+HS_STACK);
    row[parent+HS_SIZE] = 5;
    put(row+parent+HS_DEST, (uintptr_t)row+parent+HS_DATA+1);
    put(row+leaf, (uintptr_t)row+parent);
    row[leaf+HS_SIZE] = 3;
    memcpy(row+leaf+HS_DATA, "abc", 3);
    size_t bytes = halo_threads_save(&live, &globals, wire, sizeof(wire));
    assert(bytes == 70 && !halo_threads_save(&live, &globals, again, bytes-1));
    for (size_t i = 0; i < bytes; ++i)
        assert(!halo_threads_stage(&moved, &relocated, &stage, wire, i));
    assert(!halo_threads_stage(&moved, &relocated, &stage, wire, bytes+1));
    assert(!halo_threads_stage(&moved, &relocated, &moved, wire, bytes));
    assert(!moved.live && !moved.end);
    assert(halo_threads_stage(&moved, &relocated, &stage, wire, bytes));
    row = chupa_datum_get(&stage, id);
    unsigned char *final = target+2*HS_ROW;
    assert(get(row+HS_TOP) == (uintptr_t)final+leaf);
    assert(get(row+HS_STACK+HS_DEST) == (uintptr_t)other+12);
    assert(get(row+parent+HS_DEST) == (uintptr_t)final+parent+HS_DATA+1);
    assert(!memcmp(row+leaf+HS_DATA, "abc", 3));
    memcpy(target, scratch, sizeof(target));
    moved = stage;
    moved.records = target;
    assert(halo_threads_save(&moved, &relocated, again, sizeof(again)) == bytes);
    assert(!memcmp(wire, again, bytes));
    wire[36] = 0; /* global zero is vacant */
    assert(!halo_threads_stage(&moved, &relocated, &stage, wire, bytes));
    wire[36] = 1;
    wire[40] = wire[41] = 255;
    assert(!halo_threads_stage(&moved, &relocated, &stage, wire, bytes));
}

int main(void)
{
    checkpoint();
    unsigned char live[HS_ROW] = {1}, image[HS_ROW], moved[HS_ROW], again[HS_ROW];
    unsigned char globals[16], relocated[16];
    struct halo_script_bases a = {(uintptr_t)live, (uintptr_t)globals, 0, 0, 2};
    struct halo_script_bases b = {(uintptr_t)moved, (uintptr_t)relocated, a.row, a.globals, 2};
    enum { parent = HS_STACK + HS_FRAME + 4, leaf = parent + HS_FRAME + 7 };
    live[HS_STACK+HS_SIZE] = 4;
    live[parent+HS_SIZE] = 7;
    put(live+HS_TOP, a.row+leaf);
    put(live+leaf, a.row+parent);
    put(live+parent, a.row+HS_STACK);
    put(live+HS_STACK+HS_DEST, a.globals+12);
    put(live+parent+HS_DEST, a.row+parent+HS_DATA+3);
    put(live+leaf+HS_DEST, UINT64_MAX);
    assert(halo_script_frames(image, live, &a, 1));
    assert(halo_script_frames(moved, live, &b, 0));
    /* Poison the old row to expose any accidental dependence on it. */
    for (unsigned i = 0; i < HS_ROW; ++i) live[i] = 0xdd;
    assert(halo_script_frames(moved, image, &b, 0));
    assert(get(moved+HS_TOP) == b.row+leaf && get(moved+leaf) == b.row+parent);
    assert(get(moved+parent+HS_DEST) == b.row+parent+HS_DATA+3);
    assert(get(moved+HS_STACK+HS_DEST) == b.globals+12 && !get(moved+leaf+HS_DEST));
    assert(halo_script_frames(again, moved, &b, 1) && !memcmp(again, image, sizeof(image)));
    put(again+leaf, leaf);
    assert(!halo_script_frames(moved, again, &b, 0));
    put(image+parent+HS_DEST, parent+HS_DATA+4);
    assert(!halo_script_frames(moved, image, &b, 0));
    put(image+parent+HS_DEST, HS_RESULT);
    assert(halo_script_frames(moved, image, &b, 0));
    b.global_count = 1;
    assert(!halo_script_frames(moved, image, &b, 0));
    b.global_count = 2;
    image[leaf+HS_SIZE+1] = 255;
    assert(!halo_script_frames(moved, image, &b, 0));
    put(image+HS_TOP, UINT64_MAX);
    assert(!halo_script_frames(moved, image, &b, 0));
    return 0;
}
