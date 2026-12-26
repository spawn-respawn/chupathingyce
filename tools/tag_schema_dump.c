#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct SchemaField {
    short type, size, count, flags;
    int32_t offset, maximum, target_level, target_offset;
    const void *definition;
    const void *check;
    const char *name;
} SchemaField;
typedef struct SchemaDefinition {
    const char *name;
    int32_t size;
    const SchemaField *fields;
} SchemaDefinition;
typedef struct SchemaGroup {
    uint32_t group_tag;
    uint32_t parent_group_tags[2];
    const SchemaDefinition *definition;
} SchemaGroup;
typedef struct SchemaLayout {
    const char *name;
    const SchemaGroup *const *group_lists;
    const uint32_t (*group_aliases)[2];
    uint32_t tag_cache_size;
    uint32_t flags;
    int32_t (*field_maximum)(const SchemaField *, int32_t);
} SchemaLayout;

extern const SchemaLayout tag_schema_xbox_layout;

typedef struct { const void *ptr; const SchemaField *fields; } DefRec;
typedef struct { const void *ptr; uint32_t tags[64]; int count; } GroupRec;
typedef struct { const void *ptr; uint32_t tags[64]; int count; } TagListRec;
static DefRec defs[4096]; static int ndefs;
static GroupRec group_arrays[1024]; static int ngroups_arrays;
static TagListRec tag_lists[1024]; static int ntag_lists;
static const SchemaGroup *groups[2048]; static int ngroups;
static const void *checks[256]; static int nchecks;

