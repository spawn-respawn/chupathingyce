/* Offline Xbox v5 importer. Only this executable reads a .map. */
#include "../../games/halo/assets/media/v5/banks.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <zlib.h>

#ifdef CHUPA_BLOOD_IMPORT
struct map_layout { uint32_t length, offset, size, kind, checksum; };
extern struct map_layout chupa_blood_halo_layout(const unsigned char *, size_t);
extern bool chupa_blood_halo_index(const struct bank_index *, size_t, unsigned char *, size_t);
#endif

struct source {
    unsigned char *data, *tags;
    uint32_t length, cursor;
#ifndef CHUPA_BLOOD_IMPORT
    uint32_t base;
#endif
    struct bank_index index;
};

#ifndef CHUPA_BLOOD_IMPORT
static uint32_t word(const unsigned char *p)
{
    return content_u32le(p);
}
#endif

static bool unpack(struct source *src, FILE *file)
{
    unsigned char header[BANK_BASE];
    if (fread(header,1,sizeof(header),file) != sizeof(header)) return false;
#ifdef CHUPA_BLOOD_IMPORT
    struct map_layout layout = chupa_blood_halo_layout(header, sizeof(header));
    if (!layout.length) return false;
    src->length = layout.length;
    uint32_t offset = layout.offset, size = layout.size;
    src->index.type = layout.kind;
    src->index.checksum = layout.checksum;
#else
    if (memcmp(header,"daeh",4) ||
        word(header+4) != 5 || memcmp(header+2044,"toof",4)) return false;
    src->length = word(header+8);
    uint32_t offset = word(header+16), size = word(header+20);
    if (src->length > BANK_LIMIT || offset < BANK_BASE || offset > src->length ||
        size < 36 || size > TAG_LIMIT || size > src->length-offset) return false;
    src->index.type = word(header+96)&65535;
    src->index.checksum = word(header+100);
    if (!bank_name_valid((const char *)header+32) || src->index.type > 2) return false;
#endif
    if (fseek(file,0,SEEK_END)) return false;
    int32_t length = ftell(file);
    if (length <= BANK_BASE || length > BANK_LIMIT || fseek(file,BANK_BASE,SEEK_SET)) return false;
    src->data = malloc(src->length);
    if (!src->data) return false;
    unsigned char *body = src->data+BANK_BASE;
    uLongf bytes = src->length-BANK_BASE;
    if (length == src->length) {
        if (fread(body,1,bytes,file) != bytes) return false;
    } else {
        size_t packed = (size_t)length-BANK_BASE;
        unsigned char *buffer = malloc(packed);
        if (!buffer) return false;
        bool ok = fread(buffer,1,packed,file) == packed && uncompress(body,&bytes,buffer,packed) == Z_OK;
        free(buffer);
        if (!ok || bytes != src->length-BANK_BASE) return false;
    }
    src->tags = src->data+offset;
    if (memcmp(src->tags+32,"sgat",4)) return false;
#ifndef CHUPA_BLOOD_IMPORT
    src->base = word(src->tags)-36;
#endif
    src->cursor = BANK_BASE;
    memcpy(src->index.name,header+32,32);
    memcpy(src->index.build,header+64,32);
    src->index.size[TAGS] = size;
    return true;
}

struct writer { FILE *file; struct content_sha256 hash; };

#ifdef CHUPA_BLOOD_IMPORT
extern uint64_t chupa_blood_halo_emit_bank(unsigned char *, size_t, const unsigned char *, size_t,
                                          uint32_t, uint64_t, uint64_t);

bool halo_bank_append(uint64_t token, const unsigned char *bytes, size_t size)
{
    struct writer *out = (struct writer *)(uintptr_t)token;
    if (fwrite(bytes,1,size,out->file) != size) return false;
    content_sha256_add(&out->hash,bytes,size);
    return true;
}
#else
static unsigned char *block(struct source *src, uint32_t address, uint32_t count, uint32_t stride)
{
    uint32_t offset = address-src->base, size = src->index.size[TAGS];
    if (address < src->base || offset > size || count > 65535 || count > (size-offset)/stride) return NULL;
    return src->tags+offset;
}

static bool append(struct source *src, struct writer *out, unsigned char *field, uint32_t size)
{
    uint32_t offset = word(field);
    if (!size) return true;
    if (offset < BANK_BASE || offset > (uint32_t)(src->tags-src->data) ||
        size > (uint32_t)(src->tags-src->data)-offset || size > BANK_LIMIT-src->cursor) return false;
    if (fwrite(src->data+offset,1,size,out->file) != size) return false;
    content_sha256_add(&out->hash,src->data+offset,size);
    bank_put_u32(field,src->cursor);
    src->cursor += size;
    return true;
}

