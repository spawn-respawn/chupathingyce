#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../../../games/halo_blood/state/script_frames_abi.h"
#include "../../../games/halo/state/script_frames.h"

typedef char bases_size_check[
    sizeof(struct chupa_halo_script_frame_bases) ==
    sizeof(struct halo_script_bases) ? 1 : -1];
typedef char bases_align_check[
    _Alignof(struct chupa_halo_script_frame_bases) ==
    _Alignof(struct halo_script_bases) ? 1 : -1];
typedef char bases_row_check[
    offsetof(struct chupa_halo_script_frame_bases, row) ==
    offsetof(struct halo_script_bases, row) ? 1 : -1];
typedef char bases_globals_check[
    offsetof(struct chupa_halo_script_frame_bases, globals) ==
    offsetof(struct halo_script_bases, globals) ? 1 : -1];
typedef char bases_legacy_row_check[
    offsetof(struct chupa_halo_script_frame_bases, legacy_row) ==
    offsetof(struct halo_script_bases, legacy_row) ? 1 : -1];
typedef char bases_legacy_globals_check[
    offsetof(struct chupa_halo_script_frame_bases, legacy_globals) ==
    offsetof(struct halo_script_bases, legacy_globals) ? 1 : -1];
typedef char bases_count_check[
    offsetof(struct chupa_halo_script_frame_bases, global_count) ==
    offsetof(struct halo_script_bases, global_count) ? 1 : -1];

typedef char top_check[CHUPA_HALO_SCRIPT_FRAMES_TOP == HS_TOP ? 1 : -1];
typedef char result_check[
    CHUPA_HALO_SCRIPT_FRAMES_RESULT == HS_RESULT ? 1 : -1];
typedef char stack_check[CHUPA_HALO_SCRIPT_FRAMES_STACK == HS_STACK ? 1 : -1];
typedef char stack_bytes_check[
    CHUPA_HALO_SCRIPT_FRAMES_STACK_BYTES == HS_STACK_BYTES ? 1 : -1];
typedef char row_check[CHUPA_HALO_SCRIPT_FRAMES_ROW == HS_ROW ? 1 : -1];
typedef char previous_check[
    CHUPA_HALO_SCRIPT_FRAMES_PREVIOUS == HS_PREVIOUS ? 1 : -1];
typedef char expression_check[
    CHUPA_HALO_SCRIPT_FRAMES_EXPRESSION == HS_EXPRESSION ? 1 : -1];
typedef char dest_check[CHUPA_HALO_SCRIPT_FRAMES_DEST == HS_DEST ? 1 : -1];
typedef char size_check[CHUPA_HALO_SCRIPT_FRAMES_SIZE == HS_SIZE ? 1 : -1];
typedef char data_check[CHUPA_HALO_SCRIPT_FRAMES_DATA == HS_DATA ? 1 : -1];
typedef char frame_check[CHUPA_HALO_SCRIPT_FRAMES_FRAME == HS_FRAME ? 1 : -1];

#define STACK_V1 UINT64_C(0x4853310000000000)
#define GLOBAL UINT64_C(0x10000)
#define PARENT (HS_STACK + HS_FRAME + 4)
#define LEAF (PARENT + HS_FRAME + 7)

static uint32_t next_random(uint32_t *state)
{
    *state = *state * UINT32_C(1664525) + UINT32_C(1013904223);
    return *state;
}

static void put_u64(unsigned char *data, uint64_t value)
{
    memcpy(data, &value, sizeof value);
}

static uint64_t get_u64(const unsigned char *data)
{
    uint64_t value;
    memcpy(&value, data, sizeof value);
    return value;
}

static struct chupa_halo_script_frame_bases abi_bases(
    const struct halo_script_bases *reference)
{
    struct chupa_halo_script_frame_bases bases;
    bases.row = (uint64_t)reference->row;
    bases.globals = (uint64_t)reference->globals;
    bases.legacy_row = (uint64_t)reference->legacy_row;
    bases.legacy_globals = (uint64_t)reference->legacy_globals;
    bases.global_count = (uint32_t)reference->global_count;
    return bases;
}

static bool both_frames(unsigned char *reference_out, unsigned char *abi_out,
                        const unsigned char *src,
                        const struct halo_script_bases *reference_bases,
                        bool save)
{
    struct chupa_halo_script_frame_bases bases = abi_bases(reference_bases);
    int reference_ok;
    bool abi_ok;
    memset(reference_out, 0xa5, HS_ROW);
    memset(abi_out, 0xa5, HS_ROW);
    reference_ok = halo_script_frames(reference_out, src, reference_bases,
                                      save ? 1 : 0);
    abi_ok = chupa_blood_halo_script_frames_convert(
        abi_out, HS_ROW, src, HS_ROW, &bases, 1, save);
    assert((reference_ok != 0) == abi_ok);
    assert(memcmp(reference_out, abi_out, HS_ROW) == 0);
    return abi_ok;
}

