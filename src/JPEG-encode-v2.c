/* Amiga JPEG Encoder - Converts IFF/ILBM files to baseline JPEG
   Now using JPEGLib for all JPEG encoding functionality
   Compile with: m68k-amigaos-gcc -o jpeg-encode jpeg-encode-new.c JPEGLib.c -lamiga -lm
*/

#include "JPEGLib.h"
#include <proto/exec.h>
#include <proto/dos.h>
#include <graphics/gfx.h>
#include <graphics/modeid.h>
#include <workbench/startup.h>

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#define MAX(a,b)  (((a)>(b))?(a):(b))
#define MIN(a,b)  (((a)<(b))?(a):(b))
#define CLIP(n, min, max) MIN((MAX((n),(min))), (max))

// IFF chunk IDs
#define ID_FORM 0x464F524D  // 'FORM' 
#define ID_ILBM 0x494C424D  // 'ILBM'
#define ID_BMHD 0x424D4844  // 'BMHD'
#define ID_CMAP 0x434D4150  // 'CMAP'
#define ID_BODY 0x424F4459  // 'BODY'
#define ID_CAMG 0x43414D47  // 'CAMG'

// HAM pixel types
#define HAM_SET     0
#define HAM_MODIFY_B 1
#define HAM_MODIFY_R 2
#define HAM_MODIFY_G 3

// Byte order conversion functions
static inline ULONG ntohl(ULONG x) {
    return x;
}

static inline UWORD ntohs(UWORD x) {
    return x;
}

// Amiga argument parsing
#define TEMPLATE "INPUT/A,OUTPUT/A,QUALITY/N/K"

struct Options {
    STRPTR input;
    STRPTR output;
    LONG *quality;
};

// Stack cookie
static const char __attribute__((used)) min_stack[] = "$STACK:65536";

// IFF structures
struct IFFHeader {
    ULONG id;
    ULONG size;
    ULONG type;
};

struct IFFChunk {
    ULONG id;
    ULONG size;
};

struct BMHDChunk {
    UWORD w, h;
    WORD x, y;
    UBYTE nPlanes;
    UBYTE masking;
    UBYTE compression;
    UBYTE pad1;
    UWORD transparentColor;
    UBYTE xAspect, yAspect;
    WORD pageWidth, pageHeight;
};

// Function prototypes
int load_iff_to_rgb(const char *filename, jpeg_data* data);
LONG decompress_rle(UBYTE *src, UBYTE *dest, LONG src_len, LONG dest_len);
UWORD get_pixel_from_planes_fixed(UBYTE **planes, int plane_count, int bytes_per_row, int x, int y, int colors);
void decode_ham_pixels(UBYTE **planes, int plane_count, int bytes_per_row, int width, int height, 
                      UBYTE *colormap, int colors, ULONG camg_mode, jpeg_data* data, int orig_width, int orig_height);
BOOL parse_arguments(LONG *args, struct Options *opts);

// RLE decompression for IFF BODY data
LONG decompress_rle(UBYTE *src, UBYTE *dest, LONG src_len, LONG dest_len)
{
    LONG src_pos = 0;
    LONG dest_pos = 0;
    int safety_counter = 0;
    
    while (src_pos < src_len && dest_pos < dest_len && safety_counter < 1000) {
        safety_counter++;
        
        BYTE count = (BYTE)src[src_pos++];
        
        if (count >= 0) {
            count++;
            while (count-- && src_pos < src_len && dest_pos < dest_len) {
                dest[dest_pos++] = src[src_pos++];
            }
        } else if (count != -128) {
            count = -count + 1;
            if (src_pos < src_len) {
                UBYTE repeat_byte = src[src_pos++];
                while (count-- && dest_pos < dest_len) {
                    dest[dest_pos++] = repeat_byte;
                }
            }
        }
    }
    
    return dest_pos;
}

// Read pixel index from decompressed planar data
UWORD get_pixel_from_planes_fixed(UBYTE **planes, int plane_count, int bytes_per_row, int x, int y, int colors)
{
    UWORD result = 0;
    int byte_offset = y * bytes_per_row + (x >> 3);
    int bit_mask = 0x80 >> (x & 7);
    
    int max_planes = (colors > 0) ? (int)ceil(log2(colors)) : 1;
    for (int plane = 0; plane < MIN(plane_count, max_planes); plane++) {
        if (planes[plane] && byte_offset < bytes_per_row * y + bytes_per_row) {
            UBYTE byte_val = planes[plane][byte_offset];
            BOOL bit_set = (byte_val & bit_mask) != 0;
            
            if (bit_set) {
                result |= (1 << plane);
            }
        }
    }
    
    return result;
}

