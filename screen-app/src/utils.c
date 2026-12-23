#include "./lib/utils.h"
#include "Global.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include <libgen.h> // 提供 dirname() 和 basename() 函数声明

#define BUFFER_SIZE (256 * 1024) // 256KB 缓冲区，适合大文件

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <string.h>

/**
 * @brief 清除 Linux 系统缓存（通过调用本地脚本）
 * @return 成功返回 0，失败返回 -1
 *
 * 注意：
 * - 依赖脚本 run_clear.sh（需包含 sudo 密码）
 * - 脚本必须存在且可执行
 * - 仅用于测试环境，明文密码有安全风险
 */
int clear_system_cache(void)
{

#if MAIN_VERSION == MKS_VERSION
  const char *script_path = "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/run_clear.sh";
#else
  const char *script_path = "1";
  return -1;
#endif

  char command[256];

  // 1. 检查脚本是否存在
  if (access(script_path, F_OK) != 0)
  {
    fprintf(stderr, "[ERROR] 脚本 '%s' 不存在。\n", script_path);
    return -1;
  }

  // 2. 检查是否可读（防止空文件或权限问题）
  if (access(script_path, R_OK) != 0)
  {
    fprintf(stderr, "[ERROR] 脚本 '%s' 不可读，请检查权限。\n", script_path);
    return -1;
  }

  // 3. 如果不可执行，则尝试添加执行权限
  if (access(script_path, X_OK) != 0)
  {
    printf("[INFO] 脚本 '%s' 不可执行，正在添加权限...\n", script_path);
    int perm_result = system("chmod +x run_clear.sh");
    if (WEXITSTATUS(perm_result) != 0)
    {
      fprintf(stderr, "[ERROR] 无法设置脚本执行权限。\n");
      return -1;
    }
    printf("[INFO] 权限设置成功。\n");
  }

  // 4. 构造命令（避免直接拼接恶意字符串）
  snprintf(command, sizeof(command), "%s", script_path);

  // 5. 执行脚本并获取结果
  printf("[ACTION] 正在执行缓存清理...\n");
  int result = system(command);

  // 6. 检查 system() 是否正常调用
  if (result == -1)
  {
    fprintf(stderr, "[ERROR] system() 调用失败，可能系统资源不足。\n");
    return -1;
  }

  // 7. 检查脚本执行是否成功
  if (WIFEXITED(result))
  {
    int exit_code = WEXITSTATUS(result);
    if (exit_code == 0)
    {
      printf("[SUCCESS] ✅ 系统缓存清除完成。\n");
      return 0; // 成功
    }
    else
    {
      fprintf(stderr, "[FAILED] ❌ 脚本执行失败，退出码: %d\n", exit_code);
      return -1;
    }
  }
  else
  {
    fprintf(stderr, "[ERROR] 脚本被信号中断。\n");
    return -1;
  }
}

#include <stdio.h>
#include <string.h>

void remove_newlines(char *str, size_t buf_size)
{
  if (str == NULL || buf_size == 0)
    return;

  char *src = str;
  char *dst = str;
  char *end = str + buf_size - 1; // 最后一个可用位置（留 \0）

  while (*src && dst <= end)
  {
    if (*src == '\n' || *src == '\r')
    {
      // 跳过换行符，不写入
      src++;
    }
    else if (*src == '"')
    {
      // 转义 " 为 \"
      if (dst + 1 >= end)
        break; // 确保有空间写两个字符
      *dst++ = '\\';
      *dst++ = '"';
      src++;
    }
    else
    {
      // 普通字符，直接复制
      *dst++ = *src++;
    }
  }

  // 确保结尾
  if (dst <= end)
  {
    *dst = '\0';
  }
  else
  {
    *end = '\0'; // 强制截断
  }
}
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>

// 判断是否为目录
int is_directory(const char *path)
{
  struct stat st;
  return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

// 递归删除单个文件或目录
int remove_recursive(const char *path)
{
  if (is_directory(path))
  {
    // 是目录：递归遍历并删除内容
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
      // 跳过 . 和 ..
      if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
        continue;

      snprintf(filepath, sizeof(filepath), "%s/%s", path, entry->d_name);

      if (remove_recursive(filepath) != 0)
      {
        closedir(dir);
        return -1;
      }
    }

    closedir(dir);

    // 删除空的目录本身
    if (rmdir(path) != 0)
    {
      perror(path);
      return -1;
    }
    printf("已删除目录: %s\n", path);
  }
  else
  {
    // 是文件，直接删除
    if (remove(path) != 0)
    {
      perror(path);
      return -1;
    }
    printf("已删除文件: %s\n", path);
  }

  return 0;
}

// 清空指定目录下的所有内容（保留目录本身）
int clear_directory(const char *dir_path)
{
  DIR *dir = opendir(dir_path);
  if (!dir)
  {
    perror("opendir 失败");
    return -1;
  }
  closedir(dir); // 确保目录存在且可读

  struct dirent *entry;
  char filepath[1024];
  int deleted_count = 0;

  // 重新打开目录进行遍历
  dir = opendir(dir_path);
  while ((entry = readdir(dir)) != NULL)
  {
    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
      continue;

    snprintf(filepath, sizeof(filepath), "%s/%s", dir_path, entry->d_name);

    if (remove_recursive(filepath) == 0)
    {
      deleted_count++;
    }
  }
  closedir(dir);

  return deleted_count;
}

/**
 * 在字符数组中就地替换第一个匹配的子串
 * @param str         要修改的字符串（必须是可写的字符数组）
 * @param bufferSize  str 所在缓冲区的总字节数（包括 \0）
 * @param oldSubstr   要被替换的子串
 * @param newSubstr   替换成的新字符串
 * @return            1 = 成功, 0 = 失败（未找到或空间不足）
 */
int replaceFirstInPlace(char *str, size_t bufferSize, const char *oldSubstr, const char *newSubstr)
{
  // 参数校验
  if (!str || !oldSubstr || !newSubstr || bufferSize == 0)
  {
    return 0;
  }

  size_t oldLen = strlen(oldSubstr);
  if (oldLen == 0)
  {
    return 0; // 替换空串视为成功（无操作）
  }

  size_t newLen = strlen(newSubstr);

  // 查找第一个匹配位置
  char *pos = strstr(str, oldSubstr);
  if (pos == NULL)
  {
    return 0; // 未找到要替换的内容，也算成功（无变化）
  }

  // 计算替换后总长度是否会越界
  size_t originalLen = strlen(str);
  size_t newTotalLen = originalLen - oldLen + newLen;

  if (newTotalLen >= bufferSize)
  {
    // 新字符串长度超过缓冲区容量，拒绝操作
    return 0;
  }

  // 移动后面的字符：先从后往前移动，腾出/缩小空间
  if (newLen >= oldLen)
  {
    // 新串更长，需要向后移动
    memmove(pos + newLen, pos + oldLen, originalLen - (pos - str) - oldLen + 1); // 包含 \0
  }
  else
  {
    // 新串更短，需要向前移动
    memmove(pos + newLen, pos + oldLen, originalLen - (pos - str) - oldLen + 1);
  }

  // 插入新字符串
  memcpy(pos, newSubstr, newLen);

  return 1;
}

/**
 * 从完整路径中提取文件名（含扩展名）
 * 支持 / 分隔符（Linux/Unix 风格）
 *
 * @param path 输入的文件路径
 * @return 文件名字符串（指向原字符串的子串），失败返回 NULL
 */
const char *extract_filename(const char *path)
{
  // === 异常判断 ===
  if (path == NULL)
  {
    fprintf(stderr, "[ERROR] 输入路径为 NULL\n");
    return NULL;
  }

  if (strlen(path) == 0)
  {
    fprintf(stderr, "[ERROR] 输入路径为空字符串\n");
    return NULL;
  }

  // 打印输入
  printf("[DEBUG] 输入路径: \"%s\" => ", path);

  // 查找最后一个 '/'
  const char *last_slash = strrchr(path, '/');

  if (last_slash != NULL)
  {
    const char *filename = last_slash + 1;

    // 检查 '/' 后是否有内容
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
    // 没有 '/'，整个字符串就是文件名
    printf("提取文件名: \"%s\" (无路径前缀)\n", path);
    return path;
  }
}

// 函数：返回以 '/' 开头的子串（包含 '/' 及其后内容）
// 如果原字符串中没有 '/'，则返回 "/"
// 返回的是动态分配的字符串，调用者需 free()
char *get_slash_and_after(const char *input)
{
  if (input == NULL || *input == '\0')
  {
    // 输入为空或 NULL，返回 "/"
    char *result = (char *)malloc(2 * sizeof(char));
    result[0] = '/';
    result[1] = '\0';
    return result;
  }

  // 查找第一个 '/'
  const char *slash_pos = strchr(input, '/');
  char *base_str;

  if (slash_pos != NULL)
  {
    // 找到 '/'，复制从 '/' 开始的部分
    base_str = strdup(slash_pos);
  }
  else
  {
    // 没找到 '/'，返回 "/"
    base_str = (char *)malloc(2 * sizeof(char));
    base_str[0] = '/';
    base_str[1] = '\0';
  }

  // 判断 base_str 是否已以 '/' 结尾
  size_t len = strlen(base_str);
  if (len > 0 && base_str[len - 1] != '/')
  {
    // 不以 '/' 结尾，重新分配内存，添加 '/'
    char *new_str = (char *)malloc((len + 2) * sizeof(char)); // len + '/' + '\0'
    strcpy(new_str, base_str);
    new_str[len] = '/';
    new_str[len + 1] = '\0';
    free(base_str); // 释放临时字符串
    return new_str;
  }
  else
  {
    // 已以 '/' 结尾，直接返回
    return base_str;
  }
}

/**
 * 创建完整路径，包括所有必需的父目录
 * @param path: 完整的路径（可以是文件路径，函数会提取目录部分）
 * @return: 成功返回0，失败返回-1
 */
