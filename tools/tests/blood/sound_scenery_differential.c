#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#undef assert
#define assert(expr) do { if (!(expr)) abort(); } while (0)

#ifndef HALO_64BIT
#define HALO_64BIT 1
#endif
#include "cseries/cseries.h"
#include "object_types.h"
#include "../../../games/halo_blood/sound/sound_scenery_abi.h"

/* Prefix of struct object_datum from games/halo/gameplay/objects/objects.h, as
 * resolved by the sound_scenery_get host macro. */
struct test_object_datum {
    int32_t definition_index;
    struct {
        uint32_t flags;
    } object;
};

enum { TEST_OBJECT_SHADOWLESS_BIT = 18 };

boolean sound_scenery_new(int32_t object_index);
void sound_scenery_delete(int32_t object_index);

#undef memset
#undef memcpy
#undef memcmp
#include <string.h>

#undef assert
#define assert(expr) do { if (!(expr)) abort(); } while (0)

int halo_linux_fprintf(FILE *stream, const char *format, ...)
{
    (void)stream; (void)format;
    return 0;
}

boolean ref_sound_scenery_new(int32_t object_index);
void ref_sound_scenery_delete(int32_t object_index);

static struct test_object_datum fake_object;
static int lookup_calls;
static int32_t lookup_index;
static uint32_t lookup_type_flags;

void *object_get_and_verify_type(int32_t object_index,
                                 uint32_t valid_type_flags)
{
    lookup_calls++;
    lookup_index = object_index;
    lookup_type_flags = valid_type_flags;
    return &fake_object;
}

struct new_result {
    boolean returned;
    int32_t definition_index;
    uint32_t flags;
    int lookup_calls;
    int32_t lookup_index;
    uint32_t lookup_type_flags;
};

struct delete_result {
    int32_t definition_index;
    uint32_t flags;
    int lookup_calls;
    int32_t lookup_index;
    uint32_t lookup_type_flags;
};

static void reset_host(int32_t definition_index, uint32_t flags)
{
    memset(&fake_object, 0, sizeof(fake_object));
    fake_object.definition_index = definition_index;
    fake_object.object.flags = flags;
    lookup_calls = 0;
    lookup_index = 0;
    lookup_type_flags = 0;
}

static void run_new(int reference, int32_t object_index,
                    int32_t definition_index, uint32_t flags,
                    struct new_result *out)
{
    memset(out, 0, sizeof(*out));
    reset_host(definition_index, flags);
    out->returned = reference ? ref_sound_scenery_new(object_index)
                              : sound_scenery_new(object_index);
    out->definition_index = fake_object.definition_index;
    out->flags = fake_object.object.flags;
    out->lookup_calls = lookup_calls;
    out->lookup_index = lookup_index;
    out->lookup_type_flags = lookup_type_flags;
}

static void assert_same_new(struct new_result const *expected,
                            struct new_result const *actual,
                            char const *name)
{
    if (memcmp(expected, actual, sizeof(*expected)) != 0)
    {
        fprintf(stderr, "new mismatch: %s (ref flags=0x%08x ret=%d calls=%d, "
                "adapter flags=0x%08x ret=%d calls=%d)\n",
                name, expected->flags, expected->returned,
                expected->lookup_calls, actual->flags, actual->returned,
                actual->lookup_calls);
        abort();
    }
}

static void check_new(int32_t object_index, int32_t definition_index,
                      uint32_t flags, char const *name)
{
    struct new_result expected;
    struct new_result actual;

    run_new(1, object_index, definition_index, flags, &expected);
    run_new(0, object_index, definition_index, flags, &actual);
    assert_same_new(&expected, &actual, name);
    assert(expected.returned == TRUE);
    assert(expected.definition_index == definition_index);
    assert(expected.flags ==
           (flags | (1u << TEST_OBJECT_SHADOWLESS_BIT)));
    assert(expected.lookup_calls == 1);
    assert(expected.lookup_index == object_index);
    assert(expected.lookup_type_flags == _object_mask_sound_scenery);
}

static void run_delete(int reference, int32_t object_index,
                       int32_t definition_index, uint32_t flags,
                       struct delete_result *out)
{
    memset(out, 0, sizeof(*out));
    reset_host(definition_index, flags);
    if (reference)
        ref_sound_scenery_delete(object_index);
    else
        sound_scenery_delete(object_index);
    out->definition_index = fake_object.definition_index;
    out->flags = fake_object.object.flags;
    out->lookup_calls = lookup_calls;
    out->lookup_index = lookup_index;
    out->lookup_type_flags = lookup_type_flags;
}

static void check_delete(int32_t object_index, int32_t definition_index,
                         uint32_t flags, char const *name)
{
    struct delete_result expected;
    struct delete_result actual;

    run_delete(1, object_index, definition_index, flags, &expected);
    run_delete(0, object_index, definition_index, flags, &actual);
    if (memcmp(&expected, &actual, sizeof(expected)) != 0)
    {
        fprintf(stderr, "delete mismatch: %s\n", name);
        abort();
    }
    assert(expected.definition_index == definition_index);
    assert(expected.flags == flags);
    assert(expected.lookup_calls == 0);
    assert(actual.lookup_calls == 0);
}

static void check_abi(void)
{
    struct chupa_halo_sound_scenery_datum datum;
    struct chupa_halo_sound_scenery_datum untouched;

    datum.definition_index = 23;
    datum.flags = 0x10;
    assert(chupa_blood_halo_sound_scenery_new(&datum, 1));
    assert(datum.definition_index == 23);
    assert(datum.flags == (0x10u | (1u << 18)));

    datum.flags = 0xffffffffu;
    assert(chupa_blood_halo_sound_scenery_new(&datum, 1));
    assert(datum.flags == 0xffffffffu);

    untouched.definition_index = 5;
    untouched.flags = 7;
    assert(!chupa_blood_halo_sound_scenery_new(&untouched, 0));
    assert(untouched.definition_index == 5 && untouched.flags == 7);
    assert(!chupa_blood_halo_sound_scenery_new(NULL, 0));

    untouched.definition_index = 8;
    untouched.flags = 0x33;
    chupa_blood_halo_sound_scenery_delete();
    assert(untouched.definition_index == 8 && untouched.flags == 0x33);
}

int main(void)
{
    check_new(17, 3, 0u, "empty flags");
    check_new(17, 3, 0x1u, "existing low flag");
    check_new(17, 3, (1u << 18), "already shadowless");
    check_new(17, 3, 0x80000000u, "high flag");
    check_new(17, 3, 0xffffffffu, "all flags");
    check_new(-1, -1, 0x1234u, "negative indices and flags");
    check_new(0, 0, 0x40000u, "zero index");

    check_delete(17, 3, 0u, "delete empty flags");
    check_delete(17, 3, 0x55u, "delete existing flags");
    check_delete(-1, 3, (1u << 18), "delete shadowless without lookup");

    check_abi();
    puts("sound_scenery differential ok");
    return 0;
}
