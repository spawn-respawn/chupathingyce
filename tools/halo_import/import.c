/* Offline Xbox v5 importer. Only this executable reads a .map. */
#include "../../games/halo/assets/media/v5/banks.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <zlib.h>

struct source {
    unsigned char *data, *tags;
    uint32_t length, base, cursor;
    struct bank_index index;
};

static uint32_t word(const unsigned char *p)
{
    return content_u32le(p);
}

static bool unpack(struct source *src, FILE *file)
{
    unsigned char header[BANK_BASE];
    if (fread(header,1,sizeof(header),file) != sizeof(header) || memcmp(header,"daeh",4) ||
        word(header+4) != 5 || memcmp(header+2044,"toof",4)) return false;
    src->length = word(header+8);
    uint32_t offset = word(header+16), size = word(header+20);
    if (src->length > BANK_LIMIT || offset < BANK_BASE || offset > src->length ||
        size < 36 || size > TAG_LIMIT || size > src->length-offset) return false;
    if (fseek(file,0,SEEK_END)) return false;
    long length = ftell(file);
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
    src->base = word(src->tags)-36;
    src->cursor = BANK_BASE;
    memcpy(src->index.name,header+32,32);
    memcpy(src->index.build,header+64,32);
    src->index.type = word(header+96)&65535;
    src->index.checksum = word(header+100);
    src->index.size[TAGS] = size;
    return bank_name_valid(src->index.name) && src->index.type <= 2;
}

static unsigned char *block(struct source *src, uint32_t address, uint32_t count, uint32_t stride)
{
    uint32_t offset = address-src->base, size = src->index.size[TAGS];
    if (address < src->base || offset > size || count > 65535 || count > (size-offset)/stride) return NULL;
    return src->tags+offset;
}

struct writer { FILE *file; struct content_sha256 hash; };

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

static bool emit(struct source *src, unsigned bank, struct writer *out)
{
    if (bank == TAGS) {
        uint32_t size = src->index.size[TAGS];
        if (size > BANK_LIMIT-src->cursor || fwrite(src->tags,1,size,out->file) != size) return false;
        content_sha256_add(&out->hash,src->tags,size);
        return true;
    }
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
    snprintf(path,sizeof(path),"%s/%s/index",root,src->index.name);
    FILE *index = fopen(path,"wb");
    if (!index) return false;
    unsigned char encoded[BANK_INDEX_BYTES];
    bank_index_encode(encoded,&src->index);
    bool ok = fwrite(encoded,sizeof(encoded),1,index) == 1;
    return fclose(index) == 0 && ok;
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
