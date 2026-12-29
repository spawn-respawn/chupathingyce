/* Exercise the real checks pass independently of the earlier extent/value repairs. */
#undef snprintf
#undef vsnprintf
#include "validation/tag_validate.c"

unsigned long long schema_address_base;

/* There are no mode hooks or external tag data in these fixtures. */
struct tag_schema_group const *const tag_schema_shadowrun_group_lists[] = {NULL};
boolean map_kind_mode_on(uint32_t kinds) { return FALSE; }
boolean map_kind_owns_data(void const *address, int32_t size) { return FALSE; }
void tag_validate_report(char const *message) {}
void xbox_address_out_of_range(void const *pointer) { abort(); }

__attribute__((visibility("default")))
int32_t schema_c(boolean pc, byte *tags, size_t size)
{
    struct tag_validation validation;

    schema_address_base = (uintptr_t)tags - 0x80000000u;
    tag_validate_globals.header = (void *)tags;
    tag_validate_globals.layout = pc ? &tag_schema_pc_layout : &tag_schema_xbox_layout;
    tag_validate_globals.tag_cache_size = size;
    tag_validate_globals.tag_data_size = size;
    validation_new(&validation, tags, size);
    validate_instance(&validation, instances_get(tag_validate_globals.header), _pass_checks);
    return 2 * validation.corrections + validation.refused;
}
