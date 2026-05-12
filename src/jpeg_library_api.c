#include "jpeg_library.h"

#include <stdlib.h>

JPEGContext* JPEG_CreateContext(int width, int height)
{
    JPEGContext* ctx;

    ctx = (JPEGContext*)malloc(sizeof(JPEGContext));
    if (!ctx) {
        return 0;
    }

    if (JPEG_Open(ctx, width, height) != 0) {
        free(ctx);
        return 0;
    }

    return ctx;
}

void JPEG_DestroyContext(JPEGContext* ctx)
{
    if (!ctx) {
        return;
    }

    JPEG_Close(ctx);
    free(ctx);
}

int JPEG_WriteRow24(JPEGContext* ctx, int y, const unsigned char* row_rgb, int row_stride_bytes)
{
    return JPEG_SetPixelRow24(ctx, y, row_rgb, row_stride_bytes);
}

int JPEG_EncodeToFile(JPEGContext* ctx, const char* output_path, int quality)
{
    return JPEG_Save(ctx, output_path, quality);
}
