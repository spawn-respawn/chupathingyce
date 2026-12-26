/* Native ABI side of the original Halo shell. No DVD or map cache is mounted. */
#include "../halo/assets/media/v5/banks.h"
#include "../halo/assets/media/v5/v5_media.h"
#include "bsp_catalog.h"
#include "model_catalog.h"
#include "object_catalog.h"
#include "../halo/state/simulation_clock.h"
#include "../../engine/memory/arena.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h> /* IWYU pragma: keep */

int halo_shell_main(void);

#ifdef CHUPA_BLOOD_BANKS
extern bool chupa_blood_halo_describe(const unsigned char *, size_t,
    const unsigned char *, size_t, uint64_t, uint64_t);
#endif

/* Process-owned simulation storage. Level changes reset the clock in place;
 * no checkpoint, tag bank or renderer owns the live bytes. */
static unsigned char simulation_storage[4096];
struct chupa_arena chupa_simulation = {simulation_storage,sizeof(simulation_storage),0};
static char root[PATH_MAX];
static int ui_ready;
static struct chupa_level initial_ui;
static struct bitmap_catalog bitmaps;
static struct sample_catalog samples;
static struct resident_bank {
    unsigned char *data;
    uint32_t start;
    struct chupa_asset_source source;
} banks[BANK_COUNT];

static int load(const char *name, const char *resource, void *data, uint32_t size)
{
    char path[PATH_MAX];
    int n = snprintf(path,sizeof(path),"%s/%s/%s",root,name,resource);
    if (n < 0 || (size_t)n >= sizeof(path)) return 0;
    /* Open natively: the legacy engine build remaps fopen to Halo's data root. */
    FILE *file = fopen(path,"rb");
    if (!file) return 0;
    struct chupa_asset_source source;
    int ok = chupa_asset_file_source(file,&source) && source.bytes == size &&
             chupa_asset_read(&source,0,data,size) &&
             fgetc(file) == EOF && !ferror(file);
    return fclose(file) == 0 && ok;
}

struct bank_staging {
    const char *name;
    struct resident_bank slots[BANK_COUNT];
};

#ifdef CHUPA_BLOOD_BANKS
extern bool chupa_blood_load_banks(const struct bank_index *, size_t, uint64_t);
#else
static
#endif
bool chupa_host_stage_bank(uint64_t token, uint32_t slot, uint32_t start, uint32_t size,
                           unsigned char *digest, size_t digest_bytes)
{
    struct bank_staging *stage = (struct bank_staging *)(uintptr_t)token;
    if (slot >= BANK_COUNT || digest_bytes != CONTENT_SHA256_SIZE) return false;
    struct resident_bank *bank = &stage->slots[slot];
    if (bank->data) return false;
    bank->data = malloc(size ? size : 1);
    if (!bank->data || !load(stage->name,bank_names[slot],bank->data,size)) return false;
    content_sha256(bank->data,size,digest);
    bank->source = chupa_asset_memory(bank->data,size);
    bank->start = start;
    return true;
}

static bool stage_banks(const struct bank_index *index, struct bank_staging *stage)
{
    uint64_t token = (uint64_t)(uintptr_t)stage;
#ifdef CHUPA_BLOOD_BANKS
    return chupa_blood_load_banks(index,1,token);
#else
    uint32_t offset = BANK_BASE;
    for (unsigned i=0; i<BANK_COUNT; i++) {
        unsigned char hash[CONTENT_SHA256_SIZE];
        if (!chupa_host_stage_bank(token,i,offset,index->size[i],hash,sizeof(hash)) ||
            memcmp(hash,index->sha[i],sizeof(hash))) return false;
        offset += index->size[i];
    }
    return true;
#endif
}

