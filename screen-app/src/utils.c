/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
功能: ARCO300 主板综合工具库 - 文件操作/配置管理/硬件通信/UI控制
      为 ARCO300 FDM 3D打印机主程序提供底层工具函数集合:
        - 文件系统操作模块:
          utils_clear_system_cache: 清除 Linux 系统缓存(MKS版本专用)
          utils_remove_newlines: 移除字符串换行符并转义双引号
          is_directory/remove_recursive/clear_directory: 目录判断/递归删除/清空
          replaceFirstInPlace: 就地替换字符串中首个子串
          extract_filename/get_slash_and_after: 路径解析和文件名提取
          create_full_path: 创建多级目录路径
          verify_files_identical: 校验两文件内容一致性
          copy_file_with_verification: 文件复制+fsync同步+内容校验
          has_gcode_extension/clear_gcode_files: .gcode 文件检测和清理
          create_directory_if_not_exists: 安全创建目录
          copyFile: 简单文件复制
        - 配置管理模块:
          extract_key_value: 从配置文件提取键值对
          replace_config_in_file_inplace: 原子性就地替换配置段(临时文件+重命名)
          extract_config_section: 提取 #*# 标记后的配置内容
          is_file_empty: 检查文件是否为空
          normalize_path: 规范化路径(移除重复/)
          extract_version_from_file: 从配置文件提取版本号
          writeToJsonFile_init/writeToJsonFile: JSON预配置文件读写
        - 颜色处理模块:
          is_dark_color: ITU-R BT.601 亮度公式判断颜色深浅
          utils_goto_polychrome: 跳转多色页面并配置颜色UI
          extractColorsFromFile: 从 G-code 文件流式提取颜色信息
          color_convert: HEX ↔ RGB565 颜色格式转换
        - 图像处理模块:
          read_bed_mesh_points: 读取床面网格校准点数据
          save_png_to_file: 保存 PNG 图像到文件
          base64_decode: Base64 解码
        - 网络通信模块:
          utils_get_local_mac: 获取网卡 MAC 地址
          utils_get_local_ip: 获取本机 IP 地址
        - UART串口通信模块:
          Utils_pic_send: 串口屏图片透传发送(重试/ACK/包编码)
          utils_fd_read_buffer_with_timeout: select() 超时读取
          utils_uart_setup_9600/115200/921600: 波特率配置
        - 字符编码模块:
          utils_code_convert/utils_u2g/utils_g2u: UTF-8 ↔ GB2312 编码转换
          utils_hex2num/utils_hex2byte: 十六进制转换
          utils_printf_decode: 转义序列字符串解析
        - UI控制模块:
          utis_pusbams_state: USB/AMS 连接状态判断和处理
          utils_Global_Control: 全局串口屏 UI 更新(60+指令批量发送)
      本文件是 ARCO300 主程序的公共工具集,
      被 main.c、各线程模块(*_pthread.c)广泛调用
*********************************************************************
*/
// lancaigang260324: _GNU_SOURCE 必须在所有 #include 之前定义，否则 sys/wait.h 等头文件
//                   在未启用GNU扩展的情况下被解析，导致 WIFEXITED/WEXITSTATUS 宏不可见;
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "./lib/utils.h" // lancaigang260324: 工具库头文件;
#include "Global.h" // lancaigang260324: 全局变量和结构体定义;
#include <stdio.h> // lancaigang260324: 标准输入输出;
#include <stdlib.h> // lancaigang260324: 标准库函数;
#include <string.h> // lancaigang260324: 字符串操作;
#include <fcntl.h> // lancaigang260324: 文件控制;
#include <unistd.h> // lancaigang260324: POSIX系统调用;
#include <sys/stat.h> // lancaigang260324: 文件状态;
#include <sys/wait.h> // lancaigang260324: 提供 WEXITSTATUS 和 WIFEXITED 宏定义;
#include <errno.h> // lancaigang260324: 错误码定义;
#include <libgen.h> // lancaigang260324: 提供 dirname() 和 basename() 函数声明;
#include <time.h>    //lcg260407: 提供 time_t/localtime/strftime, 用于 utils_upgrade_log 时间戳;
#include <stdarg.h>  //lcg260407: 提供 va_list/va_start/va_end, 用于 utils_upgrade_log 可变参数;

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define STR_LEN 64 // lancaigang260324: 字符串长度定义,确保容纳完整设备路径;


#define BUFFER_SIZE (256 * 1024) //lancaigang260324: 256KB 缓冲区，适合大文件复制操作;







/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_clear_system_cache
功能: 清除Linux系统缓存(通过调用本地脚本)
参数:
  - void : 无参数
返回值: int - 成功返回0,失败返回-1
说明:
  1. 仅在MKS版本下有效,其他版本直接返回-1
  2. 依赖脚本 /home/mks/klipper/.../run_clear.sh
  3. 检查脚本是否存在、可读、可执行
  4. 若脚本不可执行,尝试添加执行权限
  5. 执行脚本并检查返回码判断成功与否
*********************************************************************
*/
int utils_clear_system_cache(void)
{
  #if MAIN_VERSION == MKS_VERSION
  // lancaigang260324: MKS版本使用指定脚本路径;清空系统缓存;
  const char *script_path = "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/run_clear.sh";
  #else
  // lancaigang260324: 非MKS版本不支持此功能;
  const char *script_path = "1";
  return -1;
  #endif
  char command[256];
  // lancaigang260324: 检查脚本文件是否存在;
  if (access(script_path, F_OK) != 0){
    fprintf(stderr, "[ERROR] 脚本 '%s' 不存在。\n", script_path);
    PRZ_LOG_ERROR("[ERROR] 脚本 '%s' 不存在。\n", script_path);
    return -1;
  }
  PRZ_LOG_INFO("[INFO] 脚本 '%s' 存在。\n", script_path);
  // lancaigang260324: 检查脚本是否可读;
  if (access(script_path, R_OK) != 0){
    fprintf(stderr, "[ERROR] 脚本 '%s' 不可读，请检查权限。\n", script_path);
    PRZ_LOG_ERROR("[ERROR] 脚本 '%s' 不可读，请检查权限。\n", script_path);
    return -1;
  }
  PRZ_LOG_INFO("[INFO] 脚本 '%s' 可读。\n", script_path);
  PRZ_LOG_INFO("[INFO] 脚本 '%s' 可执行。\n", script_path);
  // lancaigang260324: 检查脚本是否可执行,不可执行则添加权限;
  if (access(script_path, X_OK) != 0){
    PRZ_LOG_INFO("[INFO] 脚本 '%s' 不可执行，正在添加权限...\n", script_path);
    char chmod_cmd[512];
    snprintf(chmod_cmd, sizeof(chmod_cmd), "chmod +x %s", script_path);
    int perm_result = system(chmod_cmd);
    if (WEXITSTATUS(perm_result) != 0){
      fprintf(stderr, "[ERROR] 无法设置脚本执行权限。\n");
      return -1;
    }
    PRZ_LOG_INFO("[INFO] 权限设置成功。\n");
  }
  PRZ_LOG_INFO("[INFO] 正在执行脚本 '%s'...\n", script_path);
  // lancaigang260324: 构造执行命令;
  snprintf(command, sizeof(command), "%s", script_path);
  // lancaigang260324: 执行脚本;
  PRZ_LOG_INFO("[ACTION] 正在执行缓存清理...\n");
  int result = system(command);
  // lancaigang260324: 检查system()调用是否成功;
  if (result == -1){
    fprintf(stderr, "[ERROR] system() 调用失败，可能系统资源不足。\n");
    PRZ_LOG_ERROR("[ERROR] system() 调用失败，可能系统资源不足。\n");
    return -1;
  }
  // lancaigang260324: 检查脚本执行结果;
  if (WIFEXITED(result)){
    int exit_code = WEXITSTATUS(result);
    if (exit_code == 0){
      PRZ_LOG_INFO("[SUCCESS] ✅ 系统缓存清除完成。\n");
      return 0;
    }
    else{
      PRZ_LOG_ERROR("[FAILED] ❌ 脚本执行失败，退出码: %d\n", exit_code);
      return -1;
    }
  }
  else{
    // lancaigang260324: 脚本被信号中断;
    fprintf(stderr, "[ERROR] 脚本被信号中断。\n");
    PRZ_LOG_ERROR("[ERROR] 脚本被信号中断。\n");
    return -1;
  }
}

#include <stdio.h>
#include <string.h>

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_remove_newlines
功能: 移除字符串中的换行符并转义双引号
参数:
  - str : 输入输出字符串指针(原地修改)
  - buf_size : 缓冲区总大小
返回值: void - 无返回值
说明:
  1. 跳过所有\n和\r换行符
  2. 遇到双引号时在前面插入转义符\
  3. 确保结果字符串以\0结尾
  4. 若缓冲区不足则截断
