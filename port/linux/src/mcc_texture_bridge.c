/* MCC pixels already live in immutable, independently owned storage. Keep
 * their GPU copies here rather than staging them through the Xbox LRU heap.
 * A header's exact registered identity, never its Data word, grants access. */
#ifndef HALO_MCC
#include "../include/halo_port_features.h"
#endif
#if !defined(HALO_MCC) || HALO_MCC /* Halo MCC maps (halo_port_features.h, above): a console builds this to nothing */
#ifdef HALO_MACOS_METAL_EXPERIMENTAL
#include <xgpu.h>
typedef gpu_texture mcc_texture_handle;
typedef uint32_t mcc_texture_target;
#define MCC_TEXTURE_2D GPU_TEXTURE_2D
#define MCC_TEXTURE_3D GPU_TEXTURE_3D
#define MCC_TEXTURE_CUBE GPU_TEXTURE_CUBE
#else
#include "xgpu.h"
typedef GLuint mcc_texture_handle;
typedef GLenum mcc_texture_target;
#define MCC_TEXTURE_2D GL_TEXTURE_2D
#define MCC_TEXTURE_3D GL_TEXTURE_3D
#define MCC_TEXTURE_CUBE GL_TEXTURE_CUBE_MAP
#endif
#include "mcc_texture_bridge.h"
#include "hud_hires.h"
#include "platform.h"
#include <stdlib.h>
#include <string.h>

#define MCC_TEXTURE_BUCKETS 512
struct mcc_gpu_texture {
    struct mcc_gpu_texture *next;
    struct mcc_gpu_texture *hardware_next;
    void const *bitmap;
    DWORD header[5];
    void const *pixels;
    unsigned long bytes;
#ifdef HALO_MACOS_METAL_EXPERIMENTAL
    const void *bc7;
    unsigned long bc7_bytes;
#endif
    mcc_texture_handle texture;
    D3DCOLOR palette[256];
    BOOL palette_present;
    mcc_texture_target target;
    struct xgpu_texture_description description;
    long hud_asset;
    BOOL failed;
};
static struct mcc_gpu_texture *mcc_gpu_textures[MCC_TEXTURE_BUCKETS];
static struct mcc_gpu_texture *mcc_gpu_hardware[MCC_TEXTURE_BUCKETS];

int config_boolean(char const *name);

/* The texture standing for an MCC map's stock HUD sheet: the game finds
 * those by tag, size and the checksum of the pixels the map stores
 * (hud_hires_tags.c), never by name alone, so custom art keeps its look.
 * The setting is checked at draw time, so turning High-Res HUD off
 * immediately restores the original GPU texture. */
static long mcc_hud_texture_asset(void const *bitmap)
{
    long asset=hud_hires_mcc_asset(bitmap);
    return asset>=0 && asset<(long)hud_hires_embedded_count && hud_hires_embedded[asset].mcc ? asset : -1;
}

static unsigned long mcc_texture_bucket(void const *bitmap)
{
    return (((unsigned long)(uintptr_t)bitmap >> 4) * 2654435761UL) % MCC_TEXTURE_BUCKETS;
}

void *mcc_texture_bridge_find(void const *bitmap)
{
    struct mcc_gpu_texture *entry;
    for (entry=mcc_gpu_textures[mcc_texture_bucket(bitmap)];entry;entry=entry->next)
        if (entry->bitmap==bitmap) return entry->header;
    return NULL;
}

/* Converted Gearbox meter clones carry shape coverage in green. Reuse the
 * renderer's coverage interface without changing any native texture state. */
void mcc_texture_bridge_meter(void const *bitmap)
{
    struct mcc_gpu_texture *entry;
    for (entry=mcc_gpu_textures[mcc_texture_bucket(bitmap)];entry;entry=entry->next)
        if (entry->bitmap==bitmap) {
            /* Filter the authored coverage like the adjacent HUD outline;
             * keep fill thresholds discrete so ammunition segments cannot
             * bleed into their neighbours. The Xbox meter sampler is point. */
            entry->description.hires=TRUE;
            entry->description.hires_coverage=TRUE;
            entry->description.hires_point_threshold=TRUE;
            return;
        }
}

