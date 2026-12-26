#include "media.h"

#ifdef CHUPA_BLOOD_ASSETS
#include <stdbool.h>
#include <stdint.h>

static bool host_source_read(const struct chupa_asset_source *source, uint64_t offset,
                             unsigned char *out, size_t bytes)
{
    if (!source || !source->read_at ||
        !chupa_asset_range_valid(source->bytes, offset, bytes)) return false;
    if (bytes == 0) return true;
    if (!out) return false;
    return source->read_at(source->context, offset, out, bytes) != 0;
}

bool chupa_host_assets_media_read(uint64_t token, uint64_t offset,
                                  unsigned char *out, size_t bytes)
{
    return host_source_read((const struct chupa_asset_source *)(uintptr_t)token,
                            offset, out, bytes);
}

bool chupa_host_media_asset_read(uint64_t source, uint64_t offset,
                                 uint64_t out, uint64_t bytes)
{
    return host_source_read((const struct chupa_asset_source *)(uintptr_t)source,
                            offset, (unsigned char *)(uintptr_t)out, (size_t)bytes);
}

extern bool chupa_blood_assets_ktx2(uint64_t token, uint64_t source_bytes,
                                    unsigned char *out, size_t out_bytes);
extern bool chupa_blood_assets_wave(uint64_t token, uint64_t source_bytes,
                                    unsigned char *out, size_t out_bytes);

bool chupa_ktx2(const struct chupa_asset_source *source, struct chupa_texture_info *out)
{
    if (!source || !out || source->bytes > UINT32_MAX) return false;
    struct chupa_texture_info info = {0};
    if (!chupa_blood_assets_ktx2((uint64_t)(uintptr_t)source, source->bytes,
                                 (unsigned char *)&info, sizeof(info))) return false;
    *out = info;
    return true;
}

bool chupa_wave(const struct chupa_asset_source *source, struct chupa_pcm_info *out)
{
    if (!source || !out || source->bytes > UINT32_MAX) return false;
    struct chupa_pcm_info info = {0};
    if (!chupa_blood_assets_wave((uint64_t)(uintptr_t)source, source->bytes,
                                 (unsigned char *)&info, sizeof(info))) return false;
    *out = info;
    return true;
}

#else

/* The catalog uses 32-bit spans. Reject wide offsets rather than truncating. */
static bool mip_index(const struct chupa_asset_source *source, struct chupa_texture_info *info,
                      uint32_t width, uint32_t height, uint32_t metadata_end)
{
    uint32_t end = (uint32_t)source->bytes;
    for (unsigned i = 0; i < info->count; ++i) {
        unsigned char row[24];
        if (!chupa_asset_read(source, 80 + i * 24, row, sizeof(row))) return false;
        uint32_t offset = content_u32le(row);
        uint64_t length = (uint64_t)width * height * 4 * info->faces;
        if (length > UINT32_MAX) return false;
        uint32_t bytes = (uint32_t)length;
        if (content_u32le(row + 4) || content_u32le(row + 12) || content_u32le(row + 20) ||
            content_u32le(row + 8) != bytes || content_u32le(row + 16) != bytes ||
            offset % 4 || offset < metadata_end || !chupa_asset_range_valid(end, offset, bytes)) {
            return false;
        }
        info->mips[i] = (struct chupa_mip){offset, bytes, (uint16_t)width, (uint16_t)height};
        end = offset; /* KTX2 stores the smallest mip first. */
        if (width == 1 && height == 1 && i + 1 != info->count) return false;
        if (width > 1) width /= 2;
        if (height > 1) height /= 2;
    }
    return true;
}

bool chupa_ktx2(const struct chupa_asset_source *source, struct chupa_texture_info *out)
{
    static const unsigned char magic[] = {0xab,'K','T','X',' ','2','0',0xbb,13,10,26,10};
    unsigned char h[80], dfd[28];
    if (!source || !out || source->bytes > UINT32_MAX ||
        !chupa_asset_read(source, 0, h, sizeof(h)) || memcmp(h, magic, sizeof(magic))) return false;
    uint32_t format = content_u32le(h + 12);
    uint32_t width = content_u32le(h + 20), height = content_u32le(h + 24);
    uint32_t faces = content_u32le(h + 36);
    uint32_t count = content_u32le(h + 40);
    if ((format != 37 && format != 43) || content_u32le(h + 16) != 1 ||
        !width || !height || width > 16384 || height > 16384 || !count || count > CHUPA_MIP_LIMIT ||
        content_u32le(h + 28) || content_u32le(h + 32) || (faces != 1 && (faces != 6 || width != height)) ||
        content_u32le(h + 44) || memcmp(h + 64, (unsigned char[16]){0}, 16)) return false;

    uint32_t start = 80 + 24 * count;
    if (content_u32le(h + 48) != start || content_u32le(h + 52) != 92 ||
        !chupa_asset_read(source, start, dfd, sizeof(dfd)) || content_u32le(dfd) != 92 ||
        content_u32le(dfd + 4) || content_u16le(dfd + 8) != 2 || content_u16le(dfd + 10) != 88 ||
        dfd[12] != 1 || dfd[14] != (format == 43 ? 2 : 1) || dfd[15] ||
        content_u32le(dfd + 16) || content_u32le(dfd + 20) != 4 || content_u32le(dfd + 24)) {
        return false;
    }
    uint32_t end = start + 92;
    uint32_t kv = content_u32le(h + 56), bytes = content_u32le(h + 60);
    if (kv != (bytes ? end : 0) || bytes % 4 || bytes > UINT32_MAX - end) return false;
    struct chupa_texture_info info = {.count = (uint16_t)count, .faces = (uint16_t)faces, .srgb = format == 43};
    if (!mip_index(source, &info, width, height, end + bytes)) return false;
    *out = info;
    return true;
}

bool chupa_wave(const struct chupa_asset_source *source, struct chupa_pcm_info *out)
{
    unsigned char h[12];
    if (!source || !out || source->bytes > UINT32_MAX || !chupa_asset_read(source, 0, h, 12) ||
        memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4) ||
        content_u32le(h + 4) != source->bytes - 8) return false;
    struct chupa_pcm_info info = {0};
    uint64_t at = 12;
    for (unsigned i = 0; i < 1024 && at < source->bytes; ++i) {
        unsigned char chunk[8];
        if (!chupa_asset_read(source, at, chunk, sizeof(chunk))) return false;
        at += sizeof(chunk);
        uint32_t bytes = content_u32le(chunk + 4);
        if (!chupa_asset_range_valid(source->bytes, at, bytes)) return false;
        if (!memcmp(chunk, "fmt ", 4)) {
            unsigned char fmt[16];
            if (info.channels || bytes != 16 || !chupa_asset_read(source, at, fmt, 16)) return false;
            info.channels = content_u16le(fmt + 2);
            info.rate_hz = content_u32le(fmt + 4);
            if (content_u16le(fmt) != 1 || !info.channels || info.channels > 2 ||
                !info.rate_hz || info.rate_hz > 384000 || content_u16le(fmt + 14) != 16 ||
                content_u16le(fmt + 12) != 2 * info.channels ||
                content_u32le(fmt + 8) != info.rate_hz * 2 * info.channels) return false;
        } else if (!memcmp(chunk, "data", 4)) {
            if (!info.channels || !bytes || info.bytes || bytes % (2 * info.channels)) return false;
            info.offset = (uint32_t)at;
            info.bytes = bytes;
        }
        at += (uint64_t)bytes + (bytes & 1);
    }
    if (at != source->bytes || !info.bytes) return false;
    *out = info;
    return true;
}

#endif