// HAM pixel decoder
void decode_ham_pixels(UBYTE **planes, int plane_count, int bytes_per_row, int width, int height, 
                      UBYTE *colormap, int colors, ULONG camg_mode, jpeg_data* data, int orig_width, int orig_height)
{
    printf("Decoding HAM pixels...\n");
    
    BOOL is_ham = (camg_mode & HAM_KEY) != 0;
    BOOL is_ham8 = (plane_count == 8) && is_ham;
    BOOL is_ham6 = (plane_count == 6) && is_ham;
    
    if (!is_ham6 && !is_ham8) {
        printf("ERROR: Not a HAM6 or HAM8 mode!\n");
        return;
    }
    
    printf("Detected %s mode\n", is_ham8 ? "HAM8" : "HAM6");
    
    int data_bits = is_ham8 ? 6 : 4;
    int data_mask = (1 << data_bits) - 1;
    int control_shift = data_bits;
    
    UBYTE hold_r = 0, hold_g = 0, hold_b = 0;
    
    for (int y = 0; y < height; y++) {
        hold_r = hold_g = hold_b = 0;
        
        for (int x = 0; x < width; x++) {
            UWORD pixel = get_pixel_from_planes_fixed(planes, plane_count, bytes_per_row, x, y, 1 << plane_count);
            
            int control = (pixel >> control_shift) & 0x03;
            int data_val = pixel & data_mask;
            
            UBYTE r, g, b;
            
            switch (control) {
                case HAM_SET:
                    if (data_val < colors) {
                        r = hold_r = colormap[data_val * 3 + 0];
                        g = hold_g = colormap[data_val * 3 + 1]; 
                        b = hold_b = colormap[data_val * 3 + 2];
                    } else {
                        r = hold_r = g = hold_g = b = hold_b = 0;
                    }
                    break;
                    
                case HAM_MODIFY_B:
                    if (is_ham8) {
                        b = hold_b = (data_val << 2) | (data_val >> 4);
                    } else {
                        b = hold_b = (data_val << 4) | data_val;
                    }
                    r = hold_r;
                    g = hold_g;
                    break;
                    
                case HAM_MODIFY_R:
                    if (is_ham8) {
                        r = hold_r = (data_val << 2) | (data_val >> 4);
                    } else {
                        r = hold_r = (data_val << 4) | data_val;
                    }
                    g = hold_g;
                    b = hold_b;
                    break;
                    
                case HAM_MODIFY_G:
                    if (is_ham8) {
                        g = hold_g = (data_val << 2) | (data_val >> 4);
                    } else {
                        g = hold_g = (data_val << 4) | data_val;
                    }
                    r = hold_r;
                    b = hold_b;
                    break;
            }
            
            if (x < orig_width && y < orig_height) {
                int idx = y * data->width + x;
                data->red[idx] = r;
                data->green[idx] = g;
                data->blue[idx] = b;
            }
        }
    }
    
    printf("HAM decoding completed\n");
}

