/* JPEGLib.c - JPEG Encoding Library
   Extracted from Amiga JPEG Encoder
   Provides reusable JPEG encoding functionality
*/

#include "JPEGLib.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifdef __AMIGA__
#include <proto/exec.h>
#define MALLOC(size) AllocVec(size, MEMF_ANY)
#define FREE(ptr) if(ptr) FreeVec(ptr)
#else
#define MALLOC(size) malloc(size)
#define FREE(ptr) if(ptr) free(ptr)
#endif

#define MAX(a,b)  (((a)>(b))?(a):(b))
#define MIN(a,b)  (((a)<(b))?(a):(b))
#define CLIP(n, min, max) MIN((MAX((n),(min))), (max))

// Global quantization tables
static int luma_quantizer[] = {
16, 11, 10, 16,  24,  40,  51,  61,
12, 12, 14, 19,  26,  58,  60,  55,
14, 13, 16, 24,  40,  57,  69,  56,
14, 17, 22, 29,  51,  87,  80,  62,
18, 22, 37, 56,  68, 109, 103,  77,
24, 35, 55, 64,  81, 104, 113,  92,
49, 64, 78, 87, 103, 121, 120, 101,
72, 92, 95, 98, 112, 100, 103,  99
};

static int chroma_quantizer[] = {
17, 18, 24, 47, 99, 99, 99, 99,
18, 21, 26, 66, 99, 99, 99, 99,
24, 26, 56, 99, 99, 99, 99, 99,
47, 66, 99, 99, 99, 99, 99, 99,
99, 99, 99, 99, 99, 99, 99, 99,
99, 99, 99, 99, 99, 99, 99, 99,
99, 99, 99, 99, 99, 99, 99, 99,
99, 99, 99, 99, 99, 99, 99, 99
};

// Zig-zag scan order
static int scan_order[] = {
 0,  1,  8, 16,  9,  2,  3, 10,
17, 24, 32, 25, 18, 11,  4,  5,
12, 19, 26, 33, 40, 48, 41, 34,
27, 20, 13,  6,  7, 14, 21, 28,
35, 42, 49, 56, 57, 50, 43, 36,
29, 22, 15, 23, 30, 37, 44, 51,
58, 59, 52, 45, 38, 31, 39, 46,
53, 60, 61, 54, 47, 55, 62, 63
};

// DCT lookup table
static double cos_lookup[8][8];
static int dct_initialized = 0;

// File output globals
static unsigned char byte_buffer;
static int bits_written;

// Standard JPEG Huffman tables
static unsigned char std_luma_dc_lens[16] = {0,1,5,1,1,1,1,1,1,0,0,0,0,0,0,0};
static unsigned char std_luma_dc_vals[12] = {0,1,2,3,4,5,6,7,8,9,10,11};

static unsigned char std_luma_ac_lens[16] = {0,2,1,3,3,2,4,3,5,5,4,4,0,0,1,0x7d};
static unsigned char std_luma_ac_vals[162] = {
    0x01,0x02,0x03,0x00,0x04,0x11,0x05,0x12,0x21,0x31,0x41,0x06,0x13,0x51,0x61,0x07,
    0x22,0x71,0x14,0x32,0x81,0x91,0xa1,0x08,0x23,0x42,0xb1,0xc1,0x15,0x52,0xd1,0xf0,
    0x24,0x33,0x62,0x72,0x82,0x09,0x0a,0x16,0x17,0x18,0x19,0x1a,0x25,0x26,0x27,0x28,
    0x29,0x2a,0x34,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,
    0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,
    0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x83,0x84,0x85,0x86,0x87,0x88,0x89,
    0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,
    0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,
    0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,0xe1,0xe2,
    0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf1,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,
    0xf9,0xfa
};

static unsigned char std_chroma_dc_lens[16] = {0,3,1,1,1,1,1,1,1,1,1,0,0,0,0,0};
static unsigned char std_chroma_dc_vals[12] = {0,1,2,3,4,5,6,7,8,9,10,11};

