#include "Global.h"
#include <stdio.h>
#include <stdlib.h>
#include "png.h"
#include "jpeglib.h"

typedef struct
{
    JSAMPROW row_pointer[1]; /* 指向扫描线的指针 */
} my_image;

extern int G_wifistates;
/***************************************************
函数名称：Picture_pthread
输入参数：
返 回 值:
功能描述: 处理图片线程
***************************************************/
void *Picture_pthread(void *arg)
{
}

/***************************************************
函数名称：Picture_pthread
输入参数：
返 回 值:
功能描述: 处理图片函数
***************************************************/
void *Picture_pthread_Upload()
{

    // 第一步:点击”创建文件”
    // 其中的指令是	twfile "sd0/a.jpg",825\xff\xff\xff
    // 等待串口屏返回 fe ff ff ff
    // 第二步:点击发送参数
    // 具体的参数是:	3a a1 bb 44 7f ff fe 00 00 00 39 03
    char Lo_send[256];
    memset(Lo_send, 0, 256);
    FILE *fd;
    struct stat file_stat;
    char file_name[256] = {0};
    memset(file_name, 0, 256);

#if MAIN_VERSION == MKS_VERSION
    sprintf(file_name, "%s/%s", "/home/mks/printer_data/gcodes/USB/.thumbs/", G_usbnameset.usb_info[G_usbnameset.sum].name);
#else
    sprintf(file_name, "%s/%s", "/home/prz/printer_data/gcodes/USB/.thumbs/", G_usbnameset.usb_info[G_usbnameset.sum].name);
#endif

    fd = fopen(file_name, "r"); // 打开文件
    if (fd == NULL)
    {
        printf("Open file failed : %s\n", strerror(errno));
    }
    else
    {

        fseek(fd, 0, SEEK_END);
        long int file_size = ftell(fd);
        // printf("file_size : %d \n",file_size);
        fseek(fd, 0, SEEK_SET);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "twfile \"%s\",%d", file_name, file_size);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    }
}

// 旋转180度
int Rotate180(unsigned char *src, unsigned char *dst, int srcW, int srcH, int channel)
{
    int mSize = srcW * srcH * channel;
    int i, j, k;

    for (i = 0; i < srcH; i++)
    {
        for (j = 0; j < srcW; j++)
        {
            for (k = 0; k < channel; k++)
            {
                // 计算旋转后的位置
                int newIndex = (srcH - 1 - i) * srcW * channel + (srcW - 1 - j) * channel + k;
                dst[newIndex] = src[i * srcW * channel + j * channel + k];
            }
        }
    }

    return 0;
}

// 读取JPEG文件并旋转180度
int rotate_jpg_180(const char *input_file)
{
    char temp_file[256]; // Temporary file name
    snprintf(temp_file, sizeof(temp_file), "%s.tmp", input_file);

    // Set up libjpeg structures
    struct jpeg_decompress_struct cinfo;
    struct jpeg_error_mgr jerr;
    cinfo.err = jpeg_std_error(&jerr);

    // Open the input file
    FILE *inFile = fopen(input_file, "rb");
    if (!inFile)
    {
        fprintf(stderr, "Error opening input JPEG file\n");
        return -1;
    }

    // Initialize decompression
    jpeg_create_decompress(&cinfo);
    jpeg_stdio_src(&cinfo, inFile);

    // Read header
    jpeg_read_header(&cinfo, TRUE);

    // Start decompression
    jpeg_start_decompress(&cinfo);

    // Get image dimensions and color space
    int width = cinfo.output_width;
    int height = cinfo.output_height;
    int channels = cinfo.out_color_space == JCS_RGB ? 3 : 1; // RGB or Grayscale

    // Allocate memory for the image data
    unsigned char *image_data = (unsigned char *)malloc(width * height * channels);
    if (!image_data)
    {
        fprintf(stderr, "Memory allocation failed\n");
        return -1;
    }

    // Allocate memory for the rotated image data
    unsigned char *rotated_image_data = (unsigned char *)malloc(width * height * channels);
    if (!rotated_image_data)
    {
        free(image_data);
        fprintf(stderr, "Memory allocation failed\n");
        return -1;
    }

    // Read the image data
    while (cinfo.output_scanline < cinfo.output_height)
    {
        JSAMPROW row_pointer = image_data + cinfo.output_scanline * width * channels;
        jpeg_read_scanlines(&cinfo, &row_pointer, 1);
    }

    // Perform the 180-degree rotation
    Rotate180(image_data, rotated_image_data, width, height, channels);

    // Finish decompression
    jpeg_finish_decompress(&cinfo);

    // Destroy decompression object
    jpeg_destroy_decompress(&cinfo);

    // Close the input file
    fclose(inFile);

    // Set up libjpeg structures for writing
    struct jpeg_compress_struct cinfo_out;
    struct jpeg_error_mgr jerr_out;
    cinfo_out.err = jpeg_std_error(&jerr_out);

    // Open the temporary output file
    FILE *outFile = fopen(temp_file, "wb");
    if (!outFile)
    {
        fprintf(stderr, "Error opening temporary output JPEG file\n");
        free(rotated_image_data);
        free(image_data);
        return -1;
    }

    // Initialize compression
    jpeg_create_compress(&cinfo_out);
    jpeg_stdio_dest(&cinfo_out, outFile);

    // Set image dimensions and color space
    cinfo_out.image_width = width;
    cinfo_out.image_height = height;
    cinfo_out.input_components = channels;
    cinfo_out.in_color_space = cinfo.out_color_space;

    // Set compression parameters
    jpeg_set_defaults(&cinfo_out);
    jpeg_set_quality(&cinfo_out, 75, TRUE);

    // Start compression
    jpeg_start_compress(&cinfo_out, TRUE);

    // Write the rotated image data
    while (cinfo_out.next_scanline < cinfo_out.image_height)
    {
        JSAMPROW row_pointer = rotated_image_data + cinfo_out.next_scanline * width * channels;
        jpeg_write_scanlines(&cinfo_out, &row_pointer, 1);
    }

    // Finish compression
    jpeg_finish_compress(&cinfo_out);

    // Destroy compression object
    jpeg_destroy_compress(&cinfo_out);

    // Close the temporary output file
    fclose(outFile);

    // Rename the temporary file to the original file name
    if (rename(temp_file, input_file) != 0)
    {
        fprintf(stderr, "Error renaming temporary file to original file name\n");
        free(rotated_image_data);
        free(image_data);
        return -1;
    }

    // Free allocated memory
    free(rotated_image_data);
    free(image_data);

    return 0;
}