static void *mcc_texture_register(void const *bitmap,unsigned long format,
    unsigned long size,void const *pixels,unsigned long bytes,
    unsigned long width,unsigned long height,unsigned long pitch)
{
    struct mcc_gpu_texture *entry;
    struct xgpu_texture_description description;
    unsigned long face_bytes,faces,bucket;
    void *existing=mcc_texture_bridge_find(bitmap);
    if (existing) return existing;
    if (!bitmap || !pixels || !bytes) return NULL;
    xgpu_texture_describe(format,size,&description);
    if (width || height || pitch) {
        if (description.format!=D3DFMT_LIN_A8R8G8B8 || description.cube_map ||
            description.depth!=1 || description.levels!=1 || !width || !height ||
            width>16384 || height>16384 || pitch<width*4 || (pitch&63) || pitch>65536) return NULL;
        description.width=width;description.height=height;description.pitch=pitch;
    }
    if (!description.width || !description.height || !description.depth ||
        description.width>(description.linear ? 16384u : 8192u) ||
        description.height>(description.linear ? 16384u : 8192u) || description.depth>512 ||
        (description.depth>1 && (description.width>512 || description.height>512)) ||
        !description.levels || description.levels>14) return NULL;
    face_bytes=xgpu_texture_face_size(&description);
    faces=description.cube_map ? 6 : 1;
    if (!face_bytes || face_bytes>bytes/faces) return NULL;
    entry=calloc(1,sizeof(*entry));
    if (!entry) return NULL;
    entry->bitmap=bitmap;entry->pixels=pixels;entry->bytes=bytes;
    entry->description=description;
    entry->hud_asset=mcc_hud_texture_asset(bitmap);
    entry->target=description.cube_map ? MCC_TEXTURE_CUBE :
        description.depth>1 ? MCC_TEXTURE_3D : MCC_TEXTURE_2D;
    entry->header[0]=D3DCOMMON_TYPE_TEXTURE|1;
    /* Outside the guest physical arena and never dereferenced. The device
     * requires nonzero Data; the exact header registry resolves this token. */
    entry->header[1]=0xffffffffUL;
    entry->header[3]=format;entry->header[4]=size;
    bucket=mcc_texture_bucket(bitmap);
    entry->next=mcc_gpu_textures[bucket];mcc_gpu_textures[bucket]=entry;
    bucket=mcc_texture_bucket(entry->header);
    entry->hardware_next=mcc_gpu_hardware[bucket];mcc_gpu_hardware[bucket]=entry;
    return entry->header;
}

void *mcc_texture_bridge_register(void const *bitmap,unsigned long format,
    unsigned long size,void const *pixels,unsigned long bytes)
{
    return mcc_texture_register(bitmap,format,size,pixels,bytes,0,0,0);
}

/* Linear Xbox headers have only 12-bit dimensions and an 8-bit pitch.
 * Keep wider MCC dimensions in the identity-checked descriptor instead. */
void *mcc_texture_bridge_register_linear(void const *bitmap,unsigned long format,
    unsigned long width,unsigned long height,unsigned long pitch,void const *pixels,unsigned long bytes)
{
    return mcc_texture_register(bitmap,format,0,pixels,bytes,width,height,pitch);
}

static void mcc_texture_destroy(mcc_texture_handle texture)
{
    if (!texture) return;
#ifdef HALO_MACOS_METAL_EXPERIMENTAL
    gpu_texture_destroy(texture);
#else
    glDeleteTextures(1,&texture);
    xgpu_gl_state_invalidate();
#endif
}

#ifdef HALO_MACOS_METAL_EXPERIMENTAL
int mcc_texture_bridge_native_bc7(void)
{
    return xgpu_mcc_native_bc7();
}

