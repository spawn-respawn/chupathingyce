#ifndef CHUPA_HALO_TARGA_FILE_ABI_H
#define CHUPA_HALO_TARGA_FILE_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CHUPA_HALO_TARGA_HEADER_BYTES 18
#define CHUPA_HALO_TARGA_OK 0
#define CHUPA_HALO_TARGA_OPEN_FAILED 1
#define CHUPA_HALO_TARGA_HEADER_WRITE_FAILED 2
#define CHUPA_HALO_TARGA_ROW_WRITE_FAILED 3

bool chupa_blood_halo_targa_export_header(uint16_t width, uint16_t height,
                                          uint8_t *out, size_t out_len);
int32_t chupa_blood_halo_targa_export(uint16_t width, uint16_t height,
                                      const uint8_t *pixels, size_t pixels_len,
                                      uint8_t *out, size_t out_len);

#endif