int png_to_jpg(const char *png_file, const char *jpg_file)
{
    // Open the PNG file
    FILE *png_fp = fopen(png_file, "rb");
    if (!png_fp)
    {
        fprintf(stderr, "Error opening PNG file\n");
        return -1;
    }

    // Initialize PNG structures
    png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png_ptr)
    {
        fclose(png_fp);
        fprintf(stderr, "Error creating PNG read struct\n");
        return -1;
    }

    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr)
    {
        png_destroy_read_struct(&png_ptr, (png_infopp)NULL, (png_infopp)NULL);
        fclose(png_fp);
        fprintf(stderr, "Error creating PNG info struct\n");
        return -1;
    }
    fseek(png_fp, 0, SEEK_END);
    if (ftell(png_fp) == 0)
    {
        return 0;
    }
    fseek(png_fp, 0, SEEK_SET);

    png_init_io(png_ptr, png_fp);
    png_read_info(png_ptr, info_ptr);

    // Get image info
    int width = png_get_image_width(png_ptr, info_ptr);
    int height = png_get_image_height(png_ptr, info_ptr);
    png_byte color_type = png_get_color_type(png_ptr, info_ptr);
    png_byte bit_depth = png_get_bit_depth(png_ptr, info_ptr);

    // Set up libjpeg structures
    struct jpeg_compress_struct cinfo;
    struct jpeg_error_mgr jerr;
    cinfo.err = jpeg_std_error(&jerr);
    jpeg_create_compress(&cinfo);

    FILE *jpg_fp = fopen(jpg_file, "wb");
    if (!jpg_fp)
    {
        fprintf(stderr, "Error opening JPEG file\n");
        return -1;
    }

    jpeg_stdio_dest(&cinfo, jpg_fp);
    cinfo.image_width = width;
    cinfo.image_height = height;
    cinfo.input_components = 3;
    cinfo.in_color_space = JCS_RGB;
    jpeg_set_defaults(&cinfo);
    jpeg_set_quality(&cinfo, 75, TRUE);

    jpeg_start_compress(&cinfo, TRUE);

    // Read PNG data row by row and write to JPEG
    png_bytep row_pointers[height];
    for (int y = 0; y < height; y++)
    {
        row_pointers[y] = (png_byte *)malloc(png_get_rowbytes(png_ptr, info_ptr));
    }

    png_read_image(png_ptr, row_pointers);

    while (cinfo.next_scanline < cinfo.image_height)
    {
        jpeg_write_scanlines(&cinfo, row_pointers + cinfo.next_scanline, 1);
    }

    jpeg_finish_compress(&cinfo);
    jpeg_destroy_compress(&cinfo);

    // Cleanup
    for (int y = 0; y < height; y++)
    {
        free(row_pointers[y]);
    }

    png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
    fclose(png_fp);
    fclose(jpg_fp);

    rotate_jpg_180(jpg_file);

    return 0;
}
// int png_to_jpg(const char *png_file, const char *jpg_file)
// {
//     // Open the PNG file
//     FILE *png_fp = fopen(png_file, "rb");
//     if (!png_fp)
//     {
//         fprintf(stderr, "Error opening PNG file\n");
//         return -1;
//     }

