#ifndef CHUPA_V5_TAGS_H
#define CHUPA_V5_TAGS_H

#include "banks.h"
#include <assert.h> /* IWYU pragma: keep — C11 static_assert */

/* Short-lived view used only while decoding verified v5 tag records. */
enum { V5_HEADER = 36, V5_ENTRY = 32 };
struct v5_tags {
    const unsigned char *data;
    uint32_t bytes, base, count;
};

static inline int v5_tags_open(struct v5_tags *out, const unsigned char *data, uint32_t bytes)
{
    if (!data || bytes < V5_HEADER || bytes > TAG_LIMIT || memcmp(data+32,"sgat",4)) return 0;
    uint32_t first = content_u32le(data), count = content_u32le(data+12);
    if (first < V5_HEADER || count > UINT16_MAX || count > (bytes-V5_HEADER)/V5_ENTRY) return 0;
    *out = (struct v5_tags){data,bytes,first-V5_HEADER,count};
    return 1;
}

static inline const unsigned char *v5_resolve(const struct v5_tags *tags, uint32_t address, uint32_t length)
{
    if (address < tags->base || !chupa_asset_range_valid(tags->bytes,address-tags->base,length)) return NULL;
    return tags->data + (address-tags->base);
}

static inline float v5_f32le(const unsigned char *data)
{
    uint32_t bits = content_u32le(data);
    float value;
    static_assert(sizeof(value) == sizeof(bits), "v5 requires 32-bit floats");
    memcpy(&value,&bits,sizeof(value));
    return value;
}

#endif