static unsigned char std_chroma_ac_lens[16] = {0,2,1,2,4,4,3,4,7,5,4,4,0,1,2,0x77};
static unsigned char std_chroma_ac_vals[162] = {
    0x00,0x01,0x02,0x03,0x11,0x04,0x05,0x21,0x31,0x06,0x12,0x41,0x51,0x07,0x61,0x71,
    0x13,0x22,0x32,0x81,0x08,0x14,0x42,0x91,0xa1,0xb1,0xc1,0x09,0x23,0x33,0x52,0xf0,
    0x15,0x62,0x72,0xd1,0x0a,0x16,0x24,0x34,0xe1,0x25,0xf1,0x17,0x18,0x19,0x1a,0x26,
    0x27,0x28,0x29,0x2a,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,
    0x49,0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,
    0x69,0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x82,0x83,0x84,0x85,0x86,0x87,
    0x88,0x89,0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,
    0xa6,0xa7,0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,
    0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,
    0xe2,0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,
    0xf9,0xfa
};

// Internal function prototypes
static void set_quality_internal(int quantizer[], int quality);
static void dct_block(int gap, int in[], double out[]);
static void build_standard_huffman_table(huff_code* hc, unsigned char* lens, unsigned char* vals, int num_vals);
static int huff_class(int value);
static void write_byte(FILE* f, int code_word, int start, int end);
static void write_bits(FILE* f, int code_word, int code_len);
static void fill_last_byte(FILE* f);
static void encode_dc_value(FILE* f, int dc_val, huff_code* huff);
static void encode_ac_value(FILE* f, int ac_val, int num_zeros, huff_code* huff);
static void write_coefficients(FILE* f, int num_pixel, int dct_quant[], huff_code* huff_dc, huff_code* huff_ac);
static void write_dht_header(FILE* f, int code_len_freq[], int sym_sorted[], int tc_th);

// Allocate memory for JPEG data structures
int jpeg_alloc_data(jpeg_data* data, int width, int height)
{
    // Round up to nearest multiple of 16 for JPEG compatibility
    int padded_width = ((width + 15) / 16) * 16;
    int padded_height = ((height + 15) / 16) * 16;
    
    data->width = padded_width;
    data->height = padded_height;
    data->num_pixel = padded_width * padded_height;
    
    data->red = MALLOC(data->num_pixel * sizeof(unsigned char));
    data->green = MALLOC(data->num_pixel * sizeof(unsigned char));
    data->blue = MALLOC(data->num_pixel * sizeof(unsigned char));

    data->y = MALLOC(data->num_pixel * sizeof(int));
    data->cb = MALLOC(data->num_pixel * sizeof(int));
    data->cr = MALLOC(data->num_pixel * sizeof(int));

    data->cb_sub = MALLOC(data->num_pixel/4 * sizeof(int));
    data->cr_sub = MALLOC(data->num_pixel/4 * sizeof(int));

    data->dct_y = MALLOC(data->num_pixel * sizeof(double));
    data->dct_cb = MALLOC(data->num_pixel/4 * sizeof(double));
    data->dct_cr = MALLOC(data->num_pixel/4 * sizeof(double));

    data->dct_y_quant = MALLOC(data->num_pixel * sizeof(int));
    data->dct_cb_quant = MALLOC(data->num_pixel/4 * sizeof(int));
    data->dct_cr_quant = MALLOC(data->num_pixel/4 * sizeof(int));

    if (!data->red || !data->green || !data->blue || !data->y || !data->cb || !data->cr ||
        !data->cb_sub || !data->cr_sub || !data->dct_y || !data->dct_cb || !data->dct_cr ||
        !data->dct_y_quant || !data->dct_cb_quant || !data->dct_cr_quant)
    {
        jpeg_free_data(data);
        return -1;
    }
    
    // Initialize padding areas to black
    for (int i = 0; i < data->num_pixel; i++) {
        data->red[i] = 0;
        data->green[i] = 0;
        data->blue[i] = 0;
    }
    
    return 0;
}