static void assert_rejected(const unsigned char *src,
                            const struct halo_script_bases *bases, bool save)
{
    unsigned char reference_out[HS_ROW];
    unsigned char abi_out[HS_ROW];
    assert(!both_frames(reference_out, abi_out, src, bases, save));
}

static void build_live(unsigned char *live,
                       const struct halo_script_bases *bases)
{
    for (unsigned index = 0; index < HS_ROW; ++index)
        live[index] = 0;
    live[0] = 1;
    live[HS_STACK + HS_SIZE] = 4;
    live[PARENT + HS_SIZE] = 7;
    put_u64(live + HS_TOP, (uint64_t)bases->row + LEAF);
    put_u64(live + LEAF, (uint64_t)bases->row + PARENT);
    put_u64(live + PARENT, (uint64_t)bases->row + HS_STACK);
    put_u64(live + HS_STACK + HS_DEST, (uint64_t)bases->globals + 12);
    put_u64(live + PARENT + HS_DEST,
            (uint64_t)bases->row + PARENT + HS_DATA + 3);
    put_u64(live + LEAF + HS_DEST, UINT64_MAX);
}

static void test_known_vector(void)
{
    unsigned char live[HS_ROW];
    unsigned char image[HS_ROW];
    unsigned char image_c[HS_ROW];
    unsigned char moved[HS_ROW];
    unsigned char moved_c[HS_ROW];
    unsigned char again[HS_ROW];
    unsigned char again_c[HS_ROW];
    unsigned char globals[16] = {0};
    unsigned char relocated[16] = {0};
    struct halo_script_bases a = {
        (uintptr_t)live, (uintptr_t)globals, 0, 0, 2,
    };
    struct halo_script_bases b = {
        (uintptr_t)moved, (uintptr_t)relocated, a.row, a.globals, 2,
    };

    build_live(live, &a);
    assert(both_frames(image_c, image, live, &a, true));
    assert(both_frames(moved_c, moved, live, &b, false));
    for (unsigned index = 0; index < HS_ROW; ++index)
        live[index] = 0xdd;
    assert(both_frames(moved_c, moved, image, &b, false));
    assert(get_u64(moved + HS_TOP) == (uint64_t)b.row + LEAF);
    assert(get_u64(moved + LEAF) == (uint64_t)b.row + PARENT);
    assert(get_u64(moved + PARENT + HS_DEST) ==
           (uint64_t)b.row + PARENT + HS_DATA + 3);
    assert(get_u64(moved + HS_STACK + HS_DEST) == (uint64_t)b.globals + 12);
    assert(get_u64(moved + LEAF + HS_DEST) == 0);
    assert(get_u64(moved_c + HS_TOP) == get_u64(moved + HS_TOP));
    assert(both_frames(again_c, again, moved, &b, true));
    assert(memcmp(again, image, HS_ROW) == 0);

    /* A result destination is accepted where a data-relative pointer is
     * expected, and rejects one byte beyond the frame payload. */
    memcpy(again, image, HS_ROW);
    put_u64(again + PARENT + HS_DEST, PARENT + HS_DATA + 4);
    assert_rejected(again, &b, false);
    memcpy(again, image, HS_ROW);
    put_u64(again + PARENT + HS_DEST, HS_RESULT);
    assert(both_frames(moved_c, moved, again, &b, false));
    assert(get_u64(moved + PARENT + HS_DEST) == (uint64_t)b.row + HS_RESULT);

    /* Encoded global destinations accept only slots inside global_count. */
    memcpy(again, image, HS_ROW);
    put_u64(again + HS_STACK + HS_DEST, GLOBAL);
    assert(both_frames(moved_c, moved, again, &b, false));
    assert(get_u64(moved + HS_STACK + HS_DEST) == (uint64_t)b.globals + 4);
    memcpy(again, image, HS_ROW);
    put_u64(again + HS_STACK + HS_DEST, GLOBAL + 2);
    assert_rejected(again, &b, false);
    memcpy(again, image, HS_ROW);
    put_u64(again + HS_STACK + HS_DEST, 0);
    assert_rejected(again, &b, false);
}