static int describe(const char *name, struct chupa_level *level, struct bank_index *index)
{
    unsigned char encoded[BANK_INDEX_BYTES];
    if (!name || !bank_name_valid(name) || !load(name,"index",encoded,sizeof(encoded))) return 0;
#ifdef CHUPA_BLOOD_BANKS
    struct chupa_level scratch;
    if (!chupa_blood_halo_describe(encoded, sizeof(encoded),
            (const unsigned char *)name, strlen(name),
            (uint64_t)(uintptr_t)index, (uint64_t)(uintptr_t)(level ? level : &scratch))) {
        return 0;
    }
#else
    if (!bank_index_decode(index,encoded) || !bank_name_valid(index->name) || strcmp(name,index->name) ||
        index->type > 2 || index->size[TAGS] < 36 || index->size[TAGS] > TAG_LIMIT) return 0;
    uint32_t offset = BANK_BASE;
    for (unsigned i=0; i<BANK_COUNT; i++) {
        if (index->size[i] > BANK_LIMIT-offset) return 0;
        offset += index->size[i];
    }
    if (level) {
        memcpy(level->build,index->build,32);
        level->type = index->type;
        level->checksum = index->checksum;
        level->extent = offset;
        level->tags_size = index->size[TAGS];
        level->tags_start = offset-index->size[TAGS];
    }
#endif
    return 1;
}

int chupa_level_info(const char *name, struct chupa_level *level)
{
    struct bank_index index;
    return describe(name,level,&index);
}

void chupa_level_close(void)
{
    bsp_catalog_close();
    object_catalog_close();
    model_catalog_close();
    sample_catalog_close(&samples);
    bitmap_catalog_close(&bitmaps);
    for (unsigned i=0; i<BANK_COUNT; i++) free(banks[i].data);
    memset(banks,0,sizeof(banks));
    ui_ready = 0;
}

int chupa_level_open(const char *name, struct chupa_level *level)
{
    struct bank_index index;
    if (ui_ready && !strcmp(name,"ui")) {
        *level = initial_ui;
        ui_ready = 0;
        return 1;
    }
    /* init.txt can start a campaign before the menu claims the preloaded UI.
     * Only discard that unclaimed preload, never an active map. */
    if (ui_ready) chupa_level_close();
    if (banks[TAGS].data || !describe(name,level,&index)) return 0;
    struct bank_staging stage = {.name = name};
    if (!stage_banks(&index,&stage)) {
        for (unsigned i=0; i<BANK_COUNT; i++) free(stage.slots[i].data);
        goto invalid;
    }
    memcpy(banks,stage.slots,sizeof(banks));
    if (!bitmap_catalog_open(&bitmaps,banks[TAGS].data,index.size[TAGS],banks[PIXELS].source)) {
        fprintf(stderr,"Chupa: invalid bitmap catalog for %s\n",name);
        goto invalid;
    }
    if (!sample_catalog_open(&samples,banks[TAGS].data,index.size[TAGS],
                             banks[SAMPLES].start,banks[SAMPLES].source)) {
        fprintf(stderr,"Chupa: invalid sample catalog for %s\n",name);
        goto invalid;
    }
    if (!model_catalog_open(banks[TAGS].data,index.size[TAGS])) {
        fprintf(stderr,"Chupa: invalid model catalog for %s\n",name);
        goto invalid;
    }
    if (!object_catalog_open(banks[TAGS].data,index.size[TAGS])) {
        fprintf(stderr,"Chupa: invalid object catalog for %s\n",name);
        goto invalid;
    }
    if (!bsp_catalog_open(banks[TAGS].data,index.size[TAGS],banks[STRUCTURES].data,
                          index.size[STRUCTURES],banks[STRUCTURES].start)) {
        fprintf(stderr,"Chupa: invalid BSP catalog for %s\n",name);
        goto invalid;
    }
    fprintf(stderr,"Chupa: loaded %s from verified resource banks (%u bitmaps, %u samples, %u sections)\n",
            name,bitmaps.count,samples.count,chupa_bsp_count());
    return 1;
invalid:
    fprintf(stderr,"Chupa: missing or damaged resources for %s\n",name);
    chupa_level_close();
    return 0;
}