// Free allocated memory
void jpeg_free_data(jpeg_data* data)
{
    FREE(data->red);
    FREE(data->green);
    FREE(data->blue);
    FREE(data->y);
    FREE(data->cb);
    FREE(data->cr);
    FREE(data->cb_sub);
    FREE(data->cr_sub);
    FREE(data->dct_y);
    FREE(data->dct_cb);
    FREE(data->dct_cr);
    FREE(data->dct_y_quant);
    FREE(data->dct_cb_quant);
    FREE(data->dct_cr_quant);
    
    memset(data, 0, sizeof(jpeg_data));
}

// High-level function to encode RGB data to JPEG file
int jpeg_encode_rgb_to_file(jpeg_data* data, const char* filename, int quality)
{
    // Set quantization quality
    jpeg_set_quality(quality);
    
    // Convert RGB to YCbCr
    if (jpeg_rgb_to_ycbcr(data) != 0) {
        return -1;
    }
    
    // Subsample chroma
    jpeg_subsample_chroma(data);
    
    // Initialize DCT if not already done
    if (!dct_initialized) {
        jpeg_init_dct_lookup();
    }
    
    // Perform DCT transform
    jpeg_dct_transform(data);
    
    // Quantize coefficients
    jpeg_quantize_coefficients(data);
    
    // Reorder in zig-zag pattern
    jpeg_zigzag_reorder(data);
    
    // Convert DC to differential
    jpeg_diff_dc_coefficients(data);
    
    // Initialize Huffman tables
    jpeg_init_huffman(data);
    
    // Write JPEG file
    FILE* f = fopen(filename, "wb");
    if (!f) {
        return -1;
    }
    
    // Reset bit writer
    byte_buffer = 0;
    bits_written = 0;

    // SOI marker
    fputc(0xFF, f); fputc(0xD8, f);

    // APP0 marker (JFIF)
    fputc(0xFF, f);	fputc(0xE0, f);
        fputc(0, f); fputc(16, f); // length
        fputc(0x4A, f); fputc(0x46, f); fputc(0x49, f); fputc(0x46, f); fputc(0x00, f); // "JFIF"
        fputc(0x01, f); fputc(0x01, f); // version 1.1
        fputc(0x00, f); // units (no units)
        fputc(0x00, f); fputc(0x48, f); // X density (72)
        fputc(0x00, f); fputc(0x48, f); // Y density (72)
        fputc(0x00, f); // thumbnail width
        fputc(0x00, f); // thumbnail height

    // DQT marker (luma quantization table)
    fputc(0xFF, f); fputc(0xDB, f);
        fputc(0, f); fputc(67, f); // length
        fputc(0, f); // table ID
        for (int i = 0; i < 64; i++)
            fputc(luma_quantizer[scan_order[i]], f);

    // DQT marker (chroma quantization table)
    fputc(0xFF, f); fputc(0xDB, f);
        fputc(0, f); fputc(67, f); // length
        fputc(1, f); // table ID
        for (int i = 0; i < 64; i++)
            fputc(chroma_quantizer[scan_order[i]], f);

    // DHT markers (Huffman tables)
    write_dht_header(f, data->luma_dc.code_len_freq, data->luma_dc.sym_sorted, 0x00);
    write_dht_header(f, data->luma_ac.code_len_freq, data->luma_ac.sym_sorted, 0x10);
    write_dht_header(f, data->chroma_dc.code_len_freq, data->chroma_dc.sym_sorted, 0x01);
    write_dht_header(f, data->chroma_ac.code_len_freq, data->chroma_ac.sym_sorted, 0x11);

    // SOF0 marker (Start of Frame - Baseline DCT)
    fputc(0xFF, f); fputc(0xC0, f);
        fputc(0, f); fputc(17, f); // length
        fputc(0x08, f); // precision (8 bits)
        fputc((data->height>>8)&0xFF, f); fputc(data->height&0xFF, f); // height
        fputc((data->width>>8)&0xFF, f); fputc(data->width&0xFF, f); // width
        fputc(0x03, f); // number of components
        fputc(1, f); // Y component ID
        fputc(0x22, f); // Y sampling factor (2x2)
        fputc(0, f); // Y quantization table
        fputc(2, f); // Cb component ID
        fputc(0x11, f); // Cb sampling factor (1x1)
        fputc(1, f); // Cb quantization table
        fputc(3, f); // Cr component ID
        fputc(0x11, f); // Cr sampling factor (1x1)
        fputc(1, f); // Cr quantization table

    // SOS marker (Start of Scan - Y component)
    fputc(0xFF, f); fputc(0xDA, f);
        fputc(0, f); fputc(8, f); // length
        fputc(1, f); // number of components
        fputc(1, f); // Y component ID
        fputc(0x00, f); // Huffman table selection
        fputc(0x00, f); // start of spectral selection
        fputc(0x3F, f); // end of spectral selection
        fputc(0x00, f); // successive approximation
        write_coefficients(f, data->num_pixel, data->dct_y_quant, &data->luma_dc, &data->luma_ac);
        fill_last_byte(f);

    // SOS marker (Start of Scan - Cb component)
    fputc(0xFF, f); fputc(0xDA, f);
        fputc(0, f); fputc(8, f); // length
        fputc(1, f); // number of components
        fputc(2, f); // Cb component ID
        fputc(0x11, f); // Huffman table selection
        fputc(0x00, f); fputc(0x3F, f); fputc(0x00, f);
        write_coefficients(f, data->num_pixel/4, data->dct_cb_quant, &data->chroma_dc, &data->chroma_ac);
        fill_last_byte(f);

    // SOS marker (Start of Scan - Cr component)
    fputc(0xFF, f); fputc(0xDA, f);
        fputc(0, f); fputc(8, f); // length
        fputc(1, f); // number of components
        fputc(3, f); // Cr component ID
        fputc(0x11, f); // Huffman table selection
        fputc(0x00, f); fputc(0x3F, f); fputc(0x00, f);
        write_coefficients(f, data->num_pixel/4, data->dct_cr_quant, &data->chroma_dc, &data->chroma_ac);
        fill_last_byte(f);

    // EOI marker
    fputc(0xFF, f); fputc(0xD9, f);

    fclose(f);
    return 0;
}

