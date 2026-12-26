#ifdef CHUPA_BLOOD_WORLD_CATALOG
#include "world_catalog.h"
#include "../assets/asset_source.h"

#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { ID_BYTES = 2048, MAX_JSON = 4 << 20, MAX_FILE = 512 << 20, MAX_HANDLES = 64 };

struct host_file { unsigned char *data; size_t size; };
struct host_loader {
    int dir;
    world_visit visit;
    void *context;
    struct host_file files[MAX_HANDLES];
};

static unsigned char *host_read_local(int dir, const char *name, size_t limit, size_t *size)
{
    if (!*name || strpbrk(name, "/\\:")) return NULL;
    int fd = openat(dir, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return NULL;
    struct stat st;
    FILE *file = NULL;
    if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode)) file = fdopen(fd, "rb");
    if (!file) { close(fd); return NULL; }
    struct chupa_asset_source source;
    unsigned char *data = NULL;
    bool ok = chupa_asset_file_source(file, &source) && source.bytes &&
              source.bytes <= limit;
    if (ok) {
        *size = (size_t)source.bytes;
        data = malloc(*size);
        ok = data && source.read_at &&
             source.read_at(source.context, 0, data, *size) != 0;
    }
    if (fclose(file) != 0 || !ok) { free(data); return NULL; }
    return data;
}

uint64_t chupa_host_catalog_open(uint64_t token, const unsigned char *name,
                                 size_t name_len, uint64_t limit)
{
    struct host_loader *host = (struct host_loader *)(uintptr_t)token;
    if (!host || !name || name_len == 0 || name_len >= ID_BYTES ||
        limit == 0 || limit > MAX_FILE) return 0;
    char path[ID_BYTES];
    for (size_t i = 0; i < name_len; i++) {
        if (name[i] == '/' || name[i] == '\\' || name[i] == ':' || name[i] == 0)
            return 0;
        path[i] = (char)name[i];
    }
    path[name_len] = 0;
    size_t index = 0;
    while (index < MAX_HANDLES && host->files[index].data) index++;
    if (index == MAX_HANDLES) return 0;
    size_t size = 0;
    unsigned char *data = host_read_local(host->dir, path, (size_t)limit, &size);
    if (!data) return 0;
    host->files[index].data = data;
    host->files[index].size = size;
    return (uint64_t)(index + 1);
}

uint64_t chupa_host_catalog_size(uint64_t token, uint64_t handle)
{
    struct host_loader *host = (struct host_loader *)(uintptr_t)token;
    if (!host || handle == 0 || handle > MAX_HANDLES) return 0;
    return host->files[handle - 1].data ? host->files[handle - 1].size : 0;
}

uint64_t chupa_host_catalog_read(uint64_t token, uint64_t handle, uint64_t offset,
                                 unsigned char *out, size_t out_len)
{
    struct host_loader *host = (struct host_loader *)(uintptr_t)token;
    if (!host || handle == 0 || handle > MAX_HANDLES) return UINT64_MAX;
    struct host_file *file = &host->files[handle - 1];
    if (!file->data || offset > file->size) return UINT64_MAX;
    size_t available = file->size - (size_t)offset;
    size_t take = out_len < available ? out_len : available;
    if (take && !out) return UINT64_MAX;
    if (take) memcpy(out, file->data + offset, take);
    return (uint64_t)take;
}

void chupa_host_catalog_close(uint64_t token, uint64_t handle)
{
    struct host_loader *host = (struct host_loader *)(uintptr_t)token;
    if (!host || handle == 0 || handle > MAX_HANDLES) return;
    free(host->files[handle - 1].data);
    host->files[handle - 1] = (struct host_file){0};
}

bool chupa_host_world_visit(uint64_t token, uint64_t handle, uint32_t kind,
                            const unsigned char *id, size_t id_len, uint64_t materials)
{
    struct host_loader *host = (struct host_loader *)(uintptr_t)token;
    if (!host || !host->visit || !id || id_len == 0 || id_len >= ID_BYTES || kind > 5)
        return false;
    char id_buffer[ID_BYTES];
    memcpy(id_buffer, id, id_len);
    id_buffer[id_len] = 0;
    struct world_resource resource = {
        .kind = (enum world_kind)kind, .id = id_buffer, .materials = (size_t)materials,
    };
    if (kind != WORLD_SECTION) {
        if (handle == 0 || handle > MAX_HANDLES) return false;
        struct host_file *file = &host->files[handle - 1];
        if (!file->data || !file->size) return false;
        resource.data = file->data;
        resource.size = file->size;
    }
    return host->visit(host->context, &resource);
}

extern bool chupa_blood_world_load(uint64_t token, const unsigned char *catalog,
                                   size_t catalog_size, const unsigned char *world,
                                   size_t world_size);

