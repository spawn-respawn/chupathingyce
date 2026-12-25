#include <assert.h>
#include <stddef.h>
#include <string.h>

#include "cseries.h"
#include "ima_adpcm.h"

int main(void)
{
    short samples[] = {1000, -1000, 2000, -2000, 3000};
    const short decoded[] = {1000, 989, 1019, 956, 1092};
    const byte packed[] = {0x0f, 0x7f, 0x70};
    union {
        struct bungie_ima_adpcm_header header;
        byte bytes[sizeof(struct bungie_ima_adpcm_header) + sizeof(packed) + 1];
    } encoded;
    struct bungie_ima_adpcm_state state = {0};
    short pcm[5] = {0};
    const int32_t header_size = sizeof(encoded.header);
    const int32_t encoded_size = header_size + sizeof(packed);

    memset(&encoded, 0xa5, sizeof(encoded));
    assert(compress_ima_adpcm_audio_data(samples, 5, NULL, 0) == encoded_size);
    assert(compress_ima_adpcm_audio_data(samples, 5, encoded.bytes, encoded_size) == 0);
    assert(encoded.header.initial_sample == 1000 && encoded.header.sample_count == 5);
    assert(memcmp(encoded.bytes + header_size, packed, sizeof(packed)) == 0);
    assert(encoded.bytes[encoded_size] == 0xa5);

    assert(decompress_ima_adpcm_audio_data(&encoded.header, encoded_size, NULL, 0, NULL) == 10);
    assert(decompress_ima_adpcm_audio_data(&encoded.header, encoded_size, pcm, 1, &state) == 4);
    assert(state.sample_index == 1);
    assert(decompress_ima_adpcm_audio_data(&encoded.header, header_size + 2, pcm + 1, 4, &state) == 1);
    assert(state.sample_index == 4);
    assert(decompress_ima_adpcm_audio_data(&encoded.header, encoded_size, pcm + 4, 1, &state) == 0);
    assert(memcmp(pcm, decoded, sizeof(pcm)) == 0);

    assert(decompress_ima_adpcm_audio_data(&encoded.header, header_size - 1, pcm, 5, NULL) == 0);
    assert(compress_ima_adpcm_audio_data(samples, 5, encoded.bytes, header_size + 1) == 3);
    assert(encoded.header.sample_count == 2);
    assert(encoded.bytes[header_size] == packed[0]);
    return 0;
}