static void test_rejections(void)
{
    unsigned char live[HS_ROW];
    unsigned char image[HS_ROW];
    unsigned char image_c[HS_ROW];
    unsigned char moved[HS_ROW];
    unsigned char moved_c[HS_ROW];
    unsigned char globals[16] = {0};
    unsigned char relocated[16] = {0};
    struct halo_script_bases a = {
        (uintptr_t)live, (uintptr_t)globals, 0, 0, 2,
    };
    struct halo_script_bases b = {
        (uintptr_t)moved, (uintptr_t)relocated, a.row, a.globals, 2,
    };
    struct halo_script_bases changed;

    build_live(live, &a);
    assert(both_frames(image_c, image, live, &a, true));

    live[2] = 3;
    assert_rejected(live, &a, true);
    build_live(live, &a);
    live[3] = 8;
    assert_rejected(live, &a, true);

    build_live(live, &a);
    changed = a;
    changed.global_count = 1025;
    assert_rejected(live, &changed, true);
    changed = a;
    changed.global_count = 0;
    assert_rejected(live, &changed, true);

    build_live(live, &a);
    put_u64(live + HS_TOP, (uint64_t)a.row + HS_STACK - 1);
    assert_rejected(live, &a, true);
    build_live(live, &a);
    put_u64(live + HS_TOP,
            (uint64_t)a.row + HS_STACK + HS_STACK_BYTES - HS_FRAME + 1);
    assert_rejected(live, &a, true);
    build_live(live, &a);
    put_u64(live + HS_TOP, (uint64_t)a.row);
    assert_rejected(live, &a, true);

    changed = a;
    changed.row = 0;
    build_live(live, &a);
    assert_rejected(live, &changed, true);

    build_live(live, &a);
    live[LEAF + HS_SIZE] = 0xff;
    live[LEAF + HS_SIZE + 1] = 0xff;
    assert_rejected(live, &a, true);
    build_live(live, &a);
    live[PARENT + HS_SIZE] = 6;
    assert_rejected(live, &a, true);
    build_live(live, &a);
    put_u64(live + LEAF, (uint64_t)a.row + HS_STACK - 1);
    assert_rejected(live, &a, true);
    build_live(live, &a);
    put_u64(live + LEAF, (uint64_t)a.row + LEAF);
    assert_rejected(live, &a, true);
    build_live(live, &a);
    put_u64(live + PARENT + HS_DEST,
            (uint64_t)a.row + PARENT + HS_DATA + 4);
    assert_rejected(live, &a, true);
    build_live(live, &a);
    put_u64(live + PARENT + HS_DEST, (uint64_t)a.row + HS_RESULT);
    assert(both_frames(moved_c, moved, live, &b, false));
    assert(get_u64(moved + PARENT + HS_DEST) ==
           (uint64_t)b.row + HS_RESULT);

    build_live(live, &a);
    put_u64(live + HS_STACK + HS_DEST, (uint64_t)a.globals + 4);
    assert(both_frames(moved_c, moved, live, &b, false));
    assert(get_u64(moved + HS_STACK + HS_DEST) == (uint64_t)b.globals + 4);
    build_live(live, &a);
    put_u64(live + HS_STACK + HS_DEST, (uint64_t)a.globals + 20);
    assert_rejected(live, &b, false);
    build_live(live, &a);
    put_u64(live + HS_STACK + HS_DEST, (uint64_t)a.globals);
    assert_rejected(live, &b, false);
    build_live(live, &a);
    put_u64(live + HS_STACK + HS_PREVIOUS, 1);
    assert_rejected(live, &b, false);
    build_live(live, &a);
    put_u64(live + HS_STACK + HS_DEST, (uint64_t)a.row + HS_RESULT);
    changed = b;
    changed.global_count = 0;
    assert(both_frames(moved_c, moved, live, &changed, false));

    /* Legacy stage bases are required for non-encoded rows, and encoded rows
     * can stage with zero bases because pointers carry the version tag. */
    build_live(live, &a);
    changed = b;
    changed.legacy_row = 0;
    assert_rejected(live, &changed, false);
    changed = a;
    assert(both_frames(moved_c, moved, image, &changed, false));
    changed.row = 0;
    changed.globals = 0;
    changed.legacy_row = 0;
    changed.legacy_globals = 0;
    assert(both_frames(moved_c, moved, image, &changed, false));

    unsigned char dst[HS_ROW];
    unsigned char src[HS_ROW];
    struct chupa_halo_script_frame_bases bases = abi_bases(&a);
    build_live(src, &a);
    assert(!chupa_blood_halo_script_frames_convert(
        dst, HS_ROW - 1, src, HS_ROW, &bases, 1, true));
    assert(!chupa_blood_halo_script_frames_convert(
        dst, HS_ROW, src, HS_ROW - 1, &bases, 1, true));
    assert(!chupa_blood_halo_script_frames_convert(
        dst, HS_ROW, src, HS_ROW, &bases, 0, true));
    assert(chupa_blood_halo_script_frames_convert(
        dst, HS_ROW, src, HS_ROW, &bases, 1, true));
}