bool world_load(const char *directory, const char *world, world_visit visit, void *context)
{
    if (!directory || !world || !visit || strncmp(world, "world/", 6)) return false;
    struct host_loader host = {
        .dir = open(directory, O_RDONLY | O_DIRECTORY),
        .visit = visit,
        .context = context,
    };
    if (host.dir < 0) return false;
    size_t catalog_size = 0;
    unsigned char *catalog = host_read_local(host.dir, "catalog.json", MAX_JSON, &catalog_size);
    bool ok = catalog && chupa_blood_world_load((uint64_t)(uintptr_t)&host, catalog,
        catalog_size, (const unsigned char *)world, strlen(world));
    for (size_t i = 0; i < MAX_HANDLES; i++) free(host.files[i].data);
    free(catalog);
    return close(host.dir) == 0 && ok;
}
#else
#include "world_catalog.h"
#include "../assets/asset_source.h"
#include "../../port/linux/game/content_sha256.h"
#include "../serialization/json_lookup.h"

#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

enum { ID_BYTES = 2048, MAX_JSON = 4 << 20, MAX_FILE = 512 << 20, MAX_SECTIONS = 128,
       MAX_BLOCKS = 64 };

struct loader {
    int dir;
    struct json assets;
    world_visit visit;
    void *context;
};

/* Only single regular files within the opened directory, including the index. */
static unsigned char *read_local(int dir, const char *name, size_t limit, size_t *size)
{
    if (!*name || strpbrk(name, "/\\:")) return NULL;
    int fd = openat(dir, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return NULL;
    struct stat st;
    FILE *file = NULL;
    if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode)) file = fdopen(fd, "rb");
    if (!file) {
        close(fd);
        return NULL;
    }
    struct chupa_asset_source source;
    unsigned char *data = NULL;
    bool ok = chupa_asset_file_source(file, &source) && source.bytes && source.bytes <= limit;
    if (ok) {
        *size = (size_t)source.bytes;
        data = malloc(*size);
        ok = data && chupa_asset_read(&source, 0, data, *size);
    }
    if (fclose(file) != 0 || !ok) {
        free(data);
        return NULL;
    }
    return data;
}

static bool field(struct json obj, const char *name, char *out, size_t capacity)
{
    struct json value;
    return chupa_json_member(obj, name, &value) && json_string(&value, out, capacity);
}

static bool digest_ok(const struct world_resource *r, const char *hex)
{
    unsigned char digest[CONTENT_SHA256_SIZE];
    if (strlen(hex) != 2 * sizeof(digest)) return false;
    content_sha256(r->data, r->size, digest);
    for (size_t i = 0; i < sizeof(digest); i++) {
        if (hex_digit(hex[2*i]) != digest[i] >> 4 || hex_digit(hex[2*i+1]) != (digest[i] & 15))
            return false;
    }
    return true;
}

static uint64_t u64le(const unsigned char *at)
{
    return (uint64_t)content_u32le(at) | ((uint64_t)content_u32le(at+4) << 32);
}

static bool hull_metadata(const struct world_resource *r)
{
    if (r->size < 16 || memcmp(r->data, "HULL", 4) || content_u32le(r->data+4) != 1) return false;
    uint32_t count = content_u32le(r->data+8);
    size_t cursor = 16 + (size_t)count * 32;
    if (count > 65535 || cursor > r->size) return false;
    for (uint32_t i = 0; i < count; i++) {
        const unsigned char *entry = r->data + 16 + (size_t)i * 32;
        uint32_t bytes = content_u32le(entry+12);
        uint64_t offset = u64le(entry+16), reserved = u64le(entry+24);
        if (bytes < 44 || reserved || offset != cursor || bytes > r->size - cursor ||
            memcmp(r->data+offset, "CBSP", 4) || content_u32le(r->data+offset+4) != 1) return false;
        cursor += bytes;
    }
    return cursor == r->size;
}

static bool metadata(struct json obj, struct world_resource *r)
{
    if (r->kind == WORLD_OBJECTS) return r->size <= MAX_JSON;
    if (r->kind == WORLD_SPAWNS) return r->size % 28 == 0;
    if (r->kind == WORLD_HULLS) return hull_metadata(r);
    if (r->kind == WORLD_GLB) {
        return r->size >= 12 && !memcmp(r->data, "glTF", 4) && content_u32le(r->data+4) == 2 &&
               content_u32le(r->data+8) == r->size;
    }
    struct json shaders;
    if (!chupa_json_member(obj, "shaders", &shaders) || !take(&shaders, '[')) return false;
    if (!take(&shaders, ']')) {
        do {
            if (!json_skip(&shaders, 1)) return false;
            r->materials++;
        } while (take(&shaders, ','));
        if (!take(&shaders, ']')) return false;
    }
    return r->size >= 44 && !memcmp(r->data, "CBSP", 4) && content_u32le(r->data+4) == 1 &&
           content_u32le(r->data+40) == r->materials;
}