int create_full_path(const char *path)
{
  struct stat st;
  char *dir_path = NULL;
  char *p;

  // 复制路径字符串以便修改
  dir_path = strdup(path);
  if (!dir_path)
  {
    perror("strdup");
    return -1;
  }

  // 迭代处理路径中的每一级目录
  // 从第二个字符开始，跳过根目录的 '/' (如果存在)
  for (p = dir_path + 1; *p != '\0'; p++)
  {
    if (*p == '/')
    {
      // 临时将 '/' 置为 '\0'，形成当前子路径
      *p = '\0';

      // 检查当前子路径是否存在
      if (stat(dir_path, &st) != 0)
      {
        // 目录不存在，尝试创建
        if (mkdir(dir_path, 0755) != 0)
        {
          // 除了 EEXIST (已存在) 外，其他错误都是问题
          if (errno != EEXIST)
          {
            perror("mkdir");
            free(dir_path);
            return -1;
          }
          // 如果是 EEXIST，说明另一个线程/进程刚创建了它，继续
        }
      }
      else
      {
        // 路径存在，检查是否为目录
        if (!S_ISDIR(st.st_mode))
        {
          fprintf(stderr, "Error: %s exists but is not a directory\n", dir_path);
          free(dir_path);
          return -1;
        }
      }

      // 恢复 '/' 字符，继续处理下一级
      *p = '/';
    }
  }

  // 循环结束后，dir_path 包含了完整的目录路径（不包含最后的文件名）
  // 检查或创建最终的目录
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

/**
 * 校验两个文件内容是否完全一致
 * 相同返回 0，不同或出错返回 -1
 */
int verify_files_identical(const char *file1, const char *file2)
{
  FILE *f1 = fopen(file1, "rb");
  FILE *f2 = fopen(file2, "rb");
  unsigned char buf1[BUFFER_SIZE], buf2[BUFFER_SIZE];
  size_t read1, read2;

  if (!f1)
  {
    perror("fopen file1");
    return -1;
  }
  if (!f2)
  {
    perror("fopen file2");
    fclose(f1);
    return -1;
  }

  while (1)
  {
    read1 = fread(buf1, 1, BUFFER_SIZE, f1);
    read2 = fread(buf2, 1, BUFFER_SIZE, f2);

    if (read1 != read2)
    {
      fprintf(stderr, "校验失败: 文件大小不一致\n");
      fclose(f1);
      fclose(f2);
      return -1;
    }

    if (read1 == 0)
      break; // 文件结束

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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>

/**
 * 复制文件并校验
 * 成功返回 0，失败返回 -1
 */
int copy_file_with_verification(const char *source_path, const char *dest_path)
{
  if (G_printingdata.free_ram < 0.3)
  {
    printf("内存不足，无法复制文件\n");
    return -1;
  }

  FILE *source = NULL, *dest = NULL;
  unsigned char buffer[BUFFER_SIZE];
  size_t bytes_read;
  char *dest_dir = NULL;
  char *dir_copy = NULL;

  // ✅ STEP 1: 提取目标文件所在的目录路径（不是文件本身！）
  dest_dir = strdup(dest_path);
  if (!dest_dir)
  {
    perror("strdup");
    return -1;
  }

  // 使用 dirname() 获取父目录，例如：
  // "/home/.../.tmp/asd/FDM_TEST.gcode" → "/home/.../.tmp/asd"
  dir_copy = dest_dir;                  // 保存指针用于释放
  char *parent_dir = dirname(dest_dir); // dirname 会修改字符串

  // ✅ STEP 2: 创建父目录（这才是你真正想做的）
  if (create_full_path(parent_dir) != 0)
  {
    fprintf(stderr, "创建目标目录失败: %s\n", parent_dir);
    free(dir_copy);
    return -1;
  }
  free(dir_copy); // 释放 strdup 的内存

  // ✅ STEP 3: 打开源文件
  source = fopen(source_path, "rb");
  if (!source)
  {
    perror("fopen source");
    return -1;
  }

  // ✅ STEP 4: 打开目标文件（这是一个文件，不是目录！）
  dest = fopen(dest_path, "wb");
  if (!dest)
  {
    if (errno == EISDIR)
    {
      fprintf(stderr, "❌ 错误: 目标路径 '%s' 已被创建为目录，无法写入文件！\n", dest_path);
    }
    else
    {
      perror("fopen dest");
    }
    fclose(source);
    return -1;
  }

  // ✅ STEP 5: 读取并写入数据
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

  // 刷新 C 库缓冲区
  if (fflush(dest) != 0)
  {
    perror("fflush error");
    goto fail;
  }

  // 【关键】使用 fsync 确保数据写入物理磁盘（Linux 特有）
  int dest_fd = fileno(dest);
  if (fsync(dest_fd) != 0)
  {
    perror("fsync error");
    goto fail;
  }

  // ✅ STEP 6: 关闭文件
  fclose(source);
  fclose(dest);
  source = NULL;
  dest = NULL;

  // ✅ STEP 7: 校验内容一致性
  if (verify_files_identical(source_path, dest_path) != 0)
  {
    fprintf(stderr, "校验失败: 源文件和目标文件内容不一致\n");
    return -1;
  }

  printf("✅ 文件复制成功: '%s' -> '%s'\n", source_path, dest_path);
  return 0;

fail:
  if (source)
    fclose(source);
  if (dest)
    fclose(dest);
  // 删除可能不完整的输出文件
  remove(dest_path);
  fprintf(stderr, "❌ 文件复制失败: '%s' -> '%s'\n", source_path, dest_path);
  return -1;
}
// /**
//  * 校验两个文件内容是否完全一致
//  * 相同返回 0，不同或出错返回 -1
//  */
// int verify_files_identical(const char *file1, const char *file2)
// {
//   FILE *f1 = fopen(file1, "rb");
//   FILE *f2 = fopen(file2, "rb");
//   unsigned char buf1[BUFFER_SIZE], buf2[BUFFER_SIZE];
//   size_t read1, read2;

//   if (!f1)
//   {
//     perror("fopen file1");
//     return -1;
//   }
//   if (!f2)
//   {
//     perror("fopen file2");
//     fclose(f1);
//     return -1;
//   }

//   while (1)
//   {
//     read1 = fread(buf1, 1, BUFFER_SIZE, f1);
//     read2 = fread(buf2, 1, BUFFER_SIZE, f2);

//     if (read1 != read2)
//     {
//       fprintf(stderr, "校验失败: 文件大小不一致\n");
//       fclose(f1);
//       fclose(f2);
//       return -1;
//     }

//     if (read1 == 0)
//       break; // 文件结束

//     if (memcmp(buf1, buf2, read1) != 0)
//     {
//       fprintf(stderr, "校验失败: 文件内容不一致\n");
//       fclose(f1);
//       fclose(f2);
//       return -1;
//     }
//   }

//   fclose(f1);
//   fclose(f2);
//   return 0;
// }

// /**
//  * 复制文件并校验
//  * 成功返回 0，失败返回 -1
//  */
// int copy_file_with_verification(const char *source_path, const char *dest_path)
// {
//   FILE *source = NULL, *dest = NULL;
//   unsigned char buffer[BUFFER_SIZE];
//   size_t bytes_read;

//   // 打开源文件
//   source = fopen(source_path, "rb");
//   if (!source)
//   {
//     perror("fopen source");
//     return -1;
//   }

//   // 创建目标文件（权限 0644：-rw-r--r--）
//   dest = fopen(dest_path, "wb");
//   if (!dest)
//   {
//     perror("fopen dest");
//     fclose(source);
//     return -1;
//   }

//   // 读取并写入数据
//   while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, source)) > 0)
//   {
//     if (ferror(source))
//     {
//       perror("fread error");
//       goto fail;
//     }

//     size_t bytes_written = fwrite(buffer, 1, bytes_read, dest);
//     if (bytes_written != bytes_read)
//     {
//       perror("fwrite error");
//       goto fail;
//     }
//     if (ferror(dest))
//     {
//       perror("fwrite stream error");
//       goto fail;
//     }
//   }

//   // 刷新 C 库缓冲区
//   if (fflush(dest) != 0)
//   {
//     perror("fflush error");
//     goto fail;
//   }

//   // 【关键】使用 fsync 确保数据写入物理磁盘（Linux 特有）
//   int dest_fd = fileno(dest);
//   if (fsync(dest_fd) != 0)
//   {
//     perror("fsync error");
//     goto fail;
//   }

//   // 关闭文件
//   fclose(source);
//   fclose(dest);
//   source = NULL;
//   dest = NULL;

//   // 校验内容一致性
//   if (verify_files_identical(source_path, dest_path) != 0)
//   {
//     fprintf(stderr, "校验失败: 源文件和目标文件内容不一致\n");
//     return -1;
//   }

//   printf("✅ 文件复制成功: '%s' -> '%s'\n", source_path, dest_path);
//   return 0;

// fail:
//   if (source)
//     fclose(source);
//   if (dest)
//     fclose(dest);
//   // 删除可能不完整的输出文件
//   remove(dest_path);
//   fprintf(stderr, "❌ 文件复制失败: '%s' -> '%s'\n", source_path, dest_path);
//   return -1;
// }

#include <string.h>
#include <dirent.h>
#include <unistd.h>

/**
 * 检查文件名是否以 .gcode 结尾（不区分大小写）
 * path: 文件名（如 "test.GCODE"）
 * 返回 1 表示匹配，0 表示不匹配
 */
int has_gcode_extension(const char *filename)
{
  size_t len = strlen(filename);
  if (len < 6)
    return 0; // .gcode 至少6字符

  const char *ext = filename + len - 6; // 指向最后6个字符
  return strcasecmp(ext, ".gcode") == 0;
}

/**
 * 清空指定目录下的所有 .gcode 文件
 * dir_path: 目录路径，如 "./gcodes"
 * 返回值: 成功删除的文件数，出错返回 -1
 */
int clear_gcode_files(const char *dir_path)
{
  DIR *dir = opendir(dir_path);
  if (!dir)
  {
    perror("opendir 失败");
    return -1;
  }

  struct dirent *entry;
  char filepath[1024];
  int deleted_count = 0;

  while ((entry = readdir(dir)) != NULL)
  {
    // 检查是否为 .gcode 文件
    if (has_gcode_extension(entry->d_name))
    {
      // 构造完整路径
      snprintf(filepath, sizeof(filepath), "%s/%s", dir_path, entry->d_name);

      // 尝试删除文件
      if (remove(filepath) == 0)
      {
        printf("已删除: %s\n", filepath);
        deleted_count++;
      }
      else
      {
        perror(filepath); // 输出删除失败原因
      }
    }
  }

  closedir(dir);
  return deleted_count;
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h> // for opendir, readdir, closedir

int create_directory_if_not_exists(const char *path)
{
  DIR *dir = opendir(path);
  if (dir)
  {
    // 目录存在
    closedir(dir);
    printf("目录已存在: %s\n", path);
    return 0; // 成功，无需创建
  }
  else
  {
    // 目录不存在，尝试创建
    int result = mkdir(path, 0755); // 0755 是权限位，表示 rwxr-xr-x
    if (result == 0)
    {
      printf("目录创建成功: %s\n", path);
      return 0; // 成功创建
    }
    else
    {
      perror("mkdir 失败");
      return -1; // 创建失败
    }
  }
}
//////////////////////////////////////////////

// 判断颜色是深色还是浅色
// 返回值：
//   0: 浅色
//   1: 深色
//  -1: 出错
int is_dark_color(const char *color_str)
{
  if (color_str == NULL)
  {
    return -1; // 空指针
  }

  size_t len = strlen(color_str);
  if (len != 7 || color_str[0] != '#')
  {
    return -1; // 格式错误
  }

  // 检查是否是合法的十六进制字符
  for (int i = 1; i < 7; i++)
  {
    if (!isxdigit((unsigned char)color_str[i]))
    {
      return -1;
    }
  }

  // 提取 RGB 字符
  char r_str[3] = {color_str[1], color_str[2], '\0'};
  char g_str[3] = {color_str[3], color_str[4], '\0'};
  char b_str[3] = {color_str[5], color_str[6], '\0'};

  char *endptr;
  long r = strtol(r_str, &endptr, 16);
  long g = strtol(g_str, &endptr, 16);
  long b = strtol(b_str, &endptr, 16);

  if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255)
  {
    return -1; // 超出范围
  }

  // 使用标准亮度公式计算感知亮度
  int luminance = (int)(0.299 * r + 0.587 * g + 0.114 * b);

  // 设置一个阈值判断深色/浅色
  int threshold = 150;
  if (luminance < threshold)
  {
    printf("深色\n");
    return 1; // 深色
  }
  else
  {
    return 0; // 浅色
  }
}

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h> // 用于 fsync
#include <fcntl.h>  // 用于 fileno

int copyFile(const char *srcPath, const char *dstPath)
{
  printf("开始复制文件: [%s] -> [%s]\n", srcPath, dstPath);

  FILE *srcFile = fopen(srcPath, "rb");
  if (!srcFile)
  {
    perror("打开源文件失败");
    printf("错误路径: %s\n", srcPath);
    return -1; // 打开源文件失败
  }
  else
  {
    printf("✅ 成功打开源文件: %s\n", srcPath);
  }

  FILE *dstFile = fopen(dstPath, "wb");
  if (!dstFile)
  {
    perror("创建目标文件失败");
    printf("错误路径: %s\n", dstPath);
    fclose(srcFile);
    return -1; // 创建目标文件失败
  }
  else
  {
    printf("✅ 成功创建目标文件: %s\n", dstPath);
  }

  // 使用固定大小缓冲区（如4KB）
  char buffer[4096];

  size_t totalBytesCopied = 0;
  size_t bytesRead;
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

  // 刷新缓冲区，确保数据真正写入磁盘
  fflush(dstFile);
  fsync(fileno(dstFile));

  // 检查是否读取完整个文件
  if (ferror(srcFile))
  {
    perror("读取源文件时发生错误");
    fclose(srcFile);
    fclose(dstFile);
    return -1;
  }

  if (totalBytesCopied == 0)
  {
    printf("⚠️ 源文件为空，未复制任何数据。\n");
  }
  else
  {
    printf("✅ 文件复制完成，共复制 %zu 字节。\n", totalBytesCopied);
  }

  fclose(srcFile);
  fclose(dstFile);
  return 0; // 成功
}

//////////////////////////////////////////

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 假设这些函数和宏已定义
#define MAX_LINE_LENGTH 8192
#define TEMP_FILE ".temp_update_file"

int is_file_empty(const char *filename);
int extract_config_section(const char *filename, char ***lines, int *count);

// 提取指定键的值（冒号后内容）
int extract_key_value(const char *filename, const char *key, char *value, size_t value_len)
{
  FILE *fp = fopen(filename, "r");
  if (!fp)
    return -1;

  char line[1024];
  while (fgets(line, sizeof(line), fp))
  {
    if (strncmp(line, key, strlen(key)) == 0 && line[strlen(key)] == ':')
    {
      const char *val_start = line + strlen(key) + 1;
      while (*val_start == ' ')
        val_start++;

      char *val_end = val_start + strlen(val_start);
      while (val_end > val_start && (*(val_end - 1) == '\n' || *(val_end - 1) == '\r' || *(val_end - 1) == ' '))
        val_end--;

      size_t copy_len = val_end - val_start;
      if (copy_len >= value_len)
        copy_len = value_len - 1;

      strncpy(value, val_start, copy_len);
      value[copy_len] = '\0';

      fclose(fp);
      return 0; // 成功找到
    }
  }

  fclose(fp);
  return -1; // 没找到
}

void replace_config_in_file_inplace(const char *new_file, const char *old_file)
{
  // 检查 new_file 是否为空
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

  FILE *src = fopen(new_file, "r");
  if (!src)
  {
    perror("无法打开源文件");
    return;
  }

  FILE *tmp = fopen(TEMP_FILE, "w");
  if (!tmp)
  {
    perror("无法创建临时文件");
    fclose(src);
    return;
  }

  char line[MAX_LINE_LENGTH];
  int copy_mode = 1;

  // 提取旧文件中的配置块
  char **config_lines = NULL;
  int config_count = 0;

  if (!extract_config_section(old_file, &config_lines, &config_count))
  {
    fprintf(stderr, "提取配置失败。\n");
    fclose(src);
    fclose(tmp);
    return;
  }

  // 新增：提取 fila_cut_x_pos 的值
  char old_fila_cut_x_pos[64] = {0};
  int found_fila = extract_key_value(old_file, "fila_cut_x_pos", old_fila_cut_x_pos, sizeof(old_fila_cut_x_pos));
  int replaced_fila = 0; // 标记是否已处理该参数

  // 写入新内容到临时文件
  while (fgets(line, sizeof(line), src))
  {
    if (copy_mode)
    {
      if (strncmp(line, "#*# <---------------------- SAVE_CONFIG ---------------------->", strlen("#*# <---------------------- SAVE_CONFIG ---------------------->")) == 0)
      {
        copy_mode = 0; // 遇到标记行，开始插入配置块
        for (int i = 0; i < config_count; ++i)
        {
          fputs(config_lines[i], tmp);
        }
      }
      else
      {
        // 新增：检查是否是 fila_cut_x_pos 行
        if (strncmp(line, "fila_cut_x_pos:", strlen("fila_cut_x_pos:")) == 0)
        {
          replaced_fila = 1;

          if (found_fila == 0)
          {
            // 两者都有 → 替换为旧文件的值
            fprintf(tmp, "fila_cut_x_pos: %s\n", old_fila_cut_x_pos);
          }
          else
          {
            // 旧文件无，新文件有 → **保留原行不变**
            fputs(line, tmp);
          }
        }
        else
        {
          fputs(line, tmp); // 正常写入其他行
        }
      }
    }
    // 否则跳过原文件中该标记之后的内容
  }

  // 清理资源
  for (int i = 0; i < config_count; ++i)
    free(config_lines[i]);
  free(config_lines);
  fclose(src);
  fclose(tmp);

  // 删除原文件并重命名临时文件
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

// 提取 old_file 中 #*# ... 之后的内容（包括该行）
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

  while (fgets(line, sizeof(line), fp))
  {
    // 检查是否找到标记行
    if (!found_marker)
    {
      if (strncmp(line, "#*# <---------------------- SAVE_CONFIG ---------------------->", strlen("#*# <---------------------- SAVE_CONFIG ---------------------->")) == 0)
      {
        found_marker = 1;
      }
    }

    // 找到标记行后，开始复制所有后续行
    if (found_marker)
    {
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

// 检查文件是否为空
int is_file_empty(const char *filename)
{
  FILE *fp = fopen(filename, "r");
  if (!fp)
  {
    perror("无法打开文件检查是否为空");
    return -1; // 返回-1表示文件打开失败
  }

  fseek(fp, 0L, SEEK_END);
  long size = ftell(fp);
  fclose(fp);

  return size == 0;
}

// // 就地更新 new_file 的函数
// void replace_config_in_file_inplace(const char *new_file, const char *old_file)
// {
//   // 检查 new_file 是否为空
//   int empty_check = is_file_empty(new_file);
//   if (empty_check == 1)
//   {
//     printf("目标文件 '%s' 是空的，不需要处理。\n", new_file);
//     return;
//   }
//   else if (empty_check == -1)
//   {
//     printf("无法读取目标文件 '%s'，可能不存在或权限不足。\n", new_file);
//     return;
//   }

//   FILE *src = fopen(new_file, "r");
//   if (!src)
//   {
//     perror("无法打开源文件");
//     return;
//   }

//   FILE *tmp = fopen(TEMP_FILE, "w");
//   if (!tmp)
//   {
//     perror("无法创建临时文件");
//     fclose(src);
//     return;
//   }

//   char line[MAX_LINE_LENGTH];
//   int copy_mode = 1;

//   // 提取旧文件中的配置块
//   char **config_lines = NULL;
//   int config_count = 0;

//   if (!extract_config_section(old_file, &config_lines, &config_count))
//   {
//     fprintf(stderr, "提取配置失败。\n");
//     fclose(src);
//     fclose(tmp);
//     return;
//   }

//   // 写入新内容到临时文件
//   while (fgets(line, sizeof(line), src))
//   {
//     if (copy_mode)
//     {
//       if (strncmp(line, "#*# <---------------------- SAVE_CONFIG ---------------------->", strlen("#*# <---------------------- SAVE_CONFIG ---------------------->")) == 0)
//       {
//         copy_mode = 0; // 遇到标记行，开始插入配置块
//         for (int i = 0; i < config_count; ++i)
//         {
//           fputs(config_lines[i], tmp);
//         }
//       }
//       else
//       {
//         fputs(line, tmp); // 正常写入
//       }
//     }
//     // 否则跳过原文件中该标记之后的内容
//   }

//   // 清理资源
//   for (int i = 0; i < config_count; ++i)
//     free(config_lines[i]);
//   free(config_lines);
//   fclose(src);
//   fclose(tmp);

//   // 删除原文件并重命名临时文件
//   if (unlink(new_file) != 0)
//   {
//     perror("无法删除原文件");
//     return;
//   }

//   if (rename(TEMP_FILE, new_file) != 0)
//   {
//     perror("无法重命名临时文件");
//     return;
//   }

//   printf("文件已成功就地更新。\n");
// }

//////////////////////////////////////////

extern char G_Updatepath[200];
extern Usb_Name_Set G_usbnameset;
extern version_update G_version_update;

void normalize_path(char *path)
{
  char normalized[1024]; // 假设路径长度不超过1023（包括结尾的null字符）
  int j = 0;
  int len = strlen(path);

  for (int i = 0; i < len; ++i)
  {
    if (path[i] == '/' && i + 1 < len && path[i + 1] == '/')
    {
      // 跳过重复的斜杠
      while (i + 1 < len && path[i + 1] == '/')
        ++i;
      normalized[j++] = '/';
    }
    else
    {
      normalized[j++] = path[i];
    }
  }
  normalized[j] = '\0'; // 结束符

  strcpy(path, normalized); // 将规范化的路径复制回原路径变量
}

/**
 * @brief 从指定文件中提取版本号，并存入对应的全局数组中
 * @param filename 文件名
 * @return 成功返回0，失败返回-1
 */
int extract_version_from_file(const char *filename)
{
  const char *prefix;
  char (*target_version)[32]; // 指向要更新的全局变量

  // 判断文件名并设置前缀和目标全局变量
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
    return -1; // 不支持的文件名
  }

  FILE *fp = fopen(filename, "r");
  if (!fp)
  {
    // 文件打不开，清空对应变量
    (*target_version)[0] = '\0';
    return -1;
  }

  char line[256];
  int version_found = 0;

  while (fgets(line, sizeof(line), fp))
  {
    line[strcspn(line, "\n")] = '\0'; // 去掉换行符

    // 检查是否匹配前缀
    if (strncmp(line, prefix, strlen(prefix)) == 0)
    {
      const char *version_start = strchr(line, ':');
      if (version_start != NULL)
      {
        version_start += 1; // 跳过冒号

        // 检查长度是否合适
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
    // 没有找到版本信息，清空对应变量
    (*target_version)[0] = '\0';
    return -1;
  }

  return 0;
}
void writeToJsonFile_init()
{

#if MAIN_VERSION == MKS_VERSION
  FILE *file = fopen("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json", "w");
  if (!file)
  {
    printf("无法打开文件 %s\n", "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json");
    return;
  }

#else
  FILE *file = fopen("/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json", "w");
  if (!file)
  {
    printf("无法打开文件 %s\n", "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json");
    return;
  }

#endif

  // 写入基本字段
  fprintf(file, "{\n");
  fprintf(file, "\t\"Auto_Replace_state\": %d,\n", 0);
  fprintf(file, "\t\"Chroma_Kit_state\": %d,\n", 0);
  fprintf(file, "\t\"Chroma_Kit_num\": %d,\n", 0);
  fprintf(file, "\t\"Chroma_Kit_access\": {\n");

  // 写入 T0 到 T15 的值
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

  // 结束大括号
  fprintf(file, "\t}\n");
  fprintf(file, "}\n");

  fclose(file);
  printf("writeToJsonFile_init数据已写入 plr_print_precfg.json\n");
  usleep(500);
}

// 写入文件的方法
void writeToJsonFile()
{

#if MAIN_VERSION == MKS_VERSION
  FILE *file = fopen("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json", "w");
  if (!file)
  {
    printf("无法打开文件 %s\n", "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json");
    return;
  }
#else
  FILE *file = fopen("/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json", "w");
  if (!file)
  {
    printf("无法打开文件 %s\n", "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/plr_print_precfg.json");
    return;
  }

#endif

  // 写入基本字段
  fprintf(file, "{\n");
  fprintf(file, "\t\"Auto_Replace_state\": %d,\n", colorSet.Auto_Replace_state);
  fprintf(file, "\t\"Chroma_Kit_state\": %d,\n", colorSet.Chroma_Kit_state);
  fprintf(file, "\t\"Chroma_Kit_num\": %d,\n", colorSet.Chroma_Kit_num);
  fprintf(file, "\t\"Chroma_Kit_access\": {\n");

  // 写入 T0 到 T15 的值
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

  // 结束大括号
  fprintf(file, "\t}\n");
  fprintf(file, "}\n");

  fclose(file);
  printf("数据已写入 plr_print_precfg.json\n");
}

// 跳转多色页面
void utils_goto_polychrome(const char *filename)
{
  char Lo_send[256] = {0};

  extractColorsFromFile(filename);

  G_ams_ui_state = 1;

  for (int j = 0; j < 16; ++j)
  {
    colorSet.Chroma_Kit_access[j] = 0;
  }
  writeToJsonFile();

  pthread_mutex_lock(&G_UartMute);
  Utils_sendstring(G_Uartfd, "page polychrome", strlen("page polychrome"), 0, TRUE);
  pthread_mutex_unlock(&G_UartMute);

  printf("Found %d colors:\n", colorSet.count);
  if (colorSet.count < 1)
  {
    colorSet.count = 1;
  }
  colorSet.Chroma_Kit_num = colorSet.count;
  pthread_mutex_lock(&G_UartMute);
  usleep(10);
  memset(Lo_send, 0, 256);
  sprintf(Lo_send, "pol_num.val=%d", colorSet.count);
  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  pthread_mutex_unlock(&G_UartMute);

  for (int i = 0; i < colorSet.count; ++i)
  {
    if (is_dark_color(colorSet.colors[i]) == 1)
    {
      pthread_mutex_lock(&G_UartMute);
      usleep(10);
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "type%d.pco=65535", i);
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      pthread_mutex_unlock(&G_UartMute);
    }

    printf("%s\n", colorSet.colors[i]);
    color_convert(colorSet.colors[i], &colorSet.ui_colors[i], HEX_TO_RGB_INT);
    printf("%d\n", colorSet.ui_colors[i]);

    pthread_mutex_lock(&G_UartMute);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "vis color_r%d,1", i);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "vis pc%d,1", i);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "polychrome.color_r%d.bco=%d", i, colorSet.ui_colors[i]);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "polychrome.color_r%d.pco=%d", i, colorSet.ui_colors[i]);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "vis p%d,1", i);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "type%d.txt=\"%s\"", i, G_printingdata.print_filament_types[i]);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "vis colortxt_%d,1", i);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "vis choose_%d,1", i);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    pthread_mutex_unlock(&G_UartMute);
    if (i == 0)
    {
      if (G_AmsData.A1 != 0)
      {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "colortxt_0.txt=\"A1\"", strlen("colortxt_0.txt=\"A1\""), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
      }
    }
    if (i == 1)
    {
      if (G_AmsData.A2 != 0)
      {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "colortxt_1.txt=\"A2\"", strlen("colortxt_1.txt=\"A2\""), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
      }
    }
    if (i == 2)
    {
      if (G_AmsData.A3 != 0)
      {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "colortxt_2.txt=\"A3\"", strlen("colortxt_2.txt=\"A3\""), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
      }
    }
    if (i == 3)
    {
      if (G_AmsData.A4 != 0)
      {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "colortxt_3.txt=\"A4\"", strlen("colortxt_3.txt=\"A4\""), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
      }
    }
  }

  if (G_AmsData.A1 != 0)
  {
    pthread_mutex_lock(&G_UartMute);
    Utils_sendstring(G_Uartfd, "vis CA1,1", strlen("vis CA1,1"), 0, TRUE);
    pthread_mutex_unlock(&G_UartMute);
  }
  if (G_AmsData.A2 != 0)
  {
    pthread_mutex_lock(&G_UartMute);
    Utils_sendstring(G_Uartfd, "vis CA2,1", strlen("vis CA3,1"), 0, TRUE);
    pthread_mutex_unlock(&G_UartMute);
  }
  if (G_AmsData.A3 != 0)
  {
    pthread_mutex_lock(&G_UartMute);
    Utils_sendstring(G_Uartfd, "vis CA3,1", strlen("vis CA3,1"), 0, TRUE);
    pthread_mutex_unlock(&G_UartMute);
  }
  if (G_AmsData.A4 != 0)
  {
    pthread_mutex_lock(&G_UartMute);
    Utils_sendstring(G_Uartfd, "vis CA4,1", strlen("vis CA4,1"), 0, TRUE);
    pthread_mutex_unlock(&G_UartMute);
  }

  colorSet.Channel_selected = 0;
  pthread_mutex_lock(&G_UartMute);
  Utils_sendstring(G_Uartfd, "choose_0.pic=403", strlen("choose_0.pic=403"), 0, TRUE);
  pthread_mutex_unlock(&G_UartMute);
}

