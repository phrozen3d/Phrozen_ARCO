/*
*****************************************************************
作者: lancaigang260320
文件: log_states.c
功能: 系统状态监控与异步日志管理模块
      - 本文件实现了两大核心功能:
        1) 系统状态监控: 通过读取 /proc 虚拟文件系统获取系统运行状态
           - CPU 使用率: 基于两次采样差值计算，避免瞬时值不准确
           - 内存信息: 读取总量、空闲、缓冲、缓存，计算实际使用量
           - 系统运行时间: 从 /proc/uptime 获取并格式化为时分秒
           - 系统负载: 读取 1/5/15 分钟负载平均值，超阈值触发告警
           - 进程统计: 获取系统创建的总进程数
        2) 异步日志系统: 基于生产者-消费者模型的高性能日志框架
           - 环形队列缓冲: 512 条日志容量，满时覆盖最旧记录
           - 独立写入线程: 后台异步写入，不阻塞主业务逻辑
           - 时间戳缓存: 同一秒内复用时间戳，减少系统调用
           - 日志滚动: 单文件最大 5MB，保留 2 个历史备份
           - 批量刷新: 每 1000 条强制刷盘，平衡性能与可靠性
      - 数据流向:
        log_states_pthread_main_init 主线程 -> log_states_get_system_status 采集数据 ->
        通过串口发送到 HMI 显示 -> 高负载时调用 log_states_logger_log 入队 ->
        log_states_logger_writer_thread 后台出队写入 log.txt
      - 与其他模块关系:
        - 依赖 Global.h: 使用 g_uart_screen_fd 串口句柄、g_uart_screen_lock 互斥锁、
          g_thumb_picture_send_flag 图片发送标志、utils_uart_send_string 串口发送函数
        - 对外提供: log_states_pthread_main_init 作为独立线程运行，周期性监控系统状态
          并在负载过高时记录日志
*****************************************************************
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "Global.h"

//lancaigang260320: 读取系统状态时的缓冲区大小;
#define BUFFER_SIZE_READ 4096

//lancaigang260320: CPU 使用率计算的上一次总时间和空闲时间(非线程安全);
static unsigned long long last_total_cpu = 0, last_idle_cpu = 0;



#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>
#include <stdbool.h>

//lancaigang260320: 日志环形队列容量;
#define LOG_QUEUE_SIZE 512
//lancaigang260320: 单条日志最大长度;
#define MAX_LOG_MSG_LEN 4096
//lancaigang260320: 当前日志文件名;
#define LOG_FILE_NAME "log.txt"

//lancaigang260320: 单个日志文件最大 5MB;
#define MAX_LOG_FILE_SIZE (5 * 1024 * 1024)
//lancaigang260320: 保留的历史日志文件数量;
#define MAX_LOG_BACKUPS 2
//lancaigang260320: 每写入多少条日志刷新一次文件;
// lancaigang260325: 改为每条即刷盘, 确保少量日志时也能实时写入;
#define FLUSH_INTERVAL 1

//lancaigang260320: 日志队列结构体，包含环形缓冲区和同步原语;
typedef struct
{
    char buffer[LOG_QUEUE_SIZE][MAX_LOG_MSG_LEN];
    int head;
    int tail;
    int count;
    bool shutdown;
    pthread_mutex_t mutex;
    pthread_cond_t cond_nonempty;
} LogQueue;

//lancaigang260320: 全局日志队列实例;
static LogQueue g_log_queue;

//lancaigang260320: 时间戳缓存互斥锁;
static pthread_mutex_t time_mutex = PTHREAD_MUTEX_INITIALIZER;
//lancaigang260320: 上次缓存的时间戳秒数;
static time_t last_time = 0;
//lancaigang260320: 缓存的时间字符串;
static char cached_time_str[64] = {0};
//lancaigang260320: 系统负载过高标志，1表示负载超阈值;
int G_load = 0;






/*
*****************************************************************
作者: lancaigang260320
文件: log_states.c
函数: log_states_get_cpu_usage_safe
功能: 基于两次采样差值计算 CPU 使用率
参数:
  - user    : 用户态 CPU 时间
  - nice    : 低优先级用户态 CPU 时间
  - system  : 内核态 CPU 时间
  - idle    : 空闲 CPU 时间
  - iowait  : I/O 等待 CPU 时间
返回值: double - CPU 使用率百分比(0.0-100.0)
说明:
  主逻辑:
  1) 计算当前采样的总 CPU 时间和空闲时间
  2) 首次调用时仅记录状态，返回 0.0
  3) 后续调用计算两次采样的差值
  4) 返回 (总差值-空闲差值)/总差值 * 100 作为使用率
*****************************************************************
*/
double log_states_get_cpu_usage_safe(unsigned long long user, unsigned long long nice,
                          unsigned long long system, unsigned long long idle,
                          unsigned long long iowait)
{
    //lancaigang260320: 计算本次采样的空闲时间和总时间;
    unsigned long long idle_time = idle + iowait;
    unsigned long long total = user + nice + system + idle + iowait;
    //lancaigang260320: 首次调用，记录初始状态并返回;
    if (last_total_cpu == 0){
        last_total_cpu = total;
        last_idle_cpu = idle_time;
        return 0.0;
    }
    //lancaigang260320: 计算两次采样的差值;
    unsigned long long delta_total = total - last_total_cpu;
    unsigned long long delta_idle = idle_time - last_idle_cpu;
    //lancaigang260320: 更新记录值供下次计算使用;
    last_total_cpu = total;
    last_idle_cpu = idle_time;
    //lancaigang260320: 避免除零错误;
    if (delta_total == 0)
        return 0.0;
    //lancaigang260320: 返回 CPU 使用率百分比;
    return ((double)(delta_total - delta_idle) / delta_total) * 100.0;
}


