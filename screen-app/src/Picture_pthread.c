/*
*********************************************************************
作者: lancaigang260324
文件: Picture_pthread.c
功能: 图片处理与上传线程模块
       本模块实现图片处理相关功能，包括图片线程管理、文件上传、
       图像旋转和格式转换等核心功能。
       
       主要功能:
       1) picture_pthread_init - 图片处理线程入口函数(当前空实现，预留接口)
       2) picture_pthread_upload - 文件上传功能，通过串口屏协议
          发送gcode目录下的文件信息到串口屏
       3) picture_pthread_rotate_180 - 图像180度旋转，按像素通道逐位反转实现
       4) picture_pthread_rotate_jpg_180 - JPEG文件旋转处理，读取JPEG→解压→
          旋转→再压缩→替换原文件
       5) picture_pthread_png_to_jpg - PNG转JPEG格式转换，libpng解码→libjpeg编码
          →质量因子75→自动旋转180度处理
       
       依赖库: libpng, libjpeg
       涉及模块: 串口通信(UartSend_Str_Lcd), 全局状态(Global.h)
*********************************************************************
*/

// lancaigang260324: 项目全局头文件，包含全局变量和通用定义;
#include "Global.h"
// lancaigang260324: 标准输入输出库;
#include <stdio.h>
// lancaigang260324: 标准库，提供内存分配等功能;
#include <stdlib.h>
// lancaigang260324: libpng库头文件，用于PNG图像处理;
#include "png.h"
// lancaigang260324: libjpeg库头文件，用于JPEG图像处理;
#include "jpeglib.h"

// lancaigang260324: JPEG扫描行指针结构体，用于libjpeg逐行读写操作;
typedef struct
{
    JSAMPROW row_pointer[1];
} my_image;

// lancaigang260324: 外部WiFi状态变量，用于获取当前WiFi连接状态;
extern int G_wifistates;





/*
*********************************************************************
作者: lancaigang260324
文件: Picture_pthread.c
函数: picture_pthread_rotate_180
功能: 图像数据180度旋转
参数:
  - src : 源图像数据指针
  - dst : 目标图像数据指针(旋转后)
  - srcW : 图像宽度(像素)
  - srcH : 图像高度(像素)
  - channel : 颜色通道数(RGB为3，灰度为1)
返回值: int - 0表示成功
说明:
  主逻辑:
  1) 计算图像总字节数
  2) 三层循环遍历所有像素(行、列、通道)
  3) 计算旋转后的新位置索引
  4) 将源像素值复制到目标旋转位置
     dst[末尾位置] = src[起始位置]实现180度翻转
*********************************************************************
*/
int picture_pthread_rotate_180(unsigned char *src, unsigned char *dst, int srcW, int srcH, int channel)
{
    // lancaigang260324: 计算图像总字节数;
    int mSize = srcW * srcH * channel;
    int i, j, k;
    // lancaigang260324: 遍历所有行;
    for (i = 0; i < srcH; i++){
        // lancaigang260324: 遍历所有列;
        for (j = 0; j < srcW; j++){
            // lancaigang260324: 遍历所有颜色通道;
            for (k = 0; k < channel; k++){
                // lancaigang260324: 计算旋转180度后的目标位置索引;
                int newIndex = (srcH - 1 - i) * srcW * channel + (srcW - 1 - j) * channel + k;
                // lancaigang260324: 将源像素复制到旋转后的位置;
                dst[newIndex] = src[i * srcW * channel + j * channel + k];
            }
        }
    }
    return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: Picture_pthread.c
函数: picture_pthread_rotate_jpg_180
功能: 将JPEG文件旋转180度并保存
参数:
  - input_file : 输入JPEG文件路径
返回值: int - 0表示成功，-1表示失败
说明:
  主逻辑:
  1) 创建临时文件名用于中间存储
  2) 初始化libjpeg解压结构体
  3) 打开并读取JPEG文件头信息(宽高、通道数)
  4) 分配原始图像和旋转后图像的内存
  5) 逐行读取JPEG数据到内存
  6) 调用picture_pthread_rotate_180函数进行180度旋转
  7) 初始化libjpeg压缩结构体
  8) 设置压缩质量为75
  9) 逐行写入旋转后的数据到临时文件
  10) 重命名临时文件覆盖原文件
  11) 释放所有分配的内存
