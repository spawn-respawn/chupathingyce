#include "world_catalog.h"
#include "../assets/asset_source.h"
#include "../serialization/content_sha256.h"
#include "../serialization/json_reader.h"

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

/* Return a bounded cursor, rejecting duplicate definitions of the requested key. */
static bool member(struct json object, const char *key, struct json *out)
{
    char name[ID_BYTES];
    bool found = false;
    if (!take(&object, '{') || take(&object, '}')) return false;
    do {
        if (!json_string(&object, name, sizeof(name)) || !take(&object, ':')) return false;
        const char *start = object.at;
        if (!json_skip(&object, 1)) return false;
        if (!strcmp(key, name)) {
            if (found) return false;
            *out = (struct json){start, object.at};
            found = true;
        }
    } while (take(&object, ','));
    return found && take(&object, '}');
}

static bool field(struct json obj, const char *name, char *out, size_t capacity)
{
    struct json value;
    return member(obj, name, &value) && json_string(&value, out, capacity);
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

static bool metadata(struct json obj, struct world_resource *r)
{
    if (r->kind == WORLD_SPAWNS) return r->size % 28 == 0;
    if (r->kind == WORLD_GLB) {
        return r->size >= 12 && !memcmp(r->data, "glTF", 4) && content_u32le(r->data+4) == 2 &&
               content_u32le(r->data+8) == r->size;
    }
    struct json shaders;
    if (!member(obj, "shaders", &shaders) || !take(&shaders, '[')) return false;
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
        !member(loader->assets, id, &obj) || !field(obj, "file", file, sizeof(file)) ||
        !field(obj, "kind", type, sizeof(type)) || !field(obj, "sha256", hex, sizeof(hex)) ||
        !member(obj, "size", &length) || !json_integer(&length, 1, MAX_FILE, &size)) return false;
    const char *suffix = strrchr(file, '.');
    if (!suffix || suffix == file || strcmp(suffix+1, type) ||
        strcmp(type, kind == WORLD_GLB ? "glb" : kind == WORLD_SPAWNS ? "spawn" : "cbsp")) return false;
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
    if (!member(obj, "geometry", &geometry) || !member(obj, "collision", &blocks) ||
        !take(&blocks, '[') || !loader->visit(loader->context, &marker)) return false;
    if (!json_literal(&geometry, "null")) {
        int n = snprintf(expected, sizeof(expected), "%s/geometry", id);
        if (n < 0 || n >= ID_BYTES || !deliver(loader, &geometry, expected, WORLD_GLB)) return false;
    }
    struct json starts;
    if (member(obj, "spawns", &starts)) {
        int n = snprintf(expected, sizeof(expected), "%s/spawns", id);
        if (n < 0 || n >= ID_BYTES || !deliver(loader, &starts, expected, WORLD_SPAWNS)) return false;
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
    if (cursor.at != cursor.end || !member(root, "version", &version) ||
        !json_integer(&version, 1, 1, &v) || !member(root, "assets", &loader->assets) ||
        !member(root, "worlds", &worlds) || !member(worlds, world, &sections) ||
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