/*
*****************************************************************
作者: lancaigang260320
文件: log_states.c
函数: log_states_get_system_status
功能: 采集系统状态信息并格式化输出到缓冲区
参数:
  - buffer      : 输出字符串缓冲区指针
  - buffer_size : 缓冲区大小
返回值: void
说明:
  主逻辑:
  1) 读取 /proc/stat 获取 CPU 时间并计算使用率
  2) 读取 /proc/meminfo 获取内存信息，低内存时清理缓存
  3) 读取 /proc/uptime 获取系统运行时间
  4) 读取 /proc/loadavg 获取负载，超阈值设置 G_load 标志
  5) 读取 /proc/stat 获取进程创建总数
*****************************************************************
*/
void log_states_get_system_status(char *buffer, int buffer_size)
{
    //lancaigang260320: 当前已写入缓冲区的字符数;
    int len = 0;
    //lancaigang260320: 重置负载标志;
    G_load = 0;
    //lancaigang260320: 清空缓冲区;
    buffer[0] = '\0';
    //lancaigang260320: 添加输出标题;
    len += snprintf(buffer + len, buffer_size - len,"=== Linux System Status ===\n\n");
    //lancaigang260320: 打开 /proc/stat 读取 CPU 信息;
    FILE *fp = fopen("/proc/stat", "r");
    if (!fp){
        len += snprintf(buffer + len, buffer_size - len,"Error: Cannot open /proc/stat\n");
    }
    else{
        char line[256];
        unsigned long long user = 0, nice = 0, system = 0, idle = 0, iowait = 0;
        //lancaigang260320: 逐行读取，查找 cpu 总体数据行;
        while (fgets(line, sizeof(line), fp)){
            //lancaigang260320: 解析 cpu 行的五个时间值;
            if (sscanf(line, "cpu %llu %llu %llu %llu %llu", &user, &nice, &system, &idle, &iowait) == 5){
                //lancaigang260320: 调用函数计算 CPU 使用率并输出;
                double cpu_usage = log_states_get_cpu_usage_safe(user, nice, system, idle, iowait);
                len += snprintf(buffer + len, buffer_size - len,"CPU Usage: %.2f%%\n\n", cpu_usage);
                break;
            }
        }
        fclose(fp);
    }
    //lancaigang260320: 打开 /proc/meminfo 读取内存信息;
    fp = fopen("/proc/meminfo", "r");
    if (!fp){
        len += snprintf(buffer + len, buffer_size - len,"Memory: Failed to read /proc/meminfo\n\n");
    }
    else{
        long mem_total = 0, mem_free = 0, buffers = 0, cached = 0;
        char line[256];
        //lancaigang260320: 逐行解析内存关键字段;
        while (fgets(line, sizeof(line), fp)){
            if (sscanf(line, "MemTotal: %ld kB", &mem_total) == 1)
                continue;
            if (sscanf(line, "MemFree: %ld kB", &mem_free) == 1)
                continue;
            if (sscanf(line, "Buffers: %ld kB", &buffers) == 1)
                continue;
            if (sscanf(line, "Cached: %ld kB", &cached) == 1)
                continue;
        }
        fclose(fp);
        //lancaigang260320: 计算实际使用内存并输出;
        long mem_used = mem_total - mem_free - buffers - cached;
        len += snprintf(buffer + len, buffer_size - len,
                        "Memory Usage:\n"
                        "  Total: %ld KB\n"
                        "  Free:  %ld KB\n"
                        "  Used:  %ld KB\n\n",
                        mem_total, mem_free, mem_used);
        #if MAIN_VERSION == MKS_VERSION
        //lancaigang260320: MKS 版本低内存阈值检查;
        if (mem_free < 176500){
            printf("Warning: Low memory available!\n");
            utils_clear_system_cache();
        }
        #else
        //lancaigang260320: 其他版本低内存阈值检查;
        if (mem_free < 16500){
            printf("NO!\n");
        }
        #endif
    }
    //lancaigang260320: 打开 /proc/uptime 读取运行时间;
    fp = fopen("/proc/uptime", "r");
    if (fp){
        double uptime;
        if (fscanf(fp, "%lf", &uptime) == 1){
            //lancaigang260320: 将秒数转换为时分秒格式;
            int hours = (int)(uptime / 3600);
            int minutes = (int)((uptime - hours * 3600) / 60);
            int seconds = (int)(uptime - hours * 3600 - minutes * 60);
            len += snprintf(buffer + len, buffer_size - len,
                            "Uptime: %d hours %02d minutes %02d seconds\n",
                            hours, minutes, seconds);
        }
        fclose(fp);
    }
    //lancaigang260320: 打开 /proc/loadavg 读取系统负载;
    fp = fopen("/proc/loadavg", "r");
    if (fp){
        double load1 = 0.0, load5 = 0.0, load15 = 0.0;
        if (fscanf(fp, "%lf %lf %lf", &load1, &load5, &load15) == 3){
            len += snprintf(buffer + len, buffer_size - len,
                            "Load Average:\n"
                            "  1 min:  %.2f\n"
                            "  5 min:  %.2f\n"
                            "  15 min: %.2f\n\n",
                            load1, load5, load15);
        }
        //lancaigang260320: 检查负载是否超过阈值 2.0;
        if (load1 > 2 || load5 > 2 || load15 > 2){
            G_load = 1;
            printf("load is too high!\n");
        }
        fclose(fp);
    }
    //lancaigang260320: 再次打开 /proc/stat 读取进程统计;
    fp = fopen("/proc/stat", "r");
    if (fp){
        char line[256];
        int processes = 0;
        //lancaigang260320: 查找 processes 行获取进程创建总数;
        while (fgets(line, sizeof(line), fp)){
            if (strncmp(line, "processes", 9) == 0){
                sscanf(line, "processes %d", &processes);
                len += snprintf(buffer + len, buffer_size - len,"Total Processes Created: %d\n", processes);
                break;
            }
        }
        fclose(fp);
    }
}

