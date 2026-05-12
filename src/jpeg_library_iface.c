#include "jpeg_library_iface.h"

#include <string.h>

int JPEG_Open(JPEGContext* ctx, int width, int height)
{
    if (!ctx || width <= 0 || height <= 0) {
        return -1;
    }

    memset(ctx, 0, sizeof(*ctx));
    ctx->source_width = width;
    ctx->source_height = height;

    return jpeg_alloc_data(&ctx->data, width, height);
}

void JPEG_Close(JPEGContext* ctx)
{
    if (!ctx) {
        return;
    }
    jpeg_free_data(&ctx->data);
    ctx->source_width = 0;
    ctx->source_height = 0;
}

int JPEG_SetPixelRow24(
    JPEGContext* ctx,
    int y,
    const unsigned char* row_rgb,
    int row_stride_bytes)
{
    int x;
    int base;

    if (!ctx || !row_rgb) {
        return -1;
    }
    if (y < 0 || y >= ctx->source_height) {
        return -1;
    }
    if (row_stride_bytes < (ctx->source_width * 3)) {
        return -1;
    }

    for (x = 0; x < ctx->source_width; x++) {
        base = (y * ctx->data.width) + x;
        ctx->data.red[base] = row_rgb[(x * 3) + 0];
        ctx->data.green[base] = row_rgb[(x * 3) + 1];
        ctx->data.blue[base] = row_rgb[(x * 3) + 2];
    }

    return 0;
}

int JPEG_Save(
    JPEGContext* ctx,
    const char* output_path,
    int quality)
{
    if (!ctx || !output_path) {
        return -1;
    }
    return jpeg_encode_rgb_to_file(&ctx->data, output_path, quality);
}
