/* Example usage of JPEGLib
   Demonstrates how to use the JPEG encoding library
*/

#include "JPEGLib.h"
#include <stdio.h>
#include <stdlib.h>

// Function to create a simple test pattern
void create_test_pattern(jpeg_data* data, int orig_width, int orig_height)
{
    for (int y = 0; y < orig_height; y++) {
        for (int x = 0; x < orig_width; x++) {
            int idx = y * data->width + x;
            
            // Create a simple gradient pattern
            data->red[idx] = (x * 255) / orig_width;
            data->green[idx] = (y * 255) / orig_height;
            data->blue[idx] = ((x + y) * 255) / (orig_width + orig_height);
        }
    }
}

// Function to load RGB data from your own format
int load_my_image_format(const char* filename, jpeg_data* data, int* orig_width, int* orig_height)
{
    // This is where you would load your image data
    // For this example, we'll create a test pattern
    
    *orig_width = 320;
    *orig_height = 240;
    
    // Allocate JPEG data structure
    if (jpeg_alloc_data(data, *orig_width, *orig_height) != 0) {
        printf("Failed to allocate JPEG data\n");
        return -1;
    }
    
    // Create test pattern
    create_test_pattern(data, *orig_width, *orig_height);
    
    printf("Test image created: %dx%d\n", *orig_width, *orig_height);
    return 0;
}

int main(int argc, char* argv[])
{
    jpeg_data data;
    int orig_width, orig_height;
    int quality = 85;
    
    if (argc < 3) {
        printf("Usage: %s <input> <output.jpg> [quality]\n", argv[0]);
        printf("Example: %s test.dat output.jpg 90\n", argv[0]);
        return 1;
    }
    
    if (argc >= 4) {
        quality = atoi(argv[3]);
        if (quality < 1 || quality > 100) {
            printf("Quality must be between 1 and 100\n");
            return 1;
        }
    }
    
    printf("JPEG Library Example\n");
    printf("Input: %s\n", argv[1]);
    printf("Output: %s\n", argv[2]);
    printf("Quality: %d\n", quality);
    
    // Initialize data structure
    memset(&data, 0, sizeof(jpeg_data));
    
    // Load your image data (replace this with your own loading function)
    if (load_my_image_format(argv[1], &data, &orig_width, &orig_height) != 0) {
        printf("Failed to load image\n");
        return 1;
    }
    
    // Encode to JPEG
    printf("Encoding to JPEG...\n");
    if (jpeg_encode_rgb_to_file(&data, argv[2], quality) != 0) {
        printf("Failed to encode JPEG\n");
        jpeg_free_data(&data);
        return 1;
    }
    
    printf("JPEG encoding completed successfully!\n");
    
    // Cleanup
    jpeg_free_data(&data);
    
    return 0;
}