// Load IFF file and convert to RGB
int load_iff_to_rgb(const char *filename, jpeg_data* data)
{
    FILE *file;
    struct IFFHeader header;
    struct IFFChunk chunk;
    struct BMHDChunk bmhd;
    UBYTE *colormap = NULL;
    UBYTE *body_data = NULL;
    UBYTE **planes = NULL;
    ULONG body_size = 0;
    ULONG camg_mode = 0;
    int colors = 0;
    int orig_width, orig_height;
    int bytes_per_row;
    
    printf("Loading IFF file: %s\n", filename);
    
    file = fopen(filename, "rb");
    if (!file) {
        printf("Cannot open file: %s\n", filename);
        return -1;
    }
    
    // Read IFF header
    if (fread(&header, sizeof(header), 1, file) != 1) {
        printf("Cannot read IFF header\n");
        fclose(file);
        return -1;
    }
    
    header.id = ntohl(header.id);
    header.size = ntohl(header.size);
    header.type = ntohl(header.type);
    
    if (header.id != ID_FORM || header.type != ID_ILBM) {
        printf("Not a valid ILBM file\n");
        fclose(file);
        return -1;
    }
    
    printf("Valid ILBM file detected\n");
    
    // Read chunks
    while (fread(&chunk, sizeof(chunk), 1, file) == 1) {
        chunk.id = ntohl(chunk.id);
        chunk.size = ntohl(chunk.size);
        
        printf("Found chunk: %.4s, size: %lu\n", (char*)&chunk.id, chunk.size);
        
        switch (chunk.id) {
            case ID_BMHD:
                if (fread(&bmhd, sizeof(bmhd), 1, file) != 1) {
                    printf("Cannot read BMHD chunk\n");
                    goto cleanup;
                }
                bmhd.w = ntohs(bmhd.w);
                bmhd.h = ntohs(bmhd.h);
                bmhd.x = ntohs(bmhd.x);
                bmhd.y = ntohs(bmhd.y);
                bmhd.transparentColor = ntohs(bmhd.transparentColor);
                bmhd.pageWidth = ntohs(bmhd.pageWidth);
                bmhd.pageHeight = ntohs(bmhd.pageHeight);
                
                printf("Image: %dx%d, %d planes, compression: %d\n", 
                       bmhd.w, bmhd.h, bmhd.nPlanes, bmhd.compression);
                break;
                
            case ID_CMAP:
                colors = chunk.size / 3;
                colormap = AllocVec(chunk.size, MEMF_ANY);
                if (!colormap || fread(colormap, chunk.size, 1, file) != 1) {
                    printf("Cannot read colormap\n");
                    goto cleanup;
                }
                printf("Colormap loaded: %d colors\n", colors);
                break;

            case ID_CAMG:
                if (chunk.size >= 4) {
                    if (fread(&camg_mode, 4, 1, file) != 1) {
                        printf("Cannot read CAMG chunk\n");
                        goto cleanup;
                    }
                    camg_mode = ntohl(camg_mode);
                    printf("CAMG viewport mode: 0x%08lX", camg_mode);
                    if (camg_mode & HAM_KEY) {
                        printf(" (HAM mode detected!)");
                    }
                    if (camg_mode & EXTRA_HALFBRITE) {
                        printf(" (Extra Halfbrite)");
                    }
                    printf("\n");
                } else {
                    fseek(file, chunk.size + (chunk.size & 1), SEEK_CUR);
                }
                break;

            case ID_BODY:
                body_size = chunk.size;
                body_data = AllocVec(body_size, MEMF_ANY);
                if (!body_data || fread(body_data, body_size, 1, file) != 1) {
                    printf("Cannot read BODY chunk\n");
                    goto cleanup;
                }
                printf("BODY chunk loaded: %lu bytes\n", body_size);
                break;
                
            default:
                fseek(file, chunk.size + (chunk.size & 1), SEEK_CUR);
                break;
        }
    }
    
    fclose(file);
    file = NULL;
    
    if (!body_data) {
        printf("Missing BODY chunk\n");
        goto cleanup;
    }
    if (!colormap && bmhd.nPlanes <= 8) {
        printf("Missing CMAP chunk for <=8 bitplanes\n");
        goto cleanup;
    }
    
    orig_width = bmhd.w;
    orig_height = bmhd.h;
    
    // Allocate JPEG data structure
    if (jpeg_alloc_data(data, orig_width, orig_height) != 0) {
        printf("Failed to allocate JPEG data\n");
        goto cleanup;
    }
    
    printf("Dimensions: %dx%d -> %dx%d (padded)\n", 
           orig_width, orig_height, data->width, data->height);
    
    // Calculate bytes per row for IFF format
    bytes_per_row = ((orig_width + 15) / 16) * 2;  // Word-aligned
    LONG plane_size = bytes_per_row * orig_height;
    
    printf("Bytes per row: %d, plane size: %ld\n", bytes_per_row, plane_size);
    
    // Allocate plane buffers
    planes = AllocVec(bmhd.nPlanes * sizeof(UBYTE*), MEMF_CLEAR);
    if (!planes) {
        printf("Cannot allocate plane pointers\n");
        goto cleanup;
    }
    
    for (int i = 0; i < bmhd.nPlanes; i++) {
        planes[i] = AllocVec(plane_size, MEMF_ANY);
        if (!planes[i]) {
            printf("Cannot allocate plane %d\n", i);
            goto cleanup;
        }
    }
    
    // Decompress or copy BODY data to planes
    if (bmhd.compression == 1) {
        printf("Decompressing RLE data...\n");
        LONG src_pos = 0;

        for (int row = 0; row < orig_height; row++) {
            for (int plane = 0; plane < bmhd.nPlanes; plane++) {
                LONG dest_offset = row * bytes_per_row;
                UBYTE *dest = planes[plane] + dest_offset;

                LONG bytes_written = 0;
                while (bytes_written < bytes_per_row && src_pos < body_size) {
                    BYTE count = (BYTE)body_data[src_pos++];

                    if (count >= 0) {
                        count++;
                        for (int i = 0; i < count && src_pos < body_size && bytes_written < bytes_per_row; i++) {
                            dest[bytes_written++] = body_data[src_pos++];
                        }
                    } else if (count != -128) {
                        count = -count + 1;
                        if (src_pos < body_size) {
                            UBYTE val = body_data[src_pos++];
                            for (int i = 0; i < count && bytes_written < bytes_per_row; i++) {
                                dest[bytes_written++] = val;
                            }
                        }
                    }
                }

                while (bytes_written < bytes_per_row) {
                    dest[bytes_written++] = 0;
                }
            }
        }
    } else {
        printf("Copying uncompressed BODY data...\n");
        LONG src_pos = 0;
        for (int row = 0; row < orig_height; row++) {
            for (int plane = 0; plane < bmhd.nPlanes; plane++) {
                LONG dest_offset = row * bytes_per_row;
                if (src_pos + bytes_per_row <= body_size) {
                    memcpy(planes[plane] + dest_offset, body_data + src_pos, bytes_per_row);
                    src_pos += bytes_per_row;
                }
            }
        }
    }
    
    // Check if this is a HAM mode image and process accordingly
    BOOL is_ham = (camg_mode & HAM_KEY) != 0;
    BOOL is_ham6 = is_ham && (bmhd.nPlanes == 6);
    BOOL is_ham8 = is_ham && (bmhd.nPlanes == 8);
    
    if (is_ham6 || is_ham8) {
        printf("Processing %s image...\n", is_ham8 ? "HAM8" : "HAM6");
        
        // Use HAM decoder for HAM images
        decode_ham_pixels(planes, bmhd.nPlanes, bytes_per_row, orig_width, orig_height,
                         colormap, colors, camg_mode, data, orig_width, orig_height);
        
        // Fill padding areas with black
        for (int y = 0; y < data->height; y++) {
            for (int x = 0; x < data->width; x++) {
                if (x >= orig_width || y >= orig_height) {
                    int idx = y * data->width + x;
                    data->red[idx] = 0;
                    data->green[idx] = 0;
                    data->blue[idx] = 0;
                }
            }
        }
        
    } else {
        // Convert pixels to RGB for non-HAM modes
        printf("Converting pixels to RGB (non-HAM mode)...\n");
        
        for (int y = 0; y < data->height; y++) {
            for (int x = 0; x < data->width; x++) {
                int idx = y * data->width + x;
                UBYTE r, g, b;
                
                if (x < orig_width && y < orig_height) {
                    if (bmhd.nPlanes == 24) {
                        // 24-bit ILBM
                        UBYTE r_val = 0, g_val = 0, b_val = 0;
                        for (int bit = 0; bit < 8; bit++) {
                            UBYTE r_plane = planes[bit][y * bytes_per_row + (x / 8)];
                            UBYTE g_plane = planes[bit + 8][y * bytes_per_row + (x / 8)];
                            UBYTE b_plane = planes[bit + 16][y * bytes_per_row + (x / 8)];

                            int mask = 1 << (7 - (x % 8));
                            if (r_plane & mask) r_val |= (1 << (7 - bit));
                            if (g_plane & mask) g_val |= (1 << (7 - bit));
                            if (b_plane & mask) b_val |= (1 << (7 - bit));
                        }
                        r = r_val;
                        g = g_val;
                        b = b_val;
                    } else {
                        // <=8-bit CLUT image (including EHB)
                        UWORD pixel = get_pixel_from_planes_fixed(planes, bmhd.nPlanes, bytes_per_row, x, y, colors);
                        
                        // Handle Extra Halfbrite (EHB) mode
                        if ((camg_mode & EXTRA_HALFBRITE) && bmhd.nPlanes == 6) {
                            if (pixel >= 32) {
                                int base_color = pixel - 32;
                                if (base_color < colors) {
                                    r = colormap[base_color * 3 + 0] >> 1;
                                    g = colormap[base_color * 3 + 1] >> 1;
                                    b = colormap[base_color * 3 + 2] >> 1;
                                } else {
                                    r = g = b = 0;
                                }
                            } else {
                                if (pixel < colors) {
                                    r = colormap[pixel * 3 + 0];
                                    g = colormap[pixel * 3 + 1];
                                    b = colormap[pixel * 3 + 2];
                                } else {
                                    r = g = b = 0;
                                }
                            }
                        } else {
                            // Normal palette lookup
                            if (pixel < colors) {
                                r = colormap[pixel * 3 + 0];
                                g = colormap[pixel * 3 + 1];
                                b = colormap[pixel * 3 + 2];
                            } else {
                                r = g = b = 0;
                            }
                        }
                    }
                } else {
                    r = g = b = 0;  // Padding area
                }

                data->red[idx] = r;
                data->green[idx] = g;
                data->blue[idx] = b;
            }
        }
    }
    
    // Cleanup
    if (colormap) FreeVec(colormap);
    if (body_data) FreeVec(body_data);
    if (planes) {
        for (int i = 0; i < bmhd.nPlanes; i++) {
            if (planes[i]) FreeVec(planes[i]);
        }
        FreeVec(planes);
    }
    
    printf("IFF file loaded successfully!\n");
    return 0;
    
cleanup:
    if (file) fclose(file);
    if (colormap) FreeVec(colormap);
    if (body_data) FreeVec(body_data);
    if (planes) {
        for (int i = 0; i < bmhd.nPlanes; i++) {
            if (planes[i]) FreeVec(planes[i]);
        }
        FreeVec(planes);
    }
    return -1;
}