int chupa_bitmap_info(uint32_t tag, uint32_t image, struct chupa_bitmap *out)
{
    const struct chupa_bitmap *bitmap = bitmap_catalog_find(&bitmaps,tag,image);
    if (!bitmap || !out) return 0;
    *out = *bitmap;
    return 1;
}

int chupa_bitmap_read(uint32_t tag, uint32_t image, void *out, uint32_t capacity)
{
    const struct chupa_bitmap *bitmap = bitmap_catalog_find(&bitmaps,tag,image);
    return bitmap && bitmap->bytes && capacity >= bitmap->bytes &&
           chupa_asset_read(&bitmaps.pixels,bitmap->offset,out,bitmap->bytes);
}

int chupa_sample_info(uint32_t tag, uint32_t range, uint32_t permutation, struct chupa_sample *out)
{
    const struct chupa_sample *sample = sample_catalog_find(&samples,tag,range,permutation);
    if (!sample || !out) return 0;
    *out = *sample;
    return 1;
}

int chupa_sample_read(uint32_t tag, uint32_t range, uint32_t permutation, void *out, uint32_t capacity)
{
    const struct chupa_sample *sample = sample_catalog_find(&samples,tag,range,permutation);
    return sample && sample->bytes && capacity >= sample->bytes &&
           chupa_asset_read(&samples.samples,sample->offset,out,sample->bytes);
}

int chupa_level_read(int offset, int size, void *data)
{
    if (offset < BANK_BASE || size <= 0 || !data) return 0;
    for (unsigned i=0; i<BANK_COUNT; i++) {
        if ((unsigned)offset < banks[i].start) return 0;
        uint32_t local = (unsigned)offset-banks[i].start;
        if (local >= banks[i].source.bytes) continue;
        if (i == PIXELS) return bitmap_catalog_read(&bitmaps,local,(uint32_t)size,data);
        if (i == SAMPLES) return sample_catalog_read(&samples,local,(uint32_t)size,data);
        return chupa_asset_read(&banks[i].source,local,data,(size_t)size);
    }
    return 0;
}

int main(int argc, char **argv)
{
    int smoke = argc > 1 && !strcmp(argv[1],"--smoke");
    int arg = smoke ? 2 : 1;
    if (argc > arg+1) { fprintf(stderr,"usage: chupa [--smoke] [resource-directory]\n"); return 2; }
    const char *directory = argc > arg ? argv[arg] : getenv("CHUPA_CONTENT");
    char path[PATH_MAX];
    if (!directory) {
        const char *base = SDL_GetBasePath();
        if (!base || snprintf(path,sizeof(path),"%schupa-content",base) >= (int)sizeof(path)) return 1;
        directory = path;
    }
    struct chupa_level level;
    if (!realpath(directory,root) || !chupa_level_info("ui",&level) || level.type != 2) {
        fprintf(stderr,"Chupa: import ui.map into %s with chupa-import first\n",directory);
        return 1;
    }
    /* Reject damaged resources before initializing the shell, whose error
     * screens themselves depend on a working UI. Transfer the banks on open. */
    if (!chupa_level_open("ui",&initial_ui)) return 1;
    ui_ready = 1;
    if (setenv("HALO_DATA_ROOT",root,1) || setenv("HALO_LAUNCHER_SHOW","when_needed",1) ||
        setenv("HALO_UPDATE_AUTO","false",1) || setenv("HALO_NET_MAPS_URL","",1)) return 1;
    if (smoke && (setenv("HALO_EXIT_AFTER","5",1) || setenv("HALO_NET_ONLINE","false",1) ||
                  setenv("HALO_DISPLAY_MODE","windowed",1) || setenv("HALO_WINDOW_SIZE","1280x720",1))) return 1;
    return halo_shell_main();
}