static bool deliver(struct loader *loader, struct json *binding, const char *expected, enum world_kind kind)
{
    char id[ID_BYTES], file[256], type[8], hex[65];
    struct json obj, length;
    long long size;
    if (!json_string(binding, id, sizeof(id)) || strcmp(id, expected) ||
        !chupa_json_member(loader->assets, id, &obj) || !field(obj, "file", file, sizeof(file)) ||
        !field(obj, "kind", type, sizeof(type)) || !field(obj, "sha256", hex, sizeof(hex)) ||
        !chupa_json_member(obj, "size", &length) || !json_integer(&length, 1, MAX_FILE, &size)) return false;
    const char *suffix = strrchr(file, '.');
    const char *expected_type = kind == WORLD_GLB ? "glb" : kind == WORLD_SPAWNS ? "spawn" :
                                kind == WORLD_OBJECTS ? "json" : kind == WORLD_HULLS ? "hulls" : "cbsp";
    const char *expected_suffix = kind == WORLD_HULLS ? "bin" : expected_type;
    if (!suffix || suffix == file || strcmp(suffix+1,expected_suffix) || strcmp(type,expected_type)) return false;
    struct world_resource resource = {.kind = kind, .id = id};
    unsigned char *data = read_local(loader->dir, file, (size_t)size, &resource.size);
    resource.data = data;
    bool ok = data && resource.size == (size_t)size && digest_ok(&resource, hex) &&
              metadata(obj, &resource) && loader->visit(loader->context, &resource);
    free(data);
    return ok;
}

static bool section(struct loader *loader, struct json obj, const char *id)
{
    struct json geometry, blocks;
    char expected[ID_BYTES];
    struct world_resource marker = {.kind = WORLD_SECTION, .id = id};
    if (!chupa_json_member(obj, "geometry", &geometry) || !chupa_json_member(obj, "collision", &blocks) ||
        !take(&blocks, '[') || !loader->visit(loader->context, &marker)) return false;
    if (!json_literal(&geometry, "null")) {
        int n = snprintf(expected, sizeof(expected), "%s/geometry", id);
        if (n < 0 || n >= ID_BYTES || !deliver(loader, &geometry, expected, WORLD_GLB)) return false;
    }
    struct json objects;
    if (chupa_json_member(obj, "objects", &objects)) {
        int n = snprintf(expected, sizeof(expected), "%s/objects", id);
        if (n < 0 || n >= ID_BYTES || !deliver(loader, &objects, expected, WORLD_OBJECTS)) return false;
    }
    struct json starts;
    if (chupa_json_member(obj, "spawns", &starts)) {
        int n = snprintf(expected, sizeof(expected), "%s/spawns", id);
        if (n < 0 || n >= ID_BYTES || !deliver(loader, &starts, expected, WORLD_SPAWNS)) return false;
    }
    struct json hulls;
    if (chupa_json_member(obj, "hulls", &hulls)) {
        int n = snprintf(expected, sizeof(expected), "%s/hulls", id);
        if (n < 0 || n >= ID_BYTES || !deliver(loader, &hulls, expected, WORLD_HULLS)) return false;
    }
    if (take(&blocks, ']')) return true;
    for (int i = 0; i < MAX_BLOCKS; i++) {
        int n = snprintf(expected, sizeof(expected), "%s/collision/%d", id, i);
        if (n < 0 || n >= ID_BYTES || !deliver(loader, &blocks, expected, WORLD_CBSP)) return false;
        if (take(&blocks, ']')) return true;
        if (!take(&blocks, ',')) return false;
    }
    return false;
}

static bool resolve(struct loader *loader, struct json root, const char *world, char ids[][ID_BYTES])
{
    struct json cursor = root, version, worlds, sections;
    long long v;
    if (!json_skip(&cursor, 0)) return false;
    skip_space(&cursor);
    if (cursor.at != cursor.end || !chupa_json_member(root, "version", &version) ||
        !json_integer(&version, 1, 1, &v) || !chupa_json_member(root, "assets", &loader->assets) ||
        !chupa_json_member(root, "worlds", &worlds) || !chupa_json_member(worlds, world, &sections) ||
        !take(&sections, '[')) return false;
    size_t prefix = strlen(world);
    for (int i = 0; i < MAX_SECTIONS; i++) {
        struct json obj = sections;
        if (!json_skip(&sections, 1) || !field(obj, "id", ids[i], ID_BYTES) ||
            strncmp(ids[i], world, prefix) || strncmp(ids[i]+prefix, "/section/", 9) ||
            !ids[i][prefix+9]) return false;
        for (int j = 0; j < i; j++) if (!strcmp(ids[i], ids[j])) return false;
        if (!section(loader, obj, ids[i])) return false;
        if (take(&sections, ']')) return true;
        if (!take(&sections, ',')) return false;
    }
    return false;
}

bool world_load(const char *directory, const char *world, world_visit visit, void *context)
{
    if (!directory || !world || !visit || strncmp(world, "world/", 6)) return false;
    struct loader loader = {.dir = open(directory, O_RDONLY | O_DIRECTORY),
                            .visit = visit, .context = context};
    if (loader.dir < 0) return false;
    size_t size = 0;
    char *data = (char *)read_local(loader.dir, "catalog.json", MAX_JSON, &size);
    char (*ids)[ID_BYTES] = calloc(MAX_SECTIONS, ID_BYTES);
    bool ok = data && ids && resolve(&loader, (struct json){data, data+size}, world, ids);
    free(ids);
    free(data);
    return close(loader.dir) == 0 && ok;
}
#endif