/*
*****************************************************************
作者: lancaigang260320
文件: log_states.c
函数: log_states_logger_log
功能: 将日志消息加入环形队列(生产者)
参数:
  - msg : 要记录的日志消息字符串
返回值: bool - true 成功，false 失败(空消息)
说明:
  主逻辑:
  1) 检查消息有效性
  2) 加锁保护队列操作
  3) 队列满时覆盖最旧的日志
  4) 队列未满时正常入队
  5) 发送信号通知消费者
*****************************************************************
*/
bool log_states_logger_log(const char *msg)
{
    //lancaigang260320: 检查消息有效性;
    if (!msg || strlen(msg) == 0)
        return false;
    pthread_mutex_lock(&g_log_queue.mutex);
    if (g_log_queue.count == LOG_QUEUE_SIZE){
        //lancaigang260320: 队列满，覆盖最旧日志;
        size_t len = strlen(msg);
        if (len >= MAX_LOG_MSG_LEN)
            len = MAX_LOG_MSG_LEN - 1;
        memcpy(g_log_queue.buffer[g_log_queue.tail], msg, len);
        g_log_queue.buffer[g_log_queue.tail][len] = '\0';
        //lancaigang260320: 同时移动头尾指针实现覆盖;
        g_log_queue.tail = (g_log_queue.tail + 1) % LOG_QUEUE_SIZE;
        g_log_queue.head = (g_log_queue.head + 1) % LOG_QUEUE_SIZE;
    }
    else{
        //lancaigang260320: 队列未满，正常入队;
        size_t len = strlen(msg);
        if (len >= MAX_LOG_MSG_LEN)
            len = MAX_LOG_MSG_LEN - 1;
        memcpy(g_log_queue.buffer[g_log_queue.head], msg, len);
        g_log_queue.buffer[g_log_queue.head][len] = '\0';
        g_log_queue.head = (g_log_queue.head + 1) % LOG_QUEUE_SIZE;
        g_log_queue.count++;
    }
    //lancaigang260320: 通知消费者有新日志;
    pthread_cond_signal(&g_log_queue.cond_nonempty);
    pthread_mutex_unlock(&g_log_queue.mutex);
    return true;
}

