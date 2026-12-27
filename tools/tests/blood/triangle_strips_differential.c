#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define HALO_64BIT 1
typedef uint16_t word;
typedef uint8_t boolean;

#include "../../../games/halo/render/triangle_strips.h"
#include "../../../games/halo_blood/render/triangle_strips_abi.h"

typedef char iterator_size_check[
    sizeof(struct chupa_halo_triangle_strip_iterator) ==
    sizeof(struct triangle_strip_iterator) ? 1 : -1];
typedef char iterator_align_check[
    _Alignof(struct chupa_halo_triangle_strip_iterator) ==
    _Alignof(struct triangle_strip_iterator) ? 1 : -1];
typedef char iterator_strip_count_check[
    offsetof(struct chupa_halo_triangle_strip_iterator, strip_count) ==
    offsetof(struct triangle_strip_iterator, strip_count) ? 1 : -1];
typedef char iterator_vertex_count_check[
    offsetof(struct chupa_halo_triangle_strip_iterator, vertex_count) ==
    offsetof(struct triangle_strip_iterator, vertex_count) ? 1 : -1];
typedef char iterator_indices_check[
    offsetof(struct chupa_halo_triangle_strip_iterator, triangle_strip_vertex_indices) ==
    offsetof(struct triangle_strip_iterator, triangle_strip_vertex_indices) ? 1 : -1];
typedef char iterator_winding_check[
    offsetof(struct chupa_halo_triangle_strip_iterator, reverse_winding) ==
    offsetof(struct triangle_strip_iterator, reverse_winding) ? 1 : -1];
typedef char iterator_signature_check[
    offsetof(struct chupa_halo_triangle_strip_iterator, signature) ==
    offsetof(struct triangle_strip_iterator, signature) ? 1 : -1];
typedef char signature_value_check[
    CHUPA_HALO_TRIANGLE_STRIP_SIGNATURE == _valid_strip_iterator_signature ? 1 : -1];

static void set_reference(struct triangle_strip_iterator *iterator,
                          struct chupa_halo_triangle_strip_iterator *abi,
                          uint64_t pointer, int16_t strip_count, uint8_t winding)
{
    memset(iterator, 0, sizeof *iterator);
    memset(abi, 0, sizeof *abi);
    iterator->strip_count = strip_count;
    iterator->vertex_count = 7;
    iterator->triangle_strip_vertex_indices = (word const *)(uintptr_t)pointer;
    iterator->reverse_winding = winding;
    iterator->signature = 'q';
    abi->strip_count = strip_count;
    abi->vertex_count = 7;
    abi->triangle_strip_vertex_indices = pointer;
    abi->reverse_winding = winding;
    abi->signature = 'q';
}

static void assert_same(const struct triangle_strip_iterator *reference,
                        const struct chupa_halo_triangle_strip_iterator *abi)
{
    assert(reference->strip_count == abi->strip_count);
    assert(reference->vertex_count == abi->vertex_count);
    assert((uint64_t)(uintptr_t)reference->triangle_strip_vertex_indices ==
           abi->triangle_strip_vertex_indices);
    assert((uint8_t)reference->reverse_winding == abi->reverse_winding);
    assert((uint8_t)reference->signature == abi->signature);
}

static void init_both(struct triangle_strip_iterator *reference,
                      struct chupa_halo_triangle_strip_iterator *abi,
                      const word *indices, int16_t strip_count, uint8_t winding)
{
    set_reference(reference, abi, (uint64_t)(uintptr_t)indices, strip_count, winding);
    triangle_strip_iterator_new(reference, indices, strip_count);
    chupa_blood_halo_triangle_strip_iterator_new(
        abi, 1, (uint64_t)(uintptr_t)indices, strip_count);
    assert_same(reference, abi);
}