void mcc_texture_bridge_set_bc7(const void *bitmap, const void *pixels, unsigned long bytes)
{
    for (struct mcc_gpu_texture *entry=mcc_gpu_textures[mcc_texture_bucket(bitmap)];entry;entry=entry->next) {
        if (entry->bitmap!=bitmap) continue;
        if (entry->target!=GPU_TEXTURE_2D || entry->description.linear ||
            entry->description.hires_coverage || entry->texture || !pixels || !bytes) return;
        entry->bc7=pixels;
        entry->bc7_bytes=bytes;
        return;
    }
}
#endif

static mcc_texture_handle mcc_texture_upload(struct mcc_gpu_texture const *entry,D3DCOLOR const *palette)
{
#ifdef HALO_MACOS_METAL_EXPERIMENTAL
    if (entry->bc7 && xgpu_mcc_native_bc7()) {
        struct xgpu_texture_description description=entry->description;
        description.format=D3DFMT_PORT_BC7;
        description.compressed=TRUE;
        gpu_texture texture=xgpu_mcc_texture_upload(entry->target,&description,entry->bc7,entry->bc7_bytes,NULL);
        if (texture) return texture;
    }
    return xgpu_mcc_texture_upload(entry->target,&entry->description,entry->pixels,entry->bytes,palette);
#else
    GLuint created=0;
    glGenTextures(1,&created);
    if (created && xgpu_mcc_texture_upload(created,entry->target,
        &entry->description,entry->pixels,entry->bytes,palette)) return created;
    mcc_texture_destroy(created);
    return 0;
#endif
}

BOOL xgpu_mcc_texture_get(DWORD const *resource,D3DCOLOR const *palette,
    mcc_texture_handle *texture,mcc_texture_target *target,struct xgpu_texture_description *description)
{
    struct mcc_gpu_texture *entry;
    /* Resource identity is checked without dereferencing arbitrary addresses;
     * hardware and bitmap lookups both use independent MCC hash tables. */
    for (entry=mcc_gpu_hardware[mcc_texture_bucket(resource)];entry;entry=entry->hardware_next) {
        if (entry->header!=resource) continue;
        *description=entry->description;*target=entry->target;
        if (entry->hud_asset>=0 && config_boolean("display.high_res_hud")) {
            mcc_texture_handle replacement=hud_hires_override_texture(entry->hud_asset,&description->levels);
            if (replacement) {
                description->hires=TRUE;*texture=replacement;
                /* (a high-res meter: its coverage and exact segment
                 * thresholds, as an Xbox map's are: xbox_textures.c) */
                description->hires_coverage=hud_hires_override_coverage(entry->hud_asset)!=0;
                description->hires_point_threshold=hud_hires_override_point_threshold(entry->hud_asset)!=0;
                return TRUE;
            }
            /* Allocation/upload failure retains the original descriptor. */
            *description=entry->description;
        }
        if (entry->texture && entry->description.format==0x0b &&
            (entry->palette_present!=(palette!=NULL) ||
             (palette && memcmp(entry->palette,palette,sizeof(entry->palette))))) {
            mcc_texture_destroy(entry->texture);entry->texture=0;
        }
        if (!entry->texture && !entry->failed) {
            entry->texture=mcc_texture_upload(entry,palette);
            if (entry->texture) {
                entry->palette_present=palette!=NULL;
                if (palette && entry->description.format==0x0b)
                    memcpy(entry->palette,palette,sizeof(entry->palette));
            }
            else {
                entry->failed=TRUE;
                xgpu_mcc_texture_failed(&entry->description,"renderer texture allocation or upload failed");
            }
        }
        *texture=entry->texture;
        return TRUE;
    }
    return FALSE;
}

/* The bgfx renderer's (d3d8_bgfx.inl) view of an MCC header: the same
 * identity check as xgpu_mcc_texture_get, then the immutable pixels for its
 * own upload. FALSE for a header that is not an MCC texture's. */
BOOL xgpu_mcc_texture_source(DWORD const *resource,struct xgpu_texture_description *description,
    void const **pixels,unsigned long *bytes,long *hud_asset)
{
    struct mcc_gpu_texture *entry;
    for (entry=mcc_gpu_hardware[mcc_texture_bucket(resource)];entry;entry=entry->hardware_next) {
        if (entry->header!=resource) continue;
        *description=entry->description;*pixels=entry->pixels;*bytes=entry->bytes;
        *hud_asset=entry->hud_asset;
        return TRUE;
    }
    return FALSE;
}