*********************************************************************
*/
int picture_pthread_rotate_jpg_180(const char *input_file)
{
    // lancaigang260324: 临时文件名缓冲区;
    char temp_file[256];
    // lancaigang260324: 构建临时文件名，在原文件名后加.tmp后缀;
    snprintf(temp_file, sizeof(temp_file), "%s.tmp", input_file);
    // lancaigang260324: 初始化libjpeg解压结构体;
    struct jpeg_decompress_struct cinfo;
    struct jpeg_error_mgr jerr;
    cinfo.err = jpeg_std_error(&jerr);
    // lancaigang260324: 以二进制只读模式打开输入文件;
    FILE *inFile = fopen(input_file, "rb");
    if (!inFile){
        // lancaigang260324: 文件打开失败;
        fprintf(stderr, "Error opening input JPEG file\n");
        return -1;
    }
    // lancaigang260324: 创建解压对象;
    jpeg_create_decompress(&cinfo);
    // lancaigang260324: 设置数据源为文件;
    jpeg_stdio_src(&cinfo, inFile);
    // lancaigang260324: 读取JPEG文件头信息;
    jpeg_read_header(&cinfo, TRUE);
    // lancaigang260324: 开始解压;
    jpeg_start_decompress(&cinfo);
    // lancaigang260324: 获取图像尺寸和颜色空间;
    int width = cinfo.output_width;
    int height = cinfo.output_height;
    // lancaigang260324: 根据颜色空间确定通道数，RGB为3，灰度为1;
    int channels = cinfo.out_color_space == JCS_RGB ? 3 : 1;
    // lancaigang260324: 分配原始图像数据内存;
    unsigned char *image_data = (unsigned char *)malloc(width * height * channels);
    if (!image_data){
        // lancaigang260324: 内存分配失败;
        fprintf(stderr, "Memory allocation failed\n");
        return -1;
    }
    // lancaigang260324: 分配旋转后图像数据内存;
    unsigned char *rotated_image_data = (unsigned char *)malloc(width * height * channels);
    if (!rotated_image_data){
        // lancaigang260324: 内存分配失败，释放已分配内存;
        free(image_data);
        fprintf(stderr, "Memory allocation failed\n");
        return -1;
    }
    // lancaigang260324: 逐行读取JPEG数据;
    while (cinfo.output_scanline < cinfo.output_height){
        // lancaigang260324: 计算当前行在内存中的位置;
        JSAMPROW row_pointer = image_data + cinfo.output_scanline * width * channels;
        // lancaigang260324: 读取一行数据;
        jpeg_read_scanlines(&cinfo, &row_pointer, 1);
    }
    // lancaigang260324: 执行180度旋转;
    picture_pthread_rotate_180(image_data, rotated_image_data, width, height, channels);
    // lancaigang260324: 完成解压;
    jpeg_finish_decompress(&cinfo);
    // lancaigang260324: 销毁解压对象;
    jpeg_destroy_decompress(&cinfo);
    // lancaigang260324: 关闭输入文件;
    fclose(inFile);
    // lancaigang260324: 初始化libjpeg压缩结构体;
    struct jpeg_compress_struct cinfo_out;
    struct jpeg_error_mgr jerr_out;
    cinfo_out.err = jpeg_std_error(&jerr_out);
    // lancaigang260324: 以二进制写入模式打开临时输出文件;
    FILE *outFile = fopen(temp_file, "wb");
    if (!outFile){
        // lancaigang260324: 文件打开失败，释放内存;
        fprintf(stderr, "Error opening temporary output JPEG file\n");
        free(rotated_image_data);
        free(image_data);
        return -1;
    }
    // lancaigang260324: 创建压缩对象;
    jpeg_create_compress(&cinfo_out);
    // lancaigang260324: 设置输出目标为文件;
    jpeg_stdio_dest(&cinfo_out, outFile);
    // lancaigang260324: 设置图像尺寸和颜色空间;
    cinfo_out.image_width = width;
    cinfo_out.image_height = height;
    cinfo_out.input_components = channels;
    cinfo_out.in_color_space = cinfo.out_color_space;
    // lancaigang260324: 设置压缩参数默认值;
    jpeg_set_defaults(&cinfo_out);
    // lancaigang260324: 设置压缩质量为75;
    jpeg_set_quality(&cinfo_out, 75, TRUE);
    // lancaigang260324: 开始压缩;
    jpeg_start_compress(&cinfo_out, TRUE);
    // lancaigang260324: 逐行写入旋转后的图像数据;
    while (cinfo_out.next_scanline < cinfo_out.image_height){
        // lancaigang260324: 计算当前行在内存中的位置;
        JSAMPROW row_pointer = rotated_image_data + cinfo_out.next_scanline * width * channels;
        // lancaigang260324: 写入一行数据;
        jpeg_write_scanlines(&cinfo_out, &row_pointer, 1);
    }
    // lancaigang260324: 完成压缩;
    jpeg_finish_compress(&cinfo_out);
    // lancaigang260324: 销毁压缩对象;
    jpeg_destroy_compress(&cinfo_out);
    // lancaigang260324: 关闭临时输出文件;
    fclose(outFile);
    // lancaigang260324: 将临时文件重命名为原文件名，覆盖原文件;
    if (rename(temp_file, input_file) != 0){
        // lancaigang260324: 重命名失败;
        fprintf(stderr, "Error renaming temporary file to original file name\n");
        free(rotated_image_data);
        free(image_data);
        return -1;
    }
    // lancaigang260324: 释放分配的内存;
    free(rotated_image_data);
    free(image_data);
    return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: Picture_pthread.c
函数: picture_pthread_png_to_jpg
功能: 将PNG图片转换为JPEG格式
参数:
  - png_file : PNG源文件路径
  - jpg_file : JPEG目标文件路径
返回值: int - 0表示成功，-1表示失败
说明:
  主逻辑:
  1) 打开PNG源文件
  2) 初始化libpng读取结构体(png_structp, png_infop)
  3) 检查文件是否为空，空文件直接返回
  4) 读取PNG图像信息(宽度、高度、颜色类型、位深度)
  5) 初始化libjpeg压缩结构体
  6) 设置JPEG输出参数(RGB颜色空间、质量因子75)
  7) 为每行分配内存并读取PNG图像数据
  8) 逐行写入JPEG文件
  9) 释放资源并关闭文件
  10) 调用picture_pthread_rotate_jpg_180对生成的JPEG进行180度旋转