// Convert RGB to YCbCr colorspace
int jpeg_rgb_to_ycbcr(jpeg_data* data)
{
    for (int i = 0; i < data->num_pixel; i++)
    {
        data->y[i]  =       0.299    * data->red[i] + 0.587    * data->green[i] + 0.114    * data->blue[i];
        data->cb[i] = 128 - 0.168736 * data->red[i] - 0.331264 * data->green[i] + 0.5      * data->blue[i];
        data->cr[i] = 128 + 0.5      * data->red[i] - 0.418688 * data->green[i] - 0.081312 * data->blue[i];
        
        // Clamp values
        data->y[i] = CLIP(data->y[i], 0, 255);
        data->cb[i] = CLIP(data->cb[i], 0, 255);
        data->cr[i] = CLIP(data->cr[i], 0, 255);
    }
    return 0;
}

// Subsample chroma channels (4:2:0)
void jpeg_subsample_chroma(jpeg_data* data)
{
    for (int h = 0; h < data->height/2; h++)
        for (int w = 0; w < data->width/2; w++)
        {
            int i = 2*h*data->width + 2*w;
            data->cb_sub[h*data->width/2+w] = (data->cb[i] + data->cb[i+1] + data->cb[i+data->width] + data->cb[i+data->width+1]) / 4;
            data->cr_sub[h*data->width/2+w] = (data->cr[i] + data->cr[i+1] + data->cr[i+data->width] + data->cr[i+data->width+1]) / 4;
        }
}

