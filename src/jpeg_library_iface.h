#ifndef JPEG_LIBRARY_IFACE_H
#define JPEG_LIBRARY_IFACE_H

#include "JPEGLib.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct JPEGContext {
    jpeg_data data;
    int source_width;
    int source_height;
} JPEGContext;

int JPEG_Open(JPEGContext* ctx, int width, int height);
void JPEG_Close(JPEGContext* ctx);

int JPEG_SetPixelRow24(
    JPEGContext* ctx,
    int y,
    const unsigned char* row_rgb,
    int row_stride_bytes);

int JPEG_Save(
    JPEGContext* ctx,
    const char* output_path,
    int quality);

#ifdef __cplusplus
}
#endif

#endif