static bool resources(struct source *src, struct writer *out, unsigned bank, unsigned char *tag)
{
    const unsigned offsets[] = {96,152,1444}, strides[] = {48,72,32};
    unsigned char *array = tag+offsets[bank];
    uint32_t count = word(array), stride = strides[bank];
    unsigned char *items = block(src,word(array+4),count,stride);
    if (count && !items) return false;
    for (uint32_t i=0; i<count; i++) {
        unsigned char *item = items+i*stride;
        if (bank == SAMPLES) {
            uint32_t n = word(item+60);
            unsigned char *records = block(src,word(item+64),n,124);
            if (n && !records) return false;
            for (uint32_t j=0; j<n; j++) {
                unsigned char *sample = records+j*124+64;
                if (!append(src,out,sample+8,word(sample))) return false;
            }
        } else {
            unsigned char *field = item+(bank == PIXELS ? 24 : 0);
            if (!append(src,out,field,word(field+4))) return false;
        }
    }
    return true;
}

#endif

static bool emit(struct source *src, unsigned bank, struct writer *out)
{
    if (bank == TAGS) {
        uint32_t size = src->index.size[TAGS];
        if (size > BANK_LIMIT-src->cursor || fwrite(src->tags,1,size,out->file) != size) return false;
        content_sha256_add(&out->hash,src->tags,size);
        return true;
    }
#ifdef CHUPA_BLOOD_IMPORT
    const unsigned char *payload = src->data + BANK_BASE;
    uint64_t end = chupa_blood_halo_emit_bank(src->tags, src->index.size[TAGS], payload,
                                             (size_t)(src->tags - payload), bank, src->cursor,
                                             (uint64_t)(uintptr_t)out);
    if (end < src->cursor || end > BANK_LIMIT) return false;
    src->index.size[bank] = (uint32_t)end - src->cursor;
    src->cursor = (uint32_t)end;
#else
    const char *const classes[] = {"mtib","!dns","rncs"};
    const uint32_t minimum[] = {108,164,1456};
    uint32_t count = word(src->tags+12), start = src->cursor;
    unsigned char *tags = block(src,word(src->tags),count,32);
    if (!tags) return false;
    for (uint32_t i=0; i<count; i++) {
        unsigned char *entry = tags+32*i;
        if (memcmp(entry,classes[bank],4)) continue;
        unsigned char *tag = block(src,word(entry+20),1,minimum[bank]);
        if (!tag || !resources(src,out,bank,tag)) return false;
    }
    src->index.size[bank] = src->cursor-start;
#endif
    return true;
}

static bool convert(struct source *src, const char *root)
{
    char path[4096];
    if (strlen(root)+64 >= sizeof(path)) return false;
    snprintf(path,sizeof(path),"%s/%s",root,src->index.name);
    if (mkdir(path,S_IRWXU | S_IRGRP | S_IXGRP | S_IROTH | S_IXOTH)) { perror(path); return false; }
    for (unsigned bank=0; bank<BANK_COUNT; bank++) {
        snprintf(path,sizeof(path),"%s/%s/%s",root,src->index.name,bank_names[bank]);
        struct writer out = {.file=fopen(path,"wb")};
        if (!out.file) return false;
        content_sha256_begin(&out.hash);
        bool ok = emit(src,bank,&out);
        if (fclose(out.file) || !ok) return false;
        content_sha256_end(&out.hash,src->index.sha[bank]);
        printf("%s: %s %u bytes\n",src->index.name,bank_names[bank],src->index.size[bank]);
    }
    unsigned char encoded[BANK_INDEX_BYTES];
#ifdef CHUPA_BLOOD_IMPORT
    if (!chupa_blood_halo_index(&src->index,1,encoded,sizeof(encoded))) return false;
#else
    bank_index_encode(encoded,&src->index);
#endif
    /* The index is the publication marker. Never expose a short write. */
    char temporary[sizeof(path)];
    snprintf(temporary,sizeof(temporary),"%s/%s/index.tmp",root,src->index.name);
    snprintf(path,sizeof(path),"%s/%s/index",root,src->index.name);
    FILE *index = fopen(temporary,"wb");
    if (!index) return false;
    bool ok = fwrite(encoded,sizeof(encoded),1,index) == 1;
    if (fclose(index) == 0 && ok && rename(temporary,path) == 0) return true;
    remove(temporary);
    return false;
}

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr,"usage: chupa-import OUTPUT_DIR UI.map [LEVEL.map ...]\n"); return 2; }
    for (int i=2; i<argc; i++) {
        struct source src = {0};
        FILE *file = fopen(argv[i],"rb");
        bool ok = file && unpack(&src,file);
        if (file && fclose(file)) ok = false;
        if (ok) ok = convert(&src,argv[1]);
        free(src.data);
        if (!ok) { fprintf(stderr,"Conversion failed: %s\n",argv[i]); return 1; }
    }
    return 0;
}