// Set quantization quality
void jpeg_set_quality(int quality)
{
    set_quality_internal(luma_quantizer, quality);
    set_quality_internal(chroma_quantizer, quality);
}

// Initialize DCT lookup table
void jpeg_init_dct_lookup(void)
{
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 8; j++)
            cos_lookup[i][j] = cos((2*i+1)*j*M_PI/16);
    dct_initialized = 1;
}

// Perform DCT transform
void jpeg_dct_transform(jpeg_data* data)
{
    // DCT on Y component
    for (int v = 0; v < data->height/8; v++)
        for (int h = 0; h < data->width/8; h++)
            dct_block(data->width, data->y + v*data->width*8 + h*8, data->dct_y + (v*data->width/8+h)*64);

    // DCT on Cb component
    for (int v = 0; v < data->height/16; v++)
        for (int h = 0; h < data->width/16; h++)
            dct_block(data->width/2, data->cb_sub + v*data->width*4 + h*8, data->dct_cb + (v*data->width/16+h)*64);

    // DCT on Cr component
    for (int v = 0; v < data->height/16; v++)
        for (int h = 0; h < data->width/16; h++)
            dct_block(data->width/2, data->cr_sub + v*data->width*4 + h*8, data->dct_cr + (v*data->width/16+h)*64);
}

// Quantize DCT coefficients
void jpeg_quantize_coefficients(jpeg_data* data)
{
    // Quantize Y
    for (int i = 0; i < data->num_pixel; i++)
    {
        data->dct_y_quant[i] = data->dct_y[i] / luma_quantizer[i%64];
        data->dct_y_quant[i] = CLIP(data->dct_y_quant[i], -2048, 2047);
    }
    
    // Quantize Cb
    for (int i = 0; i < data->num_pixel/4; i++)
    {
        data->dct_cb_quant[i] = data->dct_cb[i] / chroma_quantizer[i%64];
        data->dct_cb_quant[i] = CLIP(data->dct_cb_quant[i], -2048, 2047);
    }
    
    // Quantize Cr
    for (int i = 0; i < data->num_pixel/4; i++)
    {
        data->dct_cr_quant[i] = data->dct_cr[i] / chroma_quantizer[i%64];
        data->dct_cr_quant[i] = CLIP(data->dct_cr_quant[i], -2048, 2047);
    }
}

// Reorder coefficients in zig-zag pattern
void jpeg_zigzag_reorder(jpeg_data* data)
{
    int tmp[64];
    
    // Reorder Y coefficients
    for (int i = 0; i < data->num_pixel; i += 64)
    {
        for (int j = 0; j < 64; j++)
            tmp[j] = data->dct_y_quant[i+j];
        for (int j = 0; j < 64; j++)
            data->dct_y_quant[i+j] = tmp[scan_order[j]];
    }
    
    // Reorder Cb coefficients
    for (int i = 0; i < data->num_pixel/4; i += 64)
    {
        for (int j = 0; j < 64; j++)
            tmp[j] = data->dct_cb_quant[i+j];
        for (int j = 0; j < 64; j++)
            data->dct_cb_quant[i+j] = tmp[scan_order[j]];
    }
    
    // Reorder Cr coefficients
    for (int i = 0; i < data->num_pixel/4; i += 64)
    {
        for (int j = 0; j < 64; j++)
            tmp[j] = data->dct_cr_quant[i+j];
        for (int j = 0; j < 64; j++)
            data->dct_cr_quant[i+j] = tmp[scan_order[j]];
    }
}