// ------------------
int extractColorsFromFile(const char *filename)
{
  FILE *fp = fopen(filename, "rb");
  if (!fp)
  {
    perror("Failed to open file");
    return 0;
  }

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
  const char *targets[] = {
      "; filament_colour=",
      "; filament_colour =",
      "; filament_colour:"};
  const int num_targets = sizeof(targets) / sizeof(targets[0]);
  size_t lastPartLen = 0;

  while ((readSize = fread(buffer + lastPartLen, 1, COLOR_BUFFER_SIZE, fp)) > 0 && found < MAX_COLORS)
  {
    // 拼接当前缓冲区内容
    size_t totalLen = readSize + lastPartLen;
    buffer[totalLen] = '\0';

    // 查找是否有目标字符串
    for (int i = 0; i < num_targets; ++i)
    {
      const char *target = targets[i];
      size_t targetLen = strlen(target);
      char *ptr = buffer;

      while ((ptr = strstr(ptr, target)) != NULL && found < MAX_COLORS)
      {
        char *start = ptr + targetLen;

        // 跳过可能存在的空格
        while (*start == ' ')
          start++;

        // 找到换行符作为结束标志
        char *end = strchr(start, '\r');
        if (!end)
          end = strchr(start, '\n');
        if (!end)
          end = buffer + totalLen;

        // 提取颜色部分
        size_t segmentLen = end - start;
        char tempBuffer[COLOR_BUFFER_SIZE * 4];
        strncpy(tempBuffer, start, segmentLen);
        tempBuffer[segmentLen] = '\0';

        char *token = strtok(tempBuffer, ";, \t"); // 支持 ; , 空格等分割
        while (token != NULL && found < MAX_COLORS)
        {
          if (token[0] == '#' && strlen(token) >= 4 && strlen(token) <= 7)
          {
            snprintf(colorSet.colors[found++], COLOR_LEN, "%s", token);
          }
          token = strtok(NULL, ";, \t");
        }

        ptr += targetLen; // 继续查找下一个
      }
    }

    // 处理跨块边界的情况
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

  if (found == 0)
  {
    // 如果没有找到任何颜色，则填充4个默认颜色0xFFFFFF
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
  // colorSet.count = found;
  return found;
}
// int extractColorsFromFile(const char *filename)
// {
//   FILE *fp = fopen(filename, "rb");
//   if (!fp)
//   {
//     perror("Failed to open file");
//     return 0;
//   }

//   fseek(fp, 0, SEEK_END);
//   long fileSize = ftell(fp);
//   fseek(fp, 0, SEEK_SET); // Reset file position to the beginning
//   if (fileSize == -1)
//   {
//     perror("ftell failed");
//     fclose(fp);
//     return 0;
//   }

//   char buffer[COLOR_BUFFER_SIZE + COLOR_LEN]; // 缓冲区大小加上额外空间用于处理跨越块边界的情况
//   size_t readSize;
//   int found = 0;
//   const char target[] = "; filament_colour =";
//   const char target1[] = "; filament_colour:";
//   size_t lastPartLen = 0; // 上一块末尾部分的长度，用于处理跨块边界情况

//   while ((readSize = fread(buffer + lastPartLen, 1, COLOR_BUFFER_SIZE, fp)) > 0 && found < MAX_COLORS)
//   {
//     // 处理上一次读取后剩余的部分和这次读取的内容合并起来检查
//     char *ptr = buffer;
//     ptr[readSize + lastPartLen] = '\0';

//     // 检查是否前一次读取的末尾数据与本次开头数据之间存在目标字符串
//     if (lastPartLen > 0)
//     {
//       memmove(buffer, buffer + lastPartLen, readSize);
//       lastPartLen = 0;
//     }

//     char *endPtr = ptr + readSize;
//     while (((ptr = strstr(ptr, target)) != NULL) && found < MAX_COLORS) //||  (ptr = strstr(ptr, target)) != NULL
//     {
//       char tempBuffer[COLOR_BUFFER_SIZE * 4];
//       strcpy(tempBuffer, ptr + strlen(target));
//       tempBuffer[strcspn(tempBuffer, "\r\n")] = '\0';

//       char *token = strtok(tempBuffer, ";");
//       while (token != NULL && found < MAX_COLORS)
//       {
//         token += strspn(token, " "); // 去掉前导空格
//         if (strlen(token) >= 1 && token[0] == '#' && strlen(token) <= COLOR_LEN - 1)
//         {
//           strncpy(colorSet.colors[found++], token, COLOR_LEN - 1);
//           colorSet.colors[found - 1][COLOR_LEN - 1] = '\0';
//         }
//         else if (strlen(token) > COLOR_LEN - 1)
//         {
//           printf("Color code too long: %s. Ignoring this color.\n", token);
//         }
//         token = strtok(NULL, ";");
//       }
//       ptr += strlen(target);
//     }

//     // 计算当前块结尾部分，这部分可能是下一个target的开始
//     lastPartLen = strcspn(endPtr - COLOR_LEN, "\r\n");
//     if (lastPartLen > 0)
//     {
//       memcpy(buffer, endPtr - lastPartLen, lastPartLen);
//     }
//   }

//   fclose(fp);
//   colorSet.count = found;
//   return found;
// }

// // HEX -> RGB565 整数
// color_convert((void*)hexInput, (void*)&rgbInt, HEX_TO_RGB_INT);
// printf("HEX: %s -> RGB565整数: %u\n", hexInput, rgbInt);

// // RGB565整数 -> HEX
// color_convert((void*)&rgbInt, (void*)hexOutput, RGB_INT_TO_HEX);
// printf("RGB565整数: %u -> HEX: %s\n", rgbInt, hexOutput);

// const char hexInput[] = "#FFA500"; // 橙色
// unsigned int rgbInt;
// char hexOutput[10];

// 统一颜色转换函数
void color_convert(void *input, void *output, ConvertMode mode)
{
  switch (mode)
  {
  case HEX_TO_RGB_INT:
  {
    // 输入是 char*, 输出是 unsigned int*
    const char *hex = (const char *)input;
    unsigned int r, g, b;
    sscanf(hex, "#%2x%2x%2x", &r, &g, &b);

    // 缩放为RGB565格式（16位）
    unsigned int r5 = (r * 31ULL + 127) / 255; // 加127是为了四舍五入
    unsigned int g6 = (g * 63ULL + 127) / 255;
    unsigned int b5 = (b * 31ULL + 127) / 255;

    unsigned int *result = (unsigned int *)output;
    *result = (r5 << 11) | (g6 << 5) | b5;
    break;
  }

  case RGB_INT_TO_HEX:
  {
    // 输入是 unsigned int*, 输出是 char*
    unsigned int color = *(unsigned int *)input;
    unsigned int r5 = (color >> 11) & 0x1F;
    unsigned int g6 = (color >> 5) & 0x3F;
    unsigned int b5 = color & 0x1F;

    // 放大回RGB888
    unsigned char r = (r5 * 255ULL + 15) / 31; // 四舍五入
    unsigned char g = (g6 * 255ULL + 31) / 63;
    unsigned char b = (b5 * 255ULL + 15) / 31;

    char *hex = (char *)output;
    sprintf(hex, "#%02X%02X%02X", r, g, b);
    break;
  }
  }
}

#define ETH_NAME "wlan0"

// #define MAX_LINE_LENGTH 1024

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 读取 bed_mesh phrozen 中的 points 数据到一维数组，只读取前 6 行
int read_bed_mesh_points(const char *filename, double points[POINTS_SIZE])
{
  FILE *file = fopen(filename, "r");
  if (!file)
  {
    perror("Error opening file");
    return 0; // 文件打开失败，返回 0
  }

  char line[MAX_LINE_LENGTH];
  int in_bed_mesh_section = 0; // 标记是否在 bed_mesh phrozen 区域
  int point_count = 0;         // 记录已读取的数据点数量
  int row_count = 0;           // 记录已读取的行数

  while (fgets(line, sizeof(line), file))
  {
    // 检查是否进入 bed_mesh phrozen 区域
    if (strstr(line, "#*# [bed_mesh phrozen]"))
    {
      in_bed_mesh_section = 1;
      continue;
    }

    // 如果已经进入 bed_mesh phrozen 区域，检查是否找到 points
    if (in_bed_mesh_section && strstr(line, "#*# points ="))
    {
      continue; // 跳过这一行
    }

    // 读取 points 数据
    if (in_bed_mesh_section && line[0] == '#')
    {
      // 去掉行首的 "#*# \t" 等字符
      char *data_start = line + 4; // 跳过前缀
      while (*data_start == ' ' || *data_start == '\t')
      {
        data_start++;
      }

      // 解析当前行的数据
      char *token = strtok(data_start, ",");
      while (token)
      {
        // 去掉 token 中的多余空格
        char *trimmed_token = token;
        while (*trimmed_token == ' ' || *trimmed_token == '\t')
        {
          trimmed_token++;
        }

        // 转换为浮点数并存储
        double value = atof(trimmed_token);
        if (point_count >= POINTS_SIZE)
        {
          fprintf(stderr, "Too many points. Increase POINTS_SIZE.\n");
          fclose(file);
          return 0; // 数据超出范围，返回 0
        }
        points[point_count++] = value;

        token = strtok(NULL, ",");
      }

      // 增加行计数器
      row_count++;

      // 如果读取了 6 行，退出循环
      if (row_count >= 7)
      {
        break;
      }
    }

    // 如果遇到新的配置块，退出
    if (in_bed_mesh_section && line[0] == '[')
    {
      break; // 遇到新的配置块，立即退出循环
    }
  }

  fclose(file);

  // 打印读取到的 points 数据
  printf("Read points data:\n");
  for (int i = 0; i < point_count; i++)
  {
    printf("%.6f ", points[i]);
  }
  printf("\n");

  // 找出数组的最大值和最小值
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

  // 成功读取数据，返回 1
  return 1;
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <jpeglib.h>
// #define PNG_SKIP_SETJMP_CHECK
#include <png.h>

// 将解码后的 PNG 数据保存到文件
int save_png_to_file(unsigned char *png_data, size_t png_size, const char *output_png_file)
{
  FILE *outfile = fopen(output_png_file, "wb");
  if (!outfile)
  {
    fprintf(stderr, "Failed to create PNG file: %s\n", output_png_file);
    return -1;
  }

  if (fwrite(png_data, 1, png_size, outfile) != png_size)
  {
    fclose(outfile);
    fprintf(stderr, "Failed to write PNG data to file\n");
    return -1;
  }

  fclose(outfile);
  return 0;
}

// Base64 解码表
static const unsigned char base64_decode_table[256] = {
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 62, 255, 255, 255, 63,
    52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 255, 255, 255, 255, 255, 255,
    255, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14,
    15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 255, 255, 255, 255, 255,
    255, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
    41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 255, 255, 255, 255, 255};

// Base64 解码函数
int base64_decode(const char *in, unsigned char **out)
{
  size_t len = strlen(in);
  size_t pad = 0;
  if (len == 0)
    return -1;

  // 去除结尾的填充字符 '='
  while (in[len - 1] == '=')
  {
    len--;
    pad++;
  }

  // 计算解码后的长度
  size_t decoded_len = (len * 3) / 4;
  *out = (unsigned char *)malloc(decoded_len);
  if (!*out)
    return -1;

  size_t out_len = 0;
  uint32_t buffer = 0;
  int bits_in_buffer = 0;

  for (size_t i = 0; i < len; i++)
  {
    unsigned char c = in[i];
    if (base64_decode_table[c] == 255)
      continue; // 忽略非法字符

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

// 从文件中提取 Base64 数据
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

  while (fgets(line, sizeof(line), fp))
  {
    if (!found_begin && strncmp(line, "; thumbnail begin", 17) == 0)
    {
      found_begin = 1;
      continue;
    }
    if (found_begin && strncmp(line, "; thumbnail end", 15) == 0)
    {
      found_end = 1;
      break;
    }
    if (found_begin)
    {
      size_t line_len = strlen(line + 2); // 跳过 "; "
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

  buffer[buffer_len] = '\0'; // 确保字符串以 NULL 结尾
  return buffer_len;
}

// 将 PNG 数据转换为 JPG，并将透明背景替换为黑色
int convert_png_to_jpg_with_black_background(unsigned char *png_data, size_t png_size, const char *output_jpg_file)
{
  png_image image;
  memset(&image, 0, sizeof(image));
  image.version = PNG_IMAGE_VERSION;

  // 从内存中读取 PNG 数据
  if (!png_image_begin_read_from_memory(&image, png_data, png_size))
  {
    fprintf(stderr, "Failed to read PNG from memory\n");
    return -1;
  }

  // 检查图像尺寸是否为 240x224
  if (image.width != 240 || image.height != 224)
  {
    fprintf(stderr, "Image size is not 240x224 (found %ux%u)\n", image.width, image.height);
    png_image_free(&image); // 释放资源
    return -1;
  }

  // 设置图像格式为 RGBA
  image.format = PNG_FORMAT_RGBA;
  unsigned char *buffer = malloc(PNG_IMAGE_SIZE(image));
  if (!buffer)
  {
    fprintf(stderr, "Memory allocation failed\n");
    return -1;
  }

  // 完成 PNG 图像数据读取
  if (!png_image_finish_read(&image, NULL, buffer, 0, NULL))
  {
    free(buffer);
    fprintf(stderr, "Failed to finish reading PNG from memory\n");
    return -1;
  }

  // 创建一个新的 RGB 缓冲区，用于存储处理后的像素数据
  unsigned char *rgb_buffer = malloc(image.width * image.height * 3);
  if (!rgb_buffer)
  {
    free(buffer);
    fprintf(stderr, "Memory allocation failed for RGB buffer\n");
    return -1;
  }

  // 遍历每个像素，将透明背景替换为黑色，并旋转 180 度
  for (unsigned int y = 0; y < image.height; y++)
  {
    for (unsigned int x = 0; x < image.width; x++)
    {
      // 计算旋转 180 度后的像素位置
      unsigned int rotated_x = image.width - 1 - x;  // 旋转后的列号
      unsigned int rotated_y = image.height - 1 - y; // 旋转后的行号

      // 原始图像中的像素索引
      int index_rgba = (rotated_y * image.width + rotated_x) * 4; // RGBA 数据索引
      int index_rgb = (y * image.width + x) * 3;                  // 新的 RGB 数据索引

      // 获取当前像素的 RGBA 值
      unsigned char r = buffer[index_rgba];
      unsigned char g = buffer[index_rgba + 1];
      unsigned char b = buffer[index_rgba + 2];
      unsigned char a = buffer[index_rgba + 3];

      // 如果 Alpha 通道值小于阈值（例如 255），则将背景设置为黑色
      if (a < 255)
      {
        rgb_buffer[index_rgb] = 0;     // R
        rgb_buffer[index_rgb + 1] = 0; // G
        rgb_buffer[index_rgb + 2] = 0; // B
      }
      else
      {
        // 否则保留原始颜色
        rgb_buffer[index_rgb] = r;
        rgb_buffer[index_rgb + 1] = g;
        rgb_buffer[index_rgb + 2] = b;
      }
    }
  }

  // 初始化 JPEG 压缩结构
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

  // 设置 JPEG 图像参数
  cinfo.image_width = image.width;
  cinfo.image_height = image.height;
  cinfo.input_components = 3; // RGB 颜色空间
  cinfo.in_color_space = JCS_RGB;

  jpeg_set_defaults(&cinfo);
  jpeg_start_compress(&cinfo, TRUE);

  // 写入每一行像素数据
  JSAMPROW row_pointer[1];
  for (unsigned int y = 0; y < image.height; y++)
  {
    row_pointer[0] = &rgb_buffer[y * image.width * 3]; // RGB 数据
    jpeg_write_scanlines(&cinfo, row_pointer, 1);
  }

  // 完成压缩并释放资源
  jpeg_finish_compress(&cinfo);
  jpeg_destroy_compress(&cinfo);
  fclose(outfile);
  free(buffer);
  free(rgb_buffer);

  return 0;
}
int utils_pic_new(const char *filename)
{

  const char *input_file = filename;
  const char *output_jpeg_file = "./output.jpg";
  const char *output_png_file = "./output.png";
  char base64_buffer[100000]; // 根据需要调整大小
  unsigned char *decoded_data;

  // 提取 Base64 数据
  if (extract_base64_data(input_file, base64_buffer, sizeof(base64_buffer)) == -1)
  {
    return -1;
  }

  // Base64 解码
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

  if ((G_printingdata.total_ram - G_printingdata.used_ram) > 0.05)
  {
    // 将 PNG 数据转换为 JPEG 并保存到文件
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
  // png_to_jpg(output_png_file,output_jpeg_file);

  free(decoded_data);
  printf("Conversion successful: %s\n", output_jpeg_file);
  return 0;
}

/**
 * 修改配置文件中的指定键值（支持 int 和 double）
 * @param filename 配置文件路径
 * @param key 键名（精确匹配）
 * @param type 值的类型
 * @param value 新值（int 会自动转为 double 传入）
 */
void modify_config_file_new(const char *filename, const char *key, value_type_t type, double value)
{
  // 1. 打开原始文件读取
  FILE *input_file = fopen(filename, "r");
  if (!input_file)
  {
    fprintf(stderr, "Error: Cannot open '%s' for reading: %s\n", filename, strerror(errno));
    return;
  }

  // 2. 创建临时文件写入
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
  int found = 0; // 标记是否找到目标键

  // 3. 逐行处理原文件
  while (fgets(line, sizeof(line), input_file))
  {
    // 检查行是否被截断（可选警告）
    size_t len = strlen(line);
    if (len == MAX_LINE_LENGTH - 1 && line[len - 1] != '\n')
    {
      fprintf(stderr, "Warning: Line too long (truncated): %.32s...\n", line);
    }

    char *key_pos = strstr(line, key);
    if (key_pos)
    {
      // 条件1: key 前面必须是行首或空白字符
      if (key_pos == line || isspace((unsigned char)key_pos[-1]))
      {
        // 跳过 key 后的所有空白
        char *after_key = key_pos + strlen(key);
        while (isspace((unsigned char)*after_key))
        {
          after_key++;
        }
        // 条件2: 后面紧跟冒号 ':'
        if (*after_key == ':')
        {
          // ✅ 找到目标键，写入新值
          if (type == TYPE_INT)
          {
            fprintf(temp_file, "%s: %d\n", key, (int)value);
          }
          else
          {
            fprintf(temp_file, "%s: %.1f\n", key, value); // 保留一位小数
          }
          found = 1;
          continue; // 跳过原行输出
        }
      }
    }

    // 未匹配，原样写入
    fputs(line, temp_file);
  }

  // 4. 关闭文件
  int input_close = fclose(input_file);
  int temp_close = fclose(temp_file);

  if (input_close != 0 || temp_close != 0)
  {
    fprintf(stderr, "Error: Failed to close file(s).\n");
    if (!found)
      remove(temp_filename);
    return;
  }

  // 5. 检查是否找到目标键
  if (!found)
  {
    fprintf(stderr, "Warning: Key '%s' not found in '%s'. No changes made.\n", key, filename);
    remove(temp_filename); // 删除临时文件
    return;
  }

  // 6. ✅ Linux 下：rename 会自动覆盖原文件（原子操作）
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

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：修改cfg文件
***************************************************/
void modify_config_file(const char *filename, const char *key, int new_value)
{
  // 打开原始文件
  FILE *input_file = fopen(filename, "r");
  if (!input_file)
  {
    fprintf(stderr, "Warning: Unable to open file '%s' for reading.\n", filename);
    return;
  }

  // 创建一个临时文件用于写入修改后的内容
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

  // 逐行读取原文件内容并处理
  while (fgets(line, sizeof(line), input_file))
  {
    // 检查是否找到目标键，并确保其后紧跟冒号
    char *key_pos = strstr(line, key);
    if (key_pos)
    {
      char *colon_pos = key_pos + strlen(key);
      if (*colon_pos == ':' && (key_pos == line || isspace(*(key_pos - 1))))
      {
        // 替换为目标键和新值
        fprintf(temp_file, "%s: %d\n", key, new_value);
        found = 1;
        continue; // 跳过后续处理，直接读取下一行
      }
    }

    // 如果不是目标键，直接复制到临时文件
    fputs(line, temp_file);
  }

  fclose(input_file);
  fclose(temp_file);

  if (!found)
  {
    fprintf(stderr, "Warning: Key '%s' not found in the file '%s'.\n", key, filename);
    remove(temp_filename); // 删除临时文件
    return;
  }

  // 使用临时文件替换原文件
  if (rename(temp_filename, filename) != 0)
  {
    fprintf(stderr, "Warning: Failed to replace original file with temporary file. "
                    "Temporary file '%s' remains for manual inspection.\n",
            temp_filename);
    return;
  }

  printf("Value of '%s' updated to %d successfully.\n", key, new_value);
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
int utils_cope_data(int data_num, int choose, int L_id, int num)
{
  char Lo_send[256] = {0};
  int Lo_i = 0;

  if (choose == 1)
  {
    memset(G_choosedata.name, 0, 128);
    strcat(G_choosedata.name, G_usbnameset.usb_info[data_num].name);

    memset(G_choosedata.Pname, 0, 128);
    sprintf(G_choosedata.Pname, "/%s/%s", G_usbnameset.relativepath, G_usbnameset.usb_info[data_num].name);

    if (num == 1)
    {
      if (strcmp(G_usbnameset.usb_info[data_num].type, "folder") == 0)
      {
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "{\"id\":78131,\"method\":\"server.files.delete_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s\",\"force\":true}}", G_choosedata.name);
        Websocket_pthread_client_send(Lo_send);
      }
      else
      {
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "{\"id\":47171,\"method\":\"server.files.delete_file\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s\"}}", G_choosedata.name);
        Websocket_pthread_client_send(Lo_send);
      }
      usleep(1000);
    }

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "{\"id\":%d,\"method\":\"server.files.copy\",\"jsonrpc\":\"2.0\",\"params\":{\"source\":\"gcodes%s\",\"dest\":\"gcodes/%s\"}}", L_id, G_choosedata.Pname, G_choosedata.name);
    Websocket_pthread_client_send(Lo_send);

    // printf("Lo_send :%s\n", Lo_send);

    pthread_mutex_lock(&G_UartMute);
    Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis banx,1", strlen("vis banx,1"), 0, TRUE);
    usleep(10);
    pthread_mutex_unlock(&G_UartMute);
  }

  if (choose == 2)
  {

    memset(G_choosedata.name, 0, 128);
    strcat(G_choosedata.name, G_localnameset.local_info[data_num].name);

    memset(G_choosedata.Pname, 0, 128);
    sprintf(G_choosedata.Pname, "/%s/%s", G_localnameset.relativepath, G_localnameset.local_info[data_num].name);

    if (num == 1)
    {

      if (strcmp(G_localnameset.local_info[data_num].type, "folder") == 0)
      {
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "{\"id\":78131,\"method\":\"server.files.delete_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s/%s\",\"force\":true}}", G_usbnameset.relativepath, G_choosedata.name);
        Websocket_pthread_client_send(Lo_send);
      }
      else
      {
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "{\"id\":47171,\"method\":\"server.files.delete_file\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s/%s\"}}", G_usbnameset.relativepath, G_choosedata.name);
        Websocket_pthread_client_send(Lo_send);
      }
      usleep(1000);
    }

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "{\"id\":%d,\"method\":\"server.files.copy\",\"jsonrpc\":\"2.0\",\"params\":{\"source\":\"gcodes%s\",\"dest\":\"gcodes/%s/%s\"}}", L_id, G_choosedata.Pname, G_usbnameset.relativepath, G_choosedata.name);
    Websocket_pthread_client_send(Lo_send);

    // printf("Lo_send :%s\n", Lo_send);

    pthread_mutex_lock(&G_UartMute);
    Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis banx,1", strlen("vis banx,1"), 0, TRUE);
    usleep(10);
    pthread_mutex_unlock(&G_UartMute);
  }

  return 0;
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
int utils_cope_datastates(int data_num, int choose)
{
  char Lo_send[256] = {0};
  int Lo_i = 0;

  if (choose == 1)
  {

    memset(G_choosedata.name, 0, 128);
    strcat(G_choosedata.name, G_usbnameset.usb_info[data_num].name);

    memset(G_choosedata.Pname, 0, 128);
    sprintf(G_choosedata.Pname, "/%s/%s", G_usbnameset.relativepath, G_usbnameset.usb_info[data_num].name);

    for (Lo_i = 0; Lo_i < G_localnameset.sum; Lo_i++)
    {
      if (strcmp(G_localnameset.local_info[Lo_i].name, G_choosedata.name) == 0)
      {
        return 1;
      }
    }
  }

  if (choose == 2)
  {

    memset(G_choosedata.name, 0, 128);
    strcat(G_choosedata.name, G_localnameset.local_info[data_num].name);

    memset(G_choosedata.Pname, 0, 128);
    sprintf(G_choosedata.Pname, "/%s/%s", G_localnameset.relativepath, G_localnameset.local_info[data_num].name);

    for (Lo_i = 0; Lo_i < G_usbnameset.sum; Lo_i++)
    {
      if (strcmp(G_usbnameset.usb_info[Lo_i].name, G_choosedata.name) == 0)
      {
        return 1;
      }
    }
  }

  return 0;
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
int utils_delete_usb_localdata(int data_num, int choose)
{
  char Lo_send[256] = {0};
  int Lo_i = 0;

  if (choose == 1)
  {

    memset(G_choosedata.Pname, 0, 128);
    sprintf(G_choosedata.Pname, "/%s/%s", G_usbnameset.relativepath, G_usbnameset.usb_info[data_num].name);

    if (strcmp(G_usbnameset.usb_info[data_num].type, "folder") == 0)
    {
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "{\"id\":78131,\"method\":\"server.files.delete_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes%s\",\"force\":true}}", G_choosedata.Pname);
      Websocket_pthread_client_send(Lo_send);
    }
    else
    {
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "{\"id\":47171,\"method\":\"server.files.delete_file\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes%s\"}}", G_choosedata.Pname);
      Websocket_pthread_client_send(Lo_send);
    }
    // printf("Lo_send :%s\n", Lo_send);
  }
  if (choose == 2)
  {

    memset(G_choosedata.Pname, 0, 128);
    sprintf(G_choosedata.Pname, "/%s/%s", G_localnameset.relativepath, G_localnameset.local_info[data_num].name);

    if (strcmp(G_localnameset.local_info[data_num].type, "folder") == 0)
    {
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "{\"id\":78131,\"method\":\"server.files.delete_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes%s\",\"force\":true}}", G_choosedata.Pname);
      Websocket_pthread_client_send(Lo_send);
    }
    else
    {
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "{\"id\":47171,\"method\":\"server.files.delete_file\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes%s\"}}", G_choosedata.Pname);
      Websocket_pthread_client_send(Lo_send);
    }
  }

  return 0;
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
int utils_delete_hisdata(int hisdata_num)
{
  char Lo_send[256] = {0};
  int Lo_i = 0;

  memset(Lo_send, 0, 256);
  sprintf(Lo_send, "{\"id\":74526,\"method\":\"server.history.delete_job\",\"jsonrpc\":\"2.0\",\"params\":{\"uid\":\"%s\"}}", G_hisnameset.his_info[hisdata_num].job_id); // G_hisnameset.paga * 3 + G_choosedata.num
  Websocket_pthread_client_send(Lo_send);
  printf("utils_delete_hisdata hisdata_num :%d\n", hisdata_num);

  // memset(Lo_send, 0, 256);
  // sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
  // Websocket_pthread_client_send(Lo_send);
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

  G_choosedata_multi_his.sum--;

  return 0;
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：// 解析多色逻辑
***************************************************/
//{"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["File opened:D1219_ELMO_new.gcode Size:5394407"]}
int utils_amsdate(char input[])
{
  //                   SZBP1S1:Ed,1,M,0,MC,18,Ey,15,Pk,1
  // char str1[] = "// T1P1Old:St,0,M,0,MC,2,Ey,15,Pk,6";
  // char str2[] = "// T1P1Old:Ed,1,M,0,MC,2,Ey,15,Pk,6";
  // char str3[] = "// T1P1Old:St,0,M,0,MC,2,Ey,5,Pk,15";
  // char str4[] = "// T1P1Old:Ed,1,M,0,MC,2,Ey,5,Pk,15";
  printf("input: %s\n", input);

  // 提取每个字符串中的数字
  int Ey = atoi(strstr(input, "Ey,") + 3); // 从"Ey,"后提取数字
  int Pk = atoi(strstr(input, "Pk,") + 3); // 从"Pk,"后提取数字

  printf("提取的数字为: %d, %d\n", Ey, Pk);
  printf("提取的数字为: %d, %d\n", Ey, Pk);
  printf("提取的数字为: %d, %d\n", Ey, Pk);
  printf("提取的数字为: %d, %d\n", Ey, Pk);
  printf("提取的数字为: %d, %d\n", Ey, Pk);
  printf("提取的数字为: %d, %d\n", Ey, Pk);
  printf("提取的数字为: %d, %d\n", Ey, Pk);
  printf("提取的数字为: %d, %d\n", Ey, Pk);

  if (Ey < 16 && Ey >= 0)
  {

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

  if (Pk < 16 && Pk > 0)
  {
    G_AmsData.adc = 1;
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

  return 0; // 成功
}

int utils_get_videosater()
{
  DIR *fd_dir; /* 目录句柄 */

  struct dirent *ptr; /* 读取的文件名或子文件夹信息 */
  char *user_path = NULL;

  struct stat statbuf;
  int res;

  user_path = "/dev/";

  /* 2. 打开目录 */
  // if (!user_path)
  // 	user_path = DEFAULT_DIR_PATH;

  fd_dir = opendir(user_path);
  if (!fd_dir)
  {
    // printf("ERR: 打开目录%s失败！\n", user_path);
    return 0;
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

/***************************************************
函数名称：utils_FirstUpdate_fddir
输入参数：char
返 回 值:
功能描述：查找更新文件夹
***************************************************/
#include <stdio.h>
#include <string.h>
#include <ctype.h>

// 去除字符串首尾的空白字符（包括空格、\t、\n、\r）
char *trim_path(char *str)
{
  char *end;

  // 去除前导空白
  while (*str == ' ' || *str == '\t' || *str == '\n' || *str == '\r')
  {
    str++;
  }

  if (*str == 0)
  { // 如果字符串为空
    return str;
  }

  // 去除尾部空白
  end = str + strlen(str) - 1;
  while (end > str && (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r'))
  {
    end--;
  }

  // 写入结束符
  *(end + 1) = '\0';

  return str;
}
int utils_FindVersionUpdate(char path[])
{

  DIR *fd_dir; /* 目录句柄 */

  struct dirent *ptr; /* 读取的文件名或子文件夹信息 */
  char *user_path = NULL;

  char pic_name[1024] = {0};
  char gcode_name[1024] = {0};
  char pic_path[200] = {0};

  char version_str[16]; // 用来存放转换后的字符串，比如 "123"

  struct stat statbuf;
  int res;

  user_path = path;

  /* 2. 打开目录 */
  // if (!user_path)
  // 	user_path = DEFAULT_DIR_PATH;

  printf("=== 调试信息 ===\n");
  printf("原始路径: [%s]\n", path);
  printf("长度: %zu\n", strlen(path));
  for (int i = 0; i < strlen(path); i++)
  {
    printf("  [%d] '%c' (%d)\n", i, path[i], (unsigned char)path[i]);
  }

  // 清理路径
  char clean_path[PATH_MAX];
  strncpy(clean_path, path, sizeof(clean_path) - 1);
  clean_path[sizeof(clean_path) - 1] = 0;
  trim_path(clean_path);

  printf("清理后: [%s]\n", clean_path);

  fd_dir = opendir(clean_path);
  if (!fd_dir)
  {
    printf("ERR: 打开目录%s失败！\n", user_path);
    return -1;
  }
  printf("父目录名：%s\n", user_path);

  G_version_update.count = 0;
  memset(G_version_update.update, 0, 10);

  /* 3. 遍历文件夹 */
  ptr = (struct dirent *)(-1);
  while (ptr)
  {
    ptr = readdir(fd_dir);
    if (ptr)
    {
      printf("name: %s %d\n", ptr->d_name, strlen(ptr->d_name));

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
          if (G_version_info.v_AMS_SN1.fwVersion == 0 || strstr(ptr->d_name, version_str) == NULL)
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
          if (G_version_info.v_ui.fwVersion == 0 || strstr(ptr->d_name, version_str) == NULL)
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
        memset(pic_path, 0, sizeof(pic_path)); // 清空数组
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

/***************************************************
函数名称：utils_bubbleSort
输入参数：
返 回 值:
功能描述：// 冒泡排序函数
***************************************************/
void utils_bubbleSort(int arr[], int n)
{
  int i = 0, j = 0;

  printf("n:%d \n", n);

  // for (i = 0; i < n; i++)
  printf("%d ", arr[i]);
  printf("\n");

  for (i = 0; i < n - 1; i++)
  {
    // Last i elements are already in place
    for (j = 0; j < n - i - 1; j++)
    {
      // 遍历数组，如果前一个元素大于后一个元素，则交换它们
      if (arr[j] > arr[j + 1])
      {
        // 交换 arr[j] 和 arr[j+1]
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

/***************************************************
函数名称：utils_Filename
输入参数：
返 回 值:
功能描述：// 解析网上打印名字
***************************************************/
int utils_Filename(const char input[], char outputBuffer[], size_t outputSize)
{
  const char *prefix = "File opened:";
  const char *endTag = " Size:";

  // 查找"File opened:"
  const char *startPtr = strstr(input, prefix);
  if (startPtr == NULL)
    return 0; // 未找到前缀

  // 跳过前缀
  startPtr += strlen(prefix);

  // 寻找最后一个斜杠
  const char *lastSlash = strrchr(startPtr, '/');
  if (lastSlash != NULL)
  {
    startPtr = lastSlash + 1; // 移动到斜杠之后
  }

  // 查找" Size:"
  const char *endPtr = strstr(startPtr, endTag);
  if (endPtr == NULL)
    return 0; // 未找到后缀

  // 计算并复制文件名到输出缓冲区
  size_t length = endPtr - startPtr;
  if (length >= outputSize)
  {
    // 文件名太长，无法放入缓冲区
    return 0;
  }
  strncpy(outputBuffer, startPtr, length);
  outputBuffer[length] = '\0'; // 确保字符串正确终止

  return 1; // 成功
}

/***************************************************
函数名称：utils_extractFilename
输入参数：
返 回 值:
功能描述：// 解析网上打印路径
***************************************************/
//{"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["File opened:D1219_ELMO_new.gcode Size:5394407"]}
int utils_extractFilename(const char input[], char output[], size_t outputSize)
{
  // 定义查找的前后缀
  const char *prefix = "File opened:";
  const char *suffix = " Size:";

  // 查找"File opened:"之后的位置
  const char *startPtr = strstr(input, prefix);
  if (startPtr == NULL)
  {
    return -1; // 错误代码表示未找到前缀
  }
  startPtr += strlen(prefix); // 跳过前缀字符串

  // 从"File opened:"之后的文本中查找" Size:"的位置
  const char *endPtr = strstr(startPtr, suffix);
  if (endPtr == NULL)
  {
    return -1; // 错误代码表示未找到后缀
  }

  // 计算文件名长度
  size_t filenameLength = endPtr - startPtr;

  // 确保输出缓冲区足够大
  if (filenameLength >= outputSize)
  {
    return -1; // 错误代码表示缓冲区太小
  }

  // 安全地复制文件名到输出缓冲区并确保字符串终止
  strncpy(output, startPtr, filenameLength);
  output[filenameLength] = '\0';

  return 0; // 成功
}

/***************************************************
函数名称：utils_get_usbmount
输入参数：
返 回 值:
功能描述：查看挂载到哪个目录下
***************************************************/
int utils_get_usbmount(char path[])
{
  DIR *fd_dir; /* 目录句柄 */

  int i;
  struct dirent *ptr; /* 读取的文件名或子文件夹信息 */
  char user_path[128] = {0};

  struct stat statbuf;
  int res;

  memset(user_path, 0, 128);
  strcat(user_path, path);
  strcat(user_path, "/System Volume Information");

  fd_dir = opendir(user_path);
  if (!fd_dir)
  {
    // printf("ERR: 打开目录%s失败！\n", user_path);
    return 0;
  }
  else
  {

    memset(G_UsbPath, 0, 128);
    strcat(G_UsbPath, path);

    memset(G_ALLUpdatePath, 0, 128);
    strcat(G_ALLUpdatePath, path);

    memset(G_PrintPath, 0, 10);

    //"/home/mks/printer_data/gcodes/USB";
    for (i = 30; i < strlen(G_UsbPath); i++)
    {
      G_PrintPath[i - 30] = G_UsbPath[i];
    }
    // printf("G_PrintPath :%s\n", G_PrintPath);

    // printf("打开目录%s成功！\n", user_path);
    closedir(fd_dir);
    return 0;
  }

  return 0;
}

/***************************************************
功能描述：获取有没有插入ams
***************************************************/
int utils_get_amssater()
{
  DIR *fd_dir; /* 目录句柄 */

  struct dirent *ptr; /* 读取的文件名或子文件夹信息 */
  char *user_path = NULL;

  struct stat statbuf;
  int res;

  user_path = "/dev/";

  /* 2. 打开目录 */
  // if (!user_path)
  // 	user_path = DEFAULT_DIR_PATH;

  fd_dir = opendir(user_path);
  if (!fd_dir)
  {
    // printf("ERR: 打开目录%s失败！\n", user_path);
    return 0;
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
        if (strcmp(ptr->d_name, "ttyACM1") == 0)
        {
          // printf(".ttyACM1\n");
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

/***************************************************
函数名称：utils_get_usbsater
输入参数：
返 回 值: 1表示有，0表示没有
功能描述：获取有没有插入usb
***************************************************/
int utils_get_usbsater()
{
  DIR *fd_dir; /* 目录句柄 */

  struct dirent *ptr; /* 读取的文件名或子文件夹信息 */
  char *user_path = NULL;

  struct stat statbuf;
  int res;

  user_path = "/dev/";

  /* 2. 打开目录 */
  // if (!user_path)
  // 	user_path = DEFAULT_DIR_PATH;

  fd_dir = opendir(user_path);
  if (!fd_dir)
  {
    // printf("ERR: 打开目录%s失败！\n", user_path);
    return 0;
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
        if (strcmp(ptr->d_name, "sda1") == 0)
        {
          // printf(".dev有sda1\n");
          closedir(fd_dir);

          return 1;
        }
        if (strcmp(ptr->d_name, "sdb1") == 0)
        {
          // printf(".dev有sdb1\n");
          closedir(fd_dir);

          return 1;
        }
        if (strcmp(ptr->d_name, "sdc1") == 0)
        {
          // printf(".dev有sdc1\n");
          closedir(fd_dir);

          return 1;
        }
        if (strcmp(ptr->d_name, "sdd1") == 0)
        {
          // printf(".dev有sdd1\n");
          closedir(fd_dir);

          return 1;
        }
        if (strcmp(ptr->d_name, "sde1") == 0)
        {
          // printf(".dev有sde1\n");
          closedir(fd_dir);

          return 1;
        }
        if (strcmp(ptr->d_name, "sdf1") == 0)
        {
          // printf(".dev有sde1\n");
          closedir(fd_dir);

          return 1;
        }
        if (strcmp(ptr->d_name, "sdg1") == 0)
        {
          // printf(".dev有sde1\n");
          closedir(fd_dir);

          return 1;
        }
        if (strcmp(ptr->d_name, "sdh1") == 0)
        {
          // printf(".dev有sde1\n");
          closedir(fd_dir);

          return 1;
        }
        if (strcmp(ptr->d_name, "sdi1") == 0)
        {
          // printf(".dev有sde1\n");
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

/***************************************************
函数名称： utils_get_local_mac
输入参数：
返 回 值:
功能描述：// 获取本机mac
***************************************************/
int utils_get_local_mac(const char *eth_inf, char *mac)
{
  struct ifreq ifr;
  int sd;

  bzero(&ifr, sizeof(struct ifreq));
  if ((sd = socket(AF_INET, SOCK_STREAM, 0)) < 0)
  {
    // printf("get %s mac address socket creat error\n", eth_inf);
    return -1;
  }

  strncpy(ifr.ifr_name, eth_inf, sizeof(ifr.ifr_name) - 1);

  if (ioctl(sd, SIOCGIFHWADDR, &ifr) < 0)
  {
    // printf("get %s mac address error\n", eth_inf);
    close(sd);
    return -1;
  }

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

/***************************************************
函数名称：utils_get_local_ip
输入参数：
返 回 值:
功能描述：获取ip
***************************************************/
#define ETH_NAME "wlan0"

char *utils_get_local_ip()
{
  int sock;
  struct sockaddr_in sin;
  struct ifreq ifr;

  sock = socket(AF_INET, SOCK_DGRAM, 0);
  if (sock == -1)
  {
    perror("socket");
    return NULL;
  }

  strncpy(ifr.ifr_name, ETH_NAME, IFNAMSIZ);
  ifr.ifr_name[IFNAMSIZ - 1] = '\0';

  if (ioctl(sock, SIOCGIFADDR, &ifr) < 0)
  {
    perror("ioctl");
    close(sock);
    return NULL;
  }

  memcpy(&sin, &ifr.ifr_addr, sizeof(sin));

  // 检查 IP 地址是否合法
  if (sin.sin_addr.s_addr == INADDR_ANY)
  {
    fprintf(stderr, "IP address is not assigned on interface %s\n", ETH_NAME);
    close(sock);
    return NULL;
  }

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
// char *utils_get_local_ip()
// {
//   int sock;
//   struct sockaddr_in sin;
//   struct ifreq ifr;
//   sock = socket(AF_INET, SOCK_DGRAM, 0);
//   if (sock == -1)
//   {
//     perror("socket");
//     return NULL;
//   }
//   strncpy(ifr.ifr_name, ETH_NAME, IFNAMSIZ);
//   ifr.ifr_name[IFNAMSIZ - 1] = 0;
//   if (ioctl(sock, SIOCGIFADDR, &ifr) < 0)
//   {
//     close(sock);
//     perror("ioctl");
//     return NULL;
//   }
//   close(sock);

//   memcpy(&sin, &ifr.ifr_addr, sizeof(sin));
//   return inet_ntoa(sin.sin_addr);
// }

/***************************************************
函数名称：utils_usb_fddir
输入参数：char
返 回 值:
功能描述：usb查找文件
***************************************************/
int utils_usb_fddir(char path[])
{

  DIR *fd_dir; /* 目录句柄 */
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

/***************************************************
函数名称：utils_local_fddir
输入参数：char
返 回 值:
功能描述：local查找文件
***************************************************/
int utils_local_fddir(char path[])
{

  DIR *fd_dir; /* 目录句柄 */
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

/***************************************************
函数名称：utils_by_id
输入参数：
返 回 值:
功能描述：检查并获取by-id
***************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define STR_LEN 64 // 确保足够大，以容纳完整的设备路径

int utils_by_id()
{
  char config_id[STR_LEN] = "";
  char system_id[STR_LEN] = "";

  // 提取配置文件中的串行端口ID

#if MAIN_VERSION == MKS_VERSION
  FILE *file = fopen("/home/mks/printer_data/config/printer_MCU.cfg", "r");

#else
  FILE *file = fopen("/home/prz/printer_data/config/printer_MCU.cfg", "r");

#endif

  if (file == NULL)
  {
    printf("无法打开配置文件\n");
    return -1;
  }

  char line[256];
  int foundConfigId = 0;
  while (fgets(line, sizeof(line), file) != NULL)
  {
    if (!foundConfigId && strstr(line, "serial: /dev/serial/by-id/") != NULL)
    {
      const char *prefix = "serial: /dev/serial/by-id/";
      char *start = strstr(line, prefix);
      if (start != NULL)
      {
        start += strlen(prefix);
        strncpy(config_id, start, STR_LEN - 1);
        config_id[STR_LEN - 1] = '\0';              // 确保字符串终止符
        config_id[strcspn(config_id, "\n")] = '\0'; // 去除换行
        foundConfigId = 1;
      }
    }
  }
  fclose(file);

  // 获取系统上的串行端口ID
  FILE *fp = popen("ls /dev/serial/by-id | head -n 1", "r");
  if (fp == NULL)
  {
    printf("无法执行命令\n");
    return -1;
  }

  if (fgets(system_id, sizeof(system_id), fp) != NULL)
  {
    system_id[strcspn(system_id, "\n")] = '\0'; // 去除换行符
    system_id[STR_LEN - 1] = '\0';              // 强制字符串终止
  }
  else
  {
    printf("未找到任何系统串行端口ID\n");
    pclose(fp);
    return -1;
  }
  pclose(fp);

  // 打印调试信息
  printf("Config ID: %s (len: %zu)\n", config_id, strlen(config_id));
  printf("System ID: %s (len: %zu)\n", system_id, strlen(system_id));

  // 比较并更新配置文件
  const char *target_prefix = "serial: /dev/serial/by-id/";

  // 如果长度不一致，或内容不一致，则更新
  int should_update = 0;
  if (strlen(config_id) != strlen(system_id))
    should_update = 1;
  else if (strncmp(config_id, system_id, strlen(config_id)) != 0)
    should_update = 1;

  if (should_update)
  {

#if MAIN_VERSION == MKS_VERSION
    FILE *readFile = fopen("/home/mks/printer_data/config/printer_MCU.cfg", "r");
    FILE *writeFile = fopen("/home/mks/printer_data/config/printer_MCU.cfg.tmp", "w");

#else
    FILE *readFile = fopen("/home/prz/printer_data/config/printer_MCU.cfg", "r");
    FILE *writeFile = fopen("/home/prz/printer_data/config/printer_MCU.cfg.tmp", "w");

#endif

    if (readFile == NULL || writeFile == NULL)
    {
      printf("无法打开文件进行读写\n");
      if (readFile)
        fclose(readFile);
      if (writeFile)
        fclose(writeFile);
      return -1;
    }

    char buffer[256];

    while (fgets(buffer, sizeof(buffer), readFile) != NULL)
    {
      // 判断是否是目标行
      if (strncmp(buffer, target_prefix, strlen(target_prefix)) == 0)
      {
        char newEntry[STR_LEN + 32];
        snprintf(newEntry, sizeof(newEntry), "serial: /dev/serial/by-id/%s\n", system_id);
        fputs(newEntry, writeFile);
        printf("写入新行: %s", newEntry);
      }
      else
      {
        fputs(buffer, writeFile);
      }
    }

    fclose(readFile);
    fclose(writeFile);

#if MAIN_VERSION == MKS_VERSION
    // 替换原文件（先重命名再删除）
    if (rename("/home/mks/printer_data/config/printer_MCU.cfg.tmp",
               "/home/mks/printer_data/config/printer_MCU.cfg") != 0)
    {
      printf("无法重命名临时文件\n");
      remove("/home/mks/printer_data/config/printer_MCU.cfg.tmp");
      return -1;
    }

#else
    // 替换原文件（先重命名再删除）
    if (rename("/home/prz/printer_data/config/printer_MCU.cfg.tmp",
               "/home/prz/printer_data/config/printer_MCU.cfg") != 0)
    {
      printf("无法重命名临时文件\n");
      remove("/home/prz/printer_data/config/printer_MCU.cfg.tmp");
      return -1;
    }
#endif

    printf("配置文件已成功更新。\n");
  }
  else
  {
    printf("by-id 一致，无需更新。\n");
  }

  return 0;
}
// #define STR_LEN 64

// int utils_by_id()
// {
//   // 使用固定大小的一维数组存储ID
//   char config_id[STR_LEN] = "";
//   char system_id[STR_LEN] = "";

//   // 提取配置文件中的串行端口ID
//   FILE *file = fopen("/home/mks/printer_data/config/printer_MCU.cfg", "r");
//   if (file == NULL)
//   {
//     printf("无法打开文件\n");
//     return -1;
//   }

//   char line[256];
//   int foundConfigId = 0;
//   while (fgets(line, sizeof(line), file) != NULL)
//   {
//     if (!foundConfigId && strstr(line, "serial: /dev/serial/by-id/") != NULL)
//     {
//       const char *prefix = "serial: /dev/serial/by-id/";
//       char *start = strstr(line, prefix);
//       if (start != NULL)
//       {
//         start += strlen(prefix);
//         strncpy(config_id, start, STR_LEN - 1);
//         config_id[STR_LEN - 1] = '\0'; // 确保字符串终止符正确设置
//         foundConfigId = 1;
//       }
//     }
//   }
//   fclose(file);

//   // 获取系统上的串行端口ID
//   FILE *fp = popen("ls /dev/serial/by-id | head -n 1", "r"); // 只获取第一个ID
//   if (fp == NULL)
//   {
//     printf("无法执行命令\n");
//     return -1;
//   }

//   if (fgets(system_id, sizeof(system_id), fp) != NULL)
//   {
//     system_id[strcspn(system_id, "\n")] = 0; // 去除换行符
//     system_id[STR_LEN - 1] = '\0';           // 强制设置字符串结束符，以防万一
//   }
//   else
//   {
//     printf("未找到任何系统串行端口ID\n");
//     pclose(fp);
//     return -1;
//   }
//   pclose(fp);

//   // 打印config_id和system_id
//   printf("Config ID: %s %d\n", config_id, strlen(config_id));
//   printf("System ID: %s %d\n", system_id, strlen(system_id));

//   // 比较并更新配置文件
//   if ((strlen(config_id) != 54) || (strlen(config_id) > 0 && strncmp(config_id, system_id, 53) != 0))
//   { // 如果配置文件中的ID与系统中的ID不一致
//     // 重新打开文件进行读写
//     FILE *readFile = fopen("/home/mks/printer_data/config/printer_MCU.cfg", "r");
//     FILE *writeFile = fopen("/home/mks/printer_data/config/printer_MCU.cfg.tmp", "w");

//     if (readFile == NULL || writeFile == NULL)
//     {
//       printf("无法打开文件进行读写\n");
//       return -1;
//     }

//     while (fgets(line, sizeof(line), readFile) != NULL)
//     {
//       if (strstr(line, config_id))
//       {
//         char newEntry[STR_LEN + sizeof("serial: /dev/serial/by-id/")];
//         snprintf(newEntry, sizeof(newEntry), "serial: /dev/serial/by-id/%s\n", system_id);
//         fputs(newEntry, writeFile); // 写入新的条目
//         printf("即将写入的内容:\n%s\n", newEntry);
//       }
//       else
//       {
//         fputs(line, writeFile); // 保持原有行不变
//       }
//     }

//     fclose(readFile);
//     fclose(writeFile);

//     // 替换原文件
//     remove("/home/mks/printer_data/config/printer_MCU.cfg");
//     rename("/home/mks/printer_data/config/printer_MCU.cfg.tmp", "/home/mks/printer_data/config/printer_MCU.cfg");

//     printf("已更新配置文件中的条目。\n");
//   }
//   else
//   {
//     printf("by-id一样！\n");
//   }

//   return 0;
// }

/***************************************************
函数名称：utils_UsbUpdateCFG
输入参数：char
返 回 值:
功能描述：usb更新配置文件
***************************************************/
int utils_UsbUpdateCFG(char path[])
{
  cfg_archive_snapshot("pre-update");
  char Lo_update[256] = {0};

  DIR *fd_dir; /* 目录句柄 */

  struct dirent *ptr; /* 读取的文件名或子文件夹信息 */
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

          replace_config_in_file_inplace("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/printer.cfg", "/home/mks/printer_data/config/printer.cfg"); // 保存配置  缺少切刀配置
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
          utils_by_id();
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

          replace_config_in_file_inplace("/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/printer.cfg", "/home/prz/printer_data/config/printer.cfg"); // 保存配置  缺少切刀配置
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
          utils_by_id();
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

/***************************************************
函数名称：utils_FirstUpdate_fddir
输入参数：char
返 回 值:
功能描述：无法点击页面的直接更新
***************************************************/
int utils_FirstUpdate_fddir(char path[])
{

  DIR *fd_dir; /* 目录句柄 */

  struct dirent *ptr; /* 读取的文件名或子文件夹信息 */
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
        memset(pic_path, 0, sizeof(pic_path)); // 清空数组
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

/***************************************************
函数名称：utils_Update_fddir
输入参数：char
返 回 值:
功能描述：查找更新文件写入G_Updatepath
***************************************************/
int utils_Update_fddir(char path[])
{

  DIR *fd_dir; /* 目录句柄 */

  struct dirent *ptr; /* 读取的文件名或子文件夹信息 */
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
        memset(pic_path, 0, sizeof(pic_path)); // 清空数组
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
/***************************************************
函数名称：
输入参数：char
返 回 值:
功能描述：串口发送
***************************************************/
void Utils_sendstring(int Uartfd, char str[], int length, uint16_t addr, int isend)
{
  // printf(" str: %s - %d \n", str, length);
  int ret;
  char endbytes[3] = {0xFF, 0XFF, 0XFF};
  char addrbytes[2] = {0};
  if (addr != 0)
  {
    addrbytes[0] = (addr & 0xff);
    addrbytes[1] = (addr >> 8);
    ret = write(Uartfd, addrbytes, 2);
    // // printf("ret : %d , addrbytes: %s\n",ret,addrbytes);
  }
  ret = write(Uartfd, str, length);
  // // printf("ret : %d , str: %s - %d \n",ret,str,length);
  if (isend == 1)
  {
    ret = write(Uartfd, endbytes, 3);
    // // printf("ret : %d \n",ret);
  }
}

/***************************************************
函数名称：
输入参数：char
返 回 值:
功能描述：开usb3.0
***************************************************/
int Utils_on_usb_3()
{

  char *chipname = "gpiochip0"; //
  unsigned int line_num_15 = 0; //

  int val;
  struct gpiod_chip *chip;

  struct gpiod_line *line15;
  int i, ret;

  // 查找gpio_chip
  chip = gpiod_chip_open_by_name(chipname);
  if (!chip)
  {
    return -1;
  }

  // 查找gpio_line
  line15 = gpiod_chip_get_line(chip, line_num_15);
  if (!line15)
  {
    return -1;
  }

  // 将GPIO1_15设置为输出
  ret = gpiod_line_request_output(line15, CONSUMER, GPIOD_LINE_ACTIVE_STATE_HIGH);
  if (ret < 0)
  {
    return -1;
  }
  val = 1;
  ret = gpiod_line_set_value(line15, val); // 设置输出状态
  if (ret < 0)
  {
    return -1;
  }

  gpiod_line_release(line15);
  gpiod_chip_close(chip);

  return 0;
}

/***************************************************
函数名称：
输入参数：char
返 回 值:
功能描述：开灯
***************************************************/
int Utils_on_led()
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

  // 查找gpio_chip
  chip = gpiod_chip_open_by_name(chipname);
  if (!chip)
  {
    // printf("Open chip by name failed. name: %s\n", chipname);
    return -1;
  }

  // 查找gpio_line
  line15 = gpiod_chip_get_line(chip, line_num_15);
  if (!line15)
  {
    // printf("Get line failed. line_num: %u\n", line_num_15);
    return -1;
  }

  // 将GPIO1_15设置为输出
  ret = gpiod_line_request_output(line15, CONSUMER, GPIOD_LINE_ACTIVE_STATE_HIGH);
  if (ret < 0)
  {
    // printf("Request line17 as output failed\n");
    return -1;
  }
  val = 1;
  ret = gpiod_line_set_value(line15, val); // 设置输出状态
  if (ret < 0)
  {
    // printf("Set line15 output failed. val: %u\n", val);
    return -1;
  }

  // ret = gpiod_line_get_value(line15);
  // // printf("ret : %d\n", ret);

  gpiod_line_release(line15);
  gpiod_chip_close(chip);

  G_LED = 1;
  // Websocket_pthread_client_send("{\"id\":31147,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P0 LED_State=1\"}}");
  G_printingdata.LED_STATES_Standby = 1;
  return 0;
}

/***************************************************
函数名称：
输入参数：char
返 回 值:
功能描述：开灯
***************************************************/
int Utils_off_led()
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

  // 查找gpio_chip
  chip = gpiod_chip_open_by_name(chipname);
  if (!chip)
  {
    // printf("Open chip by name failed. name: %s\n", chipname);
    return -1;
  }

  // 查找gpio_line
  line15 = gpiod_chip_get_line(chip, line_num_15);
  if (!line15)
  {
    // printf("Get line failed. line_num: %u\n", line_num_15);
    return -1;
  }

  // 将GPIO1_15设置为输出
  ret = gpiod_line_request_output(line15, CONSUMER, GPIOD_LINE_ACTIVE_STATE_HIGH);
  if (ret < 0)
  {
    // printf("Request line17 as output failed\n");
    return -1;
  }
  val = 0;
  ret = gpiod_line_set_value(line15, val); // 设置输出状态
  if (ret < 0)
  {
    // printf("Set line15 output failed. val: %u\n", val);
    return -1;
  }

  gpiod_line_release(line15);
  gpiod_chip_close(chip);

  G_LED = 0;
  // Websocket_pthread_client_send("{\"id\":31146,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P0 LED_State=0\"}}");
  G_printingdata.LED_STATES_Standby = 1;
  return 0;
}
/***************************************************
函数名称：
输入参数：char
返 回 值:
功能描述：查询
***************************************************/
int Utils_get_led_status()
{

  // 如果值为1，则灯是开启的；如果值为0，则灯是关闭的
  if (G_LED == 1)
  {
    Websocket_pthread_client_send("{\"id\":31148,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P0 LED_State=1\"}}");
  }
  else
  {
    Websocket_pthread_client_send("{\"id\":31249,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P0 LED_State=0\"}}");
  }

  return 1;
}

/***************************************************
函数名称：
输入参数：char
返 回 值:
功能描述：查找某一段字符串
***************************************************/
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

/***************************************************
函数名称：Utils_Data_Analysis
输入参数：char
返 回 值:
功能描述：对应字符转成GBK码，
***************************************************/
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

/***************************************************
函数名称：Utils_Data_Analysis_Int
输入参数：int
返 回 值:
功能描述：对应字符转成GBK码，
***************************************************/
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

/***************************************************
函数名称：utils_uart_setup
输入参数：int
返 回 值:
功能描述： moren, 8, N, 1 串口信息设置
***************************************************/
int utils_uart_setup(int fd)
{
  struct termios options;

  // 获取原有串口配置
  if (tcgetattr(fd, &options) < 0)
  {
    return -1;
  }

  // 修改控制模式，保证程序不会占用串口
  options.c_cflag |= CLOCAL;

  // 修改控制模式，能够从串口读取数据
  options.c_cflag |= CREAD;

  // 不使用流控制
  options.c_cflag &= ~CRTSCTS;

  // 设置数据位
  options.c_cflag &= ~CSIZE;
  options.c_cflag |= CS8;

  // 设置奇偶校验位
  options.c_cflag &= ~PARENB;
  options.c_iflag &= ~INPCK;

  // 设置停止位
  options.c_cflag &= ~CSTOPB;

  // 设置最少字符和等待时间
  options.c_cc[VMIN] = 1;  // 读数据的最小字节数
  options.c_cc[VTIME] = 0; // 等待第1个数据，单位是10s

  // 修改输出模式，原始数据输出
  options.c_oflag &= ~OPOST;
  options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);

  // 设置波特率 9600
  // cfsetispeed(&options, B9600);
  // cfsetospeed(&options, B9600);
  cfsetispeed(&options, B115200);
  cfsetospeed(&options, B115200);

  // 清空终端未完成的数据
  tcflush(fd, TCIFLUSH);

  // 设置新属性
  if (tcsetattr(fd, TCSANOW, &options) < 0)
  {
    return -1;
  }

  return 0;
}

/***************************************************
函数名称：发送图片
输入参数：int
返 回 值:
功能描述：
***************************************************/
// 定义常量（全部带 UTILS_ 前缀）
#define UTILS_MAX_PACKET_SIZE 4096
#define UTILS_HEADER_SIZE 12
#define UTILS_RETRY_MAX 3
#define UTILS_RESPONSE_TIMEOUT_MS 1000

/**
 * @brief 发送图片文件到串口屏（使用 twfile 协议，无校验）
 * @param path 文件路径，如 "./output.jpg"
 * @return 1 成功，-1 失败
 */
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

  printf("[INFO] Starting Utils_pic_send for file: %s\n", path);

  // 打开文件
  fd = fopen(path, "rb");
  if (!fd)
  {
    printf("[ERROR] Open file failed: %s\n", strerror(errno));
    goto cleanup;
  }

  // 获取文件大小
  fseek(fd, 0, SEEK_END);
  file_size = ftell(fd);
  if (file_size <= 0)
  {
    printf("[ERROR] Invalid file size: %ld\n", file_size);
    goto cleanup;
  }
  fseek(fd, 0, SEEK_SET);
  printf("[INFO] File size: %ld bytes\n", file_size);

  // 设置串口为 115200
  // utils_uart_setup_115200(G_Uartfd);
  ret = utils_read_with_timeout(G_Uartfd, response, 10, UTILS_RESPONSE_TIMEOUT_MS);
  printf("1111111111、\n");

  tcflush(G_Uartfd, TCIOFLUSH);
  usleep(20000);

  // 构造 twfile 指令（必须以 \r 结尾）
  char cmd[256];
  snprintf(cmd, sizeof(cmd), "twfile \"ram/1.jpg\",%ld", file_size); //
  printf("[INFO] Sending command: %s", cmd);
  Utils_sendstring(G_Uartfd, cmd, strlen(cmd), 0, TRUE);
  usleep(15000);
  // tcflush(G_Uartfd, TCIOFLUSH);

  // 等待 0xFE FF FF FF（4字节）
  int retry = 0;
  while (retry < UTILS_RETRY_MAX)
  {
    tcflush(G_Uartfd, TCIOFLUSH);
    memset(response, 0, sizeof(response));
    ret = utils_read_with_timeout(G_Uartfd, response, 10, UTILS_RESPONSE_TIMEOUT_MS);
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
      Utils_sendstring(G_Uartfd, cmd, strlen(cmd), 0, TRUE);
      usleep(15000);
      retry++;
    }
  }

  if (retry >= UTILS_RETRY_MAX)
  {
    printf("[ERROR] Failed to enter transparent mode\n");
    goto send_exit_packet;
  }

  // === 开始分包发送 ===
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

    // 构造包头
    send_buffer[0] = 0x3a;
    send_buffer[1] = 0xa1;
    send_buffer[2] = 0xbb;
    send_buffer[3] = 0x44;
    send_buffer[4] = 0x7f;
    send_buffer[5] = 0xff;
    send_buffer[6] = 0xfe;
    send_buffer[7] = 0x00;                     // 无校验
    send_buffer[8] = packet_id & 0xFF;         // 包 ID 低字节
    send_buffer[9] = (packet_id >> 8) & 0xFF;  // 包 ID 高字节
    send_buffer[10] = data_size & 0xFF;        // 数据大小（低字节）
    send_buffer[11] = (data_size >> 8) & 0xFF; // 数据大小（高字节）

    printf("[SEND] Packet ID: %d, Data Size: %d\n", packet_id, data_size);

    // === 发送并等待响应 ===
    int send_success = 0;
    int attempt = 0;
    while (attempt < UTILS_RETRY_MAX && !send_success)
    {
      ret = write(G_Uartfd, send_buffer, UTILS_HEADER_SIZE + data_size);
      if (ret != UTILS_HEADER_SIZE + data_size)
      {
        printf("[ERROR] write failed, sent %d bytes\n", ret);
        goto send_exit_packet;
      }
      printf("[SEND] Sent packet %d (attempt %d)\n", packet_id, attempt + 1);

      // 先尝试读1字节：可能是 0x05 或 0x04
      memset(response, 0, sizeof(response));
      ret = utils_read_with_timeout(G_Uartfd, response, 1, UTILS_RESPONSE_TIMEOUT_MS);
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
          // 可能是 0xFD FF FF FF（传输完成）
          printf("[INFO] Received 0xFD, checking for completion...\n");
          ret = utils_read_with_timeout(G_Uartfd, response + 1, 3, 100);
          if (ret == 3 && response[1] == 0xFF && response[2] == 0xFF && response[3] == 0xFF)
          {
            printf("[SUCCESS] Received 0xFD FF FF FF, transfer complete.\n");
            fdownsize += data_size; // 更新进度
            result = 1;             // 成功
            goto cleanup;           // 直接成功退出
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
        usleep(20000); // 延迟重试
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

  // 所有包发送完，等待 0xFD FF FF FF
  printf("[INFO] All packets sent, waiting for 0xFD FF FF FF...\n");
  memset(response, 0, sizeof(response));
  ret = utils_read_with_timeout(G_Uartfd, response, 4, UTILS_RESPONSE_TIMEOUT_MS * 2);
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
    result = 1; // 仍视为成功（部分屏可能不发）
  }

  goto cleanup;

send_exit_packet:
  printf("[INFO] Aborting transfer...\n");
  tcflush(G_Uartfd, TCIOFLUSH);
  usleep(50000);

  // 发送 exit packet (0xFFFF)
  uint8_t exit_packet[12] = {0x3a, 0xa1, 0xbb, 0x44,
                             0x7f, 0xff, 0xfe, 0x00,
                             0xff, 0xff, 0x00, 0x00};
  write(G_Uartfd, exit_packet, 12);
  printf("[SENT] exit packet (0xFFFF)\n");
  usleep(100000);

  // 尝试读取 0xFD FF FF FF
  uint8_t resp[4];
  ret = utils_read_with_timeout(G_Uartfd, resp, 4, 300);
  if (ret == 4 && resp[0] == 0xFD && resp[1] == 0xFF && resp[2] == 0xFF && resp[3] == 0xFF)
  {
    printf("[SUCCESS] Received 0xFD FF FF FF, exited transparent mode.\n");
  }
  else
  {
    printf("[WARN] No 0xFD FF FF FF received.\n");
  }

cleanup:
  if (fd)
    fclose(fd);
  usleep(100000);

  return result; // 1 成功，-1 失败
}

/**
 * @brief 带超时的串口读取（非阻塞）
 * @param fd 文件描述符
 * @param buf 缓冲区
 * @param count 期望字节数
 * @param timeout_ms 超时毫秒
 * @return 实际读取字节数，超时返回 0
 */
int utils_read_with_timeout(int fd, void *buf, size_t count, int timeout_ms)
{
  fd_set readfds;
  struct timeval tv;
  FD_ZERO(&readfds);
  FD_SET(fd, &readfds);
  tv.tv_sec = timeout_ms / 1000;
  tv.tv_usec = (timeout_ms % 1000) * 1000;

  int ret = select(fd + 1, &readfds, NULL, NULL, &tv);
  if (ret > 0)
  {
    return read(fd, buf, count);
  }
  return 0; // 超时
}
// int Utils_pic_send(char path[])
// {
//   /// home/mks/demo/1.jpg
//   int Lo_or;
//   FILE *fd;
//   struct stat file_stat;
//   char tft[] = {0};
//   char Lo_send[200] = {0};
//   int Lo_ret;
//   char bt1[10];
//   int ret;
//   char end[20] = {0x3a, 0xa1, 0xbb, 0x44, 0x7f, 0xff, 0xfe, 0x00, 0xff, 0xff, 0x00, 0x00, 0xff, 0xff, 0xff};
//   char send_buffer[5000] = {0};
//   int rsize;
//   int fdownsize = 0;
//   char buffer[4096] = {0};
//   memset(send_buffer, 0, 5000);

//   fd = fopen(path, "r"); // 打开文件

//   if (fd == NULL)
//   {
//     printf("Open file failed : %s\n", strerror(errno));
//     return -1;
//   }
//   /// home/mks/printer_data/gcodes/.th。。。

//   fseek(fd, 0, SEEK_END);
//   long int file_size = ftell(fd);
//   printf("file_size : %d \n", file_size);
//   fseek(fd, 0, SEEK_SET);

//   int DownState = 1;
//   int retry = 0;
//   int G_ret = 0;
//   char Lo_chstr[4096 * 20];

//   utils_uart_setup_115200(G_Uartfd);

//   //////////////////////
//   // Utils_sendstring(G_Uartfd, "delay=2500", strlen("delay=2500"), 0, TRUE);
//   Utils_sendstring(G_Uartfd, "delay=100", strlen("delay=100"), 0, TRUE);
//   usleep(150 * 100);
//   //; // 1.5秒后发下载指令
//   // memset(Lo_send, 0, 200);
//   // Utils_sendstring(G_Uartfd, "\0", 1, 0, TRUE);
//   // sprintf(Lo_send, "whmi-wri %d,921600,0", file_size);
//   //  printf("Lo_send : %s -%d \n", Lo_send, strlen(Lo_send));
//   // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
//   // usleep(80 * 1000); // 等待串口发完数据

//   // Utils_sendstring(G_Uartfd, "bauds=921600", strlen("bauds=921600"), 0, TRUE);

//   // utils_uart_setup_921600(G_Uartfd);

//   ///////////////////////////////

//   tcflush(G_Uartfd, TCIOFLUSH);

//   while (DownState == 1 && G_ret == 0)
//   {
//     // Application.DoEvents();
//     // write(G_Uartfd, "\0", 1);
//     tcflush(G_Uartfd, TCIOFLUSH);

//     // ComPort_SendString("twfile \"" + "ram" + "\"," + AllSize.ToString(), Encoding.UTF8);
//     memset(Lo_send, 0, 200);
//     sprintf(Lo_send, "twfile \"ram/1.jpg\",%d", file_size);
//     printf("Lo_send:%s\n", Lo_send);
//     Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

//     // 74 77 66 69 6C 65 20 22 72 61 6D 2F 31 2E 6A 70 67 22 2C 33 38 39 33 ff ff ff
//     memset(bt1, 0, 10);
//     read(G_Uartfd, bt1, 10);

//     // printf("chstr:%02x\n", bt1[0]);
//     // printf("chstr:%02x\n", bt1[1]);
//     // printf("chstr:%02x\n", bt1[2]);
//     // printf("chstr:%02x\n", bt1[3]);
//     // printf("chstr:%02x\n", bt1[4]);
//     // printf("chstr:%02x\n", bt1[5]);
//     // printf("chstr:%02x\n", bt1[6]);
//     // printf("chstr:%02x\n", bt1[7]);
//     // printf("chstr:%02x\n", bt1[8]);
//     // printf("chstr:%02x\n", bt1[9]);

//     // strlen(bt1) == 4 &&

//     if (strlen(bt1) == 4 && bt1[0] == 0xfe)
//     {
//       usleep(6000);             // Wait for screen response 等待屏幕反应
//       write(G_Uartfd, "\0", 1); // 发一条空指令; //Send an invalid instruction to ensure that the correct command is received next time 发送一条无效指令确保下次能收到正确指令

//       retry++;
//       if (retry > 3)
//       {
//         printf("error1111\n");
//         DownState = 0;
//       }

//       break;
//     }
//     // The correct start transmission response cannot be received, or the screen may have entered transmission mode, only because the interference did not receive the correct response, so it is necessary to send an exit transmission package at this time
//     // 收不到正确的开始透传回应，也有可能屏幕已经进入透传模式，只是因为干扰没有收到正确回应，因此此时需要发一次退出透传包
//     usleep(30000); // 30ms delay must be recognized as an exit package by the screen 30ms延时后一定能被屏幕识别为退出包

//     // memset(Lo_send, 0, 256);
//     // sprintf(Lo_send, "%02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x", 0x3a, 0xa1, 0xbb, 0x44, 0x7f, 0xff, 0xfe, 0x00, 0xff, 0xff, 0x00, 0x00);
//     // // printf("Lo_send:%s\n", Lo_send);
//     // Utils_sendstring(G_Uartfd, end, 12, 0, 0); // Send exit packet 发送退出包
//     usleep(100000);
//     memset(send_buffer, 0, 5000);

//     send_buffer[0] = 0x3a;
//     send_buffer[1] = 0xa1;
//     send_buffer[2] = 0xbb;
//     send_buffer[3] = 0x44;
//     send_buffer[4] = 0x7f;
//     send_buffer[5] = 0xff;
//     send_buffer[6] = 0xfe;
//     send_buffer[7] = 0x00;
//     send_buffer[8] = 0xff;
//     send_buffer[9] = 0xff;
//     send_buffer[10] = 0x00;
//     send_buffer[11] = 0x00;

//     ret = write(G_Uartfd, send_buffer, 12); // Send exit packet 发送退出包
//     // printf("ret :%d\n", ret);

//     // memset(bt1, 0, 10);
//     // read(G_Uartfd, bt1, 10);

//     // // printf("chstr:%02x\n", bt1[0]);
//     // // printf("chstr:%02x\n", bt1[1]);
//     // // printf("chstr:%02x\n", bt1[2]);
//     // // printf("chstr:%02x\n", bt1[3]);
//     // // printf("chstr:%02x\n", bt1[4]);
//     // // printf("chstr:%02x\n", bt1[5]);
//     // // printf("chstr:%02x\n", bt1[6]);
//     // // printf("chstr:%02x\n", bt1[7]);
//     // // printf("chstr:%02x\n", bt1[8]);
//     // // printf("chstr:%02x\n", bt1[9]);

//     usleep(6000);             // Wait for screen response 等待屏幕反应
//     write(G_Uartfd, "\0", 1); // 发一条空指令; //Send an invalid instruction to ensure that the correct command is received next time 发送一条无效指令确保下次能收到正确指令
//     usleep(6000);             // Wait for screen response 等待屏幕反应
//     G_ret = 1;
//     retry++;
//     if (retry > 3)
//     {
//       // printf("error1111\n");
//       DownState = 0;
//     }
//   }

//   int i = 0;

//   memset(send_buffer, 0, 5000);

//   if (DownState == 1)
//   {

//     tcflush(G_Uartfd, TCIOFLUSH);

//     // printf("开始传输 :\n");

//     char senddata[200];
//     char secvdata[200];
//     memset(senddata, 0, 200);
//     memset(secvdata, 0, 200);

//     //      memset(bt1, 0, 10);
//     // read(G_Uartfd, bt1, 10);

//     // // printf("chstr:%02x\n", bt1[0]);
//     // // printf("chstr:%02x\n", bt1[1]);
//     // // printf("chstr:%02x\n", bt1[2]);
//     // // printf("chstr:%02x\n", bt1[3]);
//     // // printf("chstr:%02x\n", bt1[4]);
//     // // printf("chstr:%02x\n", bt1[5]);
//     // // printf("chstr:%02x\n", bt1[6]);
//     // // printf("chstr:%02x\n", bt1[7]);
//     // // printf("chstr:%02x\n", bt1[8]);
//     // // printf("chstr:%02x\n", bt1[9]);

//     // // printf("0:%d\n",secvdata[0]);

//     memset(buffer, 0, 4096);

//     char Lo_num[2];

//     fseek(fd, 0, SEEK_SET);

//     // && secvdata[0] == 5

//     while (fdownsize < file_size)
//     {
//       // printf("Download ...\n");

//       memset(send_buffer, 0, 5000);
//       // 3a a1 bb 44 7f ff fe 00

//       // sprintf(send_buffer, "%02x %02x %02x %02x %02x %02x %02x %02x ", 0x3a, 0xa1, 0xbb, 0x44, 0x7f, 0xff, 0xfe, 0x00);
//       send_buffer[0] = 0x3a;
//       send_buffer[1] = 0xa1;
//       send_buffer[2] = 0xbb;
//       send_buffer[3] = 0x44;
//       send_buffer[4] = 0x7f;
//       send_buffer[5] = 0xff;
//       send_buffer[6] = 0xfe;
//       send_buffer[7] = 0x00;

//       rsize = file_size - fdownsize;
//       if (rsize > 4096)
//       {
//         rsize = 4096;
//       }

//       // printf("Lo_num %02x %02x \n", i & 0xff, (i & 0xff00) >> 8);

//       send_buffer[8] = i & 0xff;
//       send_buffer[9] = (i & 0xff00) >> 8;

//       // printf("Lo_num :%02x %02x\n", rsize & 0x00ff, (rsize & 0xff00) >> 8);

//       send_buffer[10] = rsize & 0xff;
//       send_buffer[11] = (rsize & 0xff00) >> 8;

//       // printf("send_buffer:%02x\n", send_buffer[0]);
//       // printf("send_buffer:%02x\n", send_buffer[1]);
//       // printf("send_buffer:%02x\n", send_buffer[2]);
//       // printf("send_buffer:%02x\n", send_buffer[3]);
//       // printf("send_buffer:%02x\n", send_buffer[4]);
//       // printf("send_buffer:%02x\n", send_buffer[5]);
//       // printf("send_buffer:%02x\n", send_buffer[6]);
//       // printf("send_buffer:%02x\n", send_buffer[7]);
//       // printf("send_buffer:%02x\n", send_buffer[8]);
//       // printf("send_buffer:%02x\n", send_buffer[9]);
//       // printf("send_buffer:%02x\n", send_buffer[10]);
//       // printf("send_buffer:%02x\n", send_buffer[11]);

//       ret = write(G_Uartfd, send_buffer, 12);
//       // printf("ret :%d\n", ret);

//       memset(buffer, 0, 4096);
//       fread(buffer, rsize, 1, fd);

//       // printf("rsize :%d\n", rsize);

//       ret = write(G_Uartfd, buffer, rsize);
//       // printf("ret :%d\n", ret);

//       // printf("buffer:%02x\n", buffer[0]);
//       // printf("buffer:%02x\n", buffer[1]);
//       // printf("buffer:%02x\n", buffer[2]);
//       // printf("buffer:%02x\n", buffer[3]);
//       // printf("buffer:%02x\n", buffer[4]);
//       // printf("buffer:%02x\n", buffer[5]);

//       read(G_Uartfd, secvdata, 10);
//       // printf("0:%02x\n", secvdata[0]);
//       // printf("0:%02x\n", secvdata[1]);
//       // printf("0:%02x\n", secvdata[2]);
//       // printf("0:%02x\n", secvdata[3]);
//       // printf("0:%02x\n", secvdata[4]);
//       // printf("0:%02x\n", secvdata[5]);

//       fdownsize += rsize;
//       i++;
//       if (secvdata[0] != 5)
//       {
//         break;
//       }
//     }

//     // Lo_ret = utils_uart_setup(G_Uartfd);

//     // printf("file_size:%d\n", file_size);
//     // printf("fdownsize:%d\n", fdownsize);

//     if (fdownsize != file_size || DownState == 0)
//     {
//       // printf("Download failed\r\n");
//       // memset(Lo_send, 0, 256);
//       // sprintf(Lo_send, "%02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x", 0x3a, 0xa1, 0xbb, 0x44, 0x7f, 0xff, 0xfe, 0x00, 0xff, 0xff, 0x00, 0x00);
//       // Utils_sendstring(G_Uartfd, end, 15, 0, TRUE); // Send exit packet 发送退出包
//       usleep(100000);
//       memset(send_buffer, 0, 5000);

//       send_buffer[0] = 0x3a;
//       send_buffer[1] = 0xa1;
//       send_buffer[2] = 0xbb;
//       send_buffer[3] = 0x44;
//       send_buffer[4] = 0x7f;
//       send_buffer[5] = 0xff;
//       send_buffer[6] = 0xfe;
//       send_buffer[7] = 0x00;
//       send_buffer[8] = 0xff;
//       send_buffer[9] = 0xff;
//       send_buffer[10] = 0x00;
//       send_buffer[11] = 0x00;

//       ret = write(G_Uartfd, send_buffer, 12);
//       // printf("ret :%d\n", ret);

//       Lo_or = -1;
//     }
//     else
//     {
//       // printf("Download finish\r\n");
//       Lo_or = 1;
//     }
//   }
//   else
//   {
//     // printf("Download failed\r\n");
//     // memset(Lo_send, 0, 256);
//     // sprintf(Lo_send, "%02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x", 0x3a, 0xa1, 0xbb, 0x44, 0x7f, 0xff, 0xfe, 0x00, 0xff, 0xff, 0x00, 0x00);
//     // Utils_sendstring(G_Uartfd, end, 15, 0, TRUE); // Send exit packet 发送退出包
//     usleep(100000);
//     memset(send_buffer, 0, 5000);

//     send_buffer[0] = 0x3a;
//     send_buffer[1] = 0xa1;
//     send_buffer[2] = 0xbb;
//     send_buffer[3] = 0x44;
//     send_buffer[4] = 0x7f;
//     send_buffer[5] = 0xff;
//     send_buffer[6] = 0xfe;
//     send_buffer[7] = 0x00;
//     send_buffer[8] = 0xff;
//     send_buffer[9] = 0xff;
//     send_buffer[10] = 0x00;
//     send_buffer[11] = 0x00;

//     ret = write(G_Uartfd, send_buffer, 12);
//     // printf("ret :%d\n", ret);

//     Lo_or = -1;
//   }
//   fclose(fd);
//   usleep(100000);
//   return Lo_or;
// }

int checkFile(const char *filename)
{
  struct stat fileStat;
  if (stat(filename, &fileStat) == 0)
  { // 获取文件信息
    printf("文件: %s 存在。\n", filename);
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

/***************************************************
函数名称：utils_uart_setup
输入参数：int
返 回 值:
功能描述： 9600, 8, N, 1 串口信息设置
***************************************************/
int utils_uart_setup_9600(int fd)
{
  struct termios options;

  // 获取原有串口配置
  if (tcgetattr(fd, &options) < 0)
  {
    return -1;
  }

  // 修改控制模式，保证程序不会占用串口
  options.c_cflag |= CLOCAL;

  // 修改控制模式，能够从串口读取数据
  options.c_cflag |= CREAD;

  // 不使用流控制
  options.c_cflag &= ~CRTSCTS;

  // 设置数据位
  options.c_cflag &= ~CSIZE;
  options.c_cflag |= CS8;

  // 设置奇偶校验位
  options.c_cflag &= ~PARENB;
  options.c_iflag &= ~INPCK;

  // 设置停止位
  options.c_cflag &= ~CSTOPB;

  // 设置最少字符和等待时间
  options.c_cc[VMIN] = 1;  // 读数据的最小字节数
  options.c_cc[VTIME] = 0; // 等待第1个数据，单位是10s

  // 修改输出模式，原始数据输出
  options.c_oflag &= ~OPOST;
  options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);

  // 设置波特率
  cfsetispeed(&options, B9600);
  cfsetospeed(&options, B9600);

  // 清空终端未完成的数据
  tcflush(fd, TCIFLUSH);

  // 设置新属性
  if (tcsetattr(fd, TCSANOW, &options) < 0)
  {
    return -1;
  }

  return 0;
}

/***************************************************
函数名称：utils_uart_setup
输入参数：int
返 回 值:
功能描述： 115200, 8, N, 1 串口信息设置
***************************************************/
int utils_uart_setup_115200(int fd)
{
  struct termios options;

  // 获取原有串口配置
  if (tcgetattr(fd, &options) < 0)
  {
    return -1;
  }

  // 修改控制模式，保证程序不会占用串口
  options.c_cflag |= CLOCAL;

  // 修改控制模式，能够从串口读取数据
  options.c_cflag |= CREAD;

  // 不使用流控制
  options.c_cflag &= ~CRTSCTS;

  // 设置数据位
  options.c_cflag &= ~CSIZE;
  options.c_cflag |= CS8;

  // 设置奇偶校验位
  options.c_cflag &= ~PARENB;
  options.c_iflag &= ~INPCK;

  // 设置停止位
  options.c_cflag &= ~CSTOPB;

  // 设置最少字符和等待时间
  options.c_cc[VMIN] = 1;  // 读数据的最小字节数
  options.c_cc[VTIME] = 0; // 等待第1个数据，单位是10s

  // 修改输出模式，原始数据输出
  options.c_oflag &= ~OPOST;
  options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);

  // 设置波特率
  cfsetispeed(&options, B115200);
  cfsetospeed(&options, B115200);

  // 清空终端未完成的数据
  tcflush(fd, TCIFLUSH);

  // 设置新属性
  if (tcsetattr(fd, TCSANOW, &options) < 0)
  {
    return -1;
  }

  return 0;
}

/***************************************************
函数名称：
输入参数：int
返 回 值:
功能描述： 921600, 8, N, 1 串口信息设置
***************************************************/
int utils_uart_setup_921600(int fd)
{
  struct termios options;

  // 获取原有串口配置
  if (tcgetattr(fd, &options) < 0)
  {
    return -1;
  }

  // 修改控制模式，保证程序不会占用串口
  options.c_cflag |= CLOCAL;

  // 修改控制模式，能够从串口读取数据
  options.c_cflag |= CREAD;

  // 不使用流控制
  options.c_cflag &= ~CRTSCTS;

  // 设置数据位
  options.c_cflag &= ~CSIZE;
  options.c_cflag |= CS8;

  // 设置奇偶校验位
  options.c_cflag &= ~PARENB;
  options.c_iflag &= ~INPCK;

  // 设置停止位
  options.c_cflag &= ~CSTOPB;

  // 设置最少字符和等待时间
  options.c_cc[VMIN] = 1;  // 读数据的最小字节数
  options.c_cc[VTIME] = 0; // 等待第1个数据，单位是10s

  // 修改输出模式，原始数据输出
  options.c_oflag &= ~OPOST;
  options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);

  // 设置波特率
  cfsetispeed(&options, B921600);
  cfsetospeed(&options, B921600);

  // 清空终端未完成的数据
  tcflush(fd, TCIFLUSH);

  // 设置新属性
  if (tcsetattr(fd, TCSANOW, &options) < 0)
  {
    return -1;
  }

  return 0;
}

/***************************************************
函数名称：code_convert
输入参数：
返 回 值:
功能描述： 转码方法
***************************************************/
int utils_code_convert(char *from_charset, char *to_charset, char *inbuf, size_t inlen, char *outbuf, size_t outlen)
{
  iconv_t cd;
  char **pin = &inbuf;
  char **pout = &outbuf;

  cd = iconv_open(to_charset, from_charset);
  if (cd == 0)
    return -1;
  memset(outbuf, 0, outlen);
  if (iconv(cd, pin, &inlen, pout, &outlen) == -1)
    return -1;
  iconv_close(cd);
  *pout = '\0';

  return 0;
}

/***************************************************
函数名称：utils_u2g
输入参数：
返 回 值:
功能描述： 转码方法
***************************************************/
int utils_u2g(char *inbuf, size_t inlen, char *outbuf, size_t outlen)
{
  return utils_code_convert("utf-8", "gb2312", inbuf, inlen, outbuf, outlen);
}

/***************************************************
函数名称：utils_g2u
输入参数：
返 回 值:
功能描述： 转码方法
***************************************************/
int utils_g2u(char *inbuf, size_t inlen, char *outbuf, size_t outlen)
{
  return utils_code_convert("gb2312", "utf-8", inbuf, inlen, outbuf, outlen);
}

/***************************************************
函数名称：utils_hex2num
输入参数：
返 回 值:
功能描述： 解析wifi名字用到的方法
***************************************************/
int utils_hex2num(char c)
{
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

/***************************************************
函数名称：utils_hex2byte
输入参数：
返 回 值:
功能描述： 解析wifi名字用到的方法
***************************************************/
int utils_hex2byte(const char *hex)
{
  int a, b;
  a = utils_hex2num(*hex++);
  if (a < 0)
    return -1;
  b = utils_hex2num(*hex++);
  if (b < 0)
    return -1;
  return (a << 4) | b;
}

/***************************************************
函数名称：utils_printf_decode
输入参数：
返 回 值:
功能描述： 解析wifi名字用到的方法
***************************************************/
size_t utils_printf_decode(unsigned char *buf, size_t maxlen, const char *str)
{
  const char *pos = str;
  size_t len = 0;
  int val;

  while (*pos)
  {
    if (len + 1 >= maxlen)
      break;
    switch (*pos)
    {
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

// 判断是否连接usb与多色
void utis_pusbams_state()
{
  if (G_usbstates == 1 && G_AMSstate == 1)
  {
    printf("usb,ams\n");
    printf("usb,ams\n");
    printf("usb,ams\n");

    pthread_mutex_lock(&G_UartMute);
    Utils_sendstring(G_Uartfd, "G_usb=1", strlen("G_usb=1"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "G_ams=1", strlen("G_ams=1"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis pusb,0", strlen("vis pusb,0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis pams,0", strlen("vis pams,0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis pusbams,1", strlen("vis pusbams,1"), 0, TRUE);
    usleep(10);
    pthread_mutex_unlock(&G_UartMute);
  }
  else if (G_usbstates == 0 && G_AMSstate == 1)
  {
    printf("ams\n");
    printf("ams\n");
    printf("ams\n");

    pthread_mutex_lock(&G_UartMute);

    Utils_sendstring(G_Uartfd, "G_usb=0", strlen("G_usb=0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "G_ams=1", strlen("G_ams=1"), 0, TRUE);
    usleep(10);

    Utils_sendstring(G_Uartfd, "vis pusb,0", strlen("vis pusb,0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis pams,1", strlen("vis pams,1"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis pusbams,0", strlen("vis pusbams,0"), 0, TRUE);
    usleep(10);
    pthread_mutex_unlock(&G_UartMute);
  }
  else if (G_usbstates == 1 && G_AMSstate == 0)
  {
    printf("usb\n");
    printf("usb\n");
    printf("usb\n");

    pthread_mutex_lock(&G_UartMute);

    Utils_sendstring(G_Uartfd, "G_usb=1", strlen("G_usb=1"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "G_ams=0", strlen("G_ams=0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis pusb,1", strlen("vis pusb,1"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis pams,0", strlen("vis pams,0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis pusbams,0", strlen("vis pusbams,0"), 0, TRUE);
    usleep(10);
    pthread_mutex_unlock(&G_UartMute);
  }
  else if (G_usbstates == 0 && G_AMSstate == 0)
  {
    printf("------\n");
    printf("------\n");
    printf("------\n");
    pthread_mutex_lock(&G_UartMute);

    Utils_sendstring(G_Uartfd, "G_usb=0", strlen("G_usb=0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "G_ams=0", strlen("G_ams=0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis pusb,0", strlen("vis pusb,0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis pams,0", strlen("vis pams,0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis pusbams,0", strlen("vis pusbams,0"), 0, TRUE);
    usleep(10);
    pthread_mutex_unlock(&G_UartMute);
  }
}

/***************************************************
函数名称：utils_Global_Control 每个有的页面都要赋值
输入参数：char
返 回 值:
功能描述：char name[],int namestrlen,int usb,int wifi    机名，usb,wifi
***************************************************/
void utils_Global_Control(char name[], int namestrlen, int usb, int wifi)
{
  char Lo_send[256];
  memset(Lo_send, 0, 256);

  if (namestrlen != 0)
  {
    // first.NAME.txt="asd"
    pthread_mutex_lock(&G_UartMute);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, "first.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "firstname.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "firstwifi.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "check.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "NoButLoad.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "choose.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "history.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "home.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "print.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "tool.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "setting.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "info.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "setwifi.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "usb.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "printing.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "printfinish.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "manual.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "herdware.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "printerinfo.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "social.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "printerinfo.t0.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "temperature.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "print_tool.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "extruder.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "standby.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "auto.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "filament.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);
    // memset(Lo_send, 0, 256);
    // strcat(Lo_send, "filpic.NAME.txt=\"");
    // strcat(Lo_send, G_MachineName);
    // strcat(Lo_send, "\"");
    // // printf("asd:%s", Lo_send);
    // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "monochrome.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "system.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "system.temname.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "system.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "local.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "flow.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "offdet.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "setsp.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "setsd.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "language.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "settime.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "Chamber_fan.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "c_cail.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "cutt_cail.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "cutt_arco.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "update_check.NAME.txt=\"");
    strcat(Lo_send, G_MachineName);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    pthread_mutex_unlock(&G_UartMute);
  }

  if (usb == 0)
  {
    utis_pusbams_state();
    usleep(10);
    // pthread_mutex_lock(&G_UartMute);

    // Utils_sendstring(G_Uartfd, "vis pusb,0", strlen("vis pusb,0"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "G_usb=0", strlen("G_usb=0"), 0, TRUE);
    // usleep(10);

    // pthread_mutex_unlock(&G_UartMute);

    // Utils_sendstring(G_Uartfd, "first.pusb.pic=9", strlen("first.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "firstname.pusb.pic=9", strlen("firstname.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "firstwifi.pusb.pic=9", strlen("firstwifi.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "check.pusb.pic=9", strlen("check.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "NoButLoad.pusb.pic=9", strlen("NoButLoad.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "choose.pusb.pic=9", strlen("choose.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "history.pusb.pic=9", strlen("history.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "home.pusb.pic=9", strlen("home.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "print.pusb.pic=9", strlen("print.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "tool.pusb.pic=9", strlen("tool.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "setting.pusb.pic=9", strlen("setting.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "info.pusb.pic=9", strlen("info.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "setwifi.pusb.pic=9", strlen("setwifi.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "usb.pusb.pic=9", strlen("usb.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "printing.pusb.pic=9", strlen("printing.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "printfinish.pusb.pic=9", strlen("printfinish.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "manual.pusb.pic=9", strlen("manual.pusb.pic=9"), 0, TRUE);

    // usleep(10);
    // Utils_sendstring(G_Uartfd, "herdware.pusb.pic=9", strlen("herdware.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "printerinfo.pusb.pic=9", strlen("printerinfo.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "social.pusb.pic=9", strlen("social.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "temperature.pusb.pic=9", strlen("temperature.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "print_tool.pusb.pic=9", strlen("print_tool.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "extruder.pusb.pic=9", strlen("extruder.pusb.pic=9"), 0, TRUE);

    // usleep(10);
    // Utils_sendstring(G_Uartfd, "standby.pusb.pic=9", strlen("standby.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "auto.pusb.pic=9", strlen("auto.pusb.pic=9"), 0, TRUE);

    // usleep(10);
    // Utils_sendstring(G_Uartfd, "filament.pusb.pic=9", strlen("filament.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "filpic.pusb.pic=9", strlen("filpic.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "monochrome.pusb.pic=9", strlen("monochrome.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "system.pusb.pic=9", strlen("system.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "local.pusb.pic=9", strlen("local.pusb.pic=9"), 0, TRUE);

    // usleep(10);
    // Utils_sendstring(G_Uartfd, "flow.pusb.pic=9", strlen("flow.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "offdet.pusb.pic=9", strlen("offdet.pusb.pic=9"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "setsp.pusb.pic=9", strlen("setsp.pusb.pic=9"), 0, TRUE);
  }

  if (usb == 1)
  {
    utis_pusbams_state();
    usleep(10);
    // pthread_mutex_lock(&G_UartMute);

    // Utils_sendstring(G_Uartfd, "vis pusb,1", strlen("vis pusb,1"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "G_usb=1", strlen("G_usb=1"), 0, TRUE);
    // usleep(10);

    // pthread_mutex_unlock(&G_UartMute);

    // Utils_sendstring(G_Uartfd, "first.pusb.pic=10", strlen("first.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "firstname.pusb.pic=10", strlen("firstname.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "firstwifi.pusb.pic=10", strlen("firstwifi.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "check.pusb.pic=10", strlen("check.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "NoButLoad.pusb.pic=10", strlen("NoButLoad.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "choose.pusb.pic=10", strlen("choose.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "history.pusb.pic=10", strlen("history.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "home.pusb.pic=10", strlen("home.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "print.pusb.pic=10", strlen("print.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "tool.pusb.pic=10", strlen("tool.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "setting.pusb.pic=10", strlen("setting.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "info.pusb.pic=10", strlen("info.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "setwifi.pusb.pic=10", strlen("setwifi.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "usb.pusb.pic=10", strlen("usb.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "printing.pusb.pic=10", strlen("printing.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "printfinish.pusb.pic=10", strlen("printfinish.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "manual.pusb.pic=10", strlen("manual.pusb.pic=10"), 0, TRUE);

    // usleep(10);
    // Utils_sendstring(G_Uartfd, "herdware.pusb.pic=10", strlen("herdware.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "printerinfo.pusb.pic=10", strlen("printerinfo.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "social.pusb.pic=10", strlen("social.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "temperature.pusb.pic=10", strlen("temperature.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "print_tool.pusb.pic=10", strlen("print_tool.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "extruder.pusb.pic=10", strlen("extruder.pusb.pic=10"), 0, TRUE);

    // usleep(10);
    // Utils_sendstring(G_Uartfd, "standby.pusb.pic=10", strlen("standby.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "auto.pusb.pic=10", strlen("auto.pusb.pic=10"), 0, TRUE);

    // usleep(10);
    // Utils_sendstring(G_Uartfd, "filament.pusb.pic=10", strlen("filament.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "filpic.pusb.pic=10", strlen("filpic.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "monochrome.pusb.pic=10", strlen("monochrome.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "system.pusb.pic=10", strlen("system.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "local.pusb.pic=10", strlen("local.pusb.pic=10"), 0, TRUE);

    // usleep(10);
    // Utils_sendstring(G_Uartfd, "flow.pusb.pic=10", strlen("flow.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "offdet.pusb.pic=10", strlen("offdet.pusb.pic=10"), 0, TRUE);
    // usleep(10);
    // Utils_sendstring(G_Uartfd, "setsp.pusb.pic=10", strlen("setsp.pusb.pic=10"), 0, TRUE);
  }

  if (wifi == 1)
  {
    pthread_mutex_lock(&G_UartMute);

    Utils_sendstring(G_Uartfd, "first.pwifi.pic=11", strlen("first.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "firstname.pwifi.pic=11", strlen("firstname.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "firstwifi.pwifi.pic=11", strlen("firstwifi.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "check.pwifi.pic=11", strlen("check.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "NoButLoad.pwifi.pic=11", strlen("NoButLoad.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "choose.pwifi.pic=11", strlen("choose.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "history.pwifi.pic=11", strlen("history.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "home.pwifi.pic=11", strlen("home.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "print.pwifi.pic=11", strlen("print.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "tool.pwifi.pic=11", strlen("tool.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "setting.pwifi.pic=11", strlen("setting.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "info.pwifi.pic=11", strlen("info.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "setwifi.pwifi.pic=11", strlen("setwifi.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "usb.pwifi.pic=11", strlen("usb.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "printing.pwifi.pic=11", strlen("printing.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "printfinish.pwifi.pic=11", strlen("printfinish.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "manual.pwifi.pic=11", strlen("manual.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "herdware.pwifi.pic=11", strlen("herdware.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "printerinfo.pwifi.pic=11", strlen("printerinfo.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "social.pwifi.pic=11", strlen("social.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "temperature.pwifi.pic=11", strlen("temperature.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "print_tool.pwifi.pic=11", strlen("print_tool.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "extruder.pwifi.pic=11", strlen("extruder.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "standby.pwifi.pic=11", strlen("standby.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "auto.pwifi.pic=11", strlen("auto.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "filament.pwifi.pic=11", strlen("filament.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    // Utils_sendstring(G_Uartfd, "filpic.pwifi.pic=11", strlen("filpic.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "monochrome.pwifi.pic=11", strlen("monochrome.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "system.pwifi.pic=11", strlen("system.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "local.pwifi.pic=11", strlen("local.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "flow.pwifi.pic=11", strlen("flow.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "offdet.pwifi.pic=11", strlen("offdet.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "setsp.pwifi.pic=11", strlen("setsp.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "setsd.pwifi.pic=11", strlen("setsd.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "language.pwifi.pic=11", strlen("language.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "settime.pwifi.pic=11", strlen("settime.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "Chamber_fan.pwifi.pic=11", strlen("Chamber_fan.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "c_cail.pwifi.pic=11", strlen("c_cail.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "cutt_cail.pwifi.pic=11", strlen("cutt_cail.pwifi.pic=11"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "cutt_arco.pwifi.pic=11", strlen("cutt_arco.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "update_check.pwifi.pic=11", strlen("update_check.pwifi.pic=11"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "connapp.pwifi.pic=11", strlen("connapp.pwifi.pic=11"), 0, TRUE);

    pthread_mutex_unlock(&G_UartMute);
  }
  if (wifi == 0)
  {
    pthread_mutex_lock(&G_UartMute);

    Utils_sendstring(G_Uartfd, "first.pwifi.pic=12", strlen("first.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "firstname.pwifi.pic=12", strlen("firstname.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "firstwifi.pwifi.pic=12", strlen("firstwifi.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "check.pwifi.pic=12", strlen("check.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "NoButLoad.pwifi.pic=12", strlen("NoButLoad.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "choose.pwifi.pic=12", strlen("choose.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "history.pwifi.pic=12", strlen("history.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "home.pwifi.pic=12", strlen("home.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "print.pwifi.pic=12", strlen("print.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "tool.pwifi.pic=12", strlen("tool.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "setting.pwifi.pic=12", strlen("setting.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "info.pwifi.pic=12", strlen("info.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "setwifi.pwifi.pic=12", strlen("setwifi.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "usb.pwifi.pic=12", strlen("usb.pwifi.pic=12"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "printing.pwifi.pic=12", strlen("printing.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "printfinish.pwifi.pic=12", strlen("printfinish.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "manual.pwifi.pic=12", strlen("manual.pwifi.pic=12"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "herdware.pwifi.pic=12", strlen("herdware.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "printerinfo.pwifi.pic=12", strlen("printerinfo.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "social.pwifi.pic=12", strlen("social.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "temperature.pwifi.pic=12", strlen("temperature.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "print_tool.pwifi.pic=12", strlen("print_tool.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "extruder.pwifi.pic=12", strlen("extruder.pwifi.pic=12"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "standby.pwifi.pic=12", strlen("standby.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "auto.pwifi.pic=12", strlen("auto.pwifi.pic=12"), 0, TRUE);
    //
    usleep(10);
    Utils_sendstring(G_Uartfd, "filament.pwifi.pic=12", strlen("filament.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    // Utils_sendstring(G_Uartfd, "filpic.pwifi.pic=12", strlen("filpic.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "monochrome.pwifi.pic=12", strlen("monochrome.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "system.pwifi.pic=12", strlen("system.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "local.pwifi.pic=12", strlen("local.pwifi.pic=12"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "flow.pwifi.pic=12", strlen("flow.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "offdet.pwifi.pic=12", strlen("offdet.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "setsp.pwifi.pic=12", strlen("setsp.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "setsd.pwifi.pic=12", strlen("setsd.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "language.pwifi.pic=12", strlen("language.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "settime.pwifi.pic=12", strlen("settime.pwifi.pic=12"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "Chamber_fan.pwifi.pic=12", strlen("Chamber_fan.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "c_cail.pwifi.pic=12", strlen("c_cail.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "cutt_cail.pwifi.pic=12", strlen("cutt_cail.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "cutt_arco.pwifi.pic=12", strlen("cutt_arco.pwifi.pic=12"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "update_check.pwifi.pic=12", strlen("update_check.pwifi.pic=12"), 0, TRUE);

    usleep(10);
    Utils_sendstring(G_Uartfd, "connapp.pwifi.pic=12", strlen("connapp.pwifi.pic=12"), 0, TRUE);

    pthread_mutex_unlock(&G_UartMute);
  }
}