*********************************************************************
*/
void utils_remove_newlines(char *str, size_t buf_size)
{
  // lancaigang260324: 参数校验;
  if (str == NULL || buf_size == 0)
    return;

  char *src = str;
  char *dst = str;
  char *end = str + buf_size - 1; // lancaigang260324: 最后一个可用位置(留\0);

  // lancaigang260324: 遍历源字符串进行处理;
  while (*src && dst <= end)
  {
    if (*src == '\n' || *src == '\r')
    {
      // lancaigang260324: 跳过换行符;
      src++;
    }
    else if (*src == '"')
    {
      // lancaigang260324: 转义双引号为\";
      if (dst + 1 >= end)
        break;
      *dst++ = '\\';
      *dst++ = '"';
      src++;
    }
    else
    {
      // lancaigang260324: 普通字符直接复制;
      *dst++ = *src++;
    }
  }

  // lancaigang260324: 确保字符串正确结尾;
  if (dst <= end)
  {
    *dst = '\0';
  }
  else
  {
    *end = '\0';
  }
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: is_directory
功能: 使用stat判断指定路径是否为目录
参数:
  - path : 待检查的路径字符串
返回值: int - 是目录返回1,否则返回0
说明:
  使用stat()获取文件信息,通过S_ISDIR宏判断是否为目录
*********************************************************************
*/
int is_directory(const char *path)
{
  struct stat st;
  return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: remove_recursive
功能: 深度优先递归删除目录树
参数:
  - path : 待删除的文件或目录路径
返回值: int - 成功返回0,失败返回-1
说明:
  1. 若是目录则递归遍历删除所有子项
  2. 先删除子项再删除父目录
  3. 若是文件则直接删除
*********************************************************************
*/
int remove_recursive(const char *path)
{
  if (is_directory(path))
  {
    // lancaigang260324: 是目录,递归遍历并删除内容;
    DIR *dir = opendir(path);
    if (!dir)
    {
      perror("无法打开目录");
      return -1;
    }

    struct dirent *entry;
    char filepath[1024];

    while ((entry = readdir(dir)) != NULL)
    {
      // lancaigang260324: 跳过.和..目录;
      if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
        continue;

      snprintf(filepath, sizeof(filepath), "%s/%s", path, entry->d_name);

      // lancaigang260324: 递归删除子项;
      if (remove_recursive(filepath) != 0)
      {
        closedir(dir);
        return -1;
      }
    }

    closedir(dir);

    // lancaigang260324: 删除空的目录本身;
    if (rmdir(path) != 0)
    {
      perror(path);
      return -1;
    }
    printf("已删除目录: %s\n", path);
  }
  else
  {
    // lancaigang260324: 是文件,直接删除;
    if (remove(path) != 0)
    {
      perror(path);
      return -1;
    }
    printf("已删除文件: %s\n", path);
  }

  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: clear_directory
功能: 清空指定目录下的所有内容(保留目录本身)
参数:
  - dir_path : 目标目录路径
返回值: int - 成功删除的文件数,出错返回-1
说明:
  1. 验证目录是否存在且可读
  2. 遍历目录下所有项并递归删除
  3. 跳过.和..目录
*********************************************************************
*/
int clear_directory(const char *dir_path)
{
  // lancaigang260324: 验证目录存在且可读;
  DIR *dir = opendir(dir_path);
  if (!dir)
  {
    perror("opendir 失败");
    return -1;
  }
  closedir(dir);

  struct dirent *entry;
  char filepath[1024];
  int deleted_count = 0;

  // lancaigang260324: 重新打开目录进行遍历;
  dir = opendir(dir_path);
  while ((entry = readdir(dir)) != NULL)
  {
    // lancaigang260324: 跳过.和..;
    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
      continue;

    snprintf(filepath, sizeof(filepath), "%s/%s", dir_path, entry->d_name);

    // lancaigang260324: 递归删除子项;
    if (remove_recursive(filepath) == 0)
    {
      deleted_count++;
    }
  }
  closedir(dir);

  return deleted_count;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: replaceFirstInPlace
功能: 在字符数组中就地替换第一个匹配的子串
参数:
  - str : 要修改的字符串(必须是可写的字符数组)
  - bufferSize : str所在缓冲区的总字节数(包括\0)
  - oldSubstr : 要被替换的子串
  - newSubstr : 替换成的新字符串
返回值: int - 1=成功, 0=失败(未找到或空间不足)
说明:
  1. 参数校验,空串视为成功
  2. 查找第一个匹配位置
  3. 检查替换后是否会超出缓冲区
  4. 使用memmove处理内存重叠情况
*********************************************************************
*/
int replaceFirstInPlace(char *str, size_t bufferSize, const char *oldSubstr, const char *newSubstr)
{
  // lancaigang260324: 参数校验;
  if (!str || !oldSubstr || !newSubstr || bufferSize == 0)
  {
    return 0;
  }

  size_t oldLen = strlen(oldSubstr);
  if (oldLen == 0)
  {
    return 0; // lancaigang260324: 替换空串视为成功;
  }

  size_t newLen = strlen(newSubstr);

  // lancaigang260324: 查找第一个匹配位置;
  char *pos = strstr(str, oldSubstr);
  if (pos == NULL)
  {
    return 0; // lancaigang260324: 未找到要替换的内容;
  }

  // lancaigang260324: 计算替换后总长度是否会越界;
  size_t originalLen = strlen(str);
  size_t newTotalLen = originalLen - oldLen + newLen;

  if (newTotalLen >= bufferSize)
  {
    // lancaigang260324: 新字符串长度超过缓冲区容量,拒绝操作;
    return 0;
  }

  // lancaigang260324: 移动后面的字符,腐出/缩小空间;
  if (newLen >= oldLen)
  {
    // lancaigang260324: 新串更长,需要向后移动;
    memmove(pos + newLen, pos + oldLen, originalLen - (pos - str) - oldLen + 1);
  }
  else
  {
    // lancaigang260324: 新串更短,需要向前移动;
    memmove(pos + newLen, pos + oldLen, originalLen - (pos - str) - oldLen + 1);
  }

  // lancaigang260324: 插入新字符串;
  memcpy(pos, newSubstr, newLen);

  return 1;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: extract_filename
功能: 从完整路径中提取文件名(含扩展名)
参数:
  - path : 输入的文件路径
返回值: const char* - 文件名字符串(指向原字符串的子串),失败返回NULL
说明:
  1. 支持/分隔符(Linux/Unix风格)
  2. 查找最后一个'/'后的内容作为文件名
  3. 若路径以'/'结尾则返回NULL
*********************************************************************
*/
const char *extract_filename(const char *path)
{
  // lancaigang260324: 异常判断-空指针;
  if (path == NULL)
  {
    fprintf(stderr, "[ERROR] 输入路径为 NULL\n");
    return NULL;
  }

  // lancaigang260324: 异常判断-空字符串;
  if (strlen(path) == 0)
  {
    fprintf(stderr, "[ERROR] 输入路径为空字符串\n");
    return NULL;
  }

  printf("[DEBUG] 输入路径: \"%s\" => ", path);

  // lancaigang260324: 查找最后一个'/';
  const char *last_slash = strrchr(path, '/');

  if (last_slash != NULL)
  {
    const char *filename = last_slash + 1;

    // lancaigang260324: 检查'/' 后是否有内容;
    if (*filename == '\0')
    {
      printf("提取文件名: \"(无文件名，路径以/结尾)\"\n");
      fprintf(stderr, "[WARNING] 路径以 '/' 结尾，无有效文件名\n");
      return NULL;
    }

    printf("提取文件名: \"%s\"\n", filename);
    return filename;
  }
  else
  {
    // lancaigang260324: 没有'/',整个字符串就是文件名;
    printf("提取文件名: \"%s\" (无路径前缀)\n", path);
    return path;
  }
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: get_slash_and_after
功能: 返回以'/'开头的子串(包含'/'及其后内容)
参数:
  - input : 输入字符串
返回值: char* - 动态分配的字符串,调用者需free()
说明:
  1. 若输入为空或NULL,返回"/"
  2. 查找第一个'/'并复制从'/'开始的部分
  3. 若结果不以'/'结尾,自动添加'/'
*********************************************************************
*/
char *get_slash_and_after(const char *input)
{
  // lancaigang260324: 输入为空或NULL时返回"/";  
  if (input == NULL || *input == '\0')
  {
    char *result = (char *)malloc(2 * sizeof(char));
    result[0] = '/';
    result[1] = '\0';
    return result;
  }

  // lancaigang260324: 查找第一个'/';  
  const char *slash_pos = strchr(input, '/');
  char *base_str;

  if (slash_pos != NULL)
  {
    // lancaigang260324: 找到'/',复制从'/'开始的部分;  
    base_str = strdup(slash_pos);
  }
  else
  {
    // lancaigang260324: 没找到'/',返回"/";  
    base_str = (char *)malloc(2 * sizeof(char));
    base_str[0] = '/';
    base_str[1] = '\0';
  }

  // lancaigang260324: 判断base_str是否已以'/'结尾;  
  size_t len = strlen(base_str);
  if (len > 0 && base_str[len - 1] != '/')
  {
    // lancaigang260324: 不以'/'结尾,重新分配内存添加'/';  
    char *new_str = (char *)malloc((len + 2) * sizeof(char));
    strcpy(new_str, base_str);
    new_str[len] = '/';
    new_str[len + 1] = '\0';
    free(base_str);
    return new_str;
  }
  else
  {
    // lancaigang260324: 已以'/'结尾,直接返回;  
    return base_str;
  }
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: create_full_path
功能: 创建完整路径(包括所有必需的父目录)
参数:
  - path : 完整的路径(可以是文件路径,函数会提取目录部分)
返回值: int - 成功返回0,失败返回-1
说明:
  1. 复制路径字符串以便修改
  2. 逐级遍历路径中的每个'/'
  3. 对每级目录检查存在性并创建
  4. 处理EEXIST情况(并发安全)
  5. 验证路径确实是目录而非文件
*********************************************************************
*/
int create_full_path(const char *path)
{
  struct stat st;
  char *dir_path = NULL;
  char *p;

  // lancaigang260324: 复制路径字符串以便修改;  
  dir_path = strdup(path);
  if (!dir_path)
  {
    perror("strdup");
    return -1;
  }

  // lancaigang260324: 迭代处理路径中的每一级目录,从第二个字符开始跳过根'/';  
  for (p = dir_path + 1; *p != '\0'; p++)
  {
    if (*p == '/')
    {
      // lancaigang260324: 临时将'/'置为'\0'形成当前子路径;  
      *p = '\0';

      // lancaigang260324: 检查当前子路径是否存在;  
      if (stat(dir_path, &st) != 0)
      {
        // lancaigang260324: 目录不存在,尝试创建;  
        if (mkdir(dir_path, 0755) != 0)
        {
          // lancaigang260324: 除了EEXIST(已存在)外其他错误都是问题;  
          if (errno != EEXIST)
          {
            perror("mkdir");
            free(dir_path);
            return -1;
          }
          // lancaigang260324: EEXIST说明另一个线程/进程刚创建了它,继续;  
        }
      }
      else
      {
        // lancaigang260324: 路径存在,检查是否为目录;  
        if (!S_ISDIR(st.st_mode))
        {
          fprintf(stderr, "Error: %s exists but is not a directory\n", dir_path);
          free(dir_path);
          return -1;
        }
      }

      // lancaigang260324: 恢复'/'字符,继续处理下一级;  
      *p = '/';
    }
  }

  // lancaigang260324: 检查或创建最终的目录;  
  if (stat(dir_path, &st) != 0)
  {
    if (mkdir(dir_path, 0755) != 0)
    {
      if (errno != EEXIST)
      {
        perror("mkdir");
        free(dir_path);
        return -1;
      }
    }
  }
  else
  {
    if (!S_ISDIR(st.st_mode))
    {
      fprintf(stderr, "Error: %s exists but is not a directory\n", dir_path);
      free(dir_path);
      return -1;
    }
  }

  free(dir_path);
  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: verify_files_identical
功能: 校验两个文件内容是否完全一致
参数:
  - file1 : 第一个文件路径
  - file2 : 第二个文件路径
返回值: int - 相同返回0,不同或出错返回-1
说明:
  1. 分别打开两个文件为二进制只读模式
  2. 循环读取BUFFER_SIZE大小的数据块
  3. 比较读取字节数是否一致
  4. 使用memcmp比较内容是否一致
*********************************************************************
*/
int verify_files_identical(const char *file1, const char *file2)
{
  FILE *f1 = fopen(file1, "rb");
  FILE *f2 = fopen(file2, "rb");
  unsigned char buf1[BUFFER_SIZE], buf2[BUFFER_SIZE];
  size_t read1, read2;

  // lancaigang260324: 打开第一个文件;  
  if (!f1)
  {
    perror("fopen file1");
    return -1;
  }
  // lancaigang260324: 打开第二个文件;  
  if (!f2)
  {
    perror("fopen file2");
    fclose(f1);
    return -1;
  }

  // lancaigang260324: 循环逐块比较文件内容;  
  while (1)
  {
    read1 = fread(buf1, 1, BUFFER_SIZE, f1);
    read2 = fread(buf2, 1, BUFFER_SIZE, f2);

    // lancaigang260324: 检查读取字节数是否一致;  
    if (read1 != read2)
    {
      fprintf(stderr, "校验失败: 文件大小不一致\n");
      fclose(f1);
      fclose(f2);
      return -1;
    }

    // lancaigang260324: 文件结束;  
    if (read1 == 0)
      break;

    // lancaigang260324: 比较内容是否一致;  
    if (memcmp(buf1, buf2, read1) != 0)
    {
      fprintf(stderr, "校验失败: 文件内容不一致\n");
      fclose(f1);
      fclose(f2);
      return -1;
    }
  }

  fclose(f1);
  fclose(f2);
  return 0;
}

#include <stdio.h>   // lancaigang260324: 标准输入输出;  
#include <stdlib.h>  // lancaigang260324: 内存分配/退出函数;  
#include <string.h>  // lancaigang260324: 字符串操作函数;  
#include <fcntl.h>   // lancaigang260324: 文件控制选项;  
#include <unistd.h>  // lancaigang260324: POSIX系统调用;  
#include <sys/stat.h> // lancaigang260324: 文件状态定义;  
#include <errno.h>   // lancaigang260324: 错误码定义;  

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: copy_file_with_verification
功能: 复制文件并校验内容一致性
参数:
  - source_path : 源文件路径
  - dest_path : 目标文件路径
返回值: int - 成功返回0,失败返回-1
说明:
  1. 检查内存是否充足(free_ram>0.3)
  2. 提取并创建目标父目录
  3. 打开源文件和目标文件
  4. 循环读写数据块
  5. fflush+fsync确保写入物理磁盘
  6. 调用verify_files_identical校验
*********************************************************************
*/
int copy_file_with_verification(const char *source_path, const char *dest_path)
{
  // lancaigang260324: 检查内存是否充足;  
  if (g_in_printing_data_st.free_ram < 0.3)
  {
    printf("内存不足，无法复制文件\n");
    return -1;
  }

  FILE *source = NULL, *dest = NULL;
  unsigned char buffer[BUFFER_SIZE];
  size_t bytes_read;
  char *dest_dir = NULL;
  char *dir_copy = NULL;

  // lancaigang260324: STEP1-提取目标文件所在的目录路径;  
  dest_dir = strdup(dest_path);
  if (!dest_dir)
  {
    perror("strdup");
    return -1;
  }

  // lancaigang260324: 使用dirname()获取父目录;  
  dir_copy = dest_dir;
  char *parent_dir = dirname(dest_dir);

  // lancaigang260324: STEP2-创建父目录;  
  if (create_full_path(parent_dir) != 0)
  {
    fprintf(stderr, "创建目标目录失败: %s\n", parent_dir);
    free(dir_copy);
    return -1;
  }
  free(dir_copy);

  // lancaigang260324: STEP3-打开源文件;  
  source = fopen(source_path, "rb");
  if (!source)
  {
    perror("fopen source");
    return -1;
  }

  // lancaigang260324: STEP4-打开目标文件;  
  dest = fopen(dest_path, "wb");
  if (!dest)
  {
    if (errno == EISDIR)
    {
      fprintf(stderr, "✘ 错误: 目标路径 '%s' 已被创建为目录，无法写入文件！\n", dest_path);
    }
    else
    {
      perror("fopen dest");
    }
    fclose(source);
    return -1;
  }

  // lancaigang260324: STEP5-读取并写入数据;  
  while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, source)) > 0)
  {
    if (ferror(source))
    {
      perror("fread error");
      goto fail;
    }

    size_t bytes_written = fwrite(buffer, 1, bytes_read, dest);
    if (bytes_written != bytes_read)
    {
      perror("fwrite error");
      goto fail;
    }
    if (ferror(dest))
    {
      perror("fwrite stream error");
      goto fail;
    }
  }

  // lancaigang260324: 刷新C库缓冲区;  
  if (fflush(dest) != 0)
  {
    perror("fflush error");
    goto fail;
  }

  // lancaigang260324: 使用fsync确保数据写入物理磁盘(Linux特有);  
  int dest_fd = fileno(dest);
  if (fsync(dest_fd) != 0)
  {
    perror("fsync error");
    goto fail;
  }

  // lancaigang260324: STEP6-关闭文件;  
  fclose(source);
  fclose(dest);
  source = NULL;
  dest = NULL;

  // lancaigang260324: STEP7-校验内容一致性;  
  if (verify_files_identical(source_path, dest_path) != 0)
  {
    fprintf(stderr, "校验失败: 源文件和目标文件内容不一致\n");
    return -1;
  }

  printf("✔ 文件复制成功: '%s' -> '%s'\n", source_path, dest_path);
  return 0;

fail:
  if (source)
    fclose(source);
  if (dest)
    fclose(dest);
  // lancaigang260324: 删除可能不完整的输出文件;  
  remove(dest_path);
  fprintf(stderr, "✘ 文件复制失败: '%s' -> '%s'\n", source_path, dest_path);
  return -1;
}

#include <string.h>  // lancaigang260324: 字符串操作;  
#include <dirent.h>  // lancaigang260324: 目录操作;  
#include <unistd.h>  // lancaigang260324: POSIX系统调用;  

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: has_gcode_extension
功能: 检查文件名是否以.gcode结尾(不区分大小写)
参数:
  - filename : 文件名(e.g. "test.GCODE")
返回值: int - 1表示匹配,0表示不匹配
说明:
  1. 检查文件名长度是否至少6字符
  2. 提取最后6个字符与".gcode"比较
*********************************************************************
*/
int has_gcode_extension(const char *filename)
{
  size_t len = strlen(filename);
  // lancaigang260324: .gcode至少6字符;  
  if (len < 6)
    return 0;

  // lancaigang260324: 指向最后6个字符;  
  const char *ext = filename + len - 6;
  return strcasecmp(ext, ".gcode") == 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: clear_gcode_files
功能: 清空指定目录下的所有.gcode文件
参数:
  - dir_path : 目录路径(e.g. "./gcodes")
返回值: int - 成功删除的文件数,出错返回-1
说明:
  1. 打开目录
  2. 遍历所有文件
  3. 检查是否为.gcode文件
  4. 删除匹配的文件
*********************************************************************
*/
int clear_gcode_files(const char *dir_path)
{
  // lancaigang260324: 打开目录;  
  DIR *dir = opendir(dir_path);
  if (!dir)
  {
    perror("opendir 失败");
    return -1;
  }

  struct dirent *entry;
  char filepath[1024];
  int deleted_count = 0;

  // lancaigang260324: 遍历目录中的所有文件;  
  while ((entry = readdir(dir)) != NULL)
  {
    // lancaigang260324: 检查是否为.gcode文件;  
    if (has_gcode_extension(entry->d_name))
    {
      // lancaigang260324: 构造完整路径;  
      snprintf(filepath, sizeof(filepath), "%s/%s", dir_path, entry->d_name);

      // lancaigang260324: 尝试删除文件;  
      if (remove(filepath) == 0)
      {
        printf("已删除: %s\n", filepath);
        deleted_count++;
      }
      else
      {
        perror(filepath);
      }
    }
  }

  closedir(dir);
  return deleted_count;
}

#include <stdio.h>    // lancaigang260324: 标准输入输出;  
#include <stdlib.h>   // lancaigang260324: 内存分配;  
#include <string.h>   // lancaigang260324: 字符串操作;  
#include <sys/stat.h> // lancaigang260324: 文件状态;  
#include <sys/types.h> // lancaigang260324: 系统类型;  
#include <dirent.h>   // lancaigang260324: 目录操作;  

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: create_directory_if_not_exists
功能: 安全创建目录(如果不存在则创建)
参数:
  - path : 目录路径
返回值: int - 成功返回0,失败返回-1
说明:
  1. 尝试opendir检查目录是否存在
  2. 如果存在则直接返回
  3. 如果不存在则mkdir创建(0755权限)
*********************************************************************
*/
int create_directory_if_not_exists(const char *path)
{
  // lancaigang260324: 尝试打开目录检查是否存在;  
  DIR *dir = opendir(path);
  if (dir)
  {
    // lancaigang260324: 目录存在;  
    closedir(dir);
    printf("目录已存在: %s\n", path);
    return 0;
  }
  else
  {
    // lancaigang260324: 目录不存在,尝试创建;  
    int result = mkdir(path, 0755);
    if (result == 0)
    {
      printf("目录创建成功: %s\n", path);
      return 0;
    }
    else
    {
      perror("mkdir 失败");
      return -1;
    }
  }
}
/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: is_dark_color
功能: 判断16进制颜色是深色还是浅色
参数:
  - color_str : 16进制颜色字符串(e.g. "#FF5500")
返回值: int - 0=浅色,1=深色,-1=出错
说明:
  1. 校验格式(#RRGGBB,7字符)
  2. 检查是否为合法的十六进制字符
  3. 提取RGB分量
  4. 使用ITU-R BT.601亮度公式计算感知亮度
  5. 与阈值150比较判断深浅
*********************************************************************
*/
int is_dark_color(const char *color_str)
{
  // lancaigang260324: 空指针检查;  
  if (color_str == NULL)
  {
    return -1;
  }

  // lancaigang260324: 格式检查(#RRGGBB);  
  size_t len = strlen(color_str);
  if (len != 7 || color_str[0] != '#')
  {
    return -1;
  }

  // lancaigang260324: 检查是否是合法的十六进制字符;  
  for (int i = 1; i < 7; i++)
  {
    if (!isxdigit((unsigned char)color_str[i]))
    {
      return -1;
    }
  }

  // lancaigang260324: 提取RGB字符;  
  char r_str[3] = {color_str[1], color_str[2], '\0'};
  char g_str[3] = {color_str[3], color_str[4], '\0'};
  char b_str[3] = {color_str[5], color_str[6], '\0'};

  // lancaigang260324: 转换为数值;  
  char *endptr;
  long r = strtol(r_str, &endptr, 16);
  long g = strtol(g_str, &endptr, 16);
  long b = strtol(b_str, &endptr, 16);

  // lancaigang260324: 范围检查;  
  if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255)
  {
    return -1;
  }

  // lancaigang260324: ITU-R BT.601亮度公式计算感知亮度;  
  int luminance = (int)(0.299 * r + 0.587 * g + 0.114 * b);

  // lancaigang260324: 阈值150判断深色/浅色;  
  int threshold = 150;
  if (luminance < threshold)
  {
    printf("深色\n");
    return 1;
  }
  else
  {
    return 0;
  }
}

#include <stdio.h>   // lancaigang260324: 标准输入输出;  
#include <stdlib.h>  // lancaigang260324: 内存分配;  
#include <unistd.h>  // lancaigang260324: fsync等系统调用;  
#include <fcntl.h>   // lancaigang260324: fileno;  

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: copyFile
功能: 简单文件复制(无校验)
参数:
  - srcPath : 源文件路径
  - dstPath : 目标文件路径
返回值: int - 成功返回0,失败返回-1
说明:
  1. 打开源文件和目标文件
  2. 使用4KB缓冲区循环读写
  3. fflush+fsync确保写入磁盘
  4. 检查读取错误和空文件情况
*********************************************************************
*/
int copyFile(const char *srcPath, const char *dstPath)
{
  printf("开始复制文件: [%s] -> [%s]\n", srcPath, dstPath);

  // lancaigang260324: 打开源文件;  
  FILE *srcFile = fopen(srcPath, "rb");
  if (!srcFile)
  {
    perror("打开源文件失败");
    printf("错误路径: %s\n", srcPath);
    return -1;
  }
  else
  {
    printf("✔ 成功打开源文件: %s\n", srcPath);
  }

  // lancaigang260324: 创建目标文件;  
  FILE *dstFile = fopen(dstPath, "wb");
  if (!dstFile)
  {
    perror("创建目标文件失败");
    printf("错误路径: %s\n", dstPath);
    fclose(srcFile);
    return -1;
  }
  else
  {
    printf("✔ 成功创建目标文件: %s\n", dstPath);
  }

  // lancaigang260324: 使用4KB固定大小缓冲区;  
  char buffer[4096];

  size_t totalBytesCopied = 0;
  size_t bytesRead;
  // lancaigang260324: 循环读写数据;  
  while ((bytesRead = fread(buffer, 1, 4096, srcFile)) > 0)
  {
    if (fwrite(buffer, 1, bytesRead, dstFile) != bytesRead)
    {
      perror("写入目标文件失败");
      fclose(srcFile);
      fclose(dstFile);
      return -1;
    }
    totalBytesCopied += bytesRead;
  }

  // lancaigang260324: 刷新缓冲区确保数据写入磁盘;  
  fflush(dstFile);
  fsync(fileno(dstFile));

  // lancaigang260324: 检查是否读取完整个文件;  
  if (ferror(srcFile))
  {
    perror("读取源文件时发生错误");
    fclose(srcFile);
    fclose(dstFile);
    return -1;
  }

  // lancaigang260324: 检查空文件情况;  
  if (totalBytesCopied == 0)
  {
    printf("⚠️ 源文件为空，未复制任何数据。\n");
  }
  else
  {
    printf("✔ 文件复制完成，共复制 %zu 字节。\n", totalBytesCopied);
  }

  fclose(srcFile);
  fclose(dstFile);
  return 0;
}

#include <stdio.h>  // lancaigang260324: 标准输入输出;  
#include <stdlib.h> // lancaigang260324: 内存分配;  
#include <string.h> // lancaigang260324: 字符串操作;  

#define MAX_LINE_LENGTH 8192  //lancaigang260324: 最大行长度;  
#define TEMP_FILE ".temp_update_file"  //lancaigang260324: 临时文件名;  

int is_file_empty(const char *filename);
int extract_config_section(const char *filename, char ***lines, int *count);

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: extract_key_value
功能: 从配置文件提取指定键的值(冒号后内容)
参数:
  - filename : 配置文件路径
  - key : 要查找的键名
  - value : 输出值的缓冲区
  - value_len : 缓冲区大小
返回值: int - 成功返回0,未找到返回-1
说明:
  1. 逐行读取文件
  2. 匹配"key:"格式
  3. 提取冒号后的内容并去除首尾空白
*********************************************************************
*/
int extract_key_value(const char *filename, const char *key, char *value, size_t value_len)
{
  FILE *fp = fopen(filename, "r");
  if (!fp)
    return -1;

  char line[1024];
  // lancaigang260324: 逐行读取文件;  
  while (fgets(line, sizeof(line), fp))
  {
    // lancaigang260324: 匹配"key:"格式;  
    if (strncmp(line, key, strlen(key)) == 0 && line[strlen(key)] == ':')
    {
      const char *val_start = line + strlen(key) + 1;
      // lancaigang260324: 跳过前导空格;  
      while (*val_start == ' ')
        val_start++;

      // lancaigang260324: 去除尾部空白和换行符;  
      const char *val_end = val_start + strlen(val_start);
      while (val_end > val_start && (*(val_end - 1) == '\n' || *(val_end - 1) == '\r' || *(val_end - 1) == ' '))
        val_end--;

      size_t copy_len = val_end - val_start;
      if (copy_len >= value_len)
        copy_len = value_len - 1;

      strncpy(value, val_start, copy_len);
      value[copy_len] = '\0';

      fclose(fp);
      return 0;
    }
  }

  fclose(fp);
  return -1;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: replace_config_in_file_inplace
功能: 原子性就地替换配置文件中的配置段
参数:
  - new_file : 要更新的目标文件
  - old_file : 提供配置块的源文件
返回值: void
说明:
  1. 检查目标文件是否为空
  2. 从旧文件提取#*#标记后的配置块
  3. 写入临时文件,在标记处插入配置块
  4. 处理fila_cut_x_pos特殊参数
  5. 删除原文件并重命名临时文件
*********************************************************************
*/
void replace_config_in_file_inplace(const char *new_file, const char *old_file)
{
  // lancaigang260324: 检查new_file是否为空;  
  int empty_check = is_file_empty(new_file);
  if (empty_check == 1)
  {
    printf("目标文件 '%s' 是空的，不需要处理。\n", new_file);
    return;
  }
  else if (empty_check == -1)
  {
    printf("无法读取目标文件 '%s'，可能不存在或权限不足。\n", new_file);
    return;
  }

  // lancaigang260324: 打开源文件;  
  FILE *src = fopen(new_file, "r");
  if (!src)
  {
    perror("无法打开源文件");
    return;
  }

  // lancaigang260324: 创建临时文件;  
  FILE *tmp = fopen(TEMP_FILE, "w");
  if (!tmp)
  {
    perror("无法创建临时文件");
    fclose(src);
    return;
  }

  char line[MAX_LINE_LENGTH];
  int copy_mode = 1;

  // lancaigang260324: 提取旧文件中的配置块;  
  char **config_lines = NULL;
  int config_count = 0;

  if (!extract_config_section(old_file, &config_lines, &config_count))
  {
    fprintf(stderr, "提取配置失败。\n");
    fclose(src);
    fclose(tmp);
    return;
  }

  // lancaigang260324: 提取fila_cut_x_pos的值;  
  char old_fila_cut_x_pos[64] = {0};
  int found_fila = extract_key_value(old_file, "fila_cut_x_pos", old_fila_cut_x_pos, sizeof(old_fila_cut_x_pos));
  int replaced_fila = 0;

  // lancaigang260324: 写入新内容到临时文件;  
  while (fgets(line, sizeof(line), src))
  {
    if (copy_mode)
    {
      // lancaigang260324: 检查是否到达配置块标记行;  
      if (strncmp(line, "#*# <---------------------- SAVE_CONFIG ---------------------->", strlen("#*# <---------------------- SAVE_CONFIG ---------------------->")) == 0)
      {
        copy_mode = 0;
        // lancaigang260324: 插入配置块;  
        for (int i = 0; i < config_count; ++i)
        {
          fputs(config_lines[i], tmp);
        }
      }
      else
      {
        // lancaigang260324: 处理fila_cut_x_pos特殊参数;  
        if (strncmp(line, "fila_cut_x_pos:", strlen("fila_cut_x_pos:")) == 0)
        {
          replaced_fila = 1;

          if (found_fila == 0)
          {
            // lancaigang260324: 两者都有,替换为旧文件的值;  
            fprintf(tmp, "fila_cut_x_pos: %s\n", old_fila_cut_x_pos);
          }
          else
          {
            // lancaigang260324: 旧文件无,新文件有,保留原行;  
            fputs(line, tmp);
          }
        }
        else
        {
          // lancaigang260324: 正常写入其他行;  
          fputs(line, tmp);
        }
      }
    }
  }

  // lancaigang260324: 清理资源;  
  for (int i = 0; i < config_count; ++i)
    free(config_lines[i]);
  free(config_lines);
  fclose(src);
  fclose(tmp);

  // lancaigang260324: 删除原文件并重命名临时文件;  
  if (unlink(new_file) != 0)
  {
    perror("无法删除原文件");
    return;
  }

  if (rename(TEMP_FILE, new_file) != 0)
  {
    perror("无法重命名临时文件");
    return;
  }

  printf("文件已成功就地更新。\n");
}

// #include <stdio.h>
// #include <stdlib.h>
// #include <string.h>
// #include <unistd.h> // for unlink (POSIX)

// #define MAX_LINE_LENGTH 8192
// #define TEMP_FILE "temp_config.tmp"

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: extract_config_section
功能: 提取配置文件中#*#标记后的所有行
参数:
  - filename : 配置文件路径
  - lines_out : 输出-配置行数组指针
  - count_out : 输出-配置行数量
返回值: int - 成功返回1,失败返回0
说明:
  1. 逐行读取文件
  2. 查找#*# <...SAVE_CONFIG...>标记行
  3. 找到后复制所有后续行到动态数组
  4. 调用者需负责释放内存
*********************************************************************
*/
int extract_config_section(const char *filename, char ***lines_out, int *count_out)
{
  FILE *fp = fopen(filename, "r");
  if (!fp)
  {
    perror("无法打开文件 extract_config_section");
    return 0;
  }

  char line[MAX_LINE_LENGTH];
  int found_marker = 0;
  char **lines = NULL;
  int capacity = 0, count = 0;

  // lancaigang260324: 逐行读取文件;  
  while (fgets(line, sizeof(line), fp))
  {
    // lancaigang260324: 检查是否找到标记行;  
    if (!found_marker)
    {
      if (strncmp(line, "#*# <---------------------- SAVE_CONFIG ---------------------->", strlen("#*# <---------------------- SAVE_CONFIG ---------------------->")) == 0)
      {
        found_marker = 1;
      }
    }

    // lancaigang260324: 找到标记行后复制所有后续行;  
    if (found_marker)
    {
      // lancaigang260324: 动态扩展数组容量;  
      if (count >= capacity)
      {
        capacity = capacity ? capacity * 2 : 16;
        lines = realloc(lines, capacity * sizeof(char *));
        if (!lines)
        {
          fprintf(stderr, "内存分配失败。\n");
          fclose(fp);
          return 0;
        }
      }

      // lancaigang260324: 复制行内容;  
      char *dup_line = strdup(line);
      if (!dup_line)
      {
        fprintf(stderr, "strdup 分配失败。\n");
        for (int i = 0; i < count; ++i)
          free(lines[i]);
        free(lines);
        fclose(fp);
        return 0;
      }

      lines[count++] = dup_line;
    }
  }

  fclose(fp);

  // lancaigang260324: 检查是否找到标记;  
  if (!found_marker)
  {
    fprintf(stderr, "未找到标记行: %s\n", filename);
    if (lines)
    {
      for (int i = 0; i < count; ++i)
        free(lines[i]);
      free(lines);
    }
    return 0;
  }

  *lines_out = lines;
  *count_out = count;
  return 1;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: is_file_empty
功能: 检查文件是否为空
参数:
  - filename : 文件路径
返回值: int - 1=空文件,0=非空,-1=打开失败
说明:
  1. 打开文件
  2. fseek到文件末尾
  3. ftell获取文件大小
  4. 判断大小是否为0
*********************************************************************
*/
int is_file_empty(const char *filename)
{
  FILE *fp = fopen(filename, "r");
  if (!fp)
  {
    perror("无法打开文件检查是否为空");
    return -1;
  }

  // lancaigang260324: fseek到文件末尾并获取大小;  
  fseek(fp, 0L, SEEK_END);
  long size = ftell(fp);
  fclose(fp);

  return size == 0;
}


extern char G_Updatepath[200];          //lancaigang260324: 全局更新路径;  
extern Usb_Name_Set G_usbnameset;       //lancaigang260324: USB名称集合;  
extern version_update G_version_update; //lancaigang260324: 版本更新信息;  

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: normalize_path
功能: 规范化路径(移除重复的'/')
参数:
  - path : 要规范化的路径(原地修改)
返回值: void
说明:
  1. 遍历路径字符串
  2. 跳过连续的'/'字符
  3. 将规范化后的路径复制回原变量
*********************************************************************
*/
void normalize_path(char *path)
{
  char normalized[1024];
  int j = 0;
  int len = strlen(path);

  // lancaigang260324: 遍历路径字符;  
  for (int i = 0; i < len; ++i)
  {
    if (path[i] == '/' && i + 1 < len && path[i + 1] == '/')
    {
      // lancaigang260324: 跳过重复的斜杠;  
      while (i + 1 < len && path[i + 1] == '/')
        ++i;
      normalized[j++] = '/';
    }
    else
    {
      normalized[j++] = path[i];
    }
  }
  normalized[j] = '\0';

  // lancaigang260324: 将规范化的路径复制回原变量;  
  strcpy(path, normalized);
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: extract_version_from_file
功能: 从配置文件中提取版本号
参数:
  - filename : 文件路径(printer.cfg或printer_gcode_macro.cfg)
返回值: int - 成功返回0,失败返回-1
说明:
  1. 根据文件名确定版本前缀和目标全局变量
  2. 逐行读取文件查找版本标记
  3. 提取冒号后的版本号存入全局变量
*********************************************************************
*/
int extract_version_from_file(const char *filename)
{
  const char *prefix;
  char (*target_version)[32];

  // lancaigang260324: 根据文件名设置前缀和目标全局变量;  
  if (strstr(filename, "printer_gcode_macro.cfg") != NULL)
  {
    prefix = "#printer_gcode_macro.cfg_version:";
    target_version = &printer_gcode_macro_version;
  }
  else if (strstr(filename, "printer.cfg") != NULL)
  {
    prefix = "#printer.cfg_version:";
    target_version = &printer_version;
  }
  else
  {
    return -1;
  }

  FILE *fp = fopen(filename, "r");
  if (!fp)
  {
    // lancaigang260324: 文件打不开,清空对应变量;  
    (*target_version)[0] = '\0';
    return -1;
  }

  char line[256];
  int version_found = 0;

  // lancaigang260324: 逐行读取文件;  
  while (fgets(line, sizeof(line), fp))
  {
    // lancaigang260324: 去掉换行符;  
    line[strcspn(line, "\n")] = '\0';

    // lancaigang260324: 检查是否匹配前缀;  
    if (strncmp(line, prefix, strlen(prefix)) == 0)
    {
      const char *version_start = strchr(line, ':');
      if (version_start != NULL)
      {
        version_start += 1;

        // lancaigang260324: 检查长度是否合适;  
        if (strlen(version_start) < 32 - 1)
        {
          strcpy(*target_version, version_start);
          version_found = 1;
          break;
        }
      }
    }
  }

  fclose(fp);

  if (!version_found)
  {
    // lancaigang260324: 没找到版本信息,清空对应变量;  
    (*target_version)[0] = '\0';
    return -1;
  }

  return 0;
}
/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: writeToJsonFile_init
功能: 初始化JSON预配置文件(全部设为默认值)
参数: void
返回值: void
说明:
  1. 根据版本选择文件路径(MKS/PRZ)
  2. 写入默认的JSON结构
  3. Auto_Replace_state/Chroma_Kit_state/num设为0
  4. T0-T15全部设为-1
*********************************************************************
*/
void writeToJsonFile_init()
{

#if MAIN_VERSION == MKS_VERSION
  // lancaigang260324: MKS版本文件路径;  
  FILE *file = fopen("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json", "w");
  if (!file)
  {
    printf("无法打开文件 %s\n", "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json");
    return;
  }

#else
  // lancaigang260324: PRZ版本文件路径;  
  FILE *file = fopen("/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json", "w");
  if (!file)
  {
    printf("无法打开文件 %s\n", "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json");
    return;
  }

#endif

  // lancaigang260324: 写入基本字段;  
  fprintf(file, "{\n");
  fprintf(file, "\t\"Auto_Replace_state\": %d,\n", 0);
  fprintf(file, "\t\"Chroma_Kit_state\": %d,\n", 0);
  fprintf(file, "\t\"Chroma_Kit_num\": %d,\n", 0);
  fprintf(file, "\t\"Chroma_Kit_access\": {\n");

  // lancaigang260324: 写入T0到T15的默认值(-1);  
  for (int i = 0; i < 16; ++i)
  {
    int value = -1;
    fprintf(file, "\t\t\"T%d\": %d", i, value);
    if (i != 15)
    {
      fprintf(file, ",");
    }
    fprintf(file, "\n");
  }

  fprintf(file, "\t}\n");
  fprintf(file, "}\n");

  fclose(file);
  printf("writeToJsonFile_init数据已写入 plr_print_precfg.json\n");
  usleep(500);
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: writeToJsonFile
功能: 写入颜色配置到JSON文件
参数: void
返回值: void
说明:
  1. 根据版本选择文件路径(MKS/PRZ)
  2. 写入colorSet全局变量中的配置
  3. 包括Auto_Replace_state/Chroma_Kit_state/num
  4. T0-T15的访问值(0转为-1)
*********************************************************************
*/
void writeToJsonFile()
{

#if MAIN_VERSION == MKS_VERSION
  // lancaigang260324: MKS版本文件路径;  
  FILE *file = fopen("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json", "w");
  if (!file)
  {
    printf("无法打开文件 %s\n", "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json");
    return;
  }
#else
  // lancaigang260324: PRZ版本文件路径;  
  FILE *file = fopen("/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json", "w");
  if (!file)
  {
    printf("无法打开文件 %s\n", "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json");
    return;
  }

#endif

  // lancaigang260324: 写入基本字段;  
  fprintf(file, "{\n");
  fprintf(file, "\t\"Auto_Replace_state\": %d,\n", colorSet.Auto_Replace_state);
  fprintf(file, "\t\"Chroma_Kit_state\": %d,\n", colorSet.Chroma_Kit_state);
  fprintf(file, "\t\"Chroma_Kit_num\": %d,\n", colorSet.Chroma_Kit_num);
  fprintf(file, "\t\"Chroma_Kit_access\": {\n");

  // lancaigang260324: 写入T0到T15的值(0转为-1);  
  for (int i = 0; i < 16; ++i)
  {
    printf("colorSet.Chroma_Kit_access[i] %d\n", colorSet.Chroma_Kit_access[i]);
    int value = (colorSet.Chroma_Kit_access[i] == 0) ? -1 : colorSet.Chroma_Kit_access[i];
    fprintf(file, "\t\t\"T%d\": %d", i, value);
    if (i != 15)
    {
      fprintf(file, ",");
    }
    fprintf(file, "\n");
  }

  fprintf(file, "\t}\n");
  fprintf(file, "}\n");

  fclose(file);
  printf("数据已写入 plr_print_precfg.json\n");
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_goto_polychrome
功能: 跳转到多色页面并配置颜色UI
参数:
  - filename : G-code文件路径
返回值: void
说明:
  1. 从G-code文件提取颜色信息
  2. 初始化colorSet并写入JSON
  3. 发送串口屏指令跳转页面
  4. 配置颜色数量/深浅色判断/转换为RGB565
  5. 配置AMS状态显示
*********************************************************************
*/
void utils_goto_polychrome(const char *filename)
{
  char Lo_send[256] = {0};

  // lancaigang260324: 从文件提取颜色;  
  extractColorsFromFile(filename);

  G_ams_ui_state = 1;

  // lancaigang260324: 初始化Chroma_Kit_access数组;  
  for (int j = 0; j < 16; ++j)
  {
    colorSet.Chroma_Kit_access[j] = 0;
  }
  writeToJsonFile();

  // lancaigang260324: 发送跳转多色页面指令;  
  pthread_mutex_lock(&g_uart_screen_lock);
  utils_uart_send_string(g_uart_screen_fd, "page polychrome", strlen("page polychrome"), 0, TRUE);
  pthread_mutex_unlock(&g_uart_screen_lock);

  printf("Found %d colors:\n", colorSet.count);
  // lancaigang260324: 至少显示1个颜色;  
  if (colorSet.count < 1)
  {
    colorSet.count = 1;
  }
  colorSet.Chroma_Kit_num = colorSet.count;
  // lancaigang260324: 发送颜色数量;  
  pthread_mutex_lock(&g_uart_screen_lock);
  usleep(10);
  memset(Lo_send, 0, 256);
  sprintf(Lo_send, "pol_num.val=%d", colorSet.count);
  utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  pthread_mutex_unlock(&g_uart_screen_lock);

  // lancaigang260324: 遍历每个颜色配置UI;  
  for (int i = 0; i < colorSet.count; ++i)
  {
    // lancaigang260324: 深色则设置白色文字;  
    if (is_dark_color(colorSet.colors[i]) == 1)
    {
      pthread_mutex_lock(&g_uart_screen_lock);
      usleep(10);
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "type%d.pco=65535", i);
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      pthread_mutex_unlock(&g_uart_screen_lock);
    }

    printf("%s\n", colorSet.colors[i]);
    // lancaigang260324: HEX转换为RGB565;  
    color_convert(colorSet.colors[i], &colorSet.ui_colors[i], HEX_TO_RGB_INT);
    printf("%d\n", colorSet.ui_colors[i]);

    // lancaigang260324: 发送颜色显示指令;  
    pthread_mutex_lock(&g_uart_screen_lock);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "vis color_r%d,1", i);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "vis pc%d,1", i);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "polychrome.color_r%d.bco=%d", i, colorSet.ui_colors[i]);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "polychrome.color_r%d.pco=%d", i, colorSet.ui_colors[i]);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "vis p%d,1", i);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "type%d.txt=\"%s\"", i, g_in_printing_data_st.print_filament_types[i]);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "vis colortxt_%d,1", i);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "vis choose_%d,1", i);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    pthread_mutex_unlock(&g_uart_screen_lock);
    // lancaigang260324: 配置AMS通道标签;  
    if (i == 0)
    {
      if (G_AmsData.A1 != 0)
      {
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "colortxt_0.txt=\"A1\"", strlen("colortxt_0.txt=\"A1\""), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
      }
    }
    if (i == 1)
    {
      if (G_AmsData.A2 != 0)
      {
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "colortxt_1.txt=\"A2\"", strlen("colortxt_1.txt=\"A2\""), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
      }
    }
    if (i == 2)
    {
      if (G_AmsData.A3 != 0)
      {
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "colortxt_2.txt=\"A3\"", strlen("colortxt_2.txt=\"A3\""), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
      }
    }
    if (i == 3)
    {
      if (G_AmsData.A4 != 0)
      {
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "colortxt_3.txt=\"A4\"", strlen("colortxt_3.txt=\"A4\""), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
      }
    }
  }

  // lancaigang260324: 显示AMS通道按钮;  
  if (G_AmsData.A1 != 0)
  {
    pthread_mutex_lock(&g_uart_screen_lock);
    utils_uart_send_string(g_uart_screen_fd, "vis CA1,1", strlen("vis CA1,1"), 0, TRUE);
    pthread_mutex_unlock(&g_uart_screen_lock);
  }
  if (G_AmsData.A2 != 0)
  {
    pthread_mutex_lock(&g_uart_screen_lock);
    utils_uart_send_string(g_uart_screen_fd, "vis CA2,1", strlen("vis CA3,1"), 0, TRUE);
    pthread_mutex_unlock(&g_uart_screen_lock);
  }
  if (G_AmsData.A3 != 0)
  {
    pthread_mutex_lock(&g_uart_screen_lock);
    utils_uart_send_string(g_uart_screen_fd, "vis CA3,1", strlen("vis CA3,1"), 0, TRUE);
    pthread_mutex_unlock(&g_uart_screen_lock);
  }
  if (G_AmsData.A4 != 0)
  {
    pthread_mutex_lock(&g_uart_screen_lock);
    utils_uart_send_string(g_uart_screen_fd, "vis CA4,1", strlen("vis CA4,1"), 0, TRUE);
    pthread_mutex_unlock(&g_uart_screen_lock);
  }

  // lancaigang260324: 默认选中第一个颜色;  
  colorSet.Channel_selected = 0;
  pthread_mutex_lock(&g_uart_screen_lock);
  utils_uart_send_string(g_uart_screen_fd, "choose_0.pic=403", strlen("choose_0.pic=403"), 0, TRUE);
  pthread_mutex_unlock(&g_uart_screen_lock);
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: extractColorsFromFile
功能: 从G-code文件流式提取颜色信息
参数:
  - filename : G-code文件路径
返回值: int - 找到的颜色数量
说明:
  1. 以二进制模式打开文件
  2. 使用缓冲区流式读取
  3. 查找"; filament_colour="/": "等标记
  4. 提取#RRGGBB格式的颜色值
  5. 处理跨块边界情况
  6. 未找到时填充4个默认白色
*********************************************************************
*/
int extractColorsFromFile(const char *filename)
{
  FILE *fp = fopen(filename, "rb");
  if (!fp)
  {
    perror("Failed to open file");
    return 0;
  }

  // lancaigang260324: 获取文件大小;  
  fseek(fp, 0, SEEK_END);
  long fileSize = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  if (fileSize == -1)
  {
    perror("ftell failed");
    fclose(fp);
    return 0;
  }

  char buffer[COLOR_BUFFER_SIZE + COLOR_LEN];
  size_t readSize;
  int found = 0;
  // lancaigang260324: 目标字符串数组;  
  const char *targets[] = {
      "; filament_colour=",
      "; filament_colour =",
      "; filament_colour:"};
  const int num_targets = sizeof(targets) / sizeof(targets[0]);
  size_t lastPartLen = 0;

  // lancaigang260324: 流式读取文件;  
  while ((readSize = fread(buffer + lastPartLen, 1, COLOR_BUFFER_SIZE, fp)) > 0 && found < MAX_COLORS)
  {
    size_t totalLen = readSize + lastPartLen;
    buffer[totalLen] = '\0';

    // lancaigang260324: 查找目标字符串;  
    for (int i = 0; i < num_targets; ++i)
    {
      const char *target = targets[i];
      size_t targetLen = strlen(target);
      char *ptr = buffer;

      while ((ptr = strstr(ptr, target)) != NULL && found < MAX_COLORS)
      {
        char *start = ptr + targetLen;

        // lancaigang260324: 跳过空格;  
        while (*start == ' ')
          start++;

        // lancaigang260324: 找到换行符作为结束标志;  
        char *end = strchr(start, '\r');
        if (!end)
          end = strchr(start, '\n');
        if (!end)
          end = buffer + totalLen;

        // lancaigang260324: 提取颜色部分;  
        size_t segmentLen = end - start;
        char tempBuffer[COLOR_BUFFER_SIZE * 4];
        strncpy(tempBuffer, start, segmentLen);
        tempBuffer[segmentLen] = '\0';

        // lancaigang260324: 分割多个颜色;  
        char *token = strtok(tempBuffer, ";, \t");
        while (token != NULL && found < MAX_COLORS)
        {
          if (token[0] == '#' && strlen(token) >= 4 && strlen(token) <= 7)
          {
            snprintf(colorSet.colors[found++], COLOR_LEN, "%s", token);
          }
          token = strtok(NULL, ";, \t");
        }

        ptr += targetLen;
      }
    }

    // lancaigang260324: 处理跨块边界情况;  
    if (readSize == COLOR_BUFFER_SIZE)
    {
      lastPartLen = strlen(buffer + COLOR_BUFFER_SIZE);
      memmove(buffer, buffer + COLOR_BUFFER_SIZE - lastPartLen, lastPartLen);
    }
    else
    {
      lastPartLen = 0;
    }
  }

  fclose(fp);

  // lancaigang260324: 未找到颜色时填充默认值;  
  if (found == 0)
  {
    for (int i = 0; i < 4; ++i)
    {
      printf("No colord\n");
      snprintf(colorSet.colors[i], COLOR_LEN, "#FFFFFF");
    }
    colorSet.count = 4;
  }
  else
  {
    colorSet.count = found;
  }
  return found;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: color_convert
功能: 统一颜色格式转换(HEX↔RGB565)
参数:
  - input : 输入数据指针(char*或unsigned int*)
  - output : 输出数据指针
  - mode : 转换模式(HEX_TO_RGB_INT/RGB_INT_TO_HEX)
返回值: void
说明:
  1. HEX_TO_RGB_INT: 解析#RRGGBB格式,转换为RGB565整数
  2. RGB_INT_TO_HEX: RGB565整数转换为#RRGGBB字符串
  3. 使用四舍五入确保精度
*********************************************************************
*/
void color_convert(void *input, void *output, ConvertMode mode)
{
  switch (mode)
  {
  case HEX_TO_RGB_INT:
  {
    // lancaigang260324: 输入是char*,输出是unsigned int*;  
    const char *hex = (const char *)input;
    unsigned int r, g, b;
    sscanf(hex, "#%2x%2x%2x", &r, &g, &b);

    // lancaigang260324: 缩放为RGB565格式(16位),加127四舍五入;  
    unsigned int r5 = (r * 31ULL + 127) / 255;
    unsigned int g6 = (g * 63ULL + 127) / 255;
    unsigned int b5 = (b * 31ULL + 127) / 255;

    unsigned int *result = (unsigned int *)output;
    *result = (r5 << 11) | (g6 << 5) | b5;
    break;
  }

  case RGB_INT_TO_HEX:
  {
    // lancaigang260324: 输入是unsigned int*,输出是char*;  
    unsigned int color = *(unsigned int *)input;
    unsigned int r5 = (color >> 11) & 0x1F;
    unsigned int g6 = (color >> 5) & 0x3F;
    unsigned int b5 = color & 0x1F;

    // lancaigang260324: 放大回RGB888,四舍五入;  
    unsigned char r = (r5 * 255ULL + 15) / 31;
    unsigned char g = (g6 * 255ULL + 31) / 63;
    unsigned char b = (b5 * 255ULL + 15) / 31;

    char *hex = (char *)output;
    sprintf(hex, "#%02X%02X%02X", r, g, b);
    break;
  }
  }
}

#define ETH_NAME "wlan0"  //lancaigang260324: 网卡名称;  

#include <stdio.h>   // lancaigang260324: 标准输入输出;  
#include <stdlib.h>  // lancaigang260324: 内存分配;  
#include <string.h>  // lancaigang260324: 字符串操作;  

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: read_bed_mesh_points
功能: 读取printer.cfg中bed_mesh phrozen的points数据
参数:
  - filename : 配置文件路径
  - points : 输出数组,存储校准点数据
返回值: int - 成功返回数据点数量,失败返回0
说明:
  1. 查找#*# [bed_mesh phrozen]标记
  2. 解析points =后的数据行
  3. 只读取前6行数据
  4. 将逗号分隔的浮点数存入一维数组
*********************************************************************
*/
int read_bed_mesh_points(const char *filename, double points[POINTS_SIZE])
{
  FILE *file = fopen(filename, "r");
  if (!file)
  {
    perror("Error opening file");
    return 0;
  }

  char line[MAX_LINE_LENGTH];
  int in_bed_mesh_section = 0;
  int point_count = 0;
  int row_count = 0;

  // lancaigang260324: 逐行读取文件;  
  while (fgets(line, sizeof(line), file))
  {
    // lancaigang260324: 检查是否进入bed_mesh phrozen区域;  
    if (strstr(line, "#*# [bed_mesh phrozen]"))
    {
      in_bed_mesh_section = 1;
      continue;
    }

    // lancaigang260324: 检查是否找到points;  
    if (in_bed_mesh_section && strstr(line, "#*# points ="))
    {
      continue;
    }

    // lancaigang260324: 读取points数据;  
    if (in_bed_mesh_section && line[0] == '#')
    {
      // lancaigang260324: 去掉行首的"#*# \t"等字符;  
      char *data_start = line + 4;
      while (*data_start == ' ' || *data_start == '\t')
      {
        data_start++;
      }

      // lancaigang260324: 解析当前行的数据;  
      char *token = strtok(data_start, ",");
      while (token)
      {
        // lancaigang260324: 去掉token中的多余空格;  
        char *trimmed_token = token;
        while (*trimmed_token == ' ' || *trimmed_token == '\t')
        {
          trimmed_token++;
        }

        // lancaigang260324: 转换为浮点数并存储;  
        double value = atof(trimmed_token);
        if (point_count >= POINTS_SIZE)
        {
          fprintf(stderr, "Too many points. Increase POINTS_SIZE.\n");
          fclose(file);
          return 0;
        }
        points[point_count++] = value;

        token = strtok(NULL, ",");
      }

      row_count++;

      // lancaigang260324: 读取了7行后退出;  
      if (row_count >= 7)
      {
        break;
      }
    }

  // lancaigang260324: 如果遇到新的配置块,退出;  
    if (in_bed_mesh_section && line[0] == '[')
    {
      break;
    }
  }

  fclose(file);

  // lancaigang260324: 打印读取到的points数据;  
  printf("Read points data:\n");
  for (int i = 0; i < point_count; i++)
  {
    printf("%.6f ", points[i]);
  }
  printf("\n");

  // lancaigang260324: 找出数组的最大值和最小值;  
  if (point_count > 0)
  {
    G_max_points_value = points[0];
    G_min_points_value = points[0];

    for (int i = 1; i < point_count; i++)
    {
      if (points[i] > G_max_points_value)
      {
        G_max_points_value = points[i];
      }
      if (points[i] < G_min_points_value)
      {
        G_min_points_value = points[i];
      }
    }

    printf("Maximum value: %.6f\n", G_max_points_value);
    printf("Minimum value: %.6f\n", G_min_points_value);
    printf("Points : %.6f\n", G_max_points_value - G_min_points_value);
  }
  else
  {
    printf("No points data to process.\n");
  }

  return 1;
}

#include <stdio.h>    // lancaigang260324: 标准输入输出;  
#include <stdlib.h>   // lancaigang260324: 内存分配;  
#include <string.h>   // lancaigang260324: 字符串操作;  
#include <jpeglib.h>  // lancaigang260324: JPEG库;  
#include <png.h>      // lancaigang260324: PNG库;  

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: save_png_to_file
功能: 将解码后的PNG数据保存到文件
参数:
  - png_data : PNG二进制数据
  - png_size : 数据大小
  - output_png_file : 输出文件路径
返回值: int - 成功返回0,失败返回-1
说明:
  1. 以二进制写模式打开文件
  2. fwrite写入数据
  3. 检查写入字节数是否一致
*********************************************************************
*/
int save_png_to_file(unsigned char *png_data, size_t png_size, const char *output_png_file)
{
  // lancaigang260324: 打开输出文件;  
  FILE *outfile = fopen(output_png_file, "wb");
  if (!outfile)
  {
    fprintf(stderr, "Failed to create PNG file: %s\n", output_png_file);
    return -1;
  }

  // lancaigang260324: 写入PNG数据;  
  if (fwrite(png_data, 1, png_size, outfile) != png_size)
  {
    fclose(outfile);
    fprintf(stderr, "Failed to write PNG data to file\n");
    return -1;
  }

  fclose(outfile);
  return 0;
}

//lancaigang260324: Base64解码表;  
static const unsigned char base64_decode_table[256] = {
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 62, 255, 255, 255, 63,
    52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 255, 255, 255, 255, 255, 255,
    255, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14,
    15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 255, 255, 255, 255, 255,
    255, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
    41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 255, 255, 255, 255, 255};

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: base64_decode
功能: Base64字符串解码为二进制数据
参数:
  - in : Base64编码的输入字符串
  - out : 输出二进制数据指针(动态分配)
返回值: int - 解码后的字节数,失败返回-1
说明:
  1. 去除结尾的填充字符'='
  2. 计算解码后的长度并分配内存
  3. 每4个Base64字符解码为3字节
  4. 调用者需负责释放内存
*********************************************************************
*/
int base64_decode(const char *in, unsigned char **out)
{
  size_t len = strlen(in);
  size_t pad = 0;
  if (len == 0)
    return -1;

  // lancaigang260324: 去除结尾的填充字符'=';  
  while (in[len - 1] == '=')
  {
    len--;
    pad++;
  }

  // lancaigang260324: 计算解码后的长度并分配内存;  
  size_t decoded_len = (len * 3) / 4;
  *out = (unsigned char *)malloc(decoded_len);
  if (!*out)
    return -1;

  size_t out_len = 0;
  uint32_t buffer = 0;
  int bits_in_buffer = 0;

  // lancaigang260324: 遍历输入字符进行解码;  
  for (size_t i = 0; i < len; i++)
  {
    unsigned char c = in[i];
    // lancaigang260324: 忽略非法字符;  
    if (base64_decode_table[c] == 255)
      continue;

    buffer = (buffer << 6) | base64_decode_table[c];
    bits_in_buffer += 6;

    if (bits_in_buffer >= 8)
    {
      bits_in_buffer -= 8;
      (*out)[out_len++] = (buffer >> bits_in_buffer) & 0xFF;
    }
  }

  return out_len;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: extract_base64_data
功能: 从文件中提取Base64编码的缩略图数据
参数:
  - filename : 输入文件路径
  - buffer : 输出缓冲区
  - buffer_size : 缓冲区大小
返回值: int - 成功返回数据长度,失败返回-1
说明:
  1. 查找"; thumbnail begin"标记
  2. 读取直到"; thumbnail end"
  3. 跳过每行前缀"; "
*********************************************************************
*/
int extract_base64_data(const char *filename, char *buffer, size_t buffer_size)
{
  FILE *fp = fopen(filename, "r");
  if (!fp)
  {
    perror("Failed to open file");
    return -1;
  }

  char line[256];
  int found_begin = 0, found_end = 0;
  size_t buffer_len = 0;

  // lancaigang260324: 逐行读取文件;  
  while (fgets(line, sizeof(line), fp))
  {
    // lancaigang260324: 查找开始标记;  
    if (!found_begin && strncmp(line, "; thumbnail begin", 17) == 0)
    {
      found_begin = 1;
      continue;
    }
    // lancaigang260324: 查找结束标记;  
    if (found_begin && strncmp(line, "; thumbnail end", 15) == 0)
    {
      found_end = 1;
      break;
    }
    // lancaigang260324: 提取Base64数据;  
    if (found_begin)
    {
      size_t line_len = strlen(line + 2);
      if (buffer_len + line_len >= buffer_size)
      {
        fprintf(stderr, "Buffer overflow\n");
        fclose(fp);
        return -1;
      }
      memcpy(buffer + buffer_len, line + 2, line_len);
      buffer_len += line_len;
    }
  }

  fclose(fp);
  if (!found_begin || !found_end)
  {
    fprintf(stderr, "Base64 data not found in file\n");
    return -1;
  }

  buffer[buffer_len] = '\0'; // lancaigang260324: 确保字符串以NULL结尾;
  return buffer_len;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: convert_png_to_jpg_with_black_background
功能: 将PNG数据转换为JPG,透明背景替换为黑色
参数:
  - png_data : PNG图像数据
  - png_size : 数据大小
  - output_jpg_file : 输出JPG文件路径
返回值: int - 成功返回0,失败返回-1
说明:
  1. 从内存读取PNG数据
  2. 检查图像尺寸是否为240x224
  3. RGBA格式转RGB,透明像素置为黑色
  4. 旋转180度后JPEG压缩保存
*********************************************************************
*/
int convert_png_to_jpg_with_black_background(unsigned char *png_data, size_t png_size, const char *output_jpg_file)
{
  png_image image;
  memset(&image, 0, sizeof(image));
  image.version = PNG_IMAGE_VERSION;

  // lancaigang260324: 从内存中读取PNG数据;  
  if (!png_image_begin_read_from_memory(&image, png_data, png_size))
  {
    fprintf(stderr, "Failed to read PNG from memory\n");
    return -1;
  }

  // lancaigang260324: 检查图像尺寸是否为240x224;  
  if (image.width != 240 || image.height != 224)
  {
    fprintf(stderr, "Image size is not 240x224 (found %ux%u)\n", image.width, image.height);
    png_image_free(&image);
    return -1;
  }

  // lancaigang260324: 设置图像格式为RGBA;  
  image.format = PNG_FORMAT_RGBA;
  unsigned char *buffer = malloc(PNG_IMAGE_SIZE(image));
  if (!buffer)
  {
    fprintf(stderr, "Memory allocation failed\n");
    return -1;
  }

  // lancaigang260324: 完成PNG图像数据读取;  
  if (!png_image_finish_read(&image, NULL, buffer, 0, NULL))
  {
    free(buffer);
    fprintf(stderr, "Failed to finish reading PNG from memory\n");
    return -1;
  }

  // lancaigang260324: 创建RGB缓冲区;  
  unsigned char *rgb_buffer = malloc(image.width * image.height * 3);
  if (!rgb_buffer)
  {
    free(buffer);
    fprintf(stderr, "Memory allocation failed for RGB buffer\n");
    return -1;
  }

  // lancaigang260324: 遍历每个像素,透明背景替换为黑色,并旋转180度;  
  for (unsigned int y = 0; y < image.height; y++)
  {
    for (unsigned int x = 0; x < image.width; x++)
    {
      // lancaigang260324: 计算旋转180度后的像素位置;  
      unsigned int rotated_x = image.width - 1 - x;
      unsigned int rotated_y = image.height - 1 - y;

      int index_rgba = (rotated_y * image.width + rotated_x) * 4;
      int index_rgb = (y * image.width + x) * 3;

      unsigned char r = buffer[index_rgba];
      unsigned char g = buffer[index_rgba + 1];
      unsigned char b = buffer[index_rgba + 2];
      unsigned char a = buffer[index_rgba + 3];

      // lancaigang260324: Alpha小于255则设置为黑色;  
      if (a < 255)
      {
        rgb_buffer[index_rgb] = 0;
        rgb_buffer[index_rgb + 1] = 0;
        rgb_buffer[index_rgb + 2] = 0;
      }
      else
      {
        rgb_buffer[index_rgb] = r;
        rgb_buffer[index_rgb + 1] = g;
        rgb_buffer[index_rgb + 2] = b;
      }
    }
  }

  // lancaigang260324: 初始化JPEG压缩结构;  
  struct jpeg_compress_struct cinfo;
  struct jpeg_error_mgr jerr;
  FILE *outfile = fopen(output_jpg_file, "wb");
  if (!outfile)
  {
    free(buffer);
    free(rgb_buffer);
    fprintf(stderr, "Failed to create JPG file: %s\n", output_jpg_file);
    return -1;
  }

  cinfo.err = jpeg_std_error(&jerr);
  jpeg_create_compress(&cinfo);
  jpeg_stdio_dest(&cinfo, outfile);

  // lancaigang260324: 设置JPEG图像参数;  
  cinfo.image_width = image.width;
  cinfo.image_height = image.height;
  cinfo.input_components = 3;
  cinfo.in_color_space = JCS_RGB;

  jpeg_set_defaults(&cinfo);
  jpeg_start_compress(&cinfo, TRUE);

  // lancaigang260324: 写入每一行像素数据;  
  JSAMPROW row_pointer[1];
  for (unsigned int y = 0; y < image.height; y++)
  {
    row_pointer[0] = &rgb_buffer[y * image.width * 3];
    jpeg_write_scanlines(&cinfo, row_pointer, 1);
  }

  // lancaigang260324: 完成压缩并释放资源;  
  jpeg_finish_compress(&cinfo);
  jpeg_destroy_compress(&cinfo);
  fclose(outfile);
  free(buffer);
  free(rgb_buffer);

  return 0;
}
/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_pic_new
功能: 从G-code文件提取Base64图片并转换为JPG
参数:
  - filename : G-code文件路径
返回值: int - 成功返回0,失败返回-1
说明:
  1. 从G-code文件提取Base64编码的图片数据
  2. Base64解码为PNG数据
  3. 检查内存后转换为JPG并保存
*********************************************************************
*/
int utils_pic_new(const char *filename)
{

  const char *input_file = filename;
  const char *output_jpeg_file = "./output.jpg";
  const char *output_png_file = "./output.png";
  char base64_buffer[100000];
  unsigned char *decoded_data;

  // lancaigang260324: 提取Base64数据;  
  if (extract_base64_data(input_file, base64_buffer, sizeof(base64_buffer)) == -1)
  {
    return -1;
  }

  // lancaigang260324: Base64解码;  
  int decoded_size = base64_decode(base64_buffer, &decoded_data);
  if (decoded_size == -1)
  {
    fprintf(stderr, "Base64 decode failed\n");
    return -1;
  }

  // // 新增：保存 PNG 文件
  // if (save_png_to_file(decoded_data, decoded_size, output_png_file) == -1)
  // {
  //   free(decoded_data);
  //   return -1;
  // }
  // printf("PNG file saved: %s\n", output_png_file);

  // lancaigang260324: 检查内存后转换为JPG;  
  if ((g_in_printing_data_st.total_ram - g_in_printing_data_st.used_ram) > 0.05)
  {
    if (convert_png_to_jpg_with_black_background(decoded_data, decoded_size, output_jpeg_file) == -1)
    {
      free(decoded_data);
      return -1;
    }
  }
  else
  {
    return -1;
  }
  // picture_pthread_png_to_jpg(output_png_file,output_jpeg_file);

  free(decoded_data);
  printf("Conversion successful: %s\n", output_jpeg_file);
  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: modify_config_file_new
功能: 修改配置文件中的指定键值(支持int和double)
参数:
  - filename : 配置文件路径
  - key : 键名(精确匹配)
  - type : 值的类型(TYPE_INT/TYPE_DOUBLE)
  - value : 新值
返回值: void
说明:
  1. 打开原始文件读取
  2. 创建临时文件写入
  3. 逻行处理,找到匹配键则写入新值
  4. rename原子操作替换原文件
*********************************************************************
*/
void modify_config_file_new(const char *filename, const char *key, value_type_t type, double value)
{
  // lancaigang260324: 打开原始文件读取;  
  FILE *input_file = fopen(filename, "r");
  if (!input_file)
  {
    fprintf(stderr, "Error: Cannot open '%s' for reading: %s\n", filename, strerror(errno));
    return;
  }

  // lancaigang260324: 创建临时文件写入;  
  char temp_filename[MAX_LINE_LENGTH];
  snprintf(temp_filename, sizeof(temp_filename), "%s.tmp", filename);

  FILE *temp_file = fopen(temp_filename, "w");
  if (!temp_file)
  {
    fprintf(stderr, "Error: Cannot create temporary file '%s': %s\n", temp_filename, strerror(errno));
    fclose(input_file);
    return;
  }

  char line[MAX_LINE_LENGTH];
  int found = 0;

  // lancaigang260324: 逻行处理原文件;  
  while (fgets(line, sizeof(line), input_file))
  {
    // lancaigang260324: 检查行是否被截断;  
    size_t len = strlen(line);
    if (len == MAX_LINE_LENGTH - 1 && line[len - 1] != '\n')
    {
      fprintf(stderr, "Warning: Line too long (truncated): %.32s...\n", line);
    }

    char *key_pos = strstr(line, key);
    if (key_pos)
    {
      // lancaigang260324: key前面必须是行首或空白字符;  
      if (key_pos == line || isspace((unsigned char)key_pos[-1]))
      {
        char *after_key = key_pos + strlen(key);
        while (isspace((unsigned char)*after_key))
        {
          after_key++;
        }
        // lancaigang260324: 后面紧跟冒号':';  
        if (*after_key == ':')
        {
          // lancaigang260324: 找到目标键,写入新值;  
          if (type == TYPE_INT)
          {
            fprintf(temp_file, "%s: %d\n", key, (int)value);
          }
          else
          {
            fprintf(temp_file, "%s: %.1f\n", key, value);
          }
          found = 1;
          continue;
        }
      }
    }

    fputs(line, temp_file);
  }

  // lancaigang260324: 关闭文件;  
  int input_close = fclose(input_file);
  int temp_close = fclose(temp_file);

  if (input_close != 0 || temp_close != 0)
  {
    fprintf(stderr, "Error: Failed to close file(s).\n");
    if (!found)
      remove(temp_filename);
    return;
  }

  // lancaigang260324: 检查是否找到目标键;  
  if (!found)
  {
    fprintf(stderr, "Warning: Key '%s' not found in '%s'. No changes made.\n", key, filename);
    remove(temp_filename);
    return;
  }

  // lancaigang260324: rename原子操作替换原文件;  
  if (rename(temp_filename, filename) != 0)
  {
    fprintf(stderr, "Error: Failed to replace '%s' with '%s': %s\n"
                    "       Temporary file '%s' remains. Please check permissions.\n",
            filename, temp_filename, strerror(errno), temp_filename);
    return;
  }

  printf("Success: '%s' updated to ", key);
  if (type == TYPE_INT)
  {
    printf("%d", (int)value);
  }
  else
  {
    printf("%.1f", value);
  }
  printf(" in '%s'\n", filename);
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: modify_config_file
功能: 修改配置文件中的指定键值(int类型)
参数:
  - filename : 配置文件路径
  - key : 键名
  - new_value : 新的int值
返回值: void
说明:
  1. 打开原始文件读取
  2. 创建临时文件写入
  3. 逻行处理,找到匹配键则写入新值
  4. rename原子操作替换原文件
*********************************************************************
*/
void modify_config_file(const char *filename, const char *key, int new_value)
{
  // lancaigang260324: 打开原始文件;  
  FILE *input_file = fopen(filename, "r");
  if (!input_file)
  {
    fprintf(stderr, "Warning: Unable to open file '%s' for reading.\n", filename);
    return;
  }

  // lancaigang260324: 创建临时文件;  
  char temp_filename[MAX_LINE_LENGTH];
  snprintf(temp_filename, sizeof(temp_filename), "%s.tmp", filename);

  FILE *temp_file = fopen(temp_filename, "w");
  if (!temp_file)
  {
    fprintf(stderr, "Warning: Unable to create temporary file '%s'.\n", temp_filename);
    fclose(input_file);
    return;
  }

  char line[MAX_LINE_LENGTH];
  int found = 0;

  // lancaigang260324: 逻行读取原文件内容并处理;  
  while (fgets(line, sizeof(line), input_file))
  {
    // lancaigang260324: 检查是否找到目标键;  
    char *key_pos = strstr(line, key);
    if (key_pos)
    {
      char *colon_pos = key_pos + strlen(key);
      if (*colon_pos == ':' && (key_pos == line || isspace(*(key_pos - 1))))
      {
        // lancaigang260324: 替换为目标键和新值;  
        fprintf(temp_file, "%s: %d\n", key, new_value);
        found = 1;
        continue;
      }
    }

    fputs(line, temp_file);
  }

  fclose(input_file);
  fclose(temp_file);

  if (!found)
  {
    fprintf(stderr, "Warning: Key '%s' not found in the file '%s'.\n", key, filename);
    remove(temp_filename);
    return;
  }

  // lancaigang260324: 使用临时文件替换原文件;  
  if (rename(temp_filename, filename) != 0)
  {
    fprintf(stderr, "Warning: Failed to replace original file with temporary file. "
                    "Temporary file '%s' remains for manual inspection.\n",
            temp_filename);
    return;
  }

  printf("Value of '%s' updated to %d successfully.\n", key, new_value);
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_copy_file_to_target
功能: 复制USB/本地文件到目标目录
参数:
  - data_num : 数据索引
  - choose : 1=USB源, 2=本地源
  - L_id : WebSocket请求ID
  - num : 1=先删除目标, 0=直接复制
返回值: int - 成功返回0
说明:
  1. 根据choose选择数据源
  2. 拼接源路径和目标路径
  3. 发送WebSocket复制请求（等待页面由调用方负责显示）
*********************************************************************
*/
int utils_copy_file_to_target(int data_num, int choose, int L_id, int num)
{
  char Lo_send[768] = {0};
  int Lo_i = 0;
  // lancaigang260324: choose=1表示USB源;  
  if (choose == 1){
    memset(g_file_choose_data_st.name, 0, 128);
    strcat(g_file_choose_data_st.name, G_usbnameset.usb_info[data_num].name);
    memset(g_file_choose_data_st.Pname, 0, 128);
    snprintf(g_file_choose_data_st.Pname, sizeof(g_file_choose_data_st.Pname), "/%s/%s", G_usbnameset.relativepath, G_usbnameset.usb_info[data_num].name);
    if (num == 1){
      if (strcmp(G_usbnameset.usb_info[data_num].type, "folder") == 0){
        memset(Lo_send, 0, 256);
        snprintf(Lo_send, sizeof(Lo_send), "{\"id\":78131,\"method\":\"server.files.delete_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s\",\"force\":true}}", g_file_choose_data_st.name);
        websocket_pthread_client_send(Lo_send);
      }
      else{
        memset(Lo_send, 0, 256);
        snprintf(Lo_send, sizeof(Lo_send), "{\"id\":47171,\"method\":\"server.files.delete_file\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s\"}}", g_file_choose_data_st.name);
        websocket_pthread_client_send(Lo_send);
      }
      usleep(1000);
    }
    memset(Lo_send, 0, 256);
    snprintf(Lo_send, sizeof(Lo_send), "{\"id\":%d,\"method\":\"server.files.copy\",\"jsonrpc\":\"2.0\",\"params\":{\"source\":\"gcodes%s\",\"dest\":\"gcodes/%s\"}}", L_id, g_file_choose_data_st.Pname, g_file_choose_data_st.name);
    websocket_pthread_client_send(Lo_send);
    // printf("Lo_send :%s\n", Lo_send);
    // lancaigang260330: page wait 已由调用方显示,此处不再重复发送,避免与响应处理器的 page choose 产生竞态;
  }
  // lancaigang260324: choose=2表示本地源;  
  if (choose == 2){
    memset(g_file_choose_data_st.name, 0, 128);
    strcat(g_file_choose_data_st.name, G_localnameset.local_info[data_num].name);
    memset(g_file_choose_data_st.Pname, 0, 128);
    snprintf(g_file_choose_data_st.Pname, sizeof(g_file_choose_data_st.Pname), "/%s/%s", G_localnameset.relativepath, G_localnameset.local_info[data_num].name);
    if (num == 1){

      if (strcmp(G_localnameset.local_info[data_num].type, "folder") == 0){
        memset(Lo_send, 0, 256);
        snprintf(Lo_send, sizeof(Lo_send), "{\"id\":78131,\"method\":\"server.files.delete_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s/%s\",\"force\":true}}", G_usbnameset.relativepath, g_file_choose_data_st.name);
        websocket_pthread_client_send(Lo_send);
      }
      else{
        memset(Lo_send, 0, 256);
        snprintf(Lo_send, sizeof(Lo_send), "{\"id\":47171,\"method\":\"server.files.delete_file\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s/%s\"}}", G_usbnameset.relativepath, g_file_choose_data_st.name);
        websocket_pthread_client_send(Lo_send);
      }
      usleep(1000);
    }
    memset(Lo_send, 0, 256);
    snprintf(Lo_send, sizeof(Lo_send), "{\"id\":%d,\"method\":\"server.files.copy\",\"jsonrpc\":\"2.0\",\"params\":{\"source\":\"gcodes%s\",\"dest\":\"gcodes/%s/%s\"}}", L_id, g_file_choose_data_st.Pname, G_usbnameset.relativepath, g_file_choose_data_st.name);
    websocket_pthread_client_send(Lo_send);
    // printf("Lo_send :%s\n", Lo_send);
    // lancaigang260330: page wait 已由调用方显示,此处不再重复发送,避免与响应处理器的 page choose 产生竞态;
  }
  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_check_copy_file_if_exist
功能: 检查文件是否已存在于目标位置
参数:
  - data_num : 数据索引
  - choose : 1=USB源, 2=本地源
返回值: int - 1=已存在, 0=不存在
说明:
  遍历目标列表检查同名文件是否存在
*********************************************************************
*/
int utils_check_copy_file_if_exist(int data_num, int choose)
{
  char Lo_send[256] = {0};
  int Lo_i = 0;
  // lancaigang260324: USB源,检查本地列表;  
  if (choose == 1){
    memset(g_file_choose_data_st.name, 0, 128);
    strcat(g_file_choose_data_st.name, G_usbnameset.usb_info[data_num].name);
    memset(g_file_choose_data_st.Pname, 0, 128);
    snprintf(g_file_choose_data_st.Pname, sizeof(g_file_choose_data_st.Pname), "/%s/%s", G_usbnameset.relativepath, G_usbnameset.usb_info[data_num].name);
    for (Lo_i = 0; Lo_i < G_localnameset.sum; Lo_i++){
      if (strcmp(G_localnameset.local_info[Lo_i].name, g_file_choose_data_st.name) == 0){
        return 1;
      }
    }
  }
  // lancaigang260324: 本地源,检查USB列表;  
  if (choose == 2){
    memset(g_file_choose_data_st.name, 0, 128);
    strcat(g_file_choose_data_st.name, G_localnameset.local_info[data_num].name);
    memset(g_file_choose_data_st.Pname, 0, 128);
    sprintf(g_file_choose_data_st.Pname, "/%s/%s", G_localnameset.relativepath, G_localnameset.local_info[data_num].name);
    for (Lo_i = 0; Lo_i < G_usbnameset.sum; Lo_i++){
      if (strcmp(G_usbnameset.usb_info[Lo_i].name, g_file_choose_data_st.name) == 0){
        return 1;
      }
    }
  }
  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_delete_usb_localdata
功能: 删除USB/本地文件或目录
参数:
  - data_num : 数据索引
  - choose : 1=USB, 2=本地
返回值: int - 成功返回0
说明:
  1. 根据choose选择数据源
  2. 根据类型发送删除文件或目录的WebSocket请求
*********************************************************************
*/
int utils_delete_usb_localdata(int data_num, int choose)
{
  char Lo_send[512] = {0};
  int Lo_i = 0;

  // lancaigang260324: choose=1表示USB文件;  
  if (choose == 1)
  {

    memset(g_file_choose_data_st.Pname, 0, 128);
    sprintf(g_file_choose_data_st.Pname, "/%s/%s", G_usbnameset.relativepath, G_usbnameset.usb_info[data_num].name);

    if (strcmp(G_usbnameset.usb_info[data_num].type, "folder") == 0)
    {
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "{\"id\":78131,\"method\":\"server.files.delete_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes%s\",\"force\":true}}", g_file_choose_data_st.Pname);
      websocket_pthread_client_send(Lo_send);
    }
    else
    {
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "{\"id\":47171,\"method\":\"server.files.delete_file\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes%s\"}}", g_file_choose_data_st.Pname);
      websocket_pthread_client_send(Lo_send);
    }
    // printf("Lo_send :%s\n", Lo_send);
  }
  // lancaigang260324: choose=2表示本地文件;  
  if (choose == 2)
  {

    memset(g_file_choose_data_st.Pname, 0, 128);
    sprintf(g_file_choose_data_st.Pname, "/%s/%s", G_localnameset.relativepath, G_localnameset.local_info[data_num].name);

    if (strcmp(G_localnameset.local_info[data_num].type, "folder") == 0)
    {
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "{\"id\":78131,\"method\":\"server.files.delete_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes%s\",\"force\":true}}", g_file_choose_data_st.Pname);
      websocket_pthread_client_send(Lo_send);
    }
    else
    {
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "{\"id\":47171,\"method\":\"server.files.delete_file\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes%s\"}}", g_file_choose_data_st.Pname);
      websocket_pthread_client_send(Lo_send);
    }
  }

  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_delete_hisdata
功能: 删除历史记录
参数:
  - hisdata_num : 历史记录索引
返回值: int - 成功返回0
说明:
  1. 发送WebSocket删除请求
  2. 前移后续数据填补删除位置
  3. 更新记录总数
*********************************************************************
*/
int utils_delete_hisdata(int hisdata_num)
{
  char Lo_send[256] = {0};
  int Lo_i = 0;

  // lancaigang260324: 发送删除请求;  
  memset(Lo_send, 0, 256);
  sprintf(Lo_send, "{\"id\":74526,\"method\":\"server.history.delete_job\",\"jsonrpc\":\"2.0\",\"params\":{\"uid\":\"%s\"}}", G_hisnameset.his_info[hisdata_num].job_id);
  websocket_pthread_client_send(Lo_send);
  printf("utils_delete_hisdata hisdata_num :%d\n", hisdata_num);

  // memset(Lo_send, 0, 256);
  // sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
  // websocket_pthread_client_send(Lo_send);
  // lancaigang260324: 前移后续数据填补删除位置;  
  for (Lo_i = hisdata_num; Lo_i < G_hisnameset.sum; Lo_i++)
  {
    printf("HLo_i :%d\n", Lo_i);

    G_hisnameset.his_info[Lo_i].p_pic = G_hisnameset.his_info[Lo_i + 1].p_pic;
    G_hisnameset.his_info[Lo_i].hp_pic = G_hisnameset.his_info[Lo_i + 1].hp_pic;
    G_hisnameset.his_info[Lo_i].status_pic = G_hisnameset.his_info[Lo_i + 1].status_pic;
    G_hisnameset.his_info[Lo_i].status_char = G_hisnameset.his_info[Lo_i + 1].status_char;
    G_hisnameset.his_info[Lo_i].Year = G_hisnameset.his_info[Lo_i + 1].Year;
    G_hisnameset.his_info[Lo_i].Mon = G_hisnameset.his_info[Lo_i + 1].Mon;
    G_hisnameset.his_info[Lo_i].Day = G_hisnameset.his_info[Lo_i + 1].Day;
    G_hisnameset.his_info[Lo_i].Hour = G_hisnameset.his_info[Lo_i + 1].Hour;
    G_hisnameset.his_info[Lo_i].Min = G_hisnameset.his_info[Lo_i + 1].Min;
    G_hisnameset.his_info[Lo_i].Second = G_hisnameset.his_info[Lo_i + 1].Second;

    memset(G_hisnameset.his_info[Lo_i].job_id, 0, 20);
    strcat(G_hisnameset.his_info[Lo_i].job_id, G_hisnameset.his_info[Lo_i + 1].job_id);
    memset(G_hisnameset.his_info[Lo_i].name, 0, 64);
    strcat(G_hisnameset.his_info[Lo_i].name, G_hisnameset.his_info[Lo_i + 1].name);
    memset(G_hisnameset.his_info[Lo_i].printname, 0, 64);
    strcat(G_hisnameset.his_info[Lo_i].printname, G_hisnameset.his_info[Lo_i + 1].printname);
  }
  G_hisnameset.sum--;

  g_file_choose_multi_history_file_st.sum--;

  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_amsdate
功能: 解析AMS多色打印状态数据
参数:
  - input : 包含AMS状态信息的字符串
返回值: int - 成功返回0
说明:
  1. 从G-code响应中提取Ey和Pk数值
  2. Ey表示各通道耗材的可用状态(4位二进制)
  3. Pk表示当前选中的AMS通道(1-4)
*********************************************************************
*/
int utils_amsdate(char input[])
{
  //                   SZBP1S1:Ed,1,M,0,MC,18,Ey,15,Pk,1
  // char str1[] = "// T1P1Old:St,0,M,0,MC,2,Ey,15,Pk,6";
  // char str2[] = "// T1P1Old:Ed,1,M,0,MC,2,Ey,15,Pk,6";
  // char str3[] = "// T1P1Old:St,0,M,0,MC,2,Ey,5,Pk,15";
  // char str4[] = "// T1P1Old:Ed,1,M,0,MC,2,Ey,5,Pk,15";
  printf("input: %s\n", input);

  // lancaigang260324: 提取Ey和Pk数值;  
  int Ey = atoi(strstr(input, "Ey,") + 3);
  int Pk = atoi(strstr(input, "Pk,") + 3);

  printf("提取的数字为: %d, %d\n", Ey, Pk);
  printf("提取的数字为: %d, %d\n", Ey, Pk);
  printf("提取的数字为: %d, %d\n", Ey, Pk);
  printf("提取的数字为: %d, %d\n", Ey, Pk);
  printf("提取的数字为: %d, %d\n", Ey, Pk);
  printf("提取的数字为: %d, %d\n", Ey, Pk);
  printf("提取的数字为: %d, %d\n", Ey, Pk);
  printf("提取的数字为: %d, %d\n", Ey, Pk);

  // lancaigang260324: 解析Ey各位表示各通道状态;  
  if (Ey < 16 && Ey >= 0)
  {

    // lancaigang260324: A1通道状态(bit0);  
    if ((Ey & 0B0001) == 0B0001)
    {
      G_AmsData.A1 = 1;
    }
    else
    {
      G_AmsData.A1 = 0;
    }
    if ((Ey & 0B0010) == 0B0010)
    {
      G_AmsData.A2 = 1;
    }
    else
    {
      G_AmsData.A2 = 0;
    }
    if ((Ey & 0B0100) == 0B0100)
    {
      G_AmsData.A3 = 1;
    }
    else
    {
      G_AmsData.A3 = 0;
    }
    if ((Ey & 0B1000) == 0B1000)
    {
      G_AmsData.A4 = 1;
    }
    else
    {
      G_AmsData.A4 = 0;
    }
  }

  // lancaigang260324: 解析Pk表示当前选中的AMS通道;  
  if (Pk < 16 && Pk > 0)
  {
    G_AmsData.adc = 1;
    // lancaigang260324: Pk各位表示AMS1-4;  
    if ((Pk & 0B0001) == 0B0001)
    {
      G_AmsData.ams = 1;
    }

    if ((Pk & 0B0010) == 0B0010)
    {
      G_AmsData.ams = 2;
    }

    if ((Pk & 0B0100) == 0B0100)
    {
      G_AmsData.ams = 3;
    }

    if ((Pk & 0B1000) == 0B1000)
    {
      G_AmsData.ams = 4;
    }
  }
  else
  {
    G_AmsData.adc = 0;
  }

  return 0; // lancaigang260324: 成功;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_get_videosater
功能: 检测摄像头设备是否存在
参数: void
返回值: int - 1=video4存在, 0=不存在
说明:
  遍历/dev/目录检查video4设备节点是否存在
*********************************************************************
*/
int utils_get_videosater()
{
  DIR *fd_dir;

  struct dirent *ptr;
  char *user_path = NULL;

  struct stat statbuf;
  int res;

  user_path = "/dev/";

  // lancaigang260324: 打开/dev/目录;  
  fd_dir = opendir(user_path);
  if (!fd_dir)
  {
    return 0;
  }

  // lancaigang260324: 遍历目录查找video4;  
  ptr = (struct dirent *)(-1);
  while (ptr)
  {
    ptr = readdir(fd_dir);
    if (ptr)
    {
      if (strcmp(ptr->d_name, ".") != 0 && strcmp(ptr->d_name, "..") != 0)
      {
        if (strcmp(ptr->d_name, "video4") == 0)
        {
          printf("video4\n");
          closedir(fd_dir);

          return 1;
        }
        /**
         * [32位linux c 判断路径是 目录还是文件]
         * 函数 stat（）用于获取一个文件路径的信息，并把获取到的信息放到结构体 struct stat 中
         * 宏 S_ISDIR（）用于判断一个文件路径是不是一个目录，是则返回1，否则返回0
         * 宏 S_ISREG（）用于判断一个文件路径是不是一个普通文件，是则返回1，否则返回0
         */
      }
    }
  }

  // printf(".dev没sd\n");
  closedir(fd_dir);
  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: trim_path
功能: 去除字符串首尾的空白字符
参数:
  - str : 待处理的字符串
返回值: char* - 去除空白后的字符串指针
说明:
  1. 去除前导空白(空格/\t/\n/\r)
  2. 去除尾部空白
*********************************************************************
*/
char *trim_path(char *str)
{
  char *end;

  // lancaigang260324: 去除前导空白;  
  while (*str == ' ' || *str == '\t' || *str == '\n' || *str == '\r')
  {
    str++;
  }

  // lancaigang260324: 空字符串直接返回;  
  if (*str == 0)
  {
    return str;
  }

  // lancaigang260324: 去除尾部空白;  
  end = str + strlen(str) - 1;
  while (end > str && (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r'))
  {
    end--;
  }

  *(end + 1) = '\0';

  return str;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_FindVersionUpdate
功能: 查找更新文件夹中的固件更新文件
参数:
  - path : 更新文件夹路径
返回值: int - 1=找到更新文件, -1=未找到
说明:
  1. 遍历更新目录查找各类固件文件
  2. 检查hub/_H7I7_, AMS/_H1I1_, TFT/_H11I11_, zip等文件
  3. 对比当前版本确定是否需要更新
*********************************************************************
*/
int utils_FindVersionUpdate(char path[])
{

  DIR *fd_dir;

  struct dirent *ptr;
  char *user_path = NULL;

  char pic_name[1024] = {0};
  char gcode_name[1024] = {0};
  char pic_path[200] = {0};

  char version_str[16];

  struct stat statbuf;
  int res;

  user_path = path;

  // lancaigang260324: 输出调试信息;  
  printf("=== 调试信息 ===\n");
  printf("原始路径: [%s]\n", path);
  printf("长度: %zu\n", strlen(path));
  for (int i = 0; i < strlen(path); i++)
  {
    printf("  [%d] '%c' (%d)\n", i, path[i], (unsigned char)path[i]);
  }

  // lancaigang260324: 清理路径空白;  
  char clean_path[PATH_MAX];
  strncpy(clean_path, path, sizeof(clean_path) - 1);
  clean_path[sizeof(clean_path) - 1] = 0;
  trim_path(clean_path);

  printf("清理后: [%s]\n", clean_path);

  // lancaigang260324: 打开更新目录;  
  fd_dir = opendir(clean_path);
  if (!fd_dir)
  {
    printf("ERR: 打开目录%s失败！\n", user_path);
    return -1;
  }
  printf("父目录名：%s\n", user_path);

  G_version_update.count = 0;
  memset(G_version_update.update, 0, 10);

  // lancaigang260324: 遍历文件夹查找更新文件;  
  ptr = (struct dirent *)(-1);
  while (ptr)
  {
    ptr = readdir(fd_dir);
    if (ptr)
    {
      printf("name: %s %zu\n", ptr->d_name, strlen(ptr->d_name));

      if (strcmp(ptr->d_name, ".") != 0 && strcmp(ptr->d_name, "..") != 0)
      {
        strcat(pic_name, ptr->d_name);

        strcat(pic_path, path);
        strcat(pic_path, "/");
        strcat(pic_path, ptr->d_name);

        res = -1;
        res = lstat(pic_path, &statbuf);

        printf("readdir \n");
        memset(pic_name, 0, 200);

        if (S_ISDIR(statbuf.st_mode) == 0 && strstr(ptr->d_name, "_H7I7_") != NULL) // hub
        {
          G_version_update.update[G_version_update.count] = 1;
          G_version_update.count++;

          memset(G_version_update.V_AMs_hub, 0, 128);
          strcat(G_version_update.V_AMs_hub, ptr->d_name);
        }
        // if (G_AMSstate == 1)
        // {
        if (S_ISDIR(statbuf.st_mode) == 0 && strstr(ptr->d_name, "_H1I1_") != NULL) // ams
        {
          memset(version_str, 0, 16);
          sprintf(version_str, "%d", G_version_info.v_AMS_SN1.fwVersion);
          //lcg260409: 版本为0时跳过升级判断, 避免UDS通讯不稳定导致误升级;
          if (G_version_info.v_AMS_SN1.fwVersion != 0 && strstr(ptr->d_name, version_str) == NULL)
          {
            printf("G_version_info.v_AMS_SN1.fwVersion---------ams\n");
            if (utils_get_amssater() == 1)
            {
              printf("G_version_info.v_AMS_SN1.fwVersion--------dev\n");
              G_version_update.update[G_version_update.count] = 2;
              G_version_update.count++;

              memset(G_version_update.v_AMS_SN1, 0, 128);
              strcat(G_version_update.v_AMS_SN1, ptr->d_name);
            }
          }
        }
        // }
        if (S_ISDIR(statbuf.st_mode) == 0 && strstr(ptr->d_name, "_H11I11_") != NULL) // fdm.tft
        {
          memset(version_str, 0, 16);
          sprintf(version_str, "%d", G_version_info.v_ui.fwVersion);
          //lcg260409: 版本为0时跳过升级判断, 避免UDS通讯不稳定导致误升级;
          if (G_version_info.v_ui.fwVersion != 0 && strstr(ptr->d_name, version_str) == NULL)
          {
            G_version_update.update[G_version_update.count] = 3;
            G_version_update.count++;

            memset(G_version_update.v_ui, 0, 128);
            strcat(G_version_update.v_ui, ptr->d_name);
          }
        }
        // if (S_ISDIR(statbuf.st_mode) == 0 && strstr(ptr->d_name, "_H10I10_") != NULL) //.zip
        if (S_ISDIR(statbuf.st_mode) == 0 && strstr(ptr->d_name, "phrozen_dev.zip") != NULL) //.zip
        {
          G_version_update.update[G_version_update.count] = 4;
          G_version_update.count++;

          memset(G_version_update.v_klipper_phrozen, 0, 128);
          // strcat(G_version_update.v_klipper_phrozen, "/");
          strcat(G_version_update.v_klipper_phrozen, ptr->d_name);
        }
        memset(pic_name, 0, sizeof(pic_name));
        memset(pic_path, 0, sizeof(pic_path)); // lancaigang260324: 清空数组;
        /**
         * [32位linux c 判断路径是 目录还是文件]
         * 函数 stat（）用于获取一个文件路径的信息，并把获取到的信息放到结构体 struct stat 中
         * 宏 S_ISDIR（）用于判断一个文件路径是不是一个目录，是则返回1，否则返回0
         * 宏 S_ISREG（）用于判断一个文件路径是不是一个普通文件，是则返回1，否则返回0
         */
      }
    }
  }

  utils_bubbleSort(G_version_update.update, G_version_update.count);

  closedir(fd_dir);

  if (G_version_update.count > 0)
  {
    return 1;
  }
  else
  {
    return -1;
  }
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_bubbleSort
功能: 冒泡排序函数
参数:
  - arr : 待排序的整数数组
  - n : 数组元素个数
返回值: void
说明:
  按升序对数组进行冒泡排序
*********************************************************************
*/
void utils_bubbleSort(int arr[], int n)
{
  int i = 0, j = 0;

  printf("n:%d \n", n);

  // for (i = 0; i < n; i++)
  printf("%d ", arr[i]);
  printf("\n");

  // lancaigang260324: 外层循环控制轮数;  
  for (i = 0; i < n - 1; i++)
  {
    // lancaigang260324: 内层循环比较相邻元素;  
    for (j = 0; j < n - i - 1; j++)
    {
      // lancaigang260324: 前元素大于后元素则交换;  
      if (arr[j] > arr[j + 1])
      {
        int temp = arr[j];
        arr[j] = arr[j + 1];
        arr[j + 1] = temp;
      }
    }
  }

  // for (i = 0; i < n; i++)
  printf("%d ", arr[i]);
  printf("\n");
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_Filename
功能: 从网络响应中解析打印文件名
参数:
  - input : 输入字符串(G-code响应)
  - outputBuffer : 输出缓冲区
  - outputSize : 缓冲区大小
返回值: int - 1=成功, 0=失败
说明:
  1. 查找"File opened:"和" Size:"标记
  2. 提取最后一个'/'之后的文件名
*********************************************************************
*/
int utils_Filename(const char input[], char outputBuffer[], size_t outputSize)
{
  const char *prefix = "File opened:";
  const char *endTag = " Size:";

  // lancaigang260324: 查找前缀;  
  const char *startPtr = strstr(input, prefix);
  if (startPtr == NULL)
    return 0;

  startPtr += strlen(prefix);

  // lancaigang260324: 寻找最后一个斜杠;  
  const char *lastSlash = strrchr(startPtr, '/');
  if (lastSlash != NULL)
  {
    startPtr = lastSlash + 1;
  }

  // lancaigang260324: 查找后缀;  
  const char *endPtr = strstr(startPtr, endTag);
  if (endPtr == NULL)
    return 0;

  // lancaigang260324: 复制文件名;  
  size_t length = endPtr - startPtr;
  if (length >= outputSize)
  {
    return 0;
  }
  strncpy(outputBuffer, startPtr, length);
  outputBuffer[length] = '\0';

  return 1;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_extractFilename
功能: 从网络响应中解析完整打印路径
参数:
  - input : 输入字符串(G-code响应)
  - output : 输出缓冲区
  - outputSize : 缓冲区大小
返回值: int - 0=成功, -1=失败
说明:
  1. 查找"File opened:"和" Size:"标记
  2. 提取完整文件路径(包含目录)
*********************************************************************
*/
int utils_extractFilename(const char input[], char output[], size_t outputSize)
{
  const char *prefix = "File opened:";
  const char *suffix = " Size:";

  // lancaigang260324: 查找前缀位置;  
  const char *startPtr = strstr(input, prefix);
  if (startPtr == NULL)
  {
    return -1;
  }
  startPtr += strlen(prefix);

  // lancaigang260324: 查找后缀位置;  
  const char *endPtr = strstr(startPtr, suffix);
  if (endPtr == NULL)
  {
    return -1;
  }

  // lancaigang260324: 复制文件名;  
  size_t filenameLength = endPtr - startPtr;

  if (filenameLength >= outputSize)
  {
    return -1;
  }

  strncpy(output, startPtr, filenameLength);
  output[filenameLength] = '\0';

  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_get_usbmount
功能: 查看USB挂载到哪个目录
参数:
  - path : USB路径
返回值: int - 0(挂载成功/失败都返回0)
说明:
  1. 检查"System Volume Information"目录存在性
  2. 存在则设置全局USB路径变量
*********************************************************************
*/
int utils_get_usbmount(char path[])
{
  DIR *fd_dir;

  int i;
  struct dirent *ptr;
  char user_path[128] = {0};

  struct stat statbuf;
  int res;

  memset(user_path, 0, 128);
  strcat(user_path, path);
  strcat(user_path, "/System Volume Information");

  // lancaigang260324: 检查USB标志目录;  
  fd_dir = opendir(user_path);
  if (!fd_dir)
  {
    return 0;
  }
  else
  {
    // lancaigang260324: 设置全局USB路径;  
    memset(G_UsbPath, 0, 128);
    strcat(G_UsbPath, path);

    memset(G_ALLUpdatePath, 0, 128);
    strcat(G_ALLUpdatePath, path);

    memset(G_PrintPath, 0, 10);

    // lancaigang260324: 提取相对路径;  
    for (i = 30; i < strlen(G_UsbPath); i++)
    {
      G_PrintPath[i - 30] = G_UsbPath[i];
    }

    closedir(fd_dir);
    return 0;
  }

  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_get_amssater
功能: 检测AMS设备是否已连接
参数: void
返回值: int - 1=已连接, 0=未连接
说明:
  遍历/dev/目录检查ttyACM1设备节点是否存在
*********************************************************************
*/
int utils_get_amssater()
{
  DIR *fd_dir;

  struct dirent *ptr;
  char *user_path = NULL;

  struct stat statbuf;
  int res;

  user_path = "/dev/";

  // lancaigang260324: 打开/dev/目录;  
  fd_dir = opendir(user_path);
  if (!fd_dir)
  {
    return 0;
  }

  // lancaigang260324: 遍历目录查找ttyACM1;  
  ptr = (struct dirent *)(-1);
  while (ptr)
  {
    ptr = readdir(fd_dir);
    if (ptr)
    {
      if (strcmp(ptr->d_name, ".") != 0 && strcmp(ptr->d_name, "..") != 0)
      {
        // lancaigang260324: 找到AMS设备;  
        if (strcmp(ptr->d_name, "ttyACM1") == 0)
        {
          closedir(fd_dir);

          return 1;
        }
      }
    }
  }

  closedir(fd_dir);
  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_get_usbsater
功能: 检测USB存储设备是否已插入
参数: void
返回值: int - 1=已插入, 0=未插入
说明:
  遍历/dev/目录检查sda1-sdi1等USB设备节点是否存在
*********************************************************************
*/
int utils_get_usbsater()
{
  DIR *fd_dir;

  struct dirent *ptr;
  char *user_path = NULL;

  struct stat statbuf;
  int res;

  user_path = "/dev/";

  // lancaigang260324: 打开/dev/目录;  
  fd_dir = opendir(user_path);
  if (!fd_dir)
  {
    return 0;
  }

  // lancaigang260324: 遍历目录查找USB设备;  
  ptr = (struct dirent *)(-1);
  while (ptr)
  {
    ptr = readdir(fd_dir);
    if (ptr)
    {
      if (strcmp(ptr->d_name, ".") != 0 && strcmp(ptr->d_name, "..") != 0)
      {
        // lancaigang260324: 检查各种可能的USB设备节点;  
        if (strcmp(ptr->d_name, "sda1") == 0)
        {
          closedir(fd_dir);
          return 1;
        }
        if (strcmp(ptr->d_name, "sdb1") == 0)
        {
          closedir(fd_dir);
          return 1;
        }
        if (strcmp(ptr->d_name, "sdc1") == 0)
        {
          closedir(fd_dir);
          return 1;
        }
        if (strcmp(ptr->d_name, "sdd1") == 0)
        {
          closedir(fd_dir);
          return 1;
        }
        if (strcmp(ptr->d_name, "sde1") == 0)
        {
          closedir(fd_dir);
          return 1;
        }
        if (strcmp(ptr->d_name, "sdf1") == 0)
        {
          closedir(fd_dir);
          return 1;
        }
        if (strcmp(ptr->d_name, "sdg1") == 0)
        {
          closedir(fd_dir);
          return 1;
        }
        if (strcmp(ptr->d_name, "sdh1") == 0)
        {
          closedir(fd_dir);
          return 1;
        }
        if (strcmp(ptr->d_name, "sdi1") == 0)
        {
          closedir(fd_dir);
          return 1;
        }
      }
    }
  }

  closedir(fd_dir);
  return 0;
}

/***************************************************
函数名称：utils_get_pic_name
输入参数：
返 回 值:
功能描述：获取图片名字
***************************************************/
// char* utils_get_pic_name(char name[])
// {
// // 123.gcode --->  123-50x50.png
//       char new_name[50];
//       memset(new_name,0,50);
//       strncpy ( new_name, name, strlen(name)- 6 );
// 	    new_name[strlen(name)- 7] = '\0';
//       strcat(new_name,"-50x50.png");
//       // printf("aa:%s\n",new_name);
//       return new_name;
// }

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_get_local_mac
功能: 获取指定网卡的MAC地址
参数:
  - eth_inf : 网卡名称(e.g. "wlan0")
  - mac : 输出缓冲区,存放格式化后的MAC地址
返回值: int - 成功返回0,失败返回-1
说明:
  1. 创建socket
  2. 使用ioctl(SIOCGIFHWADDR)获取硬件地址
  3. 格式化为xx:xx:xx:xx:xx:xx格式
*********************************************************************
*/
int utils_get_local_mac(const char *eth_inf, char *mac)
{
  struct ifreq ifr;
  int sd;

  // lancaigang260324: 初始化ifreq结构;  
  bzero(&ifr, sizeof(struct ifreq));
  // lancaigang260324: 创建socket;  
  if ((sd = socket(AF_INET, SOCK_STREAM, 0)) < 0)
  {
    return -1;
  }

  strncpy(ifr.ifr_name, eth_inf, sizeof(ifr.ifr_name) - 1);

  // lancaigang260324: ioctl获取硬件地址;  
  if (ioctl(sd, SIOCGIFHWADDR, &ifr) < 0)
  {
    close(sd);
    return -1;
  }

  // lancaigang260324: 格式化MAC地址;  
  snprintf(mac, 18, "%02x:%02x:%02x:%02x:%02x:%02x",
           (unsigned char)ifr.ifr_hwaddr.sa_data[0],
           (unsigned char)ifr.ifr_hwaddr.sa_data[1],
           (unsigned char)ifr.ifr_hwaddr.sa_data[2],
           (unsigned char)ifr.ifr_hwaddr.sa_data[3],
           (unsigned char)ifr.ifr_hwaddr.sa_data[4],
           (unsigned char)ifr.ifr_hwaddr.sa_data[5]);

  close(sd);

  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_get_local_ip
功能: 获取本机IP地址
参数: void
返回值: char* - IP地址字符串(动态分配,调用者需释放),失败返回NULL
说明:
  1. 创建UDP socket
  2. 使用ioctl(SIOCGIFADDR)获取wlan0的IP地址
  3. 检查IP是否已分配
  4. 转换为点分十进制格式并返回
*********************************************************************
*/
#define ETH_NAME "wlan0"  //lancaigang260324: 网卡名称;  

char *utils_get_local_ip()
{
  int sock;
  struct sockaddr_in sin;
  struct ifreq ifr;

  // lancaigang260324: 创建UDP socket;  
  sock = socket(AF_INET, SOCK_DGRAM, 0);
  if (sock == -1)
  {
    perror("socket");
    return NULL;
  }

  strncpy(ifr.ifr_name, ETH_NAME, IFNAMSIZ);
  ifr.ifr_name[IFNAMSIZ - 1] = '\0';

  // lancaigang260324: ioctl获取IP地址;  
  if (ioctl(sock, SIOCGIFADDR, &ifr) < 0)
  {
    perror("ioctl");
    close(sock);
    return NULL;
  }

  memcpy(&sin, &ifr.ifr_addr, sizeof(sin));

  // lancaigang260324: 检查IP地址是否合法;  
  if (sin.sin_addr.s_addr == INADDR_ANY)
  {
    fprintf(stderr, "IP address is not assigned on interface %s\n", ETH_NAME);
    close(sock);
    return NULL;
  }

  // lancaigang260324: 转换并复制IP字符串;  
  char *ip_str = strdup(inet_ntoa(sin.sin_addr));
  if (!ip_str)
  {
    perror("strdup");
    close(sock);
    return NULL;
  }

  close(sock);
  return ip_str;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_usb_fddir
功能: USB目录文件遍历与分类
参数:
  - path[] : 要遍历的目录路径
返回值: int - 固定返回-1
说明:
  遍历USB目录,将文件信息存入G_usbnameset结构体,
  根据扩展名分类为gcode/tft/cfg/word/folder
*********************************************************************
*/
int utils_usb_fddir(char path[])
{
  // lancaigang260324: 目录句柄;
  DIR *fd_dir;
  int i;
  struct dirent *ptr; /* 读取的文件名或子文件夹信息 */
  char *user_path = NULL;

  char pic_name[200] = {0};
  char gcode_name[1024] = {0};
  char pic_path[200] = {0};

  struct stat statbuf;
  int res;

  user_path = path;

  /* 2. 打开目录 */
  // if (!user_path)
  // 	user_path = DEFAULT_DIR_PATH;

  fd_dir = opendir(user_path);
  if (!fd_dir)
  {
    // printf("ERR: 打开目录%s失败！\n", user_path);
    return -1;
  }
  // printf("父目录名：%s\n", user_path);

  memset(G_usbnameset.path, 0, 128);
  strcat(G_usbnameset.path, user_path);

  // printf(" G_UsbPath: %s \n", user_path);
  // printf(" G_usbnameset.path: %s \n", G_usbnameset.path);
  // printf(" G_UsbPath: %s \n", G_UsbPath);
  //"/home/mks/printer_data/gcodes/USB";
  memset(G_usbnameset.relativepath, 0, 128);
  for (i = 30; i < strlen(G_usbnameset.path); i++)
  {
    G_usbnameset.relativepath[i - 30] = G_usbnameset.path[i];
  }
  printf("G_usbnameset.path :%s\n", G_usbnameset.relativepath);

  if (strcmp(path, G_UsbPath) == 0)
  {

    G_usbnameset.sum = 0;
    /* 3. 遍历文件夹 */
    ptr = (struct dirent *)(-1);
    while (ptr)
    {
      ptr = readdir(fd_dir);
      if (ptr)
      {
        // // printf("name: %s %d\n", ptr->d_name,strlen(ptr->d_name));

        if (strcmp(ptr->d_name, ".") != 0 && strcmp(ptr->d_name, "..") != 0 && strcmp(ptr->d_name, "System Volume Information") != 0 && strcmp(ptr->d_name, ".thumbs") != 0)
        {

          memset(pic_name, 0, 200);
          // utils_u2g(ptr->d_name, strlen(ptr->d_name), pic_name, sizeof(pic_name));
          strcat(pic_name, ptr->d_name);

          for (i = 0; i < 64; i++)
          {
            if (i < strlen(pic_name))
            {
              G_usbnameset.usb_info[G_usbnameset.sum].name[i] = pic_name[i];
            }
            else
            {
              G_usbnameset.usb_info[G_usbnameset.sum].name[i] = 0;
            }
          }

          // printf("pic_name :%s \n", G_usbnameset.usb_info[G_usbnameset.sum].name);

          strcat(pic_path, path);
          strcat(pic_path, "/");
          strcat(pic_path, ptr->d_name);

          res = -1;
          res = lstat(pic_path, &statbuf);

          if (S_ISDIR(statbuf.st_mode) == 0)
          {

            if (pic_name[strlen(pic_name) - 1] == 'e' && pic_name[strlen(pic_name) - 2] == 'd' && pic_name[strlen(pic_name) - 3] == 'o' && pic_name[strlen(pic_name) - 4] == 'c' && pic_name[strlen(pic_name) - 5] == 'g' && pic_name[strlen(pic_name) - 6] == '.')
            {
              memset(G_usbnameset.usb_info[G_usbnameset.sum].type, 0, 16);
              strcpy(G_usbnameset.usb_info[G_usbnameset.sum].type, "gcode");
              G_usbnameset.usb_info[G_usbnameset.sum].pic = 111;
            }
            else if (S_ISDIR(statbuf.st_mode) == 0 && pic_name[strlen(pic_name) - 1] == 't' && pic_name[strlen(pic_name) - 2] == 'f' && pic_name[strlen(pic_name) - 3] == 't' && pic_name[0] == 'F' && pic_name[1] == 'D' && pic_name[2] == 'M')
            {
              memset(G_usbnameset.usb_info[G_usbnameset.sum].type, 0, 16);
              strcpy(G_usbnameset.usb_info[G_usbnameset.sum].type, "tft");
              G_usbnameset.usb_info[G_usbnameset.sum].pic = 110;
            }
            else if (S_ISDIR(statbuf.st_mode) == 0 && pic_name[strlen(pic_name) - 1] == 'g' && pic_name[strlen(pic_name) - 2] == 'f' && pic_name[strlen(pic_name) - 3] == 'c')
            {
              memset(G_usbnameset.usb_info[G_usbnameset.sum].type, 0, 16);
              strcpy(G_usbnameset.usb_info[G_usbnameset.sum].type, "cfg");
              G_usbnameset.usb_info[G_usbnameset.sum].pic = 110;
            }
            else
            {
              memset(G_usbnameset.usb_info[G_usbnameset.sum].type, 0, 16);
              strcpy(G_usbnameset.usb_info[G_usbnameset.sum].type, "word");
              G_usbnameset.usb_info[G_usbnameset.sum].pic = 110;
            }
          }
          else
          {
            memset(G_usbnameset.usb_info[G_usbnameset.sum].type, 0, 16);
            strcpy(G_usbnameset.usb_info[G_usbnameset.sum].type, "folder");
            G_usbnameset.usb_info[G_usbnameset.sum].pic = 109;
          }

          // printf("pic_type :%s \n", G_usbnameset.usb_info[G_usbnameset.sum].type);

          if (G_usbnameset.sum < 200)
          {
            G_usbnameset.sum++;
          }
          memset(pic_name, 0, sizeof(pic_name));
          memset(pic_path, 0, sizeof(pic_path));
        }
      }
    }
  }
  else
  {
    G_usbnameset.sum = 0;
    /* 3. 遍历文件夹 */
    ptr = (struct dirent *)(-1);
    while (ptr)
    {
      ptr = readdir(fd_dir);
      if (ptr)
      {
        // // printf("name: %s %d\n", ptr->d_name,strlen(ptr->d_name));

        if (strcmp(ptr->d_name, ".") != 0 && strcmp(ptr->d_name, "System Volume Information") != 0 && strcmp(ptr->d_name, ".thumbs") != 0)
        {

          memset(pic_name, 0, 200);
          // utils_u2g(ptr->d_name, strlen(ptr->d_name), pic_name, sizeof(pic_name));
          strcat(pic_name, ptr->d_name);

          for (i = 0; i < 64; i++)
          {
            if (i < strlen(pic_name))
            {
              G_usbnameset.usb_info[G_usbnameset.sum].name[i] = pic_name[i];
            }
            else
            {
              G_usbnameset.usb_info[G_usbnameset.sum].name[i] = 0;
            }
          }

          // printf("pic_name :%s \n", G_usbnameset.usb_info[G_usbnameset.sum].name);

          strcat(pic_path, path);
          strcat(pic_path, "/");
          strcat(pic_path, ptr->d_name);

          res = -1;
          res = lstat(pic_path, &statbuf);

          if (S_ISDIR(statbuf.st_mode) == 0)
          {

            if (pic_name[strlen(pic_name) - 1] == 'e' && pic_name[strlen(pic_name) - 2] == 'd' && pic_name[strlen(pic_name) - 3] == 'o' && pic_name[strlen(pic_name) - 4] == 'c' && pic_name[strlen(pic_name) - 5] == 'g' && pic_name[strlen(pic_name) - 6] == '.')
            {
              memset(G_usbnameset.usb_info[G_usbnameset.sum].type, 0, 16);
              strcpy(G_usbnameset.usb_info[G_usbnameset.sum].type, "gcode");
              G_usbnameset.usb_info[G_usbnameset.sum].pic = 111;
            }
            else if (S_ISDIR(statbuf.st_mode) == 0 && pic_name[strlen(pic_name) - 1] == 't' && pic_name[strlen(pic_name) - 2] == 'f' && pic_name[strlen(pic_name) - 3] == 't' && pic_name[0] == 'F' && pic_name[1] == 'D' && pic_name[2] == 'M')
            {
              memset(G_usbnameset.usb_info[G_usbnameset.sum].type, 0, 16);
              strcpy(G_usbnameset.usb_info[G_usbnameset.sum].type, "tft");
              G_usbnameset.usb_info[G_usbnameset.sum].pic = 110;
            }
            else if (S_ISDIR(statbuf.st_mode) == 0 && pic_name[strlen(pic_name) - 1] == 'g' && pic_name[strlen(pic_name) - 2] == 'f' && pic_name[strlen(pic_name) - 3] == 'c')
            {
              memset(G_usbnameset.usb_info[G_usbnameset.sum].type, 0, 16);
              strcpy(G_usbnameset.usb_info[G_usbnameset.sum].type, "cfg");
              G_usbnameset.usb_info[G_usbnameset.sum].pic = 110;
            }
            else
            {
              memset(G_usbnameset.usb_info[G_usbnameset.sum].type, 0, 16);
              strcpy(G_usbnameset.usb_info[G_usbnameset.sum].type, "word");
              G_usbnameset.usb_info[G_usbnameset.sum].pic = 110;
            }
          }
          else
          {
            memset(G_usbnameset.usb_info[G_usbnameset.sum].type, 0, 16);
            strcpy(G_usbnameset.usb_info[G_usbnameset.sum].type, "folder");

            G_usbnameset.usb_info[G_usbnameset.sum].pic = 109;
          }

          // printf("pic_type :%s \n", G_usbnameset.usb_info[G_usbnameset.sum].type);

          if (G_usbnameset.sum < 200)
          {
            G_usbnameset.sum++;
          }
          memset(pic_name, 0, sizeof(pic_name));
          memset(pic_path, 0, sizeof(pic_path));
        }
      }
    }
  }

  closedir(fd_dir);
  return -1;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_local_fddir
功能: 本地目录文件遍历与分类
参数:
  - path[] : 要遍历的目录路径
返回值: int - 固定返回-1
说明:
  遍历本地目录,将文件信息存入G_localnameset结构体,
  根据扩展名分类为gcode/tft/word/folder
*********************************************************************
*/
int utils_local_fddir(char path[])
{
  // lancaigang260324: 目录句柄;
  DIR *fd_dir;
  int i;
  struct dirent *ptr; /* 读取的文件名或子文件夹信息 */
  char *user_path = NULL;

  char pic_name[200] = {0};
  char gcode_name[1024] = {0};
  char pic_path[200] = {0};

  struct stat statbuf;
  int res;

  user_path = path;

  /* 2. 打开目录 */
  // if (!user_path)
  // 	user_path = DEFAULT_DIR_PATH;

  fd_dir = opendir(user_path);
  if (!fd_dir)
  {
    // printf("ERR: 打开目录%s失败！\n", user_path);
    return -1;
  }
  // printf("父目录名：%s\n", user_path);

  memset(G_localnameset.path, 0, 128);
  strcat(G_localnameset.path, user_path);

  // printf(" user_path: %s \n", user_path);
  // printf(" G_localnameset.path: %s \n", G_localnameset.path);
  // // printf(" G_UsbPath: %s \n", G_UsbPath);
  //"/home/mks/printer_data/gcodes/USB";
  memset(G_localnameset.relativepath, 0, 128);
  for (i = 30; i < strlen(G_localnameset.path); i++)
  {
    G_localnameset.relativepath[i - 30] = G_localnameset.path[i];
  }
  // printf("G_localnameset.path :%s\n", G_localnameset.relativepath);

  if (strcmp(path, G_LocalPath) == 0)
  {

    G_localnameset.sum = 0;
    /* 3. 遍历文件夹 */
    ptr = (struct dirent *)(-1);
    while (ptr)
    {
      ptr = readdir(fd_dir);
      if (ptr)
      {
        // // printf("name: %s %d\n", ptr->d_name,strlen(ptr->d_name));

        if (strcmp(ptr->d_name, ".") != 0 && strcmp(ptr->d_name, "..") != 0 && strcmp(ptr->d_name, "System Volume Information") != 0 && strcmp(ptr->d_name, "USB") != 0 && strcmp(ptr->d_name, "USB_1") != 0 && strcmp(ptr->d_name, "USB") != 0 && strcmp(ptr->d_name, ".thumbs") != 0)
        {

          memset(pic_name, 0, 200);
          // utils_u2g(ptr->d_name, strlen(ptr->d_name), pic_name, sizeof(pic_name));
          strcat(pic_name, ptr->d_name);

          for (i = 0; i < 64; i++)
          {
            if (i < strlen(pic_name))
            {
              G_localnameset.local_info[G_localnameset.sum].name[i] = pic_name[i];
            }
            else
            {
              G_localnameset.local_info[G_localnameset.sum].name[i] = 0;
            }
          }

          // printf("pic_name :%s \n", G_localnameset.local_info[G_localnameset.sum].name);

          strcat(pic_path, path);
          strcat(pic_path, "/");
          strcat(pic_path, ptr->d_name);

          res = -1;
          res = lstat(pic_path, &statbuf);

          if (S_ISDIR(statbuf.st_mode) == 0)
          {

            if (pic_name[strlen(pic_name) - 1] == 'e' && pic_name[strlen(pic_name) - 2] == 'd' && pic_name[strlen(pic_name) - 3] == 'o' && pic_name[strlen(pic_name) - 4] == 'c' && pic_name[strlen(pic_name) - 5] == 'g' && pic_name[strlen(pic_name) - 6] == '.')
            {
              memset(G_localnameset.local_info[G_localnameset.sum].type, 0, 16);
              strcpy(G_localnameset.local_info[G_localnameset.sum].type, "gcode");
              G_localnameset.local_info[G_localnameset.sum].pic = 111;
            }
            else if (S_ISDIR(statbuf.st_mode) == 0 && pic_name[strlen(pic_name) - 1] == 't' && pic_name[strlen(pic_name) - 2] == 'f' && pic_name[strlen(pic_name) - 3] == 't' && pic_name[0] == 'F' && pic_name[1] == 'D' && pic_name[2] == 'M')
            {
              memset(G_localnameset.local_info[G_localnameset.sum].type, 0, 16);
              strcpy(G_localnameset.local_info[G_localnameset.sum].type, "tft");
              G_localnameset.local_info[G_localnameset.sum].pic = 110;
            }
            else
            {
              memset(G_localnameset.local_info[G_localnameset.sum].type, 0, 16);
              strcpy(G_localnameset.local_info[G_localnameset.sum].type, "word");
              G_localnameset.local_info[G_localnameset.sum].pic = 110;
            }
          }
          else
          {
            memset(G_localnameset.local_info[G_localnameset.sum].type, 0, 16);
            strcpy(G_localnameset.local_info[G_localnameset.sum].type, "folder");
            G_localnameset.local_info[G_localnameset.sum].pic = 109;
          }

          // printf("pic_type :%s \n", G_localnameset.local_info[G_localnameset.sum].type);

          if (G_localnameset.sum < 200)
          {
            G_localnameset.sum++;
          }
          memset(pic_name, 0, sizeof(pic_name));
          memset(pic_path, 0, sizeof(pic_path));
        }
      }
    }
  }
  else
  {
    G_localnameset.sum = 0;
    /* 3. 遍历文件夹 */
    ptr = (struct dirent *)(-1);
    while (ptr)
    {
      ptr = readdir(fd_dir);
      if (ptr)
      {
        // // printf("name: %s %d\n", ptr->d_name,strlen(ptr->d_name));

        if (strcmp(ptr->d_name, ".") != 0 && strcmp(ptr->d_name, "System Volume Information") != 0 && strcmp(ptr->d_name, ".thumbs") != 0)
        {

          memset(pic_name, 0, 200);
          // utils_u2g(ptr->d_name, strlen(ptr->d_name), pic_name, sizeof(pic_name));
          strcat(pic_name, ptr->d_name);

          for (i = 0; i < 64; i++)
          {
            if (i < strlen(pic_name))
            {
              G_localnameset.local_info[G_localnameset.sum].name[i] = pic_name[i];
            }
            else
            {
              G_localnameset.local_info[G_localnameset.sum].name[i] = 0;
            }
          }

          // printf("pic_name :%s \n", G_localnameset.local_info[G_localnameset.sum].name);

          strcat(pic_path, path);
          strcat(pic_path, "/");
          strcat(pic_path, ptr->d_name);

          res = -1;
          res = lstat(pic_path, &statbuf);

          if (S_ISDIR(statbuf.st_mode) == 0)
          {

            if (pic_name[strlen(pic_name) - 1] == 'e' && pic_name[strlen(pic_name) - 2] == 'd' && pic_name[strlen(pic_name) - 3] == 'o' && pic_name[strlen(pic_name) - 4] == 'c' && pic_name[strlen(pic_name) - 5] == 'g' && pic_name[strlen(pic_name) - 6] == '.')
            {
              memset(G_localnameset.local_info[G_localnameset.sum].type, 0, 16);
              strcpy(G_localnameset.local_info[G_localnameset.sum].type, "gcode");
              G_localnameset.local_info[G_localnameset.sum].pic = 111;
            }
            else if (S_ISDIR(statbuf.st_mode) == 0 && pic_name[strlen(pic_name) - 1] == 't' && pic_name[strlen(pic_name) - 2] == 'f' && pic_name[strlen(pic_name) - 3] == 't' && pic_name[0] == 'F' && pic_name[1] == 'D' && pic_name[2] == 'M')
            {
              memset(G_localnameset.local_info[G_localnameset.sum].type, 0, 16);
              strcpy(G_localnameset.local_info[G_localnameset.sum].type, "tft");
              G_localnameset.local_info[G_localnameset.sum].pic = 110;
            }
            else
            {
              memset(G_localnameset.local_info[G_localnameset.sum].type, 0, 16);
              strcpy(G_localnameset.local_info[G_localnameset.sum].type, "word");
              G_localnameset.local_info[G_localnameset.sum].pic = 110;
            }
          }
          else
          {
            memset(G_localnameset.local_info[G_localnameset.sum].type, 0, 16);
            strcpy(G_localnameset.local_info[G_localnameset.sum].type, "folder");

            G_localnameset.local_info[G_localnameset.sum].pic = 109;
          }

          // printf("pic_type :%s \n", G_localnameset.local_info[G_localnameset.sum].type);

          if (G_localnameset.sum < 200)
          {
            G_localnameset.sum++;
          }
          memset(pic_name, 0, sizeof(pic_name));
          memset(pic_path, 0, sizeof(pic_path));
        }
      }
    }
  }

  closedir(fd_dir);
  return -1;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_check_klipper_mcu_usb_by_id
功能: 检查并同步串口设备by-id
参数: void
返回值: int - 0=成功,-1=失败
说明:
  比较配置文件中的串口ID与系统实际ID,
  如果不一致则更新配置文件
*********************************************************************
*/
int utils_check_klipper_mcu_usb_by_id()
{
  // lancaigang260324: 配置文件和系统ID存储;
  char config_id[STR_LEN] = "";
  char system_id[STR_LEN] = "";
  // lancaigang260324: 提取配置文件中的串行端口ID;
  #if MAIN_VERSION == MKS_VERSION
  FILE *file = fopen("/home/mks/printer_data/config/printer_MCU.cfg", "r");
  #else
  FILE *file = fopen("/home/prz/printer_data/config/printer_MCU.cfg", "r");
  #endif
  if (file == NULL){
    printf("无法打开配置文件\n");
    return -1;
  }
  char line[256];
  int foundConfigId = 0;
  while (fgets(line, sizeof(line), file) != NULL){
    if (!foundConfigId && strstr(line, "serial: /dev/serial/by-id/") != NULL){
      const char *prefix = "serial: /dev/serial/by-id/";
      char *start = strstr(line, prefix);
      if (start != NULL){
        start += strlen(prefix);
        strncpy(config_id, start, STR_LEN - 1);
        config_id[STR_LEN - 1] = '\0';              // lancaigang260324: 确保字符串终止符;
        config_id[strcspn(config_id, "\n")] = '\0'; // lancaigang260324: 去除换行;
        foundConfigId = 1;
      }
    }
  }
  fclose(file);
  // lancaigang260324: 获取系统上的串行端口ID;
  FILE *fp = popen("ls /dev/serial/by-id | head -n 1", "r");
  if (fp == NULL){
    printf("无法执行命令\n");
    return -1;
  }
  if (fgets(system_id, sizeof(system_id), fp) != NULL){
    system_id[strcspn(system_id, "\n")] = '\0'; // lancaigang260324: 去除换行符;
    system_id[STR_LEN - 1] = '\0';              // lancaigang260324: 强制字符串终止;
  }
  else{
    printf("未找到任何系统串行端口ID\n");
    pclose(fp);
    return -1;
  }
  pclose(fp);
  // lancaigang260324: 打印调试信息;
  printf("Config ID: %s (len: %zu)\n", config_id, strlen(config_id));
  printf("System ID: %s (len: %zu)\n", system_id, strlen(system_id));
  // lancaigang260324: 比较并更新配置文件;
  const char *target_prefix = "serial: /dev/serial/by-id/";
  // lancaigang260324: 如果长度不一致或内容不一致则更新;
  int should_update = 0;
  if (strlen(config_id) != strlen(system_id))
    should_update = 1;
  else if (strncmp(config_id, system_id, strlen(config_id)) != 0)
    should_update = 1;
  if (should_update){
    #if MAIN_VERSION == MKS_VERSION
    FILE *readFile = fopen("/home/mks/printer_data/config/printer_MCU.cfg", "r");
    FILE *writeFile = fopen("/home/mks/printer_data/config/printer_MCU.cfg.tmp", "w");
    #else
    FILE *readFile = fopen("/home/prz/printer_data/config/printer_MCU.cfg", "r");
    FILE *writeFile = fopen("/home/prz/printer_data/config/printer_MCU.cfg.tmp", "w");
    #endif
    if (readFile == NULL || writeFile == NULL){
      printf("无法打开文件进行读写\n");
      if (readFile)
        fclose(readFile);
      if (writeFile)
        fclose(writeFile);
      return -1;
    }
    char buffer[256];
    while (fgets(buffer, sizeof(buffer), readFile) != NULL){
      // lancaigang260324: 判断是否是目标行;
      if (strncmp(buffer, target_prefix, strlen(target_prefix)) == 0){
        char newEntry[STR_LEN + 32];
        snprintf(newEntry, sizeof(newEntry), "serial: /dev/serial/by-id/%s\n", system_id);
        fputs(newEntry, writeFile);
        printf("写入新行: %s", newEntry);
      }
      else{
        fputs(buffer, writeFile);
      }
    }
    fclose(readFile);
    fclose(writeFile);
    #if MAIN_VERSION == MKS_VERSION
    // lancaigang260324: 替换原文件先重命名再删除;
    if (rename("/home/mks/printer_data/config/printer_MCU.cfg.tmp", "/home/mks/printer_data/config/printer_MCU.cfg") != 0){
      printf("无法重命名临时文件\n");
      remove("/home/mks/printer_data/config/printer_MCU.cfg.tmp");
      return -1;
    }
    #else
    // lancaigang260324: 替换原文件先重命名再删除;
    if (rename("/home/prz/printer_data/config/printer_MCU.cfg.tmp", "/home/prz/printer_data/config/printer_MCU.cfg") != 0){
      printf("无法重命名临时文件\n");
      remove("/home/prz/printer_data/config/printer_MCU.cfg.tmp");
      return -1;
    }
    #endif
    printf("配置文件已成功更新。\n");
  }
  else{
    printf("by-id 一致，无需更新。\n");
  }
  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_UsbUpdateCFG
功能: USB更新配置文件
参数:
  - path[] : USB目录路径
返回值: int - -1=失败
说明:
  从USB更新printer.cfg/printer_MCU.cfg等配置文件
*********************************************************************
*/
int utils_UsbUpdateCFG(char path[])
{
  cfg_archive_snapshot("pre-update");
  // lancaigang260324: 命令字符串缓冲区;
  char Lo_update[256] = {0};
  // lancaigang260324: 目录句柄;
  DIR *fd_dir;
  // lancaigang260324: 文件条目信息;
  struct dirent *ptr;
  char *user_path = NULL;

  struct stat statbuf;

  user_path = path;

  fd_dir = opendir(user_path);
  if (!fd_dir)
  {
    return -1;
  }

  ptr = (struct dirent *)(-1);
  while (ptr)
  {
    ptr = readdir(fd_dir);
    if (ptr)
    {
      if (strcmp(ptr->d_name, ".") != 0 && strcmp(ptr->d_name, "..") != 0)
      {

#if MAIN_VERSION == MKS_VERSION
        //----------------------------------------------
        if (S_ISDIR(statbuf.st_mode) == 0 && strcmp(ptr->d_name, "printer.cfg") == 0)
        {
          system("rm /home/mks/printer_data/config/printer-20*_*.cfg");
          usleep(8000);
          memset(Lo_update, 0, 256);
          sprintf(Lo_update, "cp %s/printer.cfg  /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/", user_path);
          printf("\n%s\n", Lo_update);
          system(Lo_update);

          sleep(1);
          system("sync");

          replace_config_in_file_inplace("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/printer.cfg", "/home/mks/printer_data/config/printer.cfg"); // lancaigang260324: 保存配置缺少切刀配置;
          printf("更改完成\n");

          sleep(1);

          memset(Lo_update, 0, 256);
          sprintf(Lo_update, "cp %s/printer.cfg  /home/mks/printer_data/config/", "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/");
          printf("\n%s\n", Lo_update);
          system(Lo_update);

          // sleep(1);
          // printf("G_Cutting_blade_position\n");
          // modify_config_file("/home/mks/printer_data/config/printer.cfg", "fila_cut_x_pos", G_Cutting_blade_position);
          // sleep(1);

          printf("end\n");
          sleep(1);
          // usleep(5000);
          // memset(Lo_update, 0, 256);
          // sprintf(Lo_update, "cp %s/printer.cfg  /home/mks/printer_data/config/", user_path);
          // printf("\n%s\n", Lo_update);
          // system(Lo_update);

          // return 1;
        }
        if (S_ISDIR(statbuf.st_mode) == 0 && strcmp(ptr->d_name, "printer_gcode_macro.cfg") == 0)
        {
          system("rm /home/mks/printer_data/config/printer-20*_*.cfg");
          usleep(8000);
          memset(Lo_update, 0, 256);
          sprintf(Lo_update, "cp %s/printer_gcode_macro.cfg  /home/mks/printer_data/config/", user_path);
          printf("\n%s\n", Lo_update);
          system(Lo_update);
          sleep(1);
          // return 1;
        }
        if (S_ISDIR(statbuf.st_mode) == 0 && strcmp(ptr->d_name, "printer_MCU.cfg") == 0)
        {
          memset(Lo_update, 0, 256);
          sprintf(Lo_update, "cp %s/printer_MCU.cfg  /home/mks/printer_data/config/", user_path);
          printf("\n%s\n", Lo_update);
          system(Lo_update);
          usleep(3);
          system("sync");
          utils_check_klipper_mcu_usb_by_id();
          // return 1;
        }
        //----------------------------------------------
#else
        //----------------------------------------------
        if (S_ISDIR(statbuf.st_mode) == 0 && strcmp(ptr->d_name, "printer_prz.cfg") == 0)
        {
          system("rm /home/prz/printer_data/config/printer-20*_*.cfg");
          usleep(8000);
          memset(Lo_update, 0, 256);
          sprintf(Lo_update, "cp %s/printer_prz.cfg  /home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/printer.cfg", user_path);
          printf("\n%s\n", Lo_update);
          system(Lo_update);

          sleep(1);
          system("sync");

          replace_config_in_file_inplace("/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/printer.cfg", "/home/prz/printer_data/config/printer.cfg"); // lancaigang260324: 保存配置缺少切刀配置;
          printf("更改完成\n");

          sleep(1);

          memset(Lo_update, 0, 256);
          sprintf(Lo_update, "cp %s/printer.cfg  /home/prz/printer_data/config/", "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/");
          printf("\n%s\n", Lo_update);
          system(Lo_update);

          // sleep(1);
          // printf("G_Cutting_blade_position\n");
          // modify_config_file("/home/prz/printer_data/config/printer.cfg", "fila_cut_x_pos", G_Cutting_blade_position);
          // sleep(1);

          printf("end\n");
          sleep(1);
          // usleep(5000);
          // memset(Lo_update, 0, 256);
          // sprintf(Lo_update, "cp %s/printer.cfg  /home/prz/printer_data/config/", user_path);
          // printf("\n%s\n", Lo_update);
          // system(Lo_update);

          // return 1;
        }
        if (S_ISDIR(statbuf.st_mode) == 0 && strcmp(ptr->d_name, "printer_gcode_macro_prz.cfg") == 0)
        {
          system("rm /home/prz/printer_data/config/printer-20*_*.cfg");
          usleep(8000);
          memset(Lo_update, 0, 256);
          sprintf(Lo_update, "cp %s/printer_gcode_macro_prz.cfg  /home/prz/printer_data/config/printer_gcode_macro.cfg", user_path);
          printf("\n%s\n", Lo_update);
          system(Lo_update);
          sleep(1);
          // return 1;
        }
        if (S_ISDIR(statbuf.st_mode) == 0 && strcmp(ptr->d_name, "printer_MCU_prz.cfg") == 0)
        {
          memset(Lo_update, 0, 256);
          sprintf(Lo_update, "cp %s/printer_MCU_prz.cfg  /home/prz/printer_data/config/printer_MCU.cfg", user_path);
          printf("\n%s\n", Lo_update);
          system(Lo_update);
          usleep(3);
          system("sync");
          utils_check_klipper_mcu_usb_by_id();
          // return 1;
        }
        //----------------------------------------------
#endif

        /**
         * [32位linux c 判断路径是 目录还是文件]
         * 函数 stat（）用于获取一个文件路径的信息，并把获取到的信息放到结构体 struct stat 中
         * 宏 S_ISDIR（）用于判断一个文件路径是不是一个目录，是则返回1，否则返回0
         * 宏 S_ISREG（）用于判断一个文件路径是不是一个普通文件，是则返回1，否则返回0
         */
      }
    }
  }

  sleep(1);
  closedir(fd_dir);
  return -1;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_FirstUpdate_fddir
功能: 查找首次更新文件
参数:
  - path[] : 目录路径
返回值: int - 1=找到,-1=未找到
说明:
  查找 FIRST_FDM.tft 或 UPDATERR_FDM.tft 文件,
  找到后路径存入 G_Updatepath
*********************************************************************
*/
int utils_FirstUpdate_fddir(char path[])
{
  // lancaigang260324: 目录句柄;
  DIR *fd_dir;
  // lancaigang260324: 文件条目信息;
  struct dirent *ptr;
  char *user_path = NULL;

  char pic_name[1024] = {0};
  char gcode_name[1024] = {0};
  char pic_path[200] = {0};

  struct stat statbuf;
  int res;

  user_path = path;

  /* 2. 打开目录 */
  // if (!user_path)
  // 	user_path = DEFAULT_DIR_PATH;

  fd_dir = opendir(user_path);
  if (!fd_dir)
  {
    // printf("ERR: 打开目录%s失败！\n", user_path);
    return -1;
  }
  // printf("父目录名：%s\n", user_path);

  /* 3. 遍历文件夹 */
  ptr = (struct dirent *)(-1);
  while (ptr)
  {
    ptr = readdir(fd_dir);
    if (ptr)
    {
      // // printf("name: %s %d\n", ptr->d_name,strlen(ptr->d_name));

      if (strcmp(ptr->d_name, ".") != 0 && strcmp(ptr->d_name, "..") != 0)
      {
        strcat(pic_name, ptr->d_name);

        strcat(pic_path, path);
        strcat(pic_path, "/");
        strcat(pic_path, ptr->d_name);

        res = -1;
        res = lstat(pic_path, &statbuf);

        // printf("pic_path: %s \n", pic_path);
        // printf("pic_name123: %s \n", pic_name);

        int i;
        for (i = 0; i < strlen(pic_name); i++)
        {
          // printf("%lX", pic_name[i]);
        }

        // printf(" \n");
        memset(pic_name, 0, 200);
        // utils_u2g(ptr->d_name, strlen(ptr->d_name), pic_name, sizeof(pic_name));

        for (i = 0; i < strlen(pic_name); i++)
        {
          // printf("%lX", pic_name[i]);
        }

        // printf(" \n");

        if (S_ISDIR(statbuf.st_mode) == 0 && strcmp(ptr->d_name, "FIRST_FDM.tft") == 0)
        {
          memset(G_Updatepath, 0, 200);
          strcat(G_Updatepath, pic_path);
          return 1;
        }
        if (S_ISDIR(statbuf.st_mode) == 0 && strcmp(ptr->d_name, "UPDATERR_FDM.tft") == 0)
        {
          memset(G_Updatepath, 0, 200);
          strcat(G_Updatepath, pic_path);
          return 1;
        }
        memset(pic_name, 0, sizeof(pic_name));
        memset(pic_path, 0, sizeof(pic_path)); // lancaigang260324: 清空数组;
        /**
         * [32位linux c 判断路径是 目录还是文件]
         * 函数 stat（）用于获取一个文件路径的信息，并把获取到的信息放到结构体 struct stat 中
         * 宏 S_ISDIR（）用于判断一个文件路径是不是一个目录，是则返回1，否则返回0
         * 宏 S_ISREG（）用于判断一个文件路径是不是一个普通文件，是则返回1，否则返回0
         */
      }
    }
  }

  closedir(fd_dir);
  return -1;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_Update_fddir
功能: 查找更新文件写入G_Updatepath
参数:
  - path[] : 目录路径
返回值: int - 1=找到,-1=未找到
说明:
  遍历目录查找 FDM*.tft 更新文件,
  找到后路径存入 G_Updatepath
*********************************************************************
*/
int utils_Update_fddir(char path[])
{
  // lancaigang260324: 目录句柄;
  DIR *fd_dir;
  // lancaigang260324: 文件条目信息;
  struct dirent *ptr;
  char *user_path = NULL;

  char pic_name[1024] = {0};
  char gcode_name[1024] = {0};
  char pic_path[200] = {0};

  struct stat statbuf;
  int res;

  user_path = path;

  /* 2. 打开目录 */
  // if (!user_path)
  // 	user_path = DEFAULT_DIR_PATH;

  fd_dir = opendir(user_path);
  if (!fd_dir)
  {
    // // printf("ERR: 打开目录%s失败！\n", user_path);
    return -1;
  }
  // // printf("父目录名：%s\n", user_path);

  /* 3. 遍历文件夹 */
  ptr = (struct dirent *)(-1);
  while (ptr)
  {
    ptr = readdir(fd_dir);
    if (ptr)
    {
      // // printf("name: %s %d\n", ptr->d_name,strlen(ptr->d_name));

      if (strcmp(ptr->d_name, ".") != 0 && strcmp(ptr->d_name, "..") != 0)
      {
        strcat(pic_name, ptr->d_name);

        strcat(pic_path, path);
        strcat(pic_path, "/");
        strcat(pic_path, ptr->d_name);

        res = -1;
        res = lstat(pic_path, &statbuf);

        // printf("pic_path: %s \n", pic_path);
        // printf("pic_name: %s \n", pic_name);

        if (S_ISDIR(statbuf.st_mode) == 0 && pic_name[strlen(pic_name) - 1] == 't' && pic_name[strlen(pic_name) - 2] == 'f' && pic_name[strlen(pic_name) - 3] == 't' && pic_name[0] == 'F' && pic_name[1] == 'D' && pic_name[2] == 'M')
        {
          memset(G_Updatepath, 0, 200);
          strcat(G_Updatepath, pic_path);
          // printf("----------------------------\n");
          // printf("G_Updatepath: %s \n", G_Updatepath);
          return 1;
        }
        memset(pic_name, 0, sizeof(pic_name));
        memset(pic_path, 0, sizeof(pic_path)); // lancaigang260324: 清空数组;
        /**
         * [32位linux c 判断路径是 目录还是文件]
         * 函数 stat（）用于获取一个文件路径的信息，并把获取到的信息放到结构体 struct stat 中
         * 宏 S_ISDIR（）用于判断一个文件路径是不是一个目录，是则返回1，否则返回0
         * 宏 S_ISREG（）用于判断一个文件路径是不是一个普通文件，是则返回1，否则返回0
         */
      }
    }
  }

  closedir(fd_dir);
  return -1;
}
/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_uart_send_string
功能: 串口发送字符串(Nextion协议)
参数:
  - Uartfd : 串口文件描述符
  - str[] : 要发送的字符串
  - length : 字符串长度
  - addr : 地址(0表示不发送地址)
  - isend : 是否发送结束符(3个0xFF)
返回值: void
说明:
  按Nextion串口屏协议发送命令字符串
*********************************************************************
*/
void utils_uart_send_string(int Uartfd, char str[], int length, uint16_t addr, int isend)
{
  // printf(" str: %s - %d \n", str, length);
  int ret;
  char endbytes[3] = {0xFF, 0XFF, 0XFF};
  char addrbytes[2] = {0};
  PRZ_LOG_PINK("=====UART TX DATA:%s,%d", str, length); // lancaigang260324: 添加日志;
  if (addr != 0){
    addrbytes[0] = (addr & 0xff);
    addrbytes[1] = (addr >> 8);
    ret = write(Uartfd, addrbytes, 2);
    // // printf("ret : %d , addrbytes: %s\n",ret,addrbytes);
  }
  ret = write(Uartfd, str, length);
  // // printf("ret : %d , str: %s - %d \n",ret,str,length);
  if (isend == 1){
    ret = write(Uartfd, endbytes, 3);
    // // printf("ret : %d \n",ret);
  }
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: Utils_on_usb_3
功能: 开启USB 3.0电源
参数: void
返回值: int - 成功返回0,失败返回-1
说明:
  通过GPIO控制USB 3.0电源开关
*********************************************************************
*/
int Utils_on_usb_3()
{

  char *chipname = "gpiochip0"; //
  unsigned int line_num_15 = 0; //

  int val;
  struct gpiod_chip *chip;

  struct gpiod_line *line15;
  int i, ret;

  // lancaigang260324: 查找gpio_chip;
  chip = gpiod_chip_open_by_name(chipname);
  if (!chip)
  {
    return -1;
  }

  // lancaigang260324: 查找gpio_line;
  line15 = gpiod_chip_get_line(chip, line_num_15);
  if (!line15)
  {
    return -1;
  }

  // lancaigang260324: 将GPIO1_15设置为输出;
  ret = gpiod_line_request_output(line15, CONSUMER, GPIOD_LINE_ACTIVE_STATE_HIGH);
  if (ret < 0)
  {
    return -1;
  }
  val = 1;
  ret = gpiod_line_set_value(line15, val); // lancaigang260324: 设置输出状态;
  if (ret < 0)
  {
    return -1;
  }

  gpiod_line_release(line15);
  gpiod_chip_close(chip);

  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_on_device_led
功能: 开启LED灯
参数: void
返回值: int - 成功返回0,失败返回-1
说明:
  通过GPIO控制LED灯开关(GPIO2_15或GPIO0_16)
*********************************************************************
*/
int utils_on_device_led()
{
  #if MAIN_VERSION == MKS_VERSION
  char *chipname = "gpiochip2"; // GPIO2
  unsigned int line_num_15 = 15; //
  #else
  char *chipname = "gpiochip0"; // GPIO2
  unsigned int line_num_15 = 16; //
  #endif
  int val;
  struct gpiod_chip *chip;
  struct gpiod_line *line15;
  int i, ret;
  // lancaigang260324: 查找gpio_chip;
  chip = gpiod_chip_open_by_name(chipname);
  if (!chip){
    // printf("Open chip by name failed. name: %s\n", chipname);
    return -1;
  }
  // lancaigang260324: 查找gpio_line;
  line15 = gpiod_chip_get_line(chip, line_num_15);
  if (!line15){
    // printf("Get line failed. line_num: %u\n", line_num_15);
    return -1;
  }
  // lancaigang260324: 将GPIO1_15设置为输出;
  ret = gpiod_line_request_output(line15, CONSUMER, GPIOD_LINE_ACTIVE_STATE_HIGH);
  if (ret < 0){
    // printf("Request line17 as output failed\n");
    return -1;
  }
  val = 1;
  ret = gpiod_line_set_value(line15, val); // lancaigang260324: 设置输出状态;
  if (ret < 0){
    // printf("Set line15 output failed. val: %u\n", val);
    return -1;
  }
  // ret = gpiod_line_get_value(line15);
  // // printf("ret : %d\n", ret);
  gpiod_line_release(line15);
  gpiod_chip_close(chip);
  g_dev_led_status = 1;
  // websocket_pthread_client_send("{\"id\":31147,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P0 LED_State=1\"}}");
  g_in_printing_data_st.LED_STATES_Standby = 1;
  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_off_device_led
功能: 关闭LED灯
参数: void
返回值: int - 0=成功,-1=失败
说明:
  通过GPIO控制关闭LED灯,并更新g_dev_led_status状态
*********************************************************************
*/
int utils_off_device_led()
{
  #if MAIN_VERSION == MKS_VERSION
  // lancaigang260324: MKS版本GPIO配置;
  char *chipname = "gpiochip2"; // GPIO2
  unsigned int line_num_15 = 15;
  #else
  char *chipname = "gpiochip0"; // GPIO2
  unsigned int line_num_15 = 16; //
  #endif
  int val;
  struct gpiod_chip *chip;
  struct gpiod_line *line15;
  int i, ret;
  // lancaigang260324: 查找gpio_chip;
  chip = gpiod_chip_open_by_name(chipname);
  if (!chip){
    // printf("Open chip by name failed. name: %s\n", chipname);
    return -1;
  }
  // lancaigang260324: 查找gpio_line;
  line15 = gpiod_chip_get_line(chip, line_num_15);
  if (!line15){
    // printf("Get line failed. line_num: %u\n", line_num_15);
    return -1;
  }
  // lancaigang260324: 将GPIO1_15设置为输出;
  ret = gpiod_line_request_output(line15, CONSUMER, GPIOD_LINE_ACTIVE_STATE_HIGH);
  if (ret < 0){
    // printf("Request line17 as output failed\n");
    return -1;
  }
  val = 0;
  ret = gpiod_line_set_value(line15, val); // lancaigang260324: 设置输出状态;
  if (ret < 0){
    // printf("Set line15 output failed. val: %u\n", val);
    return -1;
  }
  gpiod_line_release(line15);
  gpiod_chip_close(chip);
  g_dev_led_status = 0;
  // websocket_pthread_client_send("{\"id\":31146,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P0 LED_State=0\"}}");
  g_in_printing_data_st.LED_STATES_Standby = 1;
  return 0;
}
/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_get_led_status
功能: 查询LED灯状态并通过WebSocket发送
参数: void
返回值: int - 始终返回1
说明:
  根据全局变量g_dev_led_status状态,通过WebSocket发送对应的状态脚本
*********************************************************************
*/
int utils_get_led_status()
{
  // lancaigang260324: 如果值为1则灯是开启的如果值为0则灯是关闭的;
  if (g_dev_led_status == 1){
    //lancaigang260324: 如果值为1则灯是开启的如果值为0则灯是关闭的;
    websocket_pthread_client_send("{\"id\":31148,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P0 LED_State=1\"}}");
  }
  else{
    //lancaigang260324: 如果值为0则灯是关闭的;
    websocket_pthread_client_send("{\"id\":31249,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P0 LED_State=0\"}}");
  }
  return 1;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_findbt
功能: 在字符串中查找子串
参数:
  - bt1[] : 主字符串
  - bt2[] : 要查找的子串
返回值: int - 找到返回匹配结束位置,-1=未找到
说明:
  逐字符扫描bt1,匹配bt2的所有字符则返回索引
*********************************************************************
*/
int utils_findbt(char bt1[], char bt2[])
{
  int findid = 0;
  int index = 0;
  while (index < strlen(bt1))
  {
    if (bt1[index] == bt2[findid])
    {
      findid++;
      if (findid >= strlen(bt2))
        return index;
    }
    else
    {
      findid = 0;
    }
    index++;
  }
  return -1;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: Utils_Data_Analysis
功能: 将字符转换为GBK码(ASCII码)
参数:
  - data : 输入字符('0'-'9','A'-'Z'等)
返回值: int - 对应的GBK/ASCII码值
说明:
  字符映射表:数字/大写字母/小写字母/常用符号
*********************************************************************
*/
int Utils_Data_Analysis(char data)
{

  if (data == '0')
  {
    return 0x30;
  }
  if (data == '1')
  {
    return 0x31;
  }
  if (data == '2')
  {
    return 0x32;
  }
  if (data == '3')
  {
    return 0x33;
  }
  if (data == '4')
  {
    return 0x34;
  }
  if (data == '5')
  {
    return 0x35;
  }
  if (data == '6')
  {
    return 0x36;
  }
  if (data == '7')
  {
    return 0x37;
  }
  if (data == '8')
  {
    return 0x38;
  }
  if (data == '9')
  {
    return 0x39;
  }

  if (data == 'q')
  {
    return 0x71;
  }
  if (data == 'w')
  {
    return 0x77;
  }
  if (data == 'e')
  {
    return 0x65;
  }
  if (data == 'r')
  {
    return 0x72;
  }
  if (data == 't')
  {
    return 0x74;
  }
  if (data == 'y')
  {
    return 0x79;
  }
  if (data == 'u')
  {
    return 0x75;
  }
  if (data == 'i')
  {
    return 0x69;
  }
  if (data == 'o')
  {
    return 0x6F;
  }
  if (data == 'p')
  {
    return 0x70;
  }

  if (data == 'Q')
  {
    return 0x51;
  }
  if (data == 'W')
  {
    return 0x57;
  }
  if (data == 'E')
  {
    return 0x45;
  }
  if (data == 'R')
  {
    return 0x52;
  }
  if (data == 'T')
  {
    return 0x54;
  }
  if (data == 'Y')
  {
    return 0x59;
  }
  if (data == 'U')
  {
    return 0x55;
  }
  if (data == 'I')
  {
    return 0x49;
  }
  if (data == 'O')
  {
    return 0x4F;
  }
  if (data == 'P')
  {
    return 0x50;
  }

  if (data == 'A')
  {
    return 0x41;
  }
  if (data == 'S')
  {
    return 0x53;
  }
  if (data == 'D')
  {
    return 0x44;
  }
  if (data == 'F')
  {
    return 0x46;
  }
  if (data == 'G')
  {
    return 0x47;
  }
  if (data == 'H')
  {
    return 0x48;
  }
  if (data == 'J')
  {
    return 0x4A;
  }
  if (data == 'K')
  {
    return 0x4B;
  }
  if (data == 'L')
  {
    return 0x4C;
  }
  if (data == ':')
  {
    return 0x3A;
  }

  if (data == 'a')
  {
    return 0x61;
  }
  if (data == 's')
  {
    return 0x73;
  }
  if (data == 'd')
  {
    return 0x64;
  }
  if (data == 'f')
  {
    return 0x66;
  }
  if (data == 'g')
  {
    return 0x67;
  }
  if (data == 'h')
  {
    return 0x68;
  }
  if (data == 'j')
  {
    return 0x6A;
  }
  if (data == 'k')
  {
    return 0x6B;
  }
  if (data == 'l')
  {
    return 0x6C;
  }
  if (data == ';')
  {
    return 0x3B;
  }

  if (data == 'Z')
  {
    return 0x5A;
  }
  if (data == 'X')
  {
    return 0x58;
  }
  if (data == 'C')
  {
    return 0x43;
  }
  if (data == 'V')
  {
    return 0x56;
  }
  if (data == 'B')
  {
    return 0x42;
  }
  if (data == 'N')
  {
    return 0x4E;
  }
  if (data == 'M')
  {
    return 0x4D;
  }
  if (data == '<')
  {
    return 0x3C;
  }
  if (data == '>')
  {
    return 0x3E;
  }
  if (data == '?')
  {
    return 0x3F;
  }

  if (data == 'z')
  {
    return 0x7A;
  }
  if (data == 'x')
  {
    return 0x78;
  }
  if (data == 'c')
  {
    return 0x63;
  }
  if (data == 'v')
  {
    return 0x76;
  }
  if (data == 'b')
  {
    return 0x62;
  }
  if (data == 'n')
  {
    return 0x6E;
  }
  if (data == 'm')
  {
    return 0x6D;
  }
  if (data == ',')
  {
    return 0x2C;
  }
  if (data == '.')
  {
    return 0x2E;
  }
  if (data == '/')
  {
    return 0x2F;
  }

  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: Utils_Data_Analysis_Int
功能: 将整数(0-9)转换为GBK数字码
参数:
  - data : 输入整数(0-9)
返回值: int - 对应的GBK/ASCII码值(0x30-0x39)
说明:
  数字0-9对应ASCII码0x30-0x39
*********************************************************************
*/
int Utils_Data_Analysis_Int(int data)
{

  if (data == 0)
  {
    return 0x30;
  }
  if (data == 1)
  {
    return 0x31;
  }
  if (data == 2)
  {
    return 0x32;
  }
  if (data == 3)
  {
    return 0x33;
  }
  if (data == 4)
  {
    return 0x34;
  }
  if (data == 5)
  {
    return 0x35;
  }
  if (data == 6)
  {
    return 0x36;
  }
  if (data == 7)
  {
    return 0x37;
  }
  if (data == 8)
  {
    return 0x38;
  }
  if (data == 9)
  {
    return 0x39;
  }
  return 0x30;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_uart_setup
功能: 默认串口配置(8N1,115200波特率)
参数:
  - fd : 串口文件描述符
返回值: int - 成功返回0,失败返回-1
说明:
  1. 获取当前termios配置
  2. 设置CLOCAL+CREAD,禁用流控制
  3. 设置8位数据位,无校验,1位停止位
  4. 设置波特率115200
  5. 刷新输入缓冲区并应用新配置
*********************************************************************
*/
int utils_uart_setup(int fd)
{
  struct termios options;

  // lancaigang260324: 获取原有串口配置;
  if (tcgetattr(fd, &options) < 0)
  {
    return -1;
  }

  // lancaigang260324: 修改控制模式保证程序不会占用串口;
  options.c_cflag |= CLOCAL;

  // lancaigang260324: 修改控制模式能够从串口读取数据;
  options.c_cflag |= CREAD;

  // lancaigang260324: 不使用流控制;
  options.c_cflag &= ~CRTSCTS;

  // lancaigang260324: 设置数据位;
  options.c_cflag &= ~CSIZE;
  options.c_cflag |= CS8;

  // lancaigang260324: 设置奇偶校验位;
  options.c_cflag &= ~PARENB;
  options.c_iflag &= ~INPCK;

  // lancaigang260324: 设置停止位;
  options.c_cflag &= ~CSTOPB;

  // lancaigang260324: 设置最少字符和等待时间;
  options.c_cc[VMIN] = 1;  // lancaigang260324: 读数据的最小字节数;
  options.c_cc[VTIME] = 0; // lancaigang260324: 等待第1个数据单位是10s;

  // lancaigang260324: 修改输出模式原始数据输出;
  options.c_oflag &= ~OPOST;
  options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);

  // lancaigang260324: 设置波特率;
  // cfsetispeed(&options, B9600);
  // cfsetospeed(&options, B9600);
  cfsetispeed(&options, B115200);
  cfsetospeed(&options, B115200);

  // lancaigang260324: 清空终端未完成的数据;
  tcflush(fd, TCIFLUSH);

  // lancaigang260324: 设置新属性;
  if (tcsetattr(fd, TCSANOW, &options) < 0)
  {
    return -1;
  }

  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: Utils_pic_send
功能: 发送图片文件到串口屏(使用twfile协议)
参数:
  - path : 图片文件路径(e.g. "./output.jpg")
返回值: int - 1=成功,-1=失败
说明:
  1. 打开文件并获取大小
  2. 发送twfile指令
  3. 等待串口屏响应(0xFE FF FF FF)
  4. 分包发送图片数据
  5. 等待ACK确认
*********************************************************************
*/
#define UTILS_MAX_PACKET_SIZE 4096   //lancaigang260324: 最大包大小;  
#define UTILS_HEADER_SIZE 12         //lancaigang260324: 头部大小;  
#define UTILS_RETRY_MAX 3            //lancaigang260324: 最大重试次数;  
#define UTILS_RESPONSE_TIMEOUT_MS 1000  //lancaigang260324: 响应超时毫秒;  
// lancaigang260330: 缩略图发送全局超时(20秒);
#define THUMBNAIL_SEND_TIMEOUT_SEC 20

int Utils_pic_send(char path[])
{
  FILE *fd = NULL;
  long file_size;
  int ret;
  uint8_t send_buffer[UTILS_HEADER_SIZE + UTILS_MAX_PACKET_SIZE];
  uint8_t response[10];
  uint16_t packet_id = 0;
  int fdownsize = 0;
  int result = -1;

  // lancaigang260330: 记录函数入口时间用于全局超时检测;
  struct timespec ts_start;
  clock_gettime(CLOCK_MONOTONIC, &ts_start);

  printf("[INFO] Starting Utils_pic_send for file: %s\n", path);

  // lancaigang260324: 打开文件;
  fd = fopen(path, "rb");
  if (!fd)
  {
    printf("[ERROR] Open file failed: %s\n", strerror(errno));
    goto cleanup;
  }

  // lancaigang260324: 获取文件大小;
  fseek(fd, 0, SEEK_END);
  file_size = ftell(fd);
  if (file_size <= 0)
  {
    printf("[ERROR] Invalid file size: %ld\n", file_size);
    goto cleanup;
  }
  fseek(fd, 0, SEEK_SET);
  printf("[INFO] File size: %ld bytes\n", file_size);

  // lancaigang260324: 设置串口为115200;
  // utils_uart_setup_115200(g_uart_screen_fd);
  ret = utils_fd_read_buffer_with_timeout(g_uart_screen_fd, response, 10, UTILS_RESPONSE_TIMEOUT_MS);
  printf("1111111111、\n");

  tcflush(g_uart_screen_fd, TCIOFLUSH);
  usleep(20000);

  // lancaigang260324: 构造twfile指令必须以\r结尾;
  char cmd[256];
  snprintf(cmd, sizeof(cmd), "twfile \"ram/1.jpg\",%ld", file_size); //
  printf("[INFO] Sending command: %s", cmd);
  utils_uart_send_string(g_uart_screen_fd, cmd, strlen(cmd), 0, TRUE);
  usleep(15000);
  // tcflush(g_uart_screen_fd, TCIOFLUSH);

  // lancaigang260324: 等待0xFE_FF_FF_FF_4字节;
  int retry = 0;
  while (retry < UTILS_RETRY_MAX)
  {
    // lancaigang260330: 等待透传模式响应时检查全局超时;
    {
      struct timespec ts_now;
      clock_gettime(CLOCK_MONOTONIC, &ts_now);
      long elapsed_sec = ts_now.tv_sec - ts_start.tv_sec;
      if (elapsed_sec >= THUMBNAIL_SEND_TIMEOUT_SEC)
      {
        PRZ_LOG_ERROR("Utils_pic_send: 缩略图发送超时(%ld秒), 放弃等待透传模式\n", elapsed_sec);
        goto cleanup;
      }
    }
    tcflush(g_uart_screen_fd, TCIOFLUSH);
    memset(response, 0, sizeof(response));
    ret = utils_fd_read_buffer_with_timeout(g_uart_screen_fd, response, 10, UTILS_RESPONSE_TIMEOUT_MS);
    printf("[data] Expected , got: ");
    for (int i = 0; i < ret; i++)
      printf("%02X ", response[i]);
    printf("(data_ret %d)\n", ret);
    if ((response[0] == 0xFE && response[1] == 0xFF && response[2] == 0xFF && response[3] == 0xFF) || (response[4] == 0xFE && response[5] == 0xFF && response[6] == 0xFF && response[7] == 0xFF) || ret == 0)
    {
      printf("[SUCCESS] Received 0xFE FF FF FF, entering transparent mode.\n");
      break;
    }
    else
    {
      printf("[WARN] Expected 0xFE FF FF FF, got: ");
      for (int i = 0; i < ret; i++)
        printf("%02X ", response[i]);
      printf("(retry %d)\n", retry + 1);
      usleep(30000);
      utils_uart_send_string(g_uart_screen_fd, cmd, strlen(cmd), 0, TRUE);
      usleep(15000);
      retry++;
    }
  }

  if (retry >= UTILS_RETRY_MAX)
  {
    printf("[ERROR] Failed to enter transparent mode\n");
    goto send_exit_packet;
  }

  // lancaigang260324: 开始分包发送;
  while (fdownsize < file_size)
  {
    int data_size = (file_size - fdownsize > UTILS_MAX_PACKET_SIZE) ? UTILS_MAX_PACKET_SIZE : (file_size - fdownsize);
    uint8_t *data_ptr = send_buffer + UTILS_HEADER_SIZE;

    size_t n = fread(data_ptr, 1, data_size, fd);
    if (n != data_size)
    {
      printf("[ERROR] fread failed, read %zu bytes, expected %d\n", n, data_size);
      goto send_exit_packet;
    }

    // lancaigang260324: 构造包头;
    send_buffer[0] = 0x3a;
    send_buffer[1] = 0xa1;
    send_buffer[2] = 0xbb;
    send_buffer[3] = 0x44;
    send_buffer[4] = 0x7f;
    send_buffer[5] = 0xff;
    send_buffer[6] = 0xfe;
    send_buffer[7] = 0x00;                     // lancaigang260324: 无校验;
    send_buffer[8] = packet_id & 0xFF;         // lancaigang260324: 包ID低字节;
    send_buffer[9] = (packet_id >> 8) & 0xFF;  // lancaigang260324: 包ID高字节;
    send_buffer[10] = data_size & 0xFF;        // lancaigang260324: 数据大小低字节;
    send_buffer[11] = (data_size >> 8) & 0xFF; // lancaigang260324: 数据大小高字节;

    printf("[SEND] Packet ID: %d, Data Size: %d\n", packet_id, data_size);

    // lancaigang260324: 发送并等待响应;
    int send_success = 0;
    int attempt = 0;
    while (attempt < UTILS_RETRY_MAX && !send_success)
    {
      // lancaigang260330: 发包等待ACK时检查全局超时;
      {
        struct timespec ts_now;
        clock_gettime(CLOCK_MONOTONIC, &ts_now);
        long elapsed_sec = ts_now.tv_sec - ts_start.tv_sec;
        if (elapsed_sec >= THUMBNAIL_SEND_TIMEOUT_SEC)
        {
          PRZ_LOG_ERROR("Utils_pic_send: 缩略图发送超时(%ld秒), 放弃发送数据包 %d\n", elapsed_sec, packet_id);
          goto send_exit_packet;
        }
      }
      ret = write(g_uart_screen_fd, send_buffer, UTILS_HEADER_SIZE + data_size);
      if (ret != UTILS_HEADER_SIZE + data_size)
      {
        printf("[ERROR] write failed, sent %d bytes\n", ret);
        goto send_exit_packet;
      }
      printf("[SEND] Sent packet %d (attempt %d)\n", packet_id, attempt + 1);

      // lancaigang260324: 先尝试读1字节可能是0x05或0x04;
      memset(response, 0, sizeof(response));
      ret = utils_fd_read_buffer_with_timeout(g_uart_screen_fd, response, 1, UTILS_RESPONSE_TIMEOUT_MS);
      if (ret == 1)
      {
        if (response[0] == 0x05)
        {
          printf("[SUCCESS] ACK 0x05 received for packet %d\n", packet_id);
          send_success = 1;
        }
        else if (response[0] == 0x04)
        {
          printf("[WARN] NACK 0x04 received, retrying...\n");
        }
        else if (response[0] == 0xFD)
        {
          // lancaigang260324: 可能是0xFD_FF_FF_FF传输完成;
          printf("[INFO] Received 0xFD, checking for completion...\n");
          ret = utils_fd_read_buffer_with_timeout(g_uart_screen_fd, response + 1, 3, 100);
          if (ret == 3 && response[1] == 0xFF && response[2] == 0xFF && response[3] == 0xFF)
          {
            printf("[SUCCESS] Received 0xFD FF FF FF, transfer complete.\n");
            fdownsize += data_size; // lancaigang260324: 更新进度;
            result = 1;             // lancaigang260324: 成功;
            goto cleanup;           // lancaigang260324: 直接成功退出;
          }
          else
          {
            printf("[WARN] Incomplete 0xFD response\n");
          }
        }
        else
        {
          printf("[WARN] Unexpected byte: 0x%02X\n", response[0]);
        }
      }
      else
      {
        printf("[TIMEOUT] No response for packet %d\n", packet_id);
      }

      attempt++;
      if (!send_success && attempt < UTILS_RETRY_MAX)
      {
        usleep(20000); // lancaigang260324: 延迟重试;
      }
    }

    if (!send_success)
    {
      printf("[ERROR] Max retry exceeded for packet %d\n", packet_id);
      goto send_exit_packet;
    }

    fdownsize += data_size;
    packet_id++;
    if (packet_id > 0xFFFF)
    {
      printf("[ERROR] packet_id overflow\n");
      goto send_exit_packet;
    }
  }

  // lancaigang260324: 所有包发送完等待0xFD_FF_FF_FF;
  printf("[INFO] All packets sent, waiting for 0xFD FF FF FF...\n");
  // lancaigang260330: 等待最终完成响应时检查全局超时;
  {
    struct timespec ts_now;
    clock_gettime(CLOCK_MONOTONIC, &ts_now);
    long elapsed_sec = ts_now.tv_sec - ts_start.tv_sec;
    if (elapsed_sec >= THUMBNAIL_SEND_TIMEOUT_SEC)
    {
      PRZ_LOG_ERROR("Utils_pic_send: 缩略图发送超时(%ld秒), 放弃等待完成响应\n", elapsed_sec);
      goto send_exit_packet;
    }
  }
  memset(response, 0, sizeof(response));
  ret = utils_fd_read_buffer_with_timeout(g_uart_screen_fd, response, 4, UTILS_RESPONSE_TIMEOUT_MS * 2);
  if (ret == 4 && response[0] == 0xFD && response[1] == 0xFF && response[2] == 0xFF && response[3] == 0xFF)
  {
    printf("[SUCCESS] Received 0xFD FF FF FF, transfer complete.\n");
    result = 1;
  }
  else
  {
    printf("[WARN] Expected 0xFD FF FF FF, got: ");
    for (int i = 0; i < ret; i++)
      printf("%02X ", response[i]);
    printf("\n");
    result = 1; // lancaigang260324: 仍视为成功部分屏可能不发;
  }

  goto cleanup;

send_exit_packet:
  printf("[INFO] Aborting transfer...\n");
  tcflush(g_uart_screen_fd, TCIOFLUSH);
  usleep(50000);

  // lancaigang260324: 发送exit_packet_0xFFFF;
  uint8_t exit_packet[12] = {0x3a, 0xa1, 0xbb, 0x44,
                             0x7f, 0xff, 0xfe, 0x00,
                             0xff, 0xff, 0x00, 0x00};
  write(g_uart_screen_fd, exit_packet, 12);
  printf("[SENT] exit packet (0xFFFF)\n");
  usleep(100000);

  // lancaigang260324: 尝试读取0xFD_FF_FF_FF;
  uint8_t resp[4];
  ret = utils_fd_read_buffer_with_timeout(g_uart_screen_fd, resp, 4, 300);
  if (ret == 4 && resp[0] == 0xFD && resp[1] == 0xFF && resp[2] == 0xFF && resp[3] == 0xFF)
  {
    printf("[SUCCESS] Received 0xFD FF FF FF, exited transparent mode.\n");
  }
  else
  {
    printf("[WARN] No 0xFD FF FF FF received.\n");
  }

cleanup:
  g_thumb_picture_send_flag = 0;  //lcg260407: 缩略图发送完成, 清除标志;
  if (fd)
    fclose(fd);
  usleep(100000);

  return result; // 1 成功，-1 失败
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_fd_read_buffer_with_timeout
功能: 带超时的串口读取(非阻塞)
参数:
  - fd : 文件描述符
  - buf : 缓冲区
  - count : 期望字节数
  - timeout_ms : 超时毫秒数
返回值: int - 实际读取字节数,超时返回0
说明:
  1. 使用select()实现超时等待
  2. 超时时返回0,否则返回读取字节数
*********************************************************************
*/
int utils_fd_read_buffer_with_timeout(int fd, void *buf, size_t count, int timeout_ms)
{
  fd_set readfds;
  struct timeval tv;
  FD_ZERO(&readfds);
  FD_SET(fd, &readfds);
  tv.tv_sec = timeout_ms / 1000;
  tv.tv_usec = (timeout_ms % 1000) * 1000;
  // lancaigang260324: 使用select等待可读;  
  int ret = select(fd + 1, &readfds, NULL, NULL, &tv);
  if (ret > 0){
    // lancaigang260324: 有数据可读,调用read读取;
    return read(fd, buf, count);
  }
  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: checkFile
功能: 检查文件是否存在且非空
参数:
  - filename : 文件路径
返回值: int - 1=文件存在且非空,0=不存在或为空
说明:
  1. 使用stat获取文件信息
  2. 检查文件大小是否为0
*********************************************************************
*/
int checkFile(const char *filename)
{
  struct stat fileStat;
  // lancaigang260324: 获取文件信息;  
  if (stat(filename, &fileStat) == 0)
  {
    printf("文件: %s 存在。\n", filename);
    // lancaigang260324: 检查文件是否为空;  
    if (fileStat.st_size == 0)
    {
      printf("文件为空。\n");
      return 0;
    }
    else
    {
      printf("文件不为空，大小为 %ld 字节。\n", fileStat.st_size);
      return 1;
    }
  }
  else
  {
    printf("文件: %s 不存在或无法访问。\n", filename);
    return 0;
  }
  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_uart_setup_9600
功能: 配置串口为9600,8,N,1
参数:
  - fd : 串口文件描述符
返回值: int - 成功返回0,失败返回-1
说明:
  1. 获取当前串口配置
  2. 设置数据位8,无校验,停止位1
  3. 设置波特率9600
*********************************************************************
*/
int utils_uart_setup_9600(int fd)
{
  struct termios options;

  // lancaigang260324: 获取原有串口配置;  
  if (tcgetattr(fd, &options) < 0)
  {
    return -1;
  }

  // lancaigang260324: 修改控制模式,保证程序不会占用串口;  
  options.c_cflag |= CLOCAL;
  options.c_cflag |= CREAD;
  options.c_cflag &= ~CRTSCTS;

  // lancaigang260324: 设置数据位8;  
  options.c_cflag &= ~CSIZE;
  options.c_cflag |= CS8;

  // lancaigang260324: 无奇偶校验;  
  options.c_cflag &= ~PARENB;
  options.c_iflag &= ~INPCK;

  // lancaigang260324: 停止位1;  
  options.c_cflag &= ~CSTOPB;

  // lancaigang260324: 设置最少字符和等待时间;  
  options.c_cc[VMIN] = 1;
  options.c_cc[VTIME] = 0;

  // lancaigang260324: 原始数据输出;  
  options.c_oflag &= ~OPOST;
  options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);

  // lancaigang260324: 设置波特率9600;  
  cfsetispeed(&options, B9600);
  cfsetospeed(&options, B9600);

  // lancaigang260324: 清空终端未完成的数据;  
  tcflush(fd, TCIFLUSH);

  // lancaigang260324: 设置新属性;  
  if (tcsetattr(fd, TCSANOW, &options) < 0)
  {
    return -1;
  }

  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_uart_setup_115200
功能: 配置串口为115200,8,N,1
参数:
  - fd : 串口文件描述符
返回值: int - 成功返回0,失败返回-1
说明:
  1. 获取当前串口配置
  2. 设置数据位8,无校验,停止位1
  3. 设置波特率115200
*********************************************************************
*/
int utils_uart_setup_115200(int fd)
{
  struct termios options;

  // lancaigang260324: 获取原有串口配置;  
  if (tcgetattr(fd, &options) < 0)
  {
    return -1;
  }

  // lancaigang260324: 修改控制模式;  
  options.c_cflag |= CLOCAL;
  options.c_cflag |= CREAD;
  options.c_cflag &= ~CRTSCTS;

  // lancaigang260324: 设置数据位8;  
  options.c_cflag &= ~CSIZE;
  options.c_cflag |= CS8;

  // lancaigang260324: 无奇偶校验;  
  options.c_cflag &= ~PARENB;
  options.c_iflag &= ~INPCK;

  // lancaigang260324: 停止位1;  
  options.c_cflag &= ~CSTOPB;

  // lancaigang260324: 设置最少字符和等待时间;  
  options.c_cc[VMIN] = 1;
  options.c_cc[VTIME] = 0;

  // lancaigang260324: 原始数据输出;  
  options.c_oflag &= ~OPOST;
  options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);

  // lancaigang260324: 设置波特率115200;  
  cfsetispeed(&options, B115200);
  cfsetospeed(&options, B115200);

  // lancaigang260324: 清空终端未完成的数据;  
  tcflush(fd, TCIFLUSH);

  // lancaigang260324: 设置新属性;  
  if (tcsetattr(fd, TCSANOW, &options) < 0)
  {
    return -1;
  }

  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_uart_setup_921600
功能: 配置串口为921600,8,N,1
参数:
  - fd : 串口文件描述符
返回值: int - 成功返回0,失败返回-1
说明:
  1. 获取当前串口配置
  2. 设置数据位8,无校验,停止位1
  3. 设置波特率921600
*********************************************************************
*/
int utils_uart_setup_921600(int fd)
{
  struct termios options;

  // lancaigang260324: 获取原有串口配置;  
  if (tcgetattr(fd, &options) < 0)
  {
    return -1;
  }

  // lancaigang260324: 修改控制模式;  
  options.c_cflag |= CLOCAL;
  options.c_cflag |= CREAD;
  options.c_cflag &= ~CRTSCTS;

  // lancaigang260324: 设置数据位8;  
  options.c_cflag &= ~CSIZE;
  options.c_cflag |= CS8;

  // lancaigang260324: 无奇偶校验;  
  options.c_cflag &= ~PARENB;
  options.c_iflag &= ~INPCK;

  // lancaigang260324: 停止位1;  
  options.c_cflag &= ~CSTOPB;

  // lancaigang260324: 设置最少字符和等待时间;  
  options.c_cc[VMIN] = 1;
  options.c_cc[VTIME] = 0;

  // lancaigang260324: 原始数据输出;  
  options.c_oflag &= ~OPOST;
  options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);

  // lancaigang260324: 设置波特率921600;  
  cfsetispeed(&options, B921600);
  cfsetospeed(&options, B921600);

  // lancaigang260324: 清空终端未完成的数据;  
  tcflush(fd, TCIFLUSH);

  // lancaigang260324: 设置新属性;  
  if (tcsetattr(fd, TCSANOW, &options) < 0)
  {
    return -1;
  }

  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_code_convert
功能: iconv字符编码转换包装函数
参数:
  - from_charset : 源字符集名称(e.g. "utf-8")
  - to_charset : 目标字符集名称(e.g. "gb2312")
  - inbuf : 输入缓冲区
  - inlen : 输入长度
  - outbuf : 输出缓冲区
  - outlen : 输出缓冲区长度
返回值: int - 成功返回0,失败返回-1
说明:
  1. 打开iconv转换句柄
  2. 执行编码转换
  3. 关闭句柄
*********************************************************************
*/
int utils_code_convert(char *from_charset, char *to_charset, char *inbuf, size_t inlen, char *outbuf, size_t outlen)
{
  iconv_t cd;
  char **pin = &inbuf;
  char **pout = &outbuf;

  // lancaigang260324: 打开iconv转换句柄;  
  cd = iconv_open(to_charset, from_charset);
  if (cd == 0)
    return -1;
  // lancaigang260324: 清空输出缓冲区;  
  memset(outbuf, 0, outlen);
  // lancaigang260324: 执行编码转换;  
  if (iconv(cd, pin, &inlen, pout, &outlen) == -1)
    return -1;
  // lancaigang260324: 关闭句柄并结束字符串;  
  iconv_close(cd);
  *pout = '\0';

  return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_u2g
功能: UTF-8转GB2312编码
参数:
  - inbuf : UTF-8输入缓冲区
  - inlen : 输入长度
  - outbuf : GB2312输出缓冲区
  - outlen : 输出缓冲区长度
返回值: int - 成功返回0,失败返回-1
说明:
  调用utils_code_convert实现UTF-8到GB2312的转换
*********************************************************************
*/
int utils_u2g(char *inbuf, size_t inlen, char *outbuf, size_t outlen)
{
  return utils_code_convert("utf-8", "gb2312", inbuf, inlen, outbuf, outlen);
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_g2u
功能: GB2312转UTF-8编码
参数:
  - inbuf : GB2312输入缓冲区
  - inlen : 输入长度
  - outbuf : UTF-8输出缓冲区
  - outlen : 输出缓冲区长度
返回值: int - 成功返回0,失败返回-1
说明:
  调用utils_code_convert实现GB2312到UTF-8的转换
*********************************************************************
*/
int utils_g2u(char *inbuf, size_t inlen, char *outbuf, size_t outlen)
{
  return utils_code_convert("gb2312", "utf-8", inbuf, inlen, outbuf, outlen);
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_hex2num
功能: 单个十六进制字符转十进制值
参数:
  - c : 十六进制字符('0'-'9','a'-'f','A'-'F')
返回值: int - 0-15的十进制值,非法字符返回-1
说明:
  用于WiFi名称解析等场景的十六进制转换
*********************************************************************
*/
int utils_hex2num(char c)
{
  // lancaigang260324: 处理数字字符0-9;  
  if (c >= '0' && c <= '9')
    return c - '0';
  // lancaigang260324: 处理小写字母a-f;  
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  // lancaigang260324: 处理大写字母A-F;  
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_hex2byte
功能: 两位十六进制字符串转字节值
参数:
  - hex : 两位十六进制字符串(e.g. "FF")
返回值: int - 0-255的字节值,非法输入返回-1
说明:
  1. 解析高位hex字符
  2. 解析低位hex字符
  3. 组合为字节值
*********************************************************************
*/
int utils_hex2byte(const char *hex)
{
  int a, b;
  // lancaigang260324: 解析高位;  
  a = utils_hex2num(*hex++);
  if (a < 0)
    return -1;
  // lancaigang260324: 解析低位;  
  b = utils_hex2num(*hex++);
  if (b < 0)
    return -1;
  // lancaigang260324: 组合为字节值;  
  return (a << 4) | b;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_printf_decode
功能: 解析转义序列字符串
参数:
  - buf : 输出缓冲区
  - maxlen : 缓冲区最大长度
  - str : 输入字符串(可能包含\x, \n, \r等转义)
返回值: size_t - 解码后的实际长度
说明:
  1. 遍历输入字符串
  2. 处理\\, \", \n, \r, \t, \e, \xHH, \0-7八进制等转义
  3. 主要用于WiFi名称解析
*********************************************************************
*/
size_t utils_printf_decode(unsigned char *buf, size_t maxlen, const char *str)
{
  const char *pos = str;
  size_t len = 0;
  int val;

  // lancaigang260324: 遍历输入字符串;  
  while (*pos)
  {
    // lancaigang260324: 检查缓冲区是否溢出;  
    if (len + 1 >= maxlen)
      break;
    switch (*pos)
    {
    // lancaigang260324: 处理转义字符;  
    case '\\':
      pos++;
      switch (*pos)
      {
      case '\\':
        buf[len++] = '\\';
        pos++;
        break;
      case '"':
        buf[len++] = '"';
        pos++;
        break;
      case 'n':
        buf[len++] = '\n';
        pos++;
        break;
      case 'r':
        buf[len++] = '\r';
        pos++;
        break;
      case 't':
        buf[len++] = '\t';
        pos++;
        break;
      case 'e':
        buf[len++] = '\033';
        pos++;
        break;
      case 'x':
        pos++;
        val = utils_hex2byte(pos);
        if (val < 0)
        {
          val = utils_hex2num(*pos);
          if (val < 0)
            break;
          buf[len++] = val;
          pos++;
        }
        else
        {
          buf[len++] = val;
          pos += 2;
        }
        break;
      case '0':
      case '1':
      case '2':
      case '3':
      case '4':
      case '5':
      case '6':
      case '7':
        val = *pos++ - '0';
        if (*pos >= '0' && *pos <= '7')
          val = val * 8 + (*pos++ - '0');
        if (*pos >= '0' && *pos <= '7')
          val = val * 8 + (*pos++ - '0');
        buf[len++] = val;
        break;
      default:
        break;
      }
      break;
    default:
      buf[len++] = *pos++;
      break;
    }
  }
  if (maxlen > len)
    buf[len] = '\0';

  return len;
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utis_pusbams_state
功能: 判断USB/AMS连接状态并更新串口屏UI
参数: void
返回值: void
说明:
  1. 根据G_usbstates和G_AMSstate的组合判断连接状态
  2. 发送对应的显示/隐藏指令到串口屏
  3. 状态组合: usb+ams, ams单独, usb单独, 无连接
*********************************************************************
*/
void utis_pusbams_state()
{
  //lcg260407: 缩略图传输/升级/文件复制期间, 不允许发送状态栏数据;
  if (g_thumb_picture_send_flag == 1 || g_updating_process_flag == 1 || g_file_choose_data_st.stats == 1) {
    return;
  }
  // lancaigang260324: USB和AMS都已连接;  
  if (G_usbstates == 1 && G_AMSstate == 1){
    printf("usb,ams\n");
    pthread_mutex_lock(&g_uart_screen_lock);
    utils_uart_send_string(g_uart_screen_fd, "G_usb=1", strlen("G_usb=1"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "G_ams=1", strlen("G_ams=1"), 0, TRUE);
    usleep(10);
    //lcg260409: USB和AMS同时连接时分别显示独立图标, 不使用合并图标;
    utils_uart_send_string(g_uart_screen_fd, "vis pusb,1", strlen("vis pusb,1"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis pams,1", strlen("vis pams,1"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis pusbams,0", strlen("vis pusbams,0"), 0, TRUE);
    usleep(10);
    // //lcg260409: 发送图标位置命令, 确保状态变化时位置正确;
    // if (G_app_data.state == 1) {
    //   utils_uart_send_string(g_uart_screen_fd, "pams.x=660", strlen("pams.x=660"), 0, TRUE);
    //   usleep(10);
    //   utils_uart_send_string(g_uart_screen_fd, "pusb.x=620", strlen("pusb.x=620"), 0, TRUE);
    // } else {
    //   utils_uart_send_string(g_uart_screen_fd, "pams.x=700", strlen("pams.x=700"), 0, TRUE);
    //   usleep(10);
    //   utils_uart_send_string(g_uart_screen_fd, "pusb.x=660", strlen("pusb.x=660"), 0, TRUE);
    // }
    pthread_mutex_unlock(&g_uart_screen_lock);
  }
  // lancaigang260324: 仅AMS已连接;  
  else if (G_usbstates == 0 && G_AMSstate == 1){
    printf("ams\n");
    pthread_mutex_lock(&g_uart_screen_lock);
    utils_uart_send_string(g_uart_screen_fd, "G_usb=0", strlen("G_usb=0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "G_ams=1", strlen("G_ams=1"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis pusb,0", strlen("vis pusb,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis pams,1", strlen("vis pams,1"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis pusbams,0", strlen("vis pusbams,0"), 0, TRUE);
    usleep(10);
    // //lcg260409: 发送图标位置命令;
    // if (G_app_data.state == 1) {
    //   utils_uart_send_string(g_uart_screen_fd, "pams.x=660", strlen("pams.x=660"), 0, TRUE);
    // } else {
    //   utils_uart_send_string(g_uart_screen_fd, "pams.x=700", strlen("pams.x=700"), 0, TRUE);
    // }
    pthread_mutex_unlock(&g_uart_screen_lock);
  }
  // lancaigang260324: 仅USB已连接;  
  else if (G_usbstates == 1 && G_AMSstate == 0){
    printf("usb\n");
    pthread_mutex_lock(&g_uart_screen_lock);
    utils_uart_send_string(g_uart_screen_fd, "G_usb=1", strlen("G_usb=1"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "G_ams=0", strlen("G_ams=0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis pusb,1", strlen("vis pusb,1"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis pams,0", strlen("vis pams,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis pusbams,0", strlen("vis pusbams,0"), 0, TRUE);
    usleep(10);
    // //lcg260409: 发送图标位置命令;
    // if (G_app_data.state == 1) {
    //   utils_uart_send_string(g_uart_screen_fd, "pusb.x=660", strlen("pusb.x=660"), 0, TRUE);
    // } else {
    //   utils_uart_send_string(g_uart_screen_fd, "pusb.x=700", strlen("pusb.x=700"), 0, TRUE);
    // }
    pthread_mutex_unlock(&g_uart_screen_lock);
  }
  // lancaigang260324: USB和AMS都未连接;  
  else if (G_usbstates == 0 && G_AMSstate == 0){
    printf("------\n");
    pthread_mutex_lock(&g_uart_screen_lock);
    utils_uart_send_string(g_uart_screen_fd, "G_usb=0", strlen("G_usb=0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "G_ams=0", strlen("G_ams=0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis pusb,0", strlen("vis pusb,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis pams,0", strlen("vis pams,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis pusbams,0", strlen("vis pusbams,0"), 0, TRUE);
    usleep(10);
    pthread_mutex_unlock(&g_uart_screen_lock);
  }
}

/*
*********************************************************************
作者: lancaigang260324
文件: utils.c
函数: utils_Global_Control
功能: 全局串口屏UI控制(批量发送60+指令)
参数:
  - name[] : 机器名称
  - namestrlen : 名称长度
  - usb : USB状态
  - wifi : WiFi状态
返回值: void
说明:
  1. 根据不同参数更新多个页面的UI元素
  2. 包括机器名称/USB状态/WiFi状态等
  3. 向所有有显示区域的页面发送更新指令
*********************************************************************
*/
void utils_Global_Control(char name[], int namestrlen, int usb, int wifi)
{
  char Lo_send[256];
  memset(Lo_send, 0, 256);

  // lancaigang260324: 更新所有页面的机器名称显示;  
  if (namestrlen != 0)
  {
    // first.NAME.txt="asd"
    pthread_mutex_lock(&g_uart_screen_lock);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, "first.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "firstname.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "firstwifi.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "check.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "NoButLoad.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "choose.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "history.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "home.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "print.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "tool.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "setting.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "info.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "setwifi.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "usb.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "printing.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "printfinish.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "manual.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "herdware.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "printerinfo.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "social.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "printerinfo.t0.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "temperature.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "print_tool.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "extruder.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "standby.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "auto.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "filament.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);
    // memset(Lo_send, 0, 256);
    // strcat(Lo_send, "filpic.NAME.txt=\"");
    // strcat(Lo_send, G_MachineName);
    // strcat(Lo_send, "\"");
    // // printf("asd:%s", Lo_send);
    // utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "monochrome.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "system.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "system.temname.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "system.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "local.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "flow.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "offdet.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "setsp.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "setsd.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "language.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "settime.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "Chamber_fan.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "c_cail.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "cutt_cail.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "cutt_arco.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "update_check.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    pthread_mutex_unlock(&g_uart_screen_lock);
  }

  if (usb == 0)
  {
    utis_pusbams_state();
    usleep(10);
    // pthread_mutex_lock(&g_uart_screen_lock);

    // utils_uart_send_string(g_uart_screen_fd, "vis pusb,0", strlen("vis pusb,0"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "G_usb=0", strlen("G_usb=0"), 0, TRUE);
    // usleep(10);

    // pthread_mutex_unlock(&g_uart_screen_lock);

    // utils_uart_send_string(g_uart_screen_fd, "first.pusb.pic=9", strlen("first.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "firstname.pusb.pic=9", strlen("firstname.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "firstwifi.pusb.pic=9", strlen("firstwifi.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "check.pusb.pic=9", strlen("check.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "NoButLoad.pusb.pic=9", strlen("NoButLoad.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "choose.pusb.pic=9", strlen("choose.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "history.pusb.pic=9", strlen("history.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "home.pusb.pic=9", strlen("home.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "print.pusb.pic=9", strlen("print.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "tool.pusb.pic=9", strlen("tool.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "setting.pusb.pic=9", strlen("setting.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "info.pusb.pic=9", strlen("info.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "setwifi.pusb.pic=9", strlen("setwifi.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "usb.pusb.pic=9", strlen("usb.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "printing.pusb.pic=9", strlen("printing.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "printfinish.pusb.pic=9", strlen("printfinish.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "manual.pusb.pic=9", strlen("manual.pusb.pic=9"), 0, TRUE);

    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "herdware.pusb.pic=9", strlen("herdware.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "printerinfo.pusb.pic=9", strlen("printerinfo.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "social.pusb.pic=9", strlen("social.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "temperature.pusb.pic=9", strlen("temperature.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "print_tool.pusb.pic=9", strlen("print_tool.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "extruder.pusb.pic=9", strlen("extruder.pusb.pic=9"), 0, TRUE);

    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "standby.pusb.pic=9", strlen("standby.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "auto.pusb.pic=9", strlen("auto.pusb.pic=9"), 0, TRUE);

    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "filament.pusb.pic=9", strlen("filament.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "filpic.pusb.pic=9", strlen("filpic.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "monochrome.pusb.pic=9", strlen("monochrome.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "system.pusb.pic=9", strlen("system.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "local.pusb.pic=9", strlen("local.pusb.pic=9"), 0, TRUE);

    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "flow.pusb.pic=9", strlen("flow.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "offdet.pusb.pic=9", strlen("offdet.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "setsp.pusb.pic=9", strlen("setsp.pusb.pic=9"), 0, TRUE);
  }

  if (usb == 1)
  {
    utis_pusbams_state();
    usleep(10);
    // pthread_mutex_lock(&g_uart_screen_lock);

    // utils_uart_send_string(g_uart_screen_fd, "vis pusb,1", strlen("vis pusb,1"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "G_usb=1", strlen("G_usb=1"), 0, TRUE);
    // usleep(10);

    // pthread_mutex_unlock(&g_uart_screen_lock);

    // utils_uart_send_string(g_uart_screen_fd, "first.pusb.pic=10", strlen("first.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "firstname.pusb.pic=10", strlen("firstname.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "firstwifi.pusb.pic=10", strlen("firstwifi.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "check.pusb.pic=10", strlen("check.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "NoButLoad.pusb.pic=10", strlen("NoButLoad.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "choose.pusb.pic=10", strlen("choose.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "history.pusb.pic=10", strlen("history.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "home.pusb.pic=10", strlen("home.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "print.pusb.pic=10", strlen("print.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "tool.pusb.pic=10", strlen("tool.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "setting.pusb.pic=10", strlen("setting.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "info.pusb.pic=10", strlen("info.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "setwifi.pusb.pic=10", strlen("setwifi.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "usb.pusb.pic=10", strlen("usb.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "printing.pusb.pic=10", strlen("printing.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "printfinish.pusb.pic=10", strlen("printfinish.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "manual.pusb.pic=10", strlen("manual.pusb.pic=10"), 0, TRUE);

    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "herdware.pusb.pic=10", strlen("herdware.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "printerinfo.pusb.pic=10", strlen("printerinfo.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "social.pusb.pic=10", strlen("social.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "temperature.pusb.pic=10", strlen("temperature.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "print_tool.pusb.pic=10", strlen("print_tool.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "extruder.pusb.pic=10", strlen("extruder.pusb.pic=10"), 0, TRUE);

    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "standby.pusb.pic=10", strlen("standby.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "auto.pusb.pic=10", strlen("auto.pusb.pic=10"), 0, TRUE);

    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "filament.pusb.pic=10", strlen("filament.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "filpic.pusb.pic=10", strlen("filpic.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "monochrome.pusb.pic=10", strlen("monochrome.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "system.pusb.pic=10", strlen("system.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "local.pusb.pic=10", strlen("local.pusb.pic=10"), 0, TRUE);

    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "flow.pusb.pic=10", strlen("flow.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "offdet.pusb.pic=10", strlen("offdet.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "setsp.pusb.pic=10", strlen("setsp.pusb.pic=10"), 0, TRUE);
  }

  if (wifi == 1)
  {
    pthread_mutex_lock(&g_uart_screen_lock);

    utils_uart_send_string(g_uart_screen_fd, "first.pwifi.pic=11", strlen("first.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "firstname.pwifi.pic=11", strlen("firstname.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "firstwifi.pwifi.pic=11", strlen("firstwifi.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "check.pwifi.pic=11", strlen("check.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "NoButLoad.pwifi.pic=11", strlen("NoButLoad.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "choose.pwifi.pic=11", strlen("choose.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "history.pwifi.pic=11", strlen("history.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "home.pwifi.pic=11", strlen("home.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "print.pwifi.pic=11", strlen("print.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "tool.pwifi.pic=11", strlen("tool.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "setting.pwifi.pic=11", strlen("setting.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "info.pwifi.pic=11", strlen("info.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "setwifi.pwifi.pic=11", strlen("setwifi.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "usb.pwifi.pic=11", strlen("usb.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "printing.pwifi.pic=11", strlen("printing.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "printfinish.pwifi.pic=11", strlen("printfinish.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "manual.pwifi.pic=11", strlen("manual.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "herdware.pwifi.pic=11", strlen("herdware.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "printerinfo.pwifi.pic=11", strlen("printerinfo.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "social.pwifi.pic=11", strlen("social.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "temperature.pwifi.pic=11", strlen("temperature.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "print_tool.pwifi.pic=11", strlen("print_tool.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "extruder.pwifi.pic=11", strlen("extruder.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "standby.pwifi.pic=11", strlen("standby.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "auto.pwifi.pic=11", strlen("auto.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "filament.pwifi.pic=11", strlen("filament.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "filpic.pwifi.pic=11", strlen("filpic.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "monochrome.pwifi.pic=11", strlen("monochrome.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "system.pwifi.pic=11", strlen("system.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "local.pwifi.pic=11", strlen("local.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "flow.pwifi.pic=11", strlen("flow.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "offdet.pwifi.pic=11", strlen("offdet.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "setsp.pwifi.pic=11", strlen("setsp.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "setsd.pwifi.pic=11", strlen("setsd.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "language.pwifi.pic=11", strlen("language.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "settime.pwifi.pic=11", strlen("settime.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "Chamber_fan.pwifi.pic=11", strlen("Chamber_fan.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "c_cail.pwifi.pic=11", strlen("c_cail.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "cutt_cail.pwifi.pic=11", strlen("cutt_cail.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "cutt_arco.pwifi.pic=11", strlen("cutt_arco.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "update_check.pwifi.pic=11", strlen("update_check.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "connapp.pwifi.pic=11", strlen("connapp.pwifi.pic=11"), 0, TRUE);

    pthread_mutex_unlock(&g_uart_screen_lock);
  }
  if (wifi == 0)
  {
    pthread_mutex_lock(&g_uart_screen_lock);

    utils_uart_send_string(g_uart_screen_fd, "first.pwifi.pic=12", strlen("first.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "firstname.pwifi.pic=12", strlen("firstname.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "firstwifi.pwifi.pic=12", strlen("firstwifi.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "check.pwifi.pic=12", strlen("check.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "NoButLoad.pwifi.pic=12", strlen("NoButLoad.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "choose.pwifi.pic=12", strlen("choose.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "history.pwifi.pic=12", strlen("history.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "home.pwifi.pic=12", strlen("home.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "print.pwifi.pic=12", strlen("print.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "tool.pwifi.pic=12", strlen("tool.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "setting.pwifi.pic=12", strlen("setting.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "info.pwifi.pic=12", strlen("info.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "setwifi.pwifi.pic=12", strlen("setwifi.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "usb.pwifi.pic=12", strlen("usb.pwifi.pic=12"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "printing.pwifi.pic=12", strlen("printing.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "printfinish.pwifi.pic=12", strlen("printfinish.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "manual.pwifi.pic=12", strlen("manual.pwifi.pic=12"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "herdware.pwifi.pic=12", strlen("herdware.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "printerinfo.pwifi.pic=12", strlen("printerinfo.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "social.pwifi.pic=12", strlen("social.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "temperature.pwifi.pic=12", strlen("temperature.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "print_tool.pwifi.pic=12", strlen("print_tool.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "extruder.pwifi.pic=12", strlen("extruder.pwifi.pic=12"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "standby.pwifi.pic=12", strlen("standby.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "auto.pwifi.pic=12", strlen("auto.pwifi.pic=12"), 0, TRUE);
    //
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "filament.pwifi.pic=12", strlen("filament.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "filpic.pwifi.pic=12", strlen("filpic.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "monochrome.pwifi.pic=12", strlen("monochrome.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "system.pwifi.pic=12", strlen("system.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "local.pwifi.pic=12", strlen("local.pwifi.pic=12"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "flow.pwifi.pic=12", strlen("flow.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "offdet.pwifi.pic=12", strlen("offdet.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "setsp.pwifi.pic=12", strlen("setsp.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "setsd.pwifi.pic=12", strlen("setsd.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "language.pwifi.pic=12", strlen("language.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "settime.pwifi.pic=12", strlen("settime.pwifi.pic=12"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "Chamber_fan.pwifi.pic=12", strlen("Chamber_fan.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "c_cail.pwifi.pic=12", strlen("c_cail.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "cutt_cail.pwifi.pic=12", strlen("cutt_cail.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "cutt_arco.pwifi.pic=12", strlen("cutt_arco.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "update_check.pwifi.pic=12", strlen("update_check.pwifi.pic=12"), 0, TRUE);

    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "connapp.pwifi.pic=12", strlen("connapp.pwifi.pic=12"), 0, TRUE);

    pthread_mutex_unlock(&g_uart_screen_lock);
  }
}



/*
*********************************************************************
作者: lcg260407
文件: utils.c
函数: utils_upgrade_log
功能: 升级流程日志写入, 追加模式写入 /tmp/upgrade.log
参数:
  - fmt : 格式化字符串
  - ... : 可变参数
返回値: 无
说明:
  每条日志自动添加时间戳前缀, 格式: [YYYY-MM-DD HH:MM:SS] 内容\n
  文件以追加模式打开, 写完立即关闭, 确保数据不丢失.
*********************************************************************
*/
void utils_upgrade_log(const char *fmt, ...)
{
    //lcg260407: 日志路径基于可执行文件所在目录, 限制1MB以内;
    char log_path[256];
    ssize_t len = readlink("/proc/self/exe", log_path, sizeof(log_path) - 1);
    if (len <= 0) return;
    log_path[len] = '\0';
    //lcg260407: 截取目录部分, 拼接 upgrade.log;
    char *last_slash = strrchr(log_path, '/');
    if (last_slash) {
        strcpy(last_slash + 1, "upgrade.log");
    } else {
        strcpy(log_path, "upgrade.log");
    }
    const long max_size = 1 * 1024 * 1024;  //lcg260407: 1MB上限;

    //lcg260407: 文件超过1MB时截断重建;
    struct stat st;
    if (stat(log_path, &st) == 0 && st.st_size >= max_size) {
        FILE *fp_trunc = fopen(log_path, "w");
        if (fp_trunc) {
            fprintf(fp_trunc, "[LOG ROTATED] Previous log exceeded 1MB, truncated.\n");
            fclose(fp_trunc);
        }
    }

    FILE *fp = fopen(log_path, "a");
    if (fp == NULL) return;

    //lcg260407: 写入时间戳;
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_buf[32];
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);
    fprintf(fp, "[%s] ", time_buf);

    //lcg260407: 写入日志内容;
    va_list args;
    va_start(args, fmt);
    vfprintf(fp, fmt, args);
    va_end(args);

    fprintf(fp, "\n");
    fclose(fp);
}



/*
*********************************************************************
作者: lcg260403
文件: utils.c
函数: utils_wifi_log
功能: WiFi调试日志写入, 追加模式写入与可执行文件同目录的 wifi.log
参数:
  - fmt : 格式化字符串
  - ... : 可变参数
返回值: 无
说明:
  不依赖 ENABLE_ALL_LOG 编译开关, 始终有效.
  每条日志自动添加时间戳前缀, 格式: [YYYY-MM-DD HH:MM:SS] 内容\n
  文件以追加模式打开, 写完立即关闭, 确保数据不丢失.
  文件超过1MB时截断重建, 防止磁盘占用过大.
*********************************************************************
*/
void utils_wifi_log(const char *fmt, ...)
{
    //lcg260403: 日志路径基于可执行文件所在目录, 限制1MB以内;
    char log_path[256];
    ssize_t len = readlink("/proc/self/exe", log_path, sizeof(log_path) - 1);
    if (len <= 0) return;
    log_path[len] = '\0';
    //lcg260403: 截取目录部分, 拼接 wifi.log;
    char *last_slash = strrchr(log_path, '/');
    if (last_slash) {
        strcpy(last_slash + 1, "wifi.log");
    } else {
        strcpy(log_path, "wifi.log");
    }
    const long max_size = 1 * 1024 * 1024;  //lcg260403: 1MB上限;

    //lcg260403: 文件超过1MB时截断重建;
    struct stat st;
    if (stat(log_path, &st) == 0 && st.st_size >= max_size) {
        FILE *fp_trunc = fopen(log_path, "w");
        if (fp_trunc) {
            fprintf(fp_trunc, "[LOG ROTATED] Previous log exceeded 1MB, truncated.\n");
            fclose(fp_trunc);
        }
    }

    FILE *fp = fopen(log_path, "a");
    if (fp == NULL) return;

    //lcg260403: 写入时间戳;
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_buf[32];
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);
    fprintf(fp, "[%s] ", time_buf);

    //lcg260403: 写入日志内容;
    va_list args;
    va_start(args, fmt);
    vfprintf(fp, fmt, args);
    va_end(args);

    fprintf(fp, "\n");
    fclose(fp);
}


/*
*********************************************************************
作者: lcg260408
文件: utils.c
函数: utils_uds_log
功能: UDS连接/断连/重连关键事件日志写入, 追加模式写入与可执行文件同目录的 uds.log
参数:
  - fmt : 格式化字符串
  - ... : 可变参数
返回值: 无
说明:
  不依赖 ENABLE_ALL_LOG 编译开关, 始终有效.
  每条日志自动添加时间戳前缀, 格式: [YYYY-MM-DD HH:MM:SS] 内容\n
  文件以追加模式打开, 写完立即关闭, 确保数据不丢失.
  文件超过1MB时截断重建, 防止磁盘占用过大.
*********************************************************************
*/
void utils_uds_log(const char *fmt, ...)
{
    //lcg260408: 日志路径基于可执行文件所在目录, 限制1MB以内;
    char log_path[256];
    ssize_t len = readlink("/proc/self/exe", log_path, sizeof(log_path) - 1);
    if (len <= 0) return;
    log_path[len] = '\0';
    //lcg260408: 截取目录部分, 拼接 uds.log;
    char *last_slash = strrchr(log_path, '/');
    if (last_slash) {
        strcpy(last_slash + 1, "uds.log");
    } else {
        strcpy(log_path, "uds.log");
    }
    const long max_size = 1 * 1024 * 1024;  //lcg260408: 1MB上限;

    //lcg260408: 文件超过1MB时截断重建;
    struct stat st;
    if (stat(log_path, &st) == 0 && st.st_size >= max_size) {
        FILE *fp_trunc = fopen(log_path, "w");
        if (fp_trunc) {
            fprintf(fp_trunc, "[LOG ROTATED] Previous log exceeded 1MB, truncated.\n");
            fclose(fp_trunc);
        }
    }

    FILE *fp = fopen(log_path, "a");
    if (fp == NULL) return;

    //lcg260408: 写入时间戳;
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_buf[32];
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);
    fprintf(fp, "[%s] ", time_buf);

    //lcg260408: 写入日志内容;
    va_list args;
    va_start(args, fmt);
    vfprintf(fp, fmt, args);
    va_end(args);

    fprintf(fp, "\n");
    fclose(fp);
}


/*
*********************************************************************
函数: utils_common_log
功能: 通用关键日志写入, 追加模式写入与可执行文件同目录的 common.log
参数:
  - fmt : 格式化字符串
  - ... : 可变参数
返回值: 无
说明:
  不依赖 ENABLE_ALL_LOG 编译开关, 始终有效.
  每条日志自动添加时间戳前缀, 格式: [YYYY-MM-DD HH:MM:SS] 内容\n
  文件以追加模式打开, 写完立即关闭, 确保数据不丢失.
  文件超过1MB时截断重建, 防止磁盘占用过大.
*********************************************************************
*/
//lcg260408: 通用关键日志函数, 各模块均可调用, 日志文件为 common.log;
void utils_common_log(const char *fmt, ...)
{
    //lcg260408: 日志路径基于可执行文件所在目录, 限制1MB以内;
    char log_path[256];
    ssize_t len = readlink("/proc/self/exe", log_path, sizeof(log_path) - 1);
    if (len <= 0) return;
    log_path[len] = '\0';
    //lcg260408: 截取目录部分, 拼接 common.log;
    char *last_slash = strrchr(log_path, '/');
    if (last_slash) {
        strcpy(last_slash + 1, "common.log");
    } else {
        strcpy(log_path, "common.log");
    }
    const long max_size = 1 * 1024 * 1024;  //lcg260408: 1MB上限;

    //lcg260408: 文件超过1MB时截断重建;
    struct stat st;
    if (stat(log_path, &st) == 0 && st.st_size >= max_size) {
        FILE *fp_trunc = fopen(log_path, "w");
        if (fp_trunc) {
            fprintf(fp_trunc, "[LOG ROTATED] Previous log exceeded 1MB, truncated.\n");
            fclose(fp_trunc);
        }
    }

    FILE *fp = fopen(log_path, "a");
    if (fp == NULL) return;

    //lcg260408: 写入时间戳;
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_buf[32];
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);
    fprintf(fp, "[%s] ", time_buf);

    //lcg260408: 写入日志内容;
    va_list args;
    va_start(args, fmt);
    vfprintf(fp, fmt, args);
    va_end(args);

    fprintf(fp, "\n");
    fclose(fp);
}

/*
*********************************************************************
//lcg260408: 系统设置日志函数
函数: utils_system_log
功能: 系统设置关键日志写入, 追加模式写入与可执行文件同目录的 system.log
参数:
  - fmt : 格式化字符串
  - ... : 可变参数
返回值: 无
说明:
  不依赖 ENABLE_ALL_LOG 编译开关, 始终有效.
  每条日志自动添加时间戳前缀, 格式: [YYYY-MM-DD HH:MM:SS] 内容\n
  文件以追加模式打开, 写完立即关闭, 确保数据不丢失.
  文件超过1MB时截断重建, 防止磁盘占用过大.
*********************************************************************
*/
//lcg260408: 系统设置日志函数, 记录语言切换/恢复出厂/屏保设置等关键操作, 日志文件为 system.log;
void utils_system_log(const char *fmt, ...)
{
    //lcg260408: 日志路径基于可执行文件所在目录, 限制1MB以内;
    char log_path[256];
    ssize_t len = readlink("/proc/self/exe", log_path, sizeof(log_path) - 1);
    if (len <= 0) return;
    log_path[len] = '\0';
    //lcg260408: 截取目录部分, 拼接 system.log;
    char *last_slash = strrchr(log_path, '/');
    if (last_slash) {
        strcpy(last_slash + 1, "system.log");
    } else {
        strcpy(log_path, "system.log");
    }
    const long max_size = 1 * 1024 * 1024;  //lcg260408: 1MB上限;

    //lcg260408: 文件超过1MB时截断重建;
    struct stat st;
    if (stat(log_path, &st) == 0 && st.st_size >= max_size) {
        FILE *fp_trunc = fopen(log_path, "w");
        if (fp_trunc) {
            fprintf(fp_trunc, "[LOG ROTATED] Previous log exceeded 1MB, truncated.\n");
            fclose(fp_trunc);
        }
    }

    FILE *fp = fopen(log_path, "a");
    if (fp == NULL) return;

    //lcg260408: 写入时间戳;
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_buf[32];
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);
    fprintf(fp, "[%s] ", time_buf);

    //lcg260408: 写入日志内容;
    va_list args;
    va_start(args, fmt);
    vfprintf(fp, fmt, args);
    va_end(args);

    fprintf(fp, "\n");
    fclose(fp);
}