// Convert DC coefficients to differential values
void jpeg_diff_dc_coefficients(jpeg_data* data)
{
    // Convert Y DC coefficients
    int last = data->dct_y_quant[0];
    for (int i = 64; i < data->num_pixel; i += 64)
    {
        data->dct_y_quant[i] -= last;
        last += data->dct_y_quant[i];
    }
    
    // Convert Cb DC coefficients
    last = data->dct_cb_quant[0];
    for (int i = 64; i < data->num_pixel/4; i += 64)
    {
        data->dct_cb_quant[i] -= last;
        last += data->dct_cb_quant[i];
    }
    
    // Convert Cr DC coefficients
    last = data->dct_cr_quant[0];
    for (int i = 64; i < data->num_pixel/4; i += 64)
    {
        data->dct_cr_quant[i] -= last;
        last += data->dct_cr_quant[i];
    }
}

// Initialize Huffman tables using standard JPEG tables
void jpeg_init_huffman(jpeg_data* data)
{
    build_standard_huffman_table(&data->luma_dc, std_luma_dc_lens, std_luma_dc_vals, 12);
    build_standard_huffman_table(&data->luma_ac, std_luma_ac_lens, std_luma_ac_vals, 162);
    build_standard_huffman_table(&data->chroma_dc, std_chroma_dc_lens, std_chroma_dc_vals, 12);
    build_standard_huffman_table(&data->chroma_ac, std_chroma_ac_lens, std_chroma_ac_vals, 162);
}

// INTERNAL FUNCTIONS

// Set quantization quality (internal)
static void set_quality_internal(int quantizer[], int quality)
{
    for (int i = 0; i < 64; i++)
        quantizer[i] = CLIP((100-quality)/50.0 * quantizer[i], 1, 255);
}

// DCT transform for 8x8 block
static void dct_block(int gap, int in[], double out[])
{
    double inner_lookup[8][8];
    
    for (int x_t = 0; x_t < 8; x_t++)
        for (int y_f = 0; y_f < 8; y_f++)
        {
            inner_lookup[x_t][y_f] = 0;
            for (int y_t = 0; y_t < 8; y_t++)
                inner_lookup[x_t][y_f] += (in[y_t*gap+x_t] - 128) * cos_lookup[y_t][y_f];
        }

    for (int y_f = 0; y_f < 8; y_f++)
        for (int x_f = 0; x_f < 8; x_f++)
        {
            double freq = 0;
            for (int x_t = 0; x_t < 8; x_t++)
                freq += inner_lookup[x_t][y_f] * cos_lookup[x_t][x_f];

            if (x_f == 0) freq *= M_SQRT1_2;
            if (y_f == 0) freq *= M_SQRT1_2;
            freq /= 4;

            out[y_f*8+x_f] = freq;
        }
}

// Build Huffman codes from standard tables
static void build_standard_huffman_table(huff_code* hc, unsigned char* lens, unsigned char* vals, int num_vals)
{
    // Clear arrays
    for (int i = 0; i < 256; i++) {
        hc->sym_code_len[i] = 0;
        hc->sym_code[i] = 0;
    }
    
    // Copy length frequencies
    for (int i = 0; i < 16; i++) {
        hc->code_len_freq[i+1] = lens[i];
    }
    
    // Assign code lengths to symbols
    int k = 0;
    for (int i = 1; i <= 16; i++) {
        for (int j = 0; j < lens[i-1]; j++) {
            if (k < num_vals) {
                hc->sym_code_len[vals[k]] = i;
                hc->sym_sorted[k] = vals[k];
                k++;
            }
        }
    }
    
    // Generate codes
    int code = 0;
    int si = 1;
    for (int i = 0; i < k; i++) {
        while (hc->sym_code_len[hc->sym_sorted[i]] > si) {
            code <<= 1;
            si++;
        }
        hc->sym_code[hc->sym_sorted[i]] = code;
        code++;
    }
}

// Huffman class calculation
static int huff_class(int value)
{
    value = value < 0 ? -value : value;
    int class = 0;
    while (value > 0)
    {
        value = value >> 1;
        class++;
    }
    return class;
}

