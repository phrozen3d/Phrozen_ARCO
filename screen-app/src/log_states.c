#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "Global.h"

// 缓冲区大小定义
#define BUFFER_SIZE_READ 4096

// 静态变量用于 CPU 使用率计算（注意：非线程安全）
static unsigned long long last_total_cpu = 0, last_idle_cpu = 0;

/**
 * @brief 计算 CPU 使用率（基于两次采样）
 * @param user    user 时间
 * @param nice    nice 时间
 * @param system  system 时间
 * @param idle    idle 时间
 * @param iowait  iowait 时间
 * @return CPU 使用率百分比
 */
double get_cpu_usage_safe(unsigned long long user, unsigned long long nice,
                          unsigned long long system, unsigned long long idle,
                          unsigned long long iowait)
{
    unsigned long long idle_time = idle + iowait;
    unsigned long long total = user + nice + system + idle + iowait;

    // 第一次调用，只记录状态
    if (last_total_cpu == 0)
    {
        last_total_cpu = total;
        last_idle_cpu = idle_time;
        return 0.0;
    }

    unsigned long long delta_total = total - last_total_cpu;
    unsigned long long delta_idle = idle_time - last_idle_cpu;

    last_total_cpu = total;
    last_idle_cpu = idle_time;

    if (delta_total == 0)
        return 0.0;
    return ((double)(delta_total - delta_idle) / delta_total) * 100.0;
}

int G_load = 0;

/**
 * @brief 获取系统状态信息，写入指定缓冲区
 * @param buffer      输出字符串缓冲区
 * @param buffer_size 缓冲区大小
 */
