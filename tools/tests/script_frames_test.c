#include "../../games/halo_chupa/script_frames.h"
#include <assert.h>
#include <string.h>

static void put(unsigned char *p, uint64_t value) { memcpy(p, &value, 8); }
static uint64_t get(const unsigned char *p) { uint64_t v; memcpy(&v, p, 8); return v; }

int main(void)
{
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