/*
*****************************************************************
作者: lancaigang260320
文件: log_states.c
函数: log_states_logger_dequeue
功能: 从环形队列取出日志消息(消费者)
参数:
  - msg : 输出缓冲区，大小需 >= MAX_LOG_MSG_LEN
返回值: bool - true 成功取出，false 队列关闭且为空
说明:
  主逻辑:
  1) 加锁后检查队列状态
  2) 队列为空且未关闭时等待条件变量
  3) 关闭且为空时返回 false
  4) 复制日志消息到输出缓冲区
  5) 更新尾指针和计数
*****************************************************************
*/
bool log_states_logger_dequeue(char *msg)
{
    pthread_mutex_lock(&g_log_queue.mutex);
    //lancaigang260320: 队列为空时等待新日志或关闭信号;
    while (g_log_queue.count == 0 && !g_log_queue.shutdown){
        pthread_cond_wait(&g_log_queue.cond_nonempty, &g_log_queue.mutex);
    }
    //lancaigang260320: 关闭且队列为空，退出;
    if (g_log_queue.count == 0 && g_log_queue.shutdown){
        pthread_mutex_unlock(&g_log_queue.mutex);
        return false;
    }
    //lancaigang260320: 复制日志消息到输出缓冲区;
    memcpy(msg, g_log_queue.buffer[g_log_queue.tail], MAX_LOG_MSG_LEN - 1);
    msg[MAX_LOG_MSG_LEN - 1] = '\0';
    //lancaigang260320: 更新尾指针和计数;
    g_log_queue.tail = (g_log_queue.tail + 1) % LOG_QUEUE_SIZE;
    g_log_queue.count--;
    pthread_mutex_unlock(&g_log_queue.mutex);
    return true;
}

/*
*****************************************************************
作者: lancaigang260320
文件: log_states.c
函数: log_states_get_cached_timestamp
功能: 获取缓存的时间戳字符串，同一秒内复用
参数: 无
返回值: const char* - 格式化的时间字符串指针
说明:
  主逻辑:
  1) 获取当前时间秒数
  2) 与上次缓存时间比较
  3) 不同则重新格式化时间字符串
  4) 返回缓存的时间字符串
*****************************************************************
*/
const char *log_states_get_cached_timestamp(void)
{
    time_t now = time(NULL);
    pthread_mutex_lock(&time_mutex);
    //lancaigang260320: 时间变化时更新缓存;
    if (now != last_time){
        struct tm tm_local;
        localtime_r(&now, &tm_local);
        strftime(cached_time_str, sizeof(cached_time_str), "%Y-%m-%d %H:%M:%S", &tm_local);
        last_time = now;
    }
    pthread_mutex_unlock(&time_mutex);
    return cached_time_str;
}

