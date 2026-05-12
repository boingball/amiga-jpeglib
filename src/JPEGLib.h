#ifndef JPEGLIB_H
#define JPEGLIB_H

#include <stdio.h>

// Huffman coding structure - MUST be defined before jpeg_data
typedef struct __huff_code
{
    int sym_freq[257];     
    int code_len[257];     
    int next[257];         
    int code_len_freq[32]; 
    int sym_sorted[256];   
    int sym_code_len[256]; 
    int sym_code[256];     
} huff_code;

// JPEG data structure
typedef struct __jpeg_data
{
    int width;
    int height;
    int num_pixel;

    // RGB data
    unsigned char* red;
    unsigned char* green;
    unsigned char* blue;

    // YCbCr data
    int* y;
    int* cb;
    int* cr;

    // Sub-sampled chroma
    int* cb_sub;
    int* cr_sub;

    // DCT coefficients
    double* dct_y;
    double* dct_cb;
    double* dct_cr;

    // Quantized DCT coefficients
    int* dct_y_quant;
    int* dct_cb_quant;
    int* dct_cr_quant;

    // Huffman tables
    huff_code luma_dc;
    huff_code luma_ac;
    huff_code chroma_dc;
    huff_code chroma_ac;
} jpeg_data;

// Public API functions
int jpeg_alloc_data(jpeg_data* data, int width, int height);
void jpeg_free_data(jpeg_data* data);
int jpeg_encode_rgb_to_file(jpeg_data* data, const char* filename, int quality);
int jpeg_rgb_to_ycbcr(jpeg_data* data);
void jpeg_subsample_chroma(jpeg_data* data);
void jpeg_set_quality(int quality);

// Advanced functions for custom processing
void jpeg_init_dct_lookup(void);
void jpeg_dct_transform(jpeg_data* data);
void jpeg_quantize_coefficients(jpeg_data* data);
void jpeg_zigzag_reorder(jpeg_data* data);
void jpeg_diff_dc_coefficients(jpeg_data* data);
void jpeg_init_huffman(jpeg_data* data);

#endif // JPEGLIB_H