static bool step_both(struct triangle_strip_iterator *reference,
                      struct chupa_halo_triangle_strip_iterator *abi,
                      uint16_t out[3])
{
    uint16_t c_vertices[3] = {0xaaaa, 0xbbbb, 0xcccc};
    uint16_t a_vertices[3] = {0xaaaa, 0xbbbb, 0xcccc};
    bool c_result = triangle_strip_iterator_get_triangle(reference, c_vertices);
    bool a_result = chupa_blood_halo_triangle_strip_iterator_get_triangle(
        abi, 1, a_vertices, 3);
    assert(c_result == a_result);
    assert_same(reference, abi);
    if (c_result) {
        assert(c_vertices[0] == a_vertices[0]);
        assert(c_vertices[1] == a_vertices[1]);
        assert(c_vertices[2] == a_vertices[2]);
        out[0] = c_vertices[0];
        out[1] = c_vertices[1];
        out[2] = c_vertices[2];
    }
    return c_result;
}

static void test_known_vectors(void)
{
    uint16_t buffer[32];
    uint32_t at = 0;
    buffer[at++] = 5;
    buffer[at++] = 1;
    buffer[at++] = 2;
    buffer[at++] = 3;
    buffer[at++] = 4;
    buffer[at++] = 5;
    buffer[at++] = 3;
    buffer[at++] = 10;
    buffer[at++] = 11;
    buffer[at++] = 12;

    struct triangle_strip_iterator reference;
    struct chupa_halo_triangle_strip_iterator abi;
    init_both(&reference, &abi, buffer, 2, 0xab);
    assert(abi.reverse_winding == 0xab);
    assert(abi.signature == _valid_strip_iterator_signature);
    assert(abi.strip_count == 2 && abi.vertex_count == 0);

    const uint16_t expected[4][3] = {
        {1, 2, 3},
        {3, 2, 4},
        {3, 4, 5},
        {10, 11, 12},
    };
    for (uint32_t index = 0; index < 4; ++index) {
        uint16_t vertices[3];
        assert(step_both(&reference, &abi, vertices));
        assert(vertices[0] == expected[index][0]);
        assert(vertices[1] == expected[index][1]);
        assert(vertices[2] == expected[index][2]);
    }
    struct triangle_strip_iterator reference_snapshot = reference;
    struct chupa_halo_triangle_strip_iterator abi_snapshot = abi;
    uint16_t vertices[3];
    assert(!step_both(&reference, &abi, vertices));
    assert(memcmp(&reference, &reference_snapshot, sizeof reference) == 0);
    assert(memcmp(&abi, &abi_snapshot, sizeof abi) == 0);
    assert(!step_both(&reference, &abi, vertices));
}

static void test_known_strip_counts(void)
{
    uint16_t buffer[16];
    buffer[0] = 3;
    buffer[1] = 100;
    buffer[2] = 101;
    buffer[3] = 102;
    struct triangle_strip_iterator reference;
    struct chupa_halo_triangle_strip_iterator abi;
    init_both(&reference, &abi, buffer, 1, 0);
    uint16_t vertices[3];
    assert(step_both(&reference, &abi, vertices));
    assert(vertices[0] == 100 && vertices[1] == 101 && vertices[2] == 102);
    assert(abi.vertex_count == 0 && abi.strip_count == 0);
    struct triangle_strip_iterator reference_snapshot = reference;
    struct chupa_halo_triangle_strip_iterator abi_snapshot = abi;
    assert(!step_both(&reference, &abi, vertices));
    assert(memcmp(&reference, &reference_snapshot, sizeof reference) == 0);
    assert(memcmp(&abi, &abi_snapshot, sizeof abi) == 0);

    init_both(&reference, &abi, buffer, 0, 0xf0);
    struct triangle_strip_iterator empty_reference = reference;
    struct chupa_halo_triangle_strip_iterator empty_abi = abi;
    assert(!step_both(&reference, &abi, vertices));
    assert(memcmp(&reference, &empty_reference, sizeof reference) == 0);
    assert(memcmp(&abi, &empty_abi, sizeof abi) == 0);
}