*********************************************************************
*/
int picture_pthread_png_to_jpg(const char *png_file, const char *jpg_file)
{
    // lancaigang260324: 以二进制只读模式打开PNG文件;
    FILE *png_fp = fopen(png_file, "rb");
    if (!png_fp){
        // lancaigang260324: PNG文件打开失败;
        fprintf(stderr, "Error opening PNG file\n");
        return -1;
    }
    // lancaigang260324: 创建PNG读取结构体;
    png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png_ptr){
        // lancaigang260324: 创建失败，关闭文件;
        fclose(png_fp);
        fprintf(stderr, "Error creating PNG read struct\n");
        return -1;
    }
    // lancaigang260324: 创建PNG信息结构体;
    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr){
        // lancaigang260324: 创建失败，销毁读取结构体并关闭文件;
        png_destroy_read_struct(&png_ptr, (png_infopp)NULL, (png_infopp)NULL);
        fclose(png_fp);
        fprintf(stderr, "Error creating PNG info struct\n");
        return -1;
    }
    // lancaigang260324: 检查文件是否为空;
    fseek(png_fp, 0, SEEK_END);
    if (ftell(png_fp) == 0){
        // lancaigang260324: 空文件直接返回成功;
        return 0;
    }
    // lancaigang260324: 重置文件指针到开头;
    fseek(png_fp, 0, SEEK_SET);
    // lancaigang260324: 设置PNG读取的IO接口;
    png_init_io(png_ptr, png_fp);
    // lancaigang260324: 读取PNG文件头信息;
    png_read_info(png_ptr, info_ptr);
    // lancaigang260324: 获取图像宽度;
    int width = png_get_image_width(png_ptr, info_ptr);
    // lancaigang260324: 获取图像高度;
    int height = png_get_image_height(png_ptr, info_ptr);
    // lancaigang260324: 获取颜色类型;
    png_byte color_type = png_get_color_type(png_ptr, info_ptr);
    // lancaigang260324: 获取位深度;
    png_byte bit_depth = png_get_bit_depth(png_ptr, info_ptr);
    // lancaigang260324: 初始化libjpeg压缩结构体;
    struct jpeg_compress_struct cinfo;
    struct jpeg_error_mgr jerr;
    cinfo.err = jpeg_std_error(&jerr);
    // lancaigang260324: 创建JPEG压缩对象;
    jpeg_create_compress(&cinfo);
    // lancaigang260324: 以二进制写入模式打开JPEG目标文件;
    FILE *jpg_fp = fopen(jpg_file, "wb");
    if (!jpg_fp){
        // lancaigang260324: JPEG文件打开失败;
        fprintf(stderr, "Error opening JPEG file\n");
        return -1;
    }
    // lancaigang260324: 设置JPEG输出目标;
    jpeg_stdio_dest(&cinfo, jpg_fp);
    // lancaigang260324: 设置图像宽度;
    cinfo.image_width = width;
    // lancaigang260324: 设置图像高度;
    cinfo.image_height = height;
    // lancaigang260324: 设置颜色通道数为3(RGB);
    cinfo.input_components = 3;
    // lancaigang260324: 设置颜色空间为RGB;
    cinfo.in_color_space = JCS_RGB;
    // lancaigang260324: 设置JPEG压缩默认参数;
    jpeg_set_defaults(&cinfo);
    // lancaigang260324: 设置压缩质量为75;
    jpeg_set_quality(&cinfo, 75, TRUE);
    // lancaigang260324: 开始JPEG压缩;
    jpeg_start_compress(&cinfo, TRUE);
    // lancaigang260324: 为每行分配行指针数组;
    png_bytep row_pointers[height];
    for (int y = 0; y < height; y++){
        // lancaigang260324: 为每行分配内存，大小为PNG行字节数;
        row_pointers[y] = (png_byte *)malloc(png_get_rowbytes(png_ptr, info_ptr));
    }
    // lancaigang260324: 读取PNG图像数据到行指针数组;
    png_read_image(png_ptr, row_pointers);
    // lancaigang260324: 逐行写入JPEG数据;
    while (cinfo.next_scanline < cinfo.image_height){
        // lancaigang260324: 写入当前扫描行;
        jpeg_write_scanlines(&cinfo, row_pointers + cinfo.next_scanline, 1);
    }
    // lancaigang260324: 完成JPEG压缩;
    jpeg_finish_compress(&cinfo);
    // lancaigang260324: 销毁JPEG压缩对象;
    jpeg_destroy_compress(&cinfo);
    // lancaigang260324: 释放行指针数组的内存;
    for (int y = 0; y < height; y++){
        free(row_pointers[y]);
    }
    // lancaigang260324: 销毁PNG读取结构体;
    png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
    // lancaigang260324: 关闭PNG文件;
    fclose(png_fp);
    // lancaigang260324: 关闭JPEG文件;
    fclose(jpg_fp);
    // lancaigang260324: 对生成的JPEG文件进行180度旋转;
    picture_pthread_rotate_jpg_180(jpg_file);
    return 0;
}



