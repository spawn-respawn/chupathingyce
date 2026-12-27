#ifndef CHUPA_HALO_EFFECT_DEFINITIONS_ABI_H
#define CHUPA_HALO_EFFECT_DEFINITIONS_ABI_H

#include <stddef.h>
#include <stdint.h>

/* ABI-defined default for global_effect_reference in
 * games/halo/effects/effect_definitions.c. */
#define CHUPA_HALO_EFFECT_DEFINITIONS_REFERENCE_FLAGS 0u
#define CHUPA_HALO_EFFECT_DEFINITIONS_REFERENCE_GROUP_TAG 0x65666665u
#define CHUPA_HALO_EFFECT_DEFINITIONS_REFERENCE_GROUP_TAGS NULL

/* Matches struct tag_reference_definition in
 * source/tag_files/tag_groups.h (and games/halo/tags/tag_groups.h). */
struct chupa_halo_effect_definitions_tag_reference {
    uint32_t flags;
    uint32_t group_tag;
    uint32_t *group_tags;
};

void chupa_blood_halo_effect_definitions_reference(
    struct chupa_halo_effect_definitions_tag_reference *out,
    size_t out_len);
uint32_t chupa_blood_halo_effect_definitions_reference_flags(void);
uint32_t chupa_blood_halo_effect_definitions_reference_group_tag(void);
uint64_t chupa_blood_halo_effect_definitions_reference_group_tags(void);

#endif