static void mutate_field(unsigned char *row, uint32_t selector, uint32_t value)
{
    switch (selector % 12) {
    case 0: row[2] = (unsigned char)value; break;
    case 1: row[3] = (unsigned char)value; break;
    case 2: put_u64(row + HS_TOP, (uint64_t)value); break;
    case 3: row[HS_STACK + HS_SIZE] = (unsigned char)value; break;
    case 4: row[PARENT + HS_SIZE] = (unsigned char)value; break;
    case 5: put_u64(row + LEAF, (uint64_t)value); break;
    case 6: put_u64(row + PARENT, (uint64_t)value); break;
    case 7: put_u64(row + LEAF + HS_DEST, (uint64_t)value); break;
    case 8: put_u64(row + PARENT + HS_DEST, (uint64_t)value); break;
    case 9: put_u64(row + HS_STACK + HS_DEST, (uint64_t)value); break;
    case 10: put_u64(row + HS_STACK + HS_PREVIOUS, (uint64_t)value); break;
    default:
        row[(value % (HS_ROW - 2)) + 2] = (unsigned char)(value >> 8);
        break;
    }
}

static void test_random_differential(void)
{
    unsigned char live[HS_ROW];
    unsigned char image[HS_ROW];
    unsigned char image_c[HS_ROW];
    unsigned char globals[16] = {0};
    unsigned char relocated[16] = {0};
    struct halo_script_bases a = {
        (uintptr_t)live, (uintptr_t)globals, 0, 0, 2,
    };
    struct halo_script_bases b = {
        (uintptr_t)image, (uintptr_t)relocated, a.row, a.globals, 2,
    };
    uint32_t random = UINT32_C(0x7a4d1e93);
    uint32_t successes = 0;

    build_live(live, &a);
    assert(both_frames(image_c, image, live, &a, true));
    /* image is the stage input; b.row/globals must point at stage targets. */
    unsigned char stage[HS_ROW];
    b.row = (uintptr_t)stage;
    b.globals = (uintptr_t)relocated;

    for (uint32_t iteration = 0; iteration < 768; ++iteration)
    {
        unsigned char source[HS_ROW];
        unsigned char reference_out[HS_ROW];
        unsigned char abi_out[HS_ROW];
        struct halo_script_bases bases = (iteration & 1) != 0 ? a : b;
        bool save = (iteration % 5) == 0;
        uint32_t selector = next_random(&random);

        if ((selector % 11) == 0) {
            for (unsigned index = 0; index < HS_ROW; ++index)
                source[index] = (unsigned char)next_random(&random);
        } else if ((selector % 11) == 1) {
            memcpy(source, live, HS_ROW);
            save = true;
        } else if ((selector % 11) == 2) {
            memcpy(source, image, HS_ROW);
            save = false;
        } else {
            memcpy(source, save ? live : image, HS_ROW);
        }
        uint32_t edits = selector % 4;
        if (edits == 0) edits = 1;
        for (uint32_t edit = 0; edit < edits; ++edit) {
            uint32_t field = next_random(&random);
            uint32_t value = next_random(&random);
            switch (field % 16) {
            case 0:
                if ((field & 0x100) != 0)
                    put_u64(source + HS_TOP, (uint64_t)bases.row +
                            (value % (HS_ROW * 2)));
                else
                    put_u64(source + HS_TOP, (uint64_t)value);
                break;
            case 1:
                put_u64(source + LEAF, (uint64_t)bases.row +
                        (value % (HS_ROW * 2)));
                break;
            case 2:
                put_u64(source + PARENT, (uint64_t)bases.row +
                        (value % (HS_ROW * 2)));
                break;
            case 3:
                put_u64(source + PARENT + HS_DEST, (uint64_t)bases.row +
                        (value % (HS_ROW * 2)));
                break;
            case 4:
                put_u64(source + LEAF + HS_DEST, (uint64_t)value);
                break;
            case 5:
                put_u64(source + HS_STACK + HS_DEST, (uint64_t)bases.globals +
                        (value % 24));
                break;
            case 6:
                put_u64(source + HS_STACK + HS_DEST, (uint64_t)value);
                break;
            case 7:
                source[PARENT + HS_SIZE] = (unsigned char)value;
                break;
            case 8:
                source[LEAF + HS_SIZE] = (unsigned char)value;
                break;
            case 9:
                source[HS_STACK + HS_SIZE] = (unsigned char)value;
                break;
            case 10:
                source[2] = (unsigned char)value;
                source[3] = (unsigned char)(value >> 8);
                break;
            default:
                mutate_field(source, field, value);
                break;
            }
        }
        if ((selector % 13) == 0) {
            bases.global_count = (uint32_t)(next_random(&random) % 8);
        }
        if (both_frames(reference_out, abi_out, source, &bases, save))
            ++successes;
    }
    assert(successes > 0);
}

int main(void)
{
    test_known_vector();
    test_rejections();
    test_random_differential();
    return 0;
}