// Parse command line arguments
BOOL parse_arguments(LONG *args, struct Options *opts)
{
    opts->input = (STRPTR)args[0];
    opts->output = (STRPTR)args[1];
    opts->quality = (LONG *)args[2];
    return TRUE;
}

// Main function
int main(void)
{
    LONG args[3] = {0};
    struct Options opts = {0};
    struct RDArgs *rdargs = NULL;
    int quality = 85; // default quality

    printf("Amiga JPEG Encoder (using JPEGLib) - HAM6/HAM8/EHB support\n");

    rdargs = ReadArgs(TEMPLATE, args, NULL);
    if (!rdargs) {
        PrintFault(IoErr(), "Error parsing arguments");
        printf("Usage: jpeg-encode <input.iff> <output.jpg> [QUALITY <1-100>]\n");
        printf("Example: jpeg-encode RAM:Circles.iff RAM:Circles.jpg QUALITY 85\n");
        printf("Supports: 8-bit palette, 24-bit RGB, HAM6, HAM8, and EHB modes\n");
        return RETURN_ERROR;
    }

    if (!parse_arguments(args, &opts)) {
        FreeArgs(rdargs);
        return RETURN_ERROR;
    }

    if (!opts.input || !opts.output) {
        printf("ERROR: Both input and output files must be specified\n");
        printf("Usage: jpeg-encode <input.iff> <output.jpg> [QUALITY <1-100>]\n");
        FreeArgs(rdargs);
        return RETURN_ERROR;
    }

    if (opts.quality) {
        quality = *opts.quality;
        if (quality < 1 || quality > 100) {
            printf("Quality must be between 1 and 100\n");
            FreeArgs(rdargs);
            return RETURN_ERROR;
        }
    }

    printf("Input file: %s\n", opts.input);
    printf("Output file: %s\n", opts.output);
    printf("Quality: %d\n", quality);
    
    // Check if input file exists
    BPTR lock = Lock(opts.input, ACCESS_READ);
    if (!lock) {
        printf("ERROR: Cannot access input file: %s\n", opts.input);
        FreeArgs(rdargs);
        return RETURN_ERROR;
    }
    UnLock(lock);
    printf("Input file found and accessible\n");

    jpeg_data data;
    memset(&data, 0, sizeof(data));

    printf("Loading IFF file...\n");
    // Load IFF file and convert to RGB
    if (load_iff_to_rgb((const char *)opts.input, &data) != 0) {
        printf("Failed to load IFF file\n");
        FreeArgs(rdargs);
        return RETURN_ERROR;
    }
    printf("IFF file loaded successfully\n");

    printf("Encoding to JPEG...\n");
    // Encode to JPEG using the library
    if (jpeg_encode_rgb_to_file(&data, (const char *)opts.output, quality) != 0) {
        printf("Failed to encode JPEG\n");
        jpeg_free_data(&data);
        FreeArgs(rdargs);
        return RETURN_ERROR;
    }

    printf("Cleaning up memory...\n");
    // Cleanup
    jpeg_free_data(&data);
    FreeArgs(rdargs);

    printf("Conversion completed successfully!\n");
    return RETURN_OK;
}