/*
*********************************************************************
作者: lancaigang260324
文件: Picture_pthread.c
函数: picture_pthread_upload
功能: 文件上传处理函数，通过串口屏协议发送文件信息
参数:
  - 无
返回值: void* - 函数返回值
说明:
  主逻辑:
  1) 构建512字节发送缓冲区并清零
  2) 根据版本宏拼接USB缩略图文件路径
  3) 打开文件并获取文件大小
  4) 构建twfile串口屏协议指令
  5) 调用utils_uart_send_string发送数据到串口屏
*********************************************************************
*/
void *picture_pthread_upload()
{
    // lancaigang260324: 发送数据缓冲区，用于构建串口屏通信数据包;
    char Lo_send[512];
    // lancaigang260324: 清零缓冲区前256字节;
    memset(Lo_send, 0, 256);
    // lancaigang260324: 文件指针;
    FILE *fd;
    // lancaigang260324: 文件状态结构体;
    struct stat file_stat;
    // lancaigang260324: 文件名缓冲区;
    char file_name[256] = {0};
    memset(file_name, 0, 256);
    // lancaigang260324: 根据版本宏选择不同的文件路径;
    #if MAIN_VERSION == MKS_VERSION
    sprintf(file_name, "%s/%s", "/home/mks/printer_data/gcodes/USB/.thumbs/", G_usbnameset.usb_info[G_usbnameset.sum].name);
    #else
    sprintf(file_name, "%s/%s", "/home/prz/printer_data/gcodes/USB/.thumbs/", G_usbnameset.usb_info[G_usbnameset.sum].name);
    #endif
    // lancaigang260324: 以只读模式打开文件;
    fd = fopen(file_name, "r");
    if (fd == NULL){
        // lancaigang260324: 文件打开失败，输出错误信息;
        printf("Open file failed : %s\n", strerror(errno));
    }
    else{
        // lancaigang260324: 移动到文件末尾获取文件大小;
        fseek(fd, 0, SEEK_END);
        long int file_size = ftell(fd);
        // lancaigang260324: 重置文件指针到文件开头;
        fseek(fd, 0, SEEK_SET);
        // lancaigang260324: 清零缓冲区;
        memset(Lo_send, 0, 256);
        // lancaigang260324: 构建twfile串口屏指令，格式:twfile "文件路径",文件大小;
        snprintf(Lo_send, sizeof(Lo_send), "twfile \"%s\",%ld", file_name, file_size);
        // lancaigang260324: 发送数据到串口屏;
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    }
}

/*
*********************************************************************
作者: lancaigang260324
文件: Picture_pthread.c
函数: picture_pthread_init
功能: 图片处理线程入口函数
参数:
  - arg : 线程参数指针，当前未使用
返回值: void* - 线程返回值，当前无实现
说明:
  主逻辑:
  1) 预留的图片处理线程入口
  2) 当前为空实现，可根据需求扩展图片处理逻辑
*********************************************************************
*/
void *picture_pthread_init(void *arg)
{
}