// Bit writing functions
static void write_byte(FILE* f, int code_word, int start, int end)
{
    if (start == end) return;

    if (end > 0)
    {
        code_word <<= end;
        code_word &= (1<<start)-1;
        byte_buffer |= code_word;
        bits_written += start-end;
    }
    else
    {
        int part2 = code_word & ((1<<(-end))-1);
        code_word >>= (-end);
        code_word &= (1<<start)-1;
        byte_buffer |= code_word;
        fputc(byte_buffer, f);
        if (byte_buffer == 0xFF)
            fputc(0, f); // byte stuffing
        bits_written = 0;
        byte_buffer = 0;
        write_byte(f, part2, 8, 8+end);
        return;
    }
}

static void write_bits(FILE* f, int code_word, int code_len)
{
    if (code_len == 0) return;
    write_byte(f, code_word, 8-bits_written, 8-bits_written-code_len);
}

static void fill_last_byte(FILE* f)
{
    byte_buffer |= (1<<(8-bits_written))-1;
    fputc(byte_buffer, f);
    byte_buffer = 0;
    bits_written = 0;
}

// Encode DC coefficient
static void encode_dc_value(FILE* f, int dc_val, huff_code* huff)
{
    int class = huff_class(dc_val);
    int class_code = huff->sym_code[class];
    int class_size = huff->sym_code_len[class];
    write_bits(f, class_code, class_size);

    unsigned int id = abs(dc_val);
    if (dc_val < 0) id = ~id;
    write_bits(f, id, class);
}

// Encode AC coefficient
static void encode_ac_value(FILE* f, int ac_val, int num_zeros, huff_code* huff)
{
    int class = huff_class(ac_val);
    int v = ((num_zeros<<4)&0xF0) | (class&0x0F);
    int code = huff->sym_code[v];
    int size = huff->sym_code_len[v];
    write_bits(f, code, size);

    unsigned int id = abs(ac_val);
    if (ac_val < 0) id = ~id;
    write_bits(f, id, class);
}

// Write coefficients for one component
static void write_coefficients(FILE* f, int num_pixel, int dct_quant[], huff_code* huff_dc, huff_code* huff_ac)
{
    int num_zeros = 0;
    int last_nonzero;
    
    for (int i = 0; i < num_pixel; i++)
    {
        if (i%64 == 0)
        {
            encode_dc_value(f, dct_quant[i], huff_dc);
            for (last_nonzero = i+63; last_nonzero > i; last_nonzero--)
                if (dct_quant[last_nonzero] != 0)
                    break;
            continue;
        }
    
        if (i == last_nonzero + 1)
        {
            write_bits(f, huff_ac->sym_code[0x00], huff_ac->sym_code_len[0x00]); // EOB
            i = (i/64+1)*64-1;
            continue;
        }

        if (dct_quant[i] == 0)
        {
            num_zeros++;
            if (num_zeros == 16)
            {
                write_bits(f, huff_ac->sym_code[0xF0], huff_ac->sym_code_len[0xF0]); // ZRL
                num_zeros = 0;
            }
            continue;
        }

        encode_ac_value(f, dct_quant[i], num_zeros, huff_ac);
        num_zeros = 0;
    }
}

// Write DHT header
static void write_dht_header(FILE* f, int code_len_freq[], int sym_sorted[], int tc_th)
{
    int length = 19;
    for (int i = 1; i <= 16; i++)
        length += code_len_freq[i];

    fputc(0xFF, f); fputc(0xC4, f); // DHT marker

    fputc((length>>8)&0xFF, f); fputc(length&0xFF, f); // length

    fputc(tc_th, f); // table class and ID

    for (int i = 1; i <= 16; i++)
        fputc(code_len_freq[i], f); // code lengths

    for (int i = 0; length > 19; i++, length--)
        fputc(sym_sorted[i], f); // symbols
}