static void test_boundaries_and_slice_guards(void)
{
    uint16_t buffer[8];
    buffer[0] = 4;
    buffer[1] = 20;
    buffer[2] = 21;
    buffer[3] = 22;
    buffer[4] = 23;
    struct triangle_strip_iterator reference;
    struct chupa_halo_triangle_strip_iterator abi;
    init_both(&reference, &abi, buffer, 1, 0);

    struct chupa_halo_triangle_strip_iterator preserved = abi;
    chupa_blood_halo_triangle_strip_iterator_new(NULL, 0, 123, 9);
    assert(memcmp(&preserved, &abi, sizeof abi) == 0);
    chupa_blood_halo_triangle_strip_iterator_new(
        &preserved, 0, (uint64_t)(uintptr_t)buffer, 9);
    assert(memcmp(&preserved, &abi, sizeof abi) == 0);
    uint64_t zero = 0;
    chupa_blood_halo_triangle_strip_iterator_new(&preserved, 1, zero, 9);
    assert(memcmp(&preserved, &abi, sizeof abi) == 0);

    uint16_t short_vertices[2] = {77, 78};
    assert(!chupa_blood_halo_triangle_strip_iterator_get_triangle(
        &preserved, 1, short_vertices, 2));
    assert(short_vertices[0] == 77 && short_vertices[1] == 78);
    assert(memcmp(&preserved, &abi, sizeof abi) == 0);

    uint16_t vertices[3] = {1, 2, 3};
    assert(!chupa_blood_halo_triangle_strip_iterator_get_triangle(
        NULL, 0, vertices, 3));
    assert(!chupa_blood_halo_triangle_strip_iterator_get_triangle(
        &preserved, 0, vertices, 3));
    assert(memcmp(&preserved, &abi, sizeof abi) == 0);

    preserved.signature = 0;
    uint16_t before[3] = {5, 6, 7};
    assert(!chupa_blood_halo_triangle_strip_iterator_get_triangle(
        &preserved, 1, before, 3));
    assert(before[0] == 5 && before[1] == 6 && before[2] == 7);

    /* Truncated vertex slice must not advance or write the iterator. */
    preserved = abi;
    assert(!chupa_blood_halo_triangle_strip_iterator_get_triangle(
        &preserved, 1, vertices, 2));
    assert(memcmp(&preserved, &abi, sizeof abi) == 0);
}

static uint32_t next_random(uint32_t *state)
{
    uint32_t value = *state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;
    return value;
}

static uint32_t append_strip(uint32_t *random, uint16_t *buffer, uint32_t at)
{
    uint16_t count = (uint16_t)(3 + (next_random(random) % 5));
    buffer[at++] = count;
    for (uint16_t index = 0; index < count; ++index) {
        buffer[at++] = (uint16_t)next_random(random);
    }
    return at;
}

static void test_random_differential(void)
{
    uint32_t random = UINT32_C(0x5eed5757);
    uint16_t buffer[512];
    uint32_t triangles = 0;
    for (uint32_t trial = 0; trial < 512; ++trial) {
        uint32_t at = 0;
        uint16_t strips = (uint16_t)(1 + (next_random(&random) % 8));
        for (uint16_t strip = 0; strip < strips; ++strip) {
            at = append_strip(&random, buffer, at);
        }
        struct triangle_strip_iterator reference;
        struct chupa_halo_triangle_strip_iterator abi;
        init_both(&reference, &abi, buffer, (int16_t)strips,
            (uint8_t)(next_random(&random) & 0xff));
        uint32_t emitted = 0;
        while (true) {
            uint16_t out[3];
            bool more = step_both(&reference, &abi, out);
            if (!more) {
                break;
            }
            emitted++;
            assert(emitted <= 512);
        }
        triangles += emitted;
        struct triangle_strip_iterator reference_snapshot = reference;
        struct chupa_halo_triangle_strip_iterator abi_snapshot = abi;
        uint16_t out[3];
        assert(!step_both(&reference, &abi, out));
        assert(memcmp(&reference, &reference_snapshot, sizeof reference) == 0);
        assert(memcmp(&abi, &abi_snapshot, sizeof abi) == 0);
    }
    assert(triangles > 2000);
}

int main(void)
{
    test_known_vectors();
    test_known_strip_counts();
    test_boundaries_and_slice_guards();
    test_random_differential();
    return 0;
}
