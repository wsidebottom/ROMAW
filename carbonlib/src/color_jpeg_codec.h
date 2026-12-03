/* Windows JPEG codec and ICC transform used by ColorSync image operations. */
#ifndef ROMAW_CARBON_COLOR_JPEG_CODEC_H
#define ROMAW_CARBON_COLOR_JPEG_CODEC_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const unsigned char* bytes;
    uint32_t length;
    uint32_t intent;
} ROMlib_color_image_profile;

int ROMlib_color_transform_jpeg(const unsigned char* input, size_t length, const ROMlib_color_image_profile* profiles,
                                unsigned count, unsigned quality, unsigned char** encoded, size_t* encoded_length);

#ifdef __cplusplus
}
#endif
#endif