/* a texture the renderer could not make: counted, the first few named,
 * and the count logged when the map's textures go */
static unsigned long mcc_texture_failures;

void xgpu_mcc_texture_failed(struct xgpu_texture_description const *description,char const *reason)
{
    if (mcc_texture_failures++<8)
        platform_log("mcc textures: a %lux%lux%lu texture (format %02lx, %lu levels) is not drawn: %s",
            description->width,description->height,description->depth,(unsigned long)description->format,
            (unsigned long)description->levels,reason);
}

void mcc_texture_bridge_hud_refresh(void)
{
    unsigned long bucket;
    struct mcc_gpu_texture *entry;
    for (bucket=0;bucket<MCC_TEXTURE_BUCKETS;bucket++)
        for (entry=mcc_gpu_textures[bucket];entry;entry=entry->next)
            entry->hud_asset=mcc_hud_texture_asset(entry->bitmap);
}

void mcc_texture_bridge_dispose(void)
{
    unsigned long bucket;
    if (mcc_texture_failures)
        platform_log("mcc textures: %lu textures of this map were not drawn (the first are named above)",
            mcc_texture_failures);
    mcc_texture_failures=0;
    memset(mcc_gpu_hardware,0,sizeof(mcc_gpu_hardware));
    for (bucket=0;bucket<MCC_TEXTURE_BUCKETS;bucket++) {
        struct mcc_gpu_texture *entry=mcc_gpu_textures[bucket];
        mcc_gpu_textures[bucket]=NULL;
        while (entry) {
            struct mcc_gpu_texture *next=entry->next;
            xgpu_mcc_texture_unbind(entry->header);
            mcc_texture_destroy(entry->texture);
            free(entry);entry=next;
        }
    }
}

unsigned long mcc_texture_bridge_prepare(void const *bitmap, unsigned long budget)
{
#ifndef HALO_GL_ES
    struct mcc_gpu_texture *entry;
    for (entry=mcc_gpu_textures[mcc_texture_bucket(bitmap)];entry;entry=entry->next) {
        struct xgpu_texture_description const *description=&entry->description;
        unsigned long long estimate=0;
        unsigned long width,height,depth,level;
        if (entry->bitmap!=bitmap) continue;
#ifdef HALO_BGFX
        /* (bgfx uploads its own copies as it draws: d3d8_bgfx.inl) */
        if (xgpu_bgfx) return 0;
#endif
#ifdef HALO_VULKAN
        /* (the Vulkan backend too: d3d8_vk.inl) */
        if (xgpu_vulkan) return 0;
#endif
        /* Paletted textures need their draw's palette. HUD replacements are
         * independently owned and must not be charged to this budget. */
        if (entry->texture || description->format==0x0b ||
            (entry->hud_asset>=0 && config_boolean("display.high_res_hud"))) return 0;
        width=description->width;height=description->height;depth=description->depth;
        if (!width || !height || !depth || !description->levels || description->levels>14) return 0;
#ifndef HALO_MACOS_METAL_EXPERIMENTAL
        if (description->compressed) estimate=(unsigned long long)xgpu_texture_face_size(description)*(description->cube_map?6:1);
        else
#endif
        {
            for (level=0;level<description->levels;level++) {
                estimate+=(unsigned long long)width*height*depth*4*(description->cube_map?6:1);
                if (estimate>budget) return 0;
                if (width>1) width>>=1;
                if (height>1) height>>=1;
                if (depth>1) depth>>=1;
            }
        }
        if (estimate<256*1024 || estimate>budget) return 0;
        entry->texture=mcc_texture_upload(entry,NULL);
        if (entry->texture) {
            entry->palette_present=FALSE;
            return (unsigned long)estimate;
        }
        return 0;
    }
#else
    (void)bitmap;(void)budget;
#endif
    return 0;
}
#endif /* HALO_MCC */
