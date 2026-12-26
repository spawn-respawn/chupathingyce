/* Build with object_catalog.c as a separate TU, -O2 and no LTO. */
#include "../../games/halo_chupa/object_catalog.h"
#include "../../games/halo/assets/media/v5/v5_tags.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    FILE *file = fopen(argv[1],"rb");
    if (!file || fseek(file,0,SEEK_END)) return 1;
    int32_t length = ftell(file);
    if (length <= 0 || length > 256*1024*1024) return 1;
    rewind(file);
    unsigned char *data = malloc((size_t)length);
    struct v5_tags tags;
    if (!data || fread(data,1,length,file) != (size_t)length || fclose(file) ||
        !v5_tags_open(&tags,data,(uint32_t)length) || !object_catalog_open(data,(uint32_t)length)) return 1;
    static uint16_t slots[UINT16_MAX];
    struct chupa_object_info info;
    unsigned count = 0;
    for (uint32_t i=0; i<tags.count; i++) {
        if (chupa_object_info(i,&info)) slots[count++] = (uint16_t)i;
    }
    if (!count) return 1;
    free(data);
    enum { probes = 4000000 };
    unsigned checksum = 0, seed = 1;
    clock_t start = clock();
    for (unsigned i=0; i<probes; i++) {
        seed = seed * 1664525u + 1013904223u;
        if (!chupa_object_info(slots[seed % count],&info)) return 1;
        checksum += info.type;
    }
    double ns = (clock()-start) * 1e9 / CLOCKS_PER_SEC / probes;
    printf("%u objects/%u slots, %u bytes, %.2f ns/probe, checksum %u\n",
           count,tags.count,object_catalog_bytes(),ns,checksum);
    object_catalog_close();
    return 0;
}
