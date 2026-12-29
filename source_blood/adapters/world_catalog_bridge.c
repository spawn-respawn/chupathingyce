/* Catalog/world host services for the native Blood host build. Raw Xbox map
 * loading uses the v5 file pipeline and the engine Fs provider; this legacy
 * catalog interface reports unavailable files rather than exposing host paths. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

uint64_t chupa_host_catalog_open(uint64_t token, const unsigned char *name,
    size_t name_len, uint64_t limit)
{
    (void)token; (void)name; (void)name_len; (void)limit;
    return 0;
}

uint64_t chupa_host_catalog_size(uint64_t token, uint64_t handle)
{
    (void)token; (void)handle;
    return 0;
}

uint64_t chupa_host_catalog_read(uint64_t token, uint64_t handle,
    uint64_t offset, unsigned char *out, size_t out_len)
{
    (void)token; (void)handle; (void)offset; (void)out; (void)out_len;
    return UINT64_MAX;
}

void chupa_host_catalog_close(uint64_t token, uint64_t handle)
{
    (void)token; (void)handle;
}

bool chupa_host_world_visit(uint64_t token, uint64_t handle, uint32_t kind,
    const unsigned char *id, size_t id_len, uint64_t materials)
{
    (void)token; (void)handle; (void)kind; (void)id; (void)id_len;
    (void)materials;
    return false;
}
