#ifndef JPEG_LIBRARY_H
#define JPEG_LIBRARY_H

#include "jpeg_library_iface.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Stable API intended for export from jpeg.library */
JPEGContext* JPEG_CreateContext(int width, int height);
void JPEG_DestroyContext(JPEGContext* ctx);
int JPEG_WriteRow24(JPEGContext* ctx, int y, const unsigned char* row_rgb, int row_stride_bytes);
int JPEG_EncodeToFile(JPEGContext* ctx, const char* output_path, int quality);

#ifdef __cplusplus
}
#endif

#endif