/*
*****************************************************************
作者: lancaigang260320
文件: log_states.c
函数: log_states_rotate_log_files
功能: 执行日志文件滚动，重命名历史文件
参数: 无
返回值: void
说明:
  主逻辑:
  1) 从最后一个备份文件开始向前遍历
  2) 将 .1 重命名为 .2，当前文件重命名为 .1
  3) 删除目标文件后执行重命名避免失败
  4) 文件不存在的重命名失败是正常情况
*****************************************************************
*/
void log_states_rotate_log_files(void)
{
    char old_file[256];
    char new_file[256];
    //lancaigang260320: 从最后一个备份往前重命名;
    for (int i = MAX_LOG_BACKUPS - 1; i >= 0; i--){
        if (i == 0){
            //lancaigang260320: i=0 表示当前日志文件;
            snprintf(old_file, sizeof(old_file), "%s", LOG_FILE_NAME);
        }
        else{
            //lancaigang260320: i>0 表示备份文件;
            snprintf(old_file, sizeof(old_file), "%s.%d", LOG_FILE_NAME, i);
        }
        snprintf(new_file, sizeof(new_file), "%s.%d", LOG_FILE_NAME, i + 1);
        //lancaigang260320: 先删除目标文件避免 rename 失败;
        unlink(new_file);
        //lancaigang260320: 执行重命名，失败可能是文件不存在;
        if (rename(old_file, new_file) == 0){
        }
    }
    printf("Logger: log file rotated. Created backup %s.1\n", LOG_FILE_NAME);
}

/*
*****************************************************************
作者: lancaigang260320
文件: log_states.c
函数: log_states_logger_writer_thread
功能: 日志写入线程，从队列取出日志写入文件
参数:
  - arg : 线程参数(未使用)
返回值: void* - NULL
说明:
  主逻辑:
  1) 打开日志文件，获取当前文件大小
  2) 循环从队列取出日志消息
  3) 添加时间戳后写入文件
  4) 每 1000 条刷新一次缓冲区
  5) 文件超过 5MB 时执行滚动
  6) 收到关闭信号后退出循环
*****************************************************************
*/
void * log_states_logger_writer_thread(void *arg)
{
    //lancaigang260320: 以追加模式打开日志文件;
    FILE *fp = fopen(LOG_FILE_NAME, "a");
    if (!fp){
        perror("Failed to open log file");
        return NULL;
    }
    //lancaigang260320: 获取当前文件大小;
    fseek(fp, 0, SEEK_END);
    long current_size = ftell(fp);
    char log_msg[MAX_LOG_MSG_LEN];
    int flush_counter = 0;
    printf("Logger: writer thread started. Logging to '%s' (max 5MB, 2 backups)\n", LOG_FILE_NAME);
    //lancaigang260320: 主循环，持续处理日志;
    while (1){
        //lancaigang260320: 从队列取出日志，失败则退出;
        if (!log_states_logger_dequeue(log_msg)){
            break;
        }
        //lancaigang260320: 获取时间戳并写入文件;
        // lancaigang260325: PRZ_LOG*宏生成的log_msg内已自带时间戳和\n, 直接写入不再颜外包裹;
        int len = fprintf(fp, "%s", log_msg);
        if (len > 0){
            current_size += len;
        }
        //lancaigang260320: 计数器累加，达到阈值刷新;
        flush_counter++;
        if (flush_counter % FLUSH_INTERVAL == 0){
            fflush(fp);
        }
        //lancaigang260320: 检查文件大小是否超过 5MB;
        if (current_size >= MAX_LOG_FILE_SIZE){
            fclose(fp);
            fp = NULL;
            //lancaigang260320: 执行日志滚动;
            log_states_rotate_log_files();
            //lancaigang260320: 重新打开新的日志文件;
            fp = fopen(LOG_FILE_NAME, "a");
            if (!fp){
                perror("Failed to reopen log file after rotation");
                return NULL;
            }
            current_size = 0;
        }
    }
    //lancaigang260320: 退出前刷新并关闭文件;
    fflush(fp);
    fclose(fp);
    printf("Logger: writer thread exited.\n");
    return NULL;
}

/*
*****************************************************************
作者: lancaigang260320
文件: log_states.c
函数: log_states_logger_shutdown
功能: 通知日志系统关闭
参数: 无
返回值: void
说明:
  主逻辑:
  1) 加锁设置关闭标志
  2) 发送条件变量信号唤醒等待的写入线程
*****************************************************************
*/
void log_states_logger_shutdown(void)
{
    pthread_mutex_lock(&g_log_queue.mutex);
    //lancaigang260320: 设置关闭标志;
    g_log_queue.shutdown = true;
    //lancaigang260320: 唤醒可能等待的写入线程;
    pthread_cond_signal(&g_log_queue.cond_nonempty);
    pthread_mutex_unlock(&g_log_queue.mutex);
}