//     // Initialize PNG structures
//     png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
//     if (!png_ptr)
//     {
//         fclose(png_fp);
//         fprintf(stderr, "Error creating PNG read struct\n");
//         return -1;
//     }

//     png_infop info_ptr = png_create_info_struct(png_ptr);
//     if (!info_ptr)
//     {
//         png_destroy_read_struct(&png_ptr, (png_infopp)NULL, (png_infopp)NULL);
//         fclose(png_fp);
//         fprintf(stderr, "Error creating PNG info struct\n");
//         return -1;
//     }

//     // Check if the file is empty
//     fseek(png_fp, 0, SEEK_END);
//     if (ftell(png_fp) == 0)
//     {
//         return 0;
//     }
//     fseek(png_fp, 0, SEEK_SET);

//     // Set up PNG read interface
//     png_init_io(png_ptr, png_fp);
//     png_read_info(png_ptr, info_ptr);

//     // Get image info
//     int width = png_get_image_width(png_ptr, info_ptr);
//     int height = png_get_image_height(png_ptr, info_ptr);
//     png_byte color_type = png_get_color_type(png_ptr, info_ptr);
//     png_byte bit_depth = png_get_bit_depth(png_ptr, info_ptr);

//     // Ensure the image is RGB or convert it to RGB
//     if (color_type == PNG_COLOR_TYPE_PALETTE)
//     {
//         png_set_palette_to_rgb(png_ptr);
//     }
//     else if (color_type == PNG_COLOR_TYPE_GRAY && bit_depth < 8)
//     {
//         png_set_expand_gray_1_2_4_to_8(png_ptr);
//     }
//     else if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS))
//     {
//         png_set_tRNS_to_alpha(png_ptr);
//     }
//     else if (color_type == PNG_COLOR_TYPE_GRAY_ALPHA)
//     {
//         png_set_gray_to_rgb(png_ptr);
//     }
//     else if (color_type == PNG_COLOR_TYPE_RGBA)
//     {
//         png_set_filler(png_ptr, 0xFF, PNG_FILLER_AFTER);
//     }

//     // Set up libjpeg structures
//     struct jpeg_compress_struct cinfo;
//     struct jpeg_error_mgr jerr;
//     cinfo.err = jpeg_std_error(&jerr);
//     jpeg_create_compress(&cinfo);

//     // Open the JPEG file
//     FILE *jpg_fp = fopen(jpg_file, "wb");
//     if (!jpg_fp)
//     {
//         fprintf(stderr, "Error opening JPEG file\n");
//         return -1;
//     }

//     // Set up JPEG output destination
//     jpeg_stdio_dest(&cinfo, jpg_fp);
//     cinfo.image_width = width;
//     cinfo.image_height = height;
//     cinfo.input_components = 3;
//     cinfo.in_color_space = JCS_RGB;
//     jpeg_set_defaults(&cinfo);
//     jpeg_set_quality(&cinfo, 75, TRUE);

//     // Start JPEG compression
//     jpeg_start_compress(&cinfo, TRUE);

//     // Allocate memory for row pointers
//     png_bytep *row_pointers = (png_bytep *)malloc(height * sizeof(png_bytep));
//     for (int y = 0; y < height; y++)
//     {
//         row_pointers[y] = (png_byte *)malloc(png_get_rowbytes(png_ptr, info_ptr));
//     }

//     // Read PNG data row by row
//     png_read_image(png_ptr, row_pointers);

//     // Allocate memory for the rotated image
//     unsigned char *rotated_image = (unsigned char *)malloc(width * height * 3); // Assuming RGB

//     // Perform the 180-degree rotation
//     Rotate180((unsigned char *)row_pointers[0], rotated_image, width, height, 3);

//     // Create an array of pointers to each row of the rotated image
//     unsigned char **rotated_row_pointers = (unsigned char **)malloc(height * sizeof(unsigned char *));
//     for (int y = 0; y < height; y++)
//     {
//         rotated_row_pointers[y] = &rotated_image[y * width * 3];
//     }

//     // Write the rotated image data to the JPEG file
//     while (cinfo.next_scanline < cinfo.image_height)
//     {
//         jpeg_write_scanlines(&cinfo, rotated_row_pointers + cinfo.next_scanline, 1);
//     }

//     // Free the array of pointers
//     free(rotated_row_pointers);

//     // Free the rotated image
//     free(rotated_image);

//     // Clean up PNG structures
//     png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
//     fclose(png_fp);
//     fclose(jpg_fp);

//     rotate_jpg_180(jpg_file);

//     return 0;
// }
