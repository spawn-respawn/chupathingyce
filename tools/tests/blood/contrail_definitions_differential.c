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
#include "cseries.h"
#include "tag_files/tag_groups.h"
#include "effects/contrail_definitions.h"
#include "../../../games/halo_blood/effects/contrail_definitions_abi.h"

#undef memset
#undef memcpy
#undef memcmp

/* Untouched reference C implementation compiled with renamed globals. */
extern struct tag_reference_definition ref_global_contrail_reference;
extern struct tag_reference_definition global_contrail_reference;

typedef char chupa_contrail_reference_size_check[
    sizeof(struct chupa_halo_contrail_definitions_tag_reference) ==
    sizeof(struct tag_reference_definition) ? 1 : -1];
typedef char chupa_contrail_reference_align_check[
    _Alignof(struct chupa_halo_contrail_definitions_tag_reference) ==
    _Alignof(struct tag_reference_definition) ? 1 : -1];
typedef char chupa_contrail_reference_flags_offset_check[
    offsetof(struct chupa_halo_contrail_definitions_tag_reference, flags) ==
    offsetof(struct tag_reference_definition, flags) ? 1 : -1];
typedef char chupa_contrail_reference_group_tag_offset_check[
    offsetof(struct chupa_halo_contrail_definitions_tag_reference, group_tag) ==
    offsetof(struct tag_reference_definition, group_tag) ? 1 : -1];
typedef char chupa_contrail_reference_group_tags_offset_check[
    offsetof(struct chupa_halo_contrail_definitions_tag_reference, group_tags) ==
    offsetof(struct tag_reference_definition, group_tags) ? 1 : -1];
typedef char chupa_contrail_reference_group_tag_value_check[
    CHUPA_HALO_CONTRAIL_DEFINITIONS_REFERENCE_GROUP_TAG ==
    (uint32_t)CONTRAIL_DEFINITION_TAG ? 1 : -1];

static void test_global_matches_reference(void)
{
    assert(global_contrail_reference.flags ==
           ref_global_contrail_reference.flags);
    assert(global_contrail_reference.group_tag ==
           ref_global_contrail_reference.group_tag);
    assert(global_contrail_reference.group_tags ==
           ref_global_contrail_reference.group_tags);
    assert(memcmp(&global_contrail_reference,
                  &ref_global_contrail_reference,
                  sizeof global_contrail_reference) == 0);
    assert(global_contrail_reference.flags == 0);
    assert(global_contrail_reference.group_tag ==
           CHUPA_HALO_CONTRAIL_DEFINITIONS_REFERENCE_GROUP_TAG);
    assert(global_contrail_reference.group_tag == 0x636f6e74u);
    assert(global_contrail_reference.group_tags == NULL);
}

static void test_blood_getters_match_reference(void)
{
    struct chupa_halo_contrail_definitions_tag_reference blood;
    struct chupa_halo_contrail_definitions_tag_reference untouched;
    struct chupa_halo_contrail_definitions_tag_reference expected;

    memset(&blood, 0xa5, sizeof blood);
    chupa_blood_halo_contrail_definitions_reference(&blood, 1);
    memcpy(&expected, &ref_global_contrail_reference, sizeof expected);
    assert(memcmp(&blood, &expected, sizeof blood) == 0);
    assert(blood.flags == ref_global_contrail_reference.flags);
    assert(blood.group_tag == ref_global_contrail_reference.group_tag);
    assert(blood.group_tags == ref_global_contrail_reference.group_tags);
    assert(blood.flags == 0);
    assert(blood.group_tag == 0x636f6e74u);
    assert(blood.group_tags == NULL);

    assert(chupa_blood_halo_contrail_definitions_reference_flags() ==
           ref_global_contrail_reference.flags);
    assert(chupa_blood_halo_contrail_definitions_reference_group_tag() ==
           ref_global_contrail_reference.group_tag);
    assert(chupa_blood_halo_contrail_definitions_reference_group_tags() ==
           (uint64_t)(uintptr_t)ref_global_contrail_reference.group_tags);

    memset(&untouched, 0x5a, sizeof untouched);
    memcpy(&expected, &untouched, sizeof expected);
    chupa_blood_halo_contrail_definitions_reference(&untouched, 0);
    assert(memcmp(&untouched, &expected, sizeof untouched) == 0);
    chupa_blood_halo_contrail_definitions_reference(NULL, 0);
}

int main(void)
{
    test_global_matches_reference();
    test_blood_getters_match_reference();
    puts("contrail_definitions differential ok");
    return 0;
}