void get_system_status(char *buffer, int buffer_size)
{
    int len = 0; // 当前已写入字符数

    G_load = 0;

    // 清空缓冲区
    buffer[0] = '\0';

    // 添加标题
    len += snprintf(buffer + len, buffer_size - len,
                    "=== Linux System Status ===\n\n");

    // --- 读取 CPU 信息 ---
    FILE *fp = fopen("/proc/stat", "r");
    if (!fp)
    {
        len += snprintf(buffer + len, buffer_size - len,
                        "Error: Cannot open /proc/stat\n");
    }
    else
    {
        char line[256];
        unsigned long long user = 0, nice = 0, system = 0, idle = 0, iowait = 0;

        while (fgets(line, sizeof(line), fp))
        {
            // 只读取第一行 "cpu" 总体数据
            if (sscanf(line, "cpu %llu %llu %llu %llu %llu",
                       &user, &nice, &system, &idle, &iowait) == 5)
            {
                double cpu_usage = get_cpu_usage_safe(user, nice, system, idle, iowait);
                len += snprintf(buffer + len, buffer_size - len,
                                "CPU Usage: %.2f%%\n\n", cpu_usage);
                break;
            }
        }
        fclose(fp);
    }

    // --- 读取内存信息 ---
    fp = fopen("/proc/meminfo", "r");
    if (!fp)
    {
        len += snprintf(buffer + len, buffer_size - len,
                        "Memory: Failed to read /proc/meminfo\n\n");
    }
    else
    {
        long mem_total = 0, mem_free = 0, buffers = 0, cached = 0;
        char line[256];

        while (fgets(line, sizeof(line), fp))
        {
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

        long mem_used = mem_total - mem_free - buffers - cached;
        len += snprintf(buffer + len, buffer_size - len,
                        "Memory Usage:\n"
                        "  Total: %ld KB\n"
                        "  Free:  %ld KB\n"
                        "  Used:  %ld KB\n\n",
                        mem_total, mem_free, mem_used);

#if MAIN_VERSION == MKS_VERSION
        if (mem_free < 176500)
        {
            printf("Warning: Low memory available!\n");
            clear_system_cache();
        }
#else

        if (mem_free < 16500)
        {
            printf("NO!\n");
        }

#endif
    }

    // --- 读取运行时间 ---
    fp = fopen("/proc/uptime", "r");
    if (fp)
    {
        double uptime;
        if (fscanf(fp, "%lf", &uptime) == 1)
        {
            int hours = (int)(uptime / 3600);
            int minutes = (int)((uptime - hours * 3600) / 60);
            int seconds = (int)(uptime - hours * 3600 - minutes * 60);
            len += snprintf(buffer + len, buffer_size - len,
                            "Uptime: %d hours %02d minutes %02d seconds\n",
                            hours, minutes, seconds);
        }
        fclose(fp);
    }

    // --- 读取负载 ---
    fp = fopen("/proc/loadavg", "r");
    if (fp)
    {
        double load1 = 0.0, load5 = 0.0, load15 = 0.0;
        if (fscanf(fp, "%lf %lf %lf", &load1, &load5, &load15) == 3)
        {
            len += snprintf(buffer + len, buffer_size - len,
                            "Load Average:\n"
                            "  1 min:  %.2f\n"
                            "  5 min:  %.2f\n"
                            "  15 min: %.2f\n\n",
                            load1, load5, load15);
        }
        if (load1 > 2 || load5 > 2 || load15 > 2)
        {
            G_load = 1;
            printf("load is too high!\n");
        }

        fclose(fp);
    }

    // --- 读取进程总数 ---
    fp = fopen("/proc/stat", "r");
    if (fp)
    {
        char line[256];
        int processes = 0;
        while (fgets(line, sizeof(line), fp))
        {
            if (strncmp(line, "processes", 9) == 0)
            {
                sscanf(line, "processes %d", &processes);
                len += snprintf(buffer + len, buffer_size - len,
                                "Total Processes Created: %d\n", processes);
                break;
            }
        }
        fclose(fp);
    }
}

/////////////////////////////////////////////////

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>
#include <stdbool.h>

// ==================== 配置参数 ====================
#define LOG_QUEUE_SIZE 512      // 环形队列大小
#define MAX_LOG_MSG_LEN 4096    // 每条日志最大长度
#define LOG_FILE_NAME "log.txt" // 当前日志文件名

#define MAX_LOG_FILE_SIZE (5 * 1024 * 1024) // 5MB
#define MAX_LOG_BACKUPS 2                   // 保留 2 个历史文件
#define FLUSH_INTERVAL 1000                 // 每1000条刷新一次

// ==================== 日志队列结构 ====================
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

static LogQueue g_log_queue;

// 时间戳缓存
static pthread_mutex_t time_mutex = PTHREAD_MUTEX_INITIALIZER;
static time_t last_time = 0;
static char cached_time_str[64] = {0};

// ==================== 初始化 ====================
void logger_init(void)
{
    g_log_queue.head = 0;
    g_log_queue.tail = 0;
    g_log_queue.count = 0;
    g_log_queue.shutdown = false;
    pthread_mutex_init(&g_log_queue.mutex, NULL);
    pthread_cond_init(&g_log_queue.cond_nonempty, NULL);
}

// ==================== 快速入队 ====================
bool logger_log(const char *msg)
{
    if (!msg || strlen(msg) == 0)
        return false;

    pthread_mutex_lock(&g_log_queue.mutex);

    if (g_log_queue.count == LOG_QUEUE_SIZE)
    {
        // 队列满：覆盖最老日志
        size_t len = strlen(msg);
        if (len >= MAX_LOG_MSG_LEN)
            len = MAX_LOG_MSG_LEN - 1;
        memcpy(g_log_queue.buffer[g_log_queue.tail], msg, len);
        g_log_queue.buffer[g_log_queue.tail][len] = '\0';

        g_log_queue.tail = (g_log_queue.tail + 1) % LOG_QUEUE_SIZE;
        g_log_queue.head = (g_log_queue.head + 1) % LOG_QUEUE_SIZE;
    }
    else
    {
        size_t len = strlen(msg);
        if (len >= MAX_LOG_MSG_LEN)
            len = MAX_LOG_MSG_LEN - 1;
        memcpy(g_log_queue.buffer[g_log_queue.head], msg, len);
        g_log_queue.buffer[g_log_queue.head][len] = '\0';

        g_log_queue.head = (g_log_queue.head + 1) % LOG_QUEUE_SIZE;
        g_log_queue.count++;
    }

    pthread_cond_signal(&g_log_queue.cond_nonempty);
    pthread_mutex_unlock(&g_log_queue.mutex);

    return true;
}

// ==================== 出队 ====================
bool logger_dequeue(char *msg)
{
    pthread_mutex_lock(&g_log_queue.mutex);

    while (g_log_queue.count == 0 && !g_log_queue.shutdown)
    {
        pthread_cond_wait(&g_log_queue.cond_nonempty, &g_log_queue.mutex);
    }

    if (g_log_queue.count == 0 && g_log_queue.shutdown)
    {
        pthread_mutex_unlock(&g_log_queue.mutex);
        return false;
    }

    memcpy(msg, g_log_queue.buffer[g_log_queue.tail], MAX_LOG_MSG_LEN - 1);
    msg[MAX_LOG_MSG_LEN - 1] = '\0';

    g_log_queue.tail = (g_log_queue.tail + 1) % LOG_QUEUE_SIZE;
    g_log_queue.count--;

    pthread_mutex_unlock(&g_log_queue.mutex);
    return true;
}

// ==================== 时间戳 ====================
const char *get_cached_timestamp(void)
{
    time_t now = time(NULL);
    pthread_mutex_lock(&time_mutex);
    if (now != last_time)
    {
        struct tm tm_local;
        localtime_r(&now, &tm_local);
        strftime(cached_time_str, sizeof(cached_time_str), "%Y-%m-%d %H:%M:%S", &tm_local);
        last_time = now;
    }
    pthread_mutex_unlock(&time_mutex);
    return cached_time_str;
}

// ==================== 日志滚动 ====================
void rotate_log_files(void)
{
    char old_file[256];
    char new_file[256];

    // 从最后一个备份往前重命名：.2 ← .1 ← current
    for (int i = MAX_LOG_BACKUPS - 1; i >= 0; i--)
    {
        if (i == 0)
        {
            snprintf(old_file, sizeof(old_file), "%s", LOG_FILE_NAME);
        }
        else
        {
            snprintf(old_file, sizeof(old_file), "%s.%d", LOG_FILE_NAME, i);
        }

        snprintf(new_file, sizeof(new_file), "%s.%d", LOG_FILE_NAME, i + 1);

        // 删除目标文件（避免 rename 失败）
        unlink(new_file);

        // 执行重命名
        if (rename(old_file, new_file) == 0)
        {
            // 成功
        }
        // 失败（如文件不存在）是正常的，无需报错
    }

    printf("Logger: log file rotated. Created backup %s.1\n", LOG_FILE_NAME);
}

// ==================== 写入线程（带滚动）====================
void *logger_writer_thread(void *arg)
{
    FILE *fp = fopen(LOG_FILE_NAME, "a");
    if (!fp)
    {
        perror("Failed to open log file");
        return NULL;
    }

    // 获取当前文件大小
    fseek(fp, 0, SEEK_END);
    long current_size = ftell(fp);

    char log_msg[MAX_LOG_MSG_LEN];
    int flush_counter = 0;

    printf("Logger: writer thread started. Logging to '%s' (max 5MB, 2 backups)\n", LOG_FILE_NAME);

    while (1)
    {
        if (!logger_dequeue(log_msg))
        {
            break;
        }

        const char *ts = get_cached_timestamp();
        int len = fprintf(fp, "[%s] %s\n", ts, log_msg);
        if (len > 0)
        {
            current_size += len;
        }

        flush_counter++;
        if (flush_counter % FLUSH_INTERVAL == 0)
        {
            fflush(fp);
        }

        // 检查是否超限（5MB）
        if (current_size >= MAX_LOG_FILE_SIZE)
        {
            fclose(fp);
            fp = NULL;

            rotate_log_files(); // 执行滚动

            fp = fopen(LOG_FILE_NAME, "a");
            if (!fp)
            {
                perror("Failed to reopen log file after rotation");
                return NULL;
            }
            current_size = 0; // 重置大小
        }
    }

    fflush(fp);
    fclose(fp);
    printf("Logger: writer thread exited.\n");
    return NULL;
}

// ==================== 关闭与清理 ====================
void logger_shutdown(void)
{
    pthread_mutex_lock(&g_log_queue.mutex);
    g_log_queue.shutdown = true;
    pthread_cond_signal(&g_log_queue.cond_nonempty);
    pthread_mutex_unlock(&g_log_queue.mutex);
}

void logger_cleanup(void)
{
    pthread_mutex_destroy(&g_log_queue.mutex);
    pthread_cond_destroy(&g_log_queue.cond_nonempty);
}

/////////////////////////////////////////////////

void *log_pthread(void *arg)
{
    char system_info[BUFFER_SIZE_READ - 200];
    char lo_send[BUFFER_SIZE_READ];

    // 预热 CPU 监控（第一次调用，不输出）
    get_system_status(system_info, BUFFER_SIZE_READ - 200);
    sleep(1);

    pthread_t writer_thread;

    logger_init();

    if (pthread_create(&writer_thread, NULL, logger_writer_thread, NULL) != 0)
    {
        perror("pthread_create");
        goto log_end;
    }

    printf("Main: starting high-frequency logging...\n");

    while (1)
    {
        // 正式获取并输出
        get_system_status(system_info, BUFFER_SIZE_READ - 200);
        // printf("%s-%d\n", system_info, strlen(system_info));

        if (G_Picsend != 1)
        {
            pthread_mutex_lock(&G_UartMute);
            memset(lo_send, 0, 256);
            sprintf(lo_send, "states.STA.txt=\"%s\"", system_info);
            // printf("lo_send:%s\n", lo_send);
            Utils_sendstring(G_Uartfd, lo_send, strlen(lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
        }

        if (G_load == 1)
        {
            logger_log(system_info);
        }

        sleep(5);
    }

    printf("Main: sending shutdown...\n");
    logger_shutdown();
    pthread_join(writer_thread, NULL);
    logger_cleanup();

log_end:
    printf("Main: logging thread exited with error.\n");

    printf("Main: logging finished. Check log.txt and backups.\n");
}