/*
*****************************************************************
作者: lancaigang260320
文件: log_states.c
函数: log_states_logger_cleanup
功能: 清理日志系统的同步原语资源
参数: 无
返回值: void
说明:
  主逻辑:
  1) 销毁互斥锁
  2) 销毁条件变量
*****************************************************************
*/
void log_states_logger_cleanup(void)
{
    //lancaigang260320: 销毁同步原语;
    pthread_mutex_destroy(&g_log_queue.mutex);
    pthread_cond_destroy(&g_log_queue.cond_nonempty);
}



/*
*****************************************************************
作者: lancaigang260320
文件: log_states.c
函数: log_states_logger_init
功能: 初始化日志系统的环形队列和同步原语
参数: 无
返回值: void
说明:
  主逻辑:
  1) 初始化队列头尾指针和计数器
  2) 设置关闭标志为 false
  3) 初始化互斥锁和条件变量
*****************************************************************
*/
void log_states_logger_init(void)
{
    //lancaigang260320: 初始化队列指针和计数;
    g_log_queue.head = 0;
    g_log_queue.tail = 0;
    g_log_queue.count = 0;
    g_log_queue.shutdown = false;
    //lancaigang260320: 初始化同步原语;
    pthread_mutex_init(&g_log_queue.mutex, NULL);
    pthread_cond_init(&g_log_queue.cond_nonempty, NULL);
}

/*
*****************************************************************
作者: lancaigang260320
文件: log_states.c
函数: log_states_pthread_main_init
功能: 日志主线程，周期性采集系统状态并管理日志
参数:
  - arg : 线程参数(未使用)
返回值: void* - NULL
说明:
  主逻辑:
  1) 预热 CPU 监控，首次采样不输出
  2) 初始化日志系统并创建写入线程
  3) 主循环每 5 秒采集系统状态
  4) 通过串口发送状态到 HMI 显示
  5) 负载过高时将状态记录到日志
  6) 收到退出信号后关闭日志系统
*****************************************************************
*/
void *log_states_pthread_main_init(void *arg)
{
    char system_info[BUFFER_SIZE_READ - 200];
    char lo_send[BUFFER_SIZE_READ];
    //lancaigang260320: 预热 CPU 监控，首次采样建立基准;
    log_states_get_system_status(system_info, BUFFER_SIZE_READ - 200);
    sleep(1);
    pthread_t writer_thread;
    //lancaigang260320: 初始化日志队列;
    log_states_logger_init();
    //lancaigang260320: 创建日志写入线程;
    if (pthread_create(&writer_thread, NULL, log_states_logger_writer_thread, NULL) != 0){
        perror("pthread_create");
        goto log_end;
    }
    printf("Main: starting high-frequency logging...\n");
    //lancaigang260320: 主循环，周期性采集和发送;
    while (1){
        //lancaigang260320: 获取系统状态信息;
        log_states_get_system_status(system_info, BUFFER_SIZE_READ - 200);
        //lancaigang260320: 非图片发送期间通过串口发送状态;
        if (g_thumb_picture_send_flag != 1){
            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_send, 0, 256);
            sprintf(lo_send, "states.STA.txt=\"%s\"", system_info);
            utils_uart_send_string(g_uart_screen_fd, lo_send, strlen(lo_send), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
        }
        //lancaigang260320: 负载过高时记录日志;
        // lancaigang260325: 系统状态块不再写入log.txt, log.txt仅保留PRZ_LOG*业务日志;
        // lancaigang260325: 负载过高仅通过串口发HMI显示, 不落盘;
        // if (G_load == 1){
        //     log_states_logger_log(system_info);
        // }
        //lancaigang260320: 每 5 秒采集一次;
        sleep(5);
    }
    //lancaigang260320: 以下代码在正常运行时不会执行;
    printf("Main: sending shutdown...\n");
    log_states_logger_shutdown();
    pthread_join(writer_thread, NULL);
    log_states_logger_cleanup();

log_end:
    printf("Main: logging thread exited with error.\n");
    printf("Main: logging finished. Check log.txt and backups.\n");
}