static int find_def(const void *p){ for(int i=0;i<ndefs;i++) if(defs[i].ptr==p) return i; return -1; }
static int add_def(const void *p){
    if(!p) return -1;
    int e=find_def(p); if(e>=0) return e;
    if(ndefs>=4096) exit(2);
    const SchemaDefinition *d=(const SchemaDefinition*)p;
    int id=ndefs++; defs[id].ptr=p; defs[id].fields=d->fields;
    const SchemaField *f=d->fields;
    if(f){ for(;; f++){
        if(f->type==11) break;
        if(f->type==0 || f->type==9 || f->type==10) if(f->definition) add_def(f->definition);
    }}
    return id;
}
static int find_group_array(const void *p){ for(int i=0;i<ngroups_arrays;i++) if(group_arrays[i].ptr==p) return i; return -1; }
static int add_group_array(const void *p);
static int add_tag_list(const uint32_t *p){
    if(!p) return -1;
    for(int i=0;i<ntag_lists;i++) if(tag_lists[i].ptr==p) return i;
    int id=ntag_lists++; tag_lists[id].ptr=p; tag_lists[id].count=0;
    for(;;p++){ if(*p==0) break; if(tag_lists[id].count<64) tag_lists[id].tags[tag_lists[id].count++]=*p; }
    return id;
}
static int add_group(const SchemaGroup *g){
    for(int i=0;i<ngroups;i++) if(groups[i]==g) return i;
    groups[ngroups]=g; int id=ngroups++; if(g->definition) add_def(g->definition); return id;
}
static int add_group_array(const void *p){
    if(!p) return -1;
    int e=find_group_array(p); if(e>=0) return e;
    const SchemaGroup *g=(const SchemaGroup*)p;
    int id=ngroups_arrays++; group_arrays[id].ptr=p; group_arrays[id].count=0;
    for(;; g++){
        if(g->group_tag==0) break;
        if(group_arrays[id].count < 64) group_arrays[id].tags[group_arrays[id].count++]=g->group_tag;
        add_group(g);
    }
    return id;
}
static int find_check(const void *p){ for(int i=0;i<nchecks;i++) if(checks[i]==p) return i; return -1; }
static int add_check(const void *p){ int e=find_check(p); if(e>=0) return e; checks[nchecks]=p; return nchecks++; }
static void print_json_str(const char *s){
    putchar('"'); if(s) for(;*s;s++){ unsigned char c=*s; if(c=='"'||c=='\\'){putchar('\\');putchar(c);} else if(c<32) printf("\\u%04x",c); else putchar(c);} putchar('"');
}
int main(void){
    const SchemaLayout *L=&tag_schema_xbox_layout;
    const SchemaGroup *const *lists=L->group_lists;
    int nlists=0; while(lists[nlists]) {  add_group_array(lists[nlists]); nlists++; } 
    /* group arrays referenced by fields */
     for(int di=0; di<ndefs; di++){ 
        const SchemaDefinition *d=(const SchemaDefinition*)defs[di].ptr;  const SchemaField *f=d->fields;
        if(!f) continue;
        for(;;f++){ if(f->type==11) break;
            if((f->type==3||f->type==4) && f->definition) add_tag_list((const uint32_t*)f->definition);
            if(f->type==10 && f->check) add_check(f->check);
        }
    }
    printf("{\n\"layout_name\":"); print_json_str(L->name);
    printf(",\n\"cache_size\":%u,\n\"flags\":%u,\n\"lists\":[",L->tag_cache_size,L->flags);
     for(int i=0;i<ngroups_arrays;i++){
        const void *p=group_arrays[i].ptr;
        int li=-1; for(int k=0;k<nlists;k++) if(lists[k]==p) li=k;
        if(i) putchar(','); printf("{\"ptr\":%llu,\"tags\":[",(unsigned long long)(uintptr_t)p);
        /* re-find by ptr output via tags array */
        for(int j=0;j<group_arrays[i].count;j++){ if(j)putchar(','); printf("%u",group_arrays[i].tags[j]); }
        printf("]}");
    }
    printf("],\n\"tag_lists\":[");
    for(int ti=0;ti<ntag_lists;ti++){ if(ti)putchar(','); printf("{\"ptr\":%llu,\"tags\":[",(unsigned long long)(uintptr_t)tag_lists[ti].ptr); for(int j=0;j<tag_lists[ti].count;j++){ if(j)putchar(','); printf("%u",tag_lists[ti].tags[j]); } printf("]}"); }
    printf("],\n\"groups\":[");
     for(int i=0;i<ngroups;i++){
        const SchemaGroup *g=groups[i];
        if(i) putchar(','); printf("{\"tag\":%u,\"parents\":[%u,%u],\"def\":",g->group_tag,g->parent_group_tags[0],g->parent_group_tags[1]);
        int di=find_def(g->definition); if(di<0) printf("-1"); else printf("%d",di);
        printf("}");
    }
    printf("],\n\"definitions\":[");
    for(int i=0;i<ndefs;i++){
        const SchemaDefinition *d=(const SchemaDefinition*)defs[i].ptr;
        if(i) putchar(','); printf("{\"ptr\":%llu,\"name\":",(unsigned long long)(uintptr_t)d); print_json_str(d->name);
        printf(",\"size\":%d,\"fields\":[",d->size);
        const SchemaField *f=d->fields; int first=1;
        if(f) for(;;f++){
            if(f->type==11) break;
            if(!first) putchar(','); first=0;
            printf("{\"type\":%d,\"size\":%d,\"count\":%d,\"flags\":%d,\"offset\":%d,\"maximum\":%d,\"target_level\":%d,\"target_offset\":%d,\"definition\":%llu,\"check\":%llu,\"name\":",f->type,f->size,f->count,f->flags,f->offset,f->maximum,f->target_level,f->target_offset,(unsigned long long)(uintptr_t)f->definition,(unsigned long long)(uintptr_t)f->check);
            print_json_str(f->name); printf("}");
        }
        printf("]}");
    }
    printf("],\n\"checks\":[");
    for(int i=0;i<nchecks;i++){ if(i)putchar(','); printf("%llu",(unsigned long long)(uintptr_t)checks[i]); }
    printf("]\n}\n");
    return 0;
}
