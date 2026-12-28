#ifndef Global__h
#define Global__h

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <stdbool.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <termios.h>
#include <pthread.h>
#include <unistd.h>
#include <iconv.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include <netinet/in.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/epoll.h>
#include <errno.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/epoll.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <errno.h>

#include "./lib/post.h"
#include "./lib/cJSON.h"
#include "./lib/ws_com.h"
#include "./lib/wpa_ctrl.h"

#include "./lib/utils.h"

#include <gpiod.h>
#include <unistd.h>

// extern bool log_states_logger_log(const char *msg);

// lancaigang240415：
// lancaigang240416：
// lancaigang240417：
// lancaigang240418：添加版本信息

#define FW_VERSION 25099 //25086 FW_VERSION SOFTVERSION_DATA都要改版本号               16.16.25097
#define SOFTVERSION_DATA "1.9.9-oss" // open-source build of official 1.9.9
#define HARDVERSION_DATA "1.9.9" //



#define MKS_VERSION 251101
#define PRZ_VERSION 251102
#ifndef MAIN_VERSION
#define MAIN_VERSION MKS_VERSION  //主板是mks还是自研主板 (override: make BOARD=prz)
#endif
#define HW_VERSION 10
#define IMAGE_VERSION 10
// #    define DRIVER_CODE //如Linux主板+多个完全相同固件的MCU，需要协议通过SN号区分
//  #    格式：V - H1 - I1 - F24045 - SN1
//  #    格式：V - H1 - I1 - F24045 - SN2
//  #    格式：V - H1 - I1 - F24045 - SN3
//  #    格式：V - H1 - I1 - F24045 - SN4
//  #    格式：V - H16 - I16 - F24045 - SN0
//  #    固件 镜像版本 HW版本 FW版本
//  #    // AMS主板1固件-1 1 24045(24年04月第5次发布)
//  #    // AMS主板2固件-1 1
//  #    // AMS主板3固件-1 1
//  #    // AMS主板4固件-1 1
//  #    // AMS-OTA子程序-5 5
//  #    // 缓冲器板固件-6 6
//  #    // 16色HUB板固件-7 7
// #    // 调平板固件-8 8
//  #    // 陶晶池串口屏后台子程序-10 10
//  #    // 陶晶池串口屏前台HMI固件-11 11
// # // 陶晶池串口屏虚拟App-12 12
//  #    // klipper-phrozen插件-16 16

#define ENABLE_ALL_LOG



#ifndef CONSUMER
#define CONSUMER "Consumer"
#endif

#define WIFIPATH "/var/run/wpa_supplicant/wlan0"

#if MAIN_VERSION == MKS_VERSION
#define OTA_PROCESS "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/ota_control"
#else
#define OTA_PROCESS "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/ota_control"
#endif

#if MAIN_VERSION == MKS_VERSION
#define LO_PATH_S "mks"
#else
#define LO_PATH_S "prz"
#endif

#define TRUE 1

// lancaigang260325: ANSI颜色转义码定义，用于终端彩色输出
#define ANSI_COLOR_RED     "\x1b[31m"
#define ANSI_COLOR_GREEN   "\x1b[32m"
#define ANSI_COLOR_YELLOW  "\x1b[33m"
#define ANSI_COLOR_BLUE    "\x1b[34m"
#define ANSI_COLOR_MAGENTA "\x1b[35m"
#define ANSI_COLOR_CYAN    "\x1b[36m"
#define ANSI_COLOR_WHITE   "\x1b[37m"
#define ANSI_COLOR_RESET   "\x1b[0m"

/* ---- 扩展 ANSI 颜色定义 ---- lancaigang 2026-03-26 */
#define ANSI_COLOR_BOLD_RED     "\x1b[1;31m"
#define ANSI_COLOR_BOLD_GREEN   "\x1b[1;32m"
#define ANSI_COLOR_BOLD_YELLOW  "\x1b[1;33m"
#define ANSI_COLOR_BOLD_BLUE    "\x1b[1;34m"
#define ANSI_COLOR_BOLD_MAGENTA "\x1b[1;35m"
#define ANSI_COLOR_BOLD_CYAN    "\x1b[1;36m"
#define ANSI_COLOR_BOLD_WHITE   "\x1b[1;37m"
#define ANSI_COLOR_LIGHT_RED    "\x1b[91m"
#define ANSI_COLOR_LIGHT_GREEN  "\x1b[92m"
#define ANSI_COLOR_LIGHT_YELLOW "\x1b[93m"
#define ANSI_COLOR_LIGHT_BLUE   "\x1b[94m"
#define ANSI_COLOR_LIGHT_MAGENTA "\x1b[95m"
#define ANSI_COLOR_LIGHT_CYAN   "\x1b[96m"
#define ANSI_COLOR_ORANGE       "\x1b[38;5;208m"
#define ANSI_COLOR_PINK         "\x1b[38;5;213m"
#define ANSI_COLOR_GRAY         "\x1b[90m"

// lancaigang260325: 日志时间戳辅助宏，获取当前日期时分秒;
#define PRZ_LOG_TIME_FMT "%04d-%02d-%02d %02d:%02d:%02d"
#define PRZ_LOG_TIME_VAL \
    ({\
        time_t _t = time(NULL);\
        struct tm *_tm = localtime(&_t);\
        _tm;\
    })

// lancaigang260325: 声明异步日志写入接口，定义于 log_states.c;
extern bool log_states_logger_log(const char *msg);

/* ---- 日志开关控制宏 ---- lancaigang 2026-04-02 */
/* 
 * 使用方法：
 * 1. 在 Makefile 的 CFLAGS 中添加 -DENABLE_ALL_LOG 开启所有日志
 * 2. 或在编译命令中直接添加 -DENABLE_ALL_LOG
 * 3. 未定义 ENABLE_ALL_LOG 时，仅保留 ERROR/FATAL 级别日志
 *
 * 示例 (Makefile):
 *   CFLAGS += -DENABLE_ALL_LOG    # 开启所有日志
 *   # CFLAGS -= -DENABLE_ALL_LOG  # 仅保留 ERROR/FATAL
 */

/* PRZ_LOGE - 错误日志（红色），始终开启 */
#define PRZ_LOGE(fmt, ...) do { \
    struct tm *_tm = PRZ_LOG_TIME_VAL; \
    char _prz_log_buf[2048]; \
    snprintf(_prz_log_buf, sizeof(_prz_log_buf), \
        ANSI_COLOR_RED "[ERROR][" PRZ_LOG_TIME_FMT "][%s][%s] " fmt ANSI_COLOR_RESET "\n", \
        _tm->tm_year+1900, _tm->tm_mon+1, _tm->tm_mday, \
        _tm->tm_hour, _tm->tm_min, _tm->tm_sec, \
        __FILE__, __func__, ##__VA_ARGS__); \
    printf("%s", _prz_log_buf); \
} while(0)

/* PRZ_LOGF - 致命日志（加粗红色），始终开启 */
#define PRZ_LOGF(fmt, ...) do { \
    struct tm *_tm = PRZ_LOG_TIME_VAL; \
    char _prz_log_buf[2048]; \
    snprintf(_prz_log_buf, sizeof(_prz_log_buf), \
        ANSI_COLOR_BOLD_RED "[FATAL][" PRZ_LOG_TIME_FMT "][%s][%s] " fmt ANSI_COLOR_RESET "\n", \
        _tm->tm_year+1900, _tm->tm_mon+1, _tm->tm_mday, \
        _tm->tm_hour, _tm->tm_min, _tm->tm_sec, \
        __FILE__, __func__, ##__VA_ARGS__); \
    printf("%s", _prz_log_buf); \
} while(0)




/* PRZ_LOGW - 警告日志（黄色），受开关控制 */
#ifdef ENABLE_ALL_LOG
#define PRZ_LOGW(fmt, ...) do { \
    struct tm *_tm = PRZ_LOG_TIME_VAL; \
    char _prz_log_buf[2048]; \
    snprintf(_prz_log_buf, sizeof(_prz_log_buf), \
        ANSI_COLOR_YELLOW "[WARN][" PRZ_LOG_TIME_FMT "][%s][%s] " fmt ANSI_COLOR_RESET "\n", \
        _tm->tm_year+1900, _tm->tm_mon+1, _tm->tm_mday, \
        _tm->tm_hour, _tm->tm_min, _tm->tm_sec, \
        __FILE__, __func__, ##__VA_ARGS__); \
    printf("%s", _prz_log_buf); \
} while(0)
#else
#define PRZ_LOGW(fmt, ...) do{}while(0)
#endif

/* PRZ_LOGI - 信息日志（绿色），受开关控制 */
#ifdef ENABLE_ALL_LOG
#define PRZ_LOGI(fmt, ...) do { \
    struct tm *_tm = PRZ_LOG_TIME_VAL; \
    char _prz_log_buf[2048]; \
    snprintf(_prz_log_buf, sizeof(_prz_log_buf), \
        ANSI_COLOR_GREEN "[INFO][" PRZ_LOG_TIME_FMT "][%s][%s] " fmt ANSI_COLOR_RESET "\n", \
        _tm->tm_year+1900, _tm->tm_mon+1, _tm->tm_mday, \
        _tm->tm_hour, _tm->tm_min, _tm->tm_sec, \
        __FILE__, __func__, ##__VA_ARGS__); \
    printf("%s", _prz_log_buf); \
} while(0)
#else
#define PRZ_LOGI(fmt, ...) do{}while(0)
#endif

/* PRZ_LOGD - 调试日志（蓝色），受开关控制 */
#ifdef ENABLE_ALL_LOG
#define PRZ_LOGD(fmt, ...) do { \
    struct tm *_tm = PRZ_LOG_TIME_VAL; \
    char _prz_log_buf[2048]; \
    snprintf(_prz_log_buf, sizeof(_prz_log_buf), \
        ANSI_COLOR_BLUE "[DEBUG][" PRZ_LOG_TIME_FMT "][%s][%s] " fmt ANSI_COLOR_RESET "\n", \
        _tm->tm_year+1900, _tm->tm_mon+1, _tm->tm_mday, \
        _tm->tm_hour, _tm->tm_min, _tm->tm_sec, \
        __FILE__, __func__, ##__VA_ARGS__); \
    printf("%s", _prz_log_buf); \
} while(0)
#else
#define PRZ_LOGD(fmt, ...) do{}while(0)
#endif

/* PRZ_LOGV - 详细日志（青色），受开关控制 */
#ifdef ENABLE_ALL_LOG
#define PRZ_LOGV(fmt, ...) do { \
    struct tm *_tm = PRZ_LOG_TIME_VAL; \
    char _prz_log_buf[2048]; \
    snprintf(_prz_log_buf, sizeof(_prz_log_buf), \
        ANSI_COLOR_CYAN "[VERB][" PRZ_LOG_TIME_FMT "][%s][%s] " fmt ANSI_COLOR_RESET "\n", \
        _tm->tm_year+1900, _tm->tm_mon+1, _tm->tm_mday, \
        _tm->tm_hour, _tm->tm_min, _tm->tm_sec, \
        __FILE__, __func__, ##__VA_ARGS__); \
    printf("%s", _prz_log_buf); \
} while(0)
#else
#define PRZ_LOGV(fmt, ...) do{}while(0)
#endif

/* PRZ_LOGM - 重要日志（紫色），受开关控制 */
#ifdef ENABLE_ALL_LOG
#define PRZ_LOGM(fmt, ...) do { \
    struct tm *_tm = PRZ_LOG_TIME_VAL; \
    char _prz_log_buf[2048]; \
    snprintf(_prz_log_buf, sizeof(_prz_log_buf), \
        ANSI_COLOR_MAGENTA "[IMPORT][" PRZ_LOG_TIME_FMT "][%s][%s] " fmt ANSI_COLOR_RESET "\n", \
        _tm->tm_year+1900, _tm->tm_mon+1, _tm->tm_mday, \
        _tm->tm_hour, _tm->tm_min, _tm->tm_sec, \
        __FILE__, __func__, ##__VA_ARGS__); \
    printf("%s", _prz_log_buf); \
} while(0)
#else
#define PRZ_LOGM(fmt, ...) do{}while(0)
#endif

/* PRZ_LOGF - 致命日志（加粗红色）lancaigang 2026-03-26 - 已在上面定义，此处跳过 */

/* 通知日志（亮蓝色）lancaigang 2026-03-26 - 受开关控制 */
#ifdef ENABLE_ALL_LOG
#define PRZ_LOGN(fmt, ...) do { \
    struct tm *_tm = PRZ_LOG_TIME_VAL; \
    char _prz_log_buf[2048]; \
    snprintf(_prz_log_buf, sizeof(_prz_log_buf), \
        ANSI_COLOR_LIGHT_BLUE "[NOTICE][" PRZ_LOG_TIME_FMT "][%s][%s] " fmt ANSI_COLOR_RESET "\n", \
        _tm->tm_year+1900, _tm->tm_mon+1, _tm->tm_mday, \
        _tm->tm_hour, _tm->tm_min, _tm->tm_sec, \
        __FILE__, __func__, ##__VA_ARGS__); \
    printf("%s", _prz_log_buf); \
} while(0)
#else
#define PRZ_LOGN(fmt, ...) do{}while(0)
#endif

/* 成功日志（加粗绿色）lancaigang 2026-03-26 - 受开关控制 */
#ifdef ENABLE_ALL_LOG
#define PRZ_LOGS(fmt, ...) do { \
    struct tm *_tm = PRZ_LOG_TIME_VAL; \
    char _prz_log_buf[2048]; \
    snprintf(_prz_log_buf, sizeof(_prz_log_buf), \
        ANSI_COLOR_BOLD_GREEN "[SUCCESS][" PRZ_LOG_TIME_FMT "][%s][%s] " fmt ANSI_COLOR_RESET "\n", \
        _tm->tm_year+1900, _tm->tm_mon+1, _tm->tm_mday, \
        _tm->tm_hour, _tm->tm_min, _tm->tm_sec, \
        __FILE__, __func__, ##__VA_ARGS__); \
    printf("%s", _prz_log_buf); \
} while(0)
#else
#define PRZ_LOGS(fmt, ...) do{}while(0)
#endif

/* 追踪日志（灰色）lancaigang 2026-03-26 - 受开关控制 */
#ifdef ENABLE_ALL_LOG
#define PRZ_LOGT(fmt, ...) do { \
    struct tm *_tm = PRZ_LOG_TIME_VAL; \
    char _prz_log_buf[2048]; \
    snprintf(_prz_log_buf, sizeof(_prz_log_buf), \
        ANSI_COLOR_GRAY "[TRACE][" PRZ_LOG_TIME_FMT "][%s][%s] " fmt ANSI_COLOR_RESET "\n", \
        _tm->tm_year+1900, _tm->tm_mon+1, _tm->tm_mday, \
        _tm->tm_hour, _tm->tm_min, _tm->tm_sec, \
        __FILE__, __func__, ##__VA_ARGS__); \
    printf("%s", _prz_log_buf); \
} while(0)
#else
#define PRZ_LOGT(fmt, ...) do{}while(0)
#endif

/* 橙色日志 lancaigang 2026-03-26 - 受开关控制 */
#ifdef ENABLE_ALL_LOG
#define PRZ_LOGO(fmt, ...) do { \
    struct tm *_tm = PRZ_LOG_TIME_VAL; \
    char _prz_log_buf[2048]; \
    snprintf(_prz_log_buf, sizeof(_prz_log_buf), \
        ANSI_COLOR_ORANGE "[ORANGE][" PRZ_LOG_TIME_FMT "][%s][%s] " fmt ANSI_COLOR_RESET "\n", \
        _tm->tm_year+1900, _tm->tm_mon+1, _tm->tm_mday, \
        _tm->tm_hour, _tm->tm_min, _tm->tm_sec, \
        __FILE__, __func__, ##__VA_ARGS__); \
    printf("%s", _prz_log_buf); \
} while(0)
#else
#define PRZ_LOGO(fmt, ...) do{}while(0)
#endif

/* 粉色日志 lancaigang 2026-03-26 - 受开关控制 */
#ifdef ENABLE_ALL_LOG
#define PRZ_LOGP(fmt, ...) do { \
    struct tm *_tm = PRZ_LOG_TIME_VAL; \
    char _prz_log_buf[2048]; \
    snprintf(_prz_log_buf, sizeof(_prz_log_buf), \
        ANSI_COLOR_PINK "[PINK][" PRZ_LOG_TIME_FMT "][%s][%s] " fmt ANSI_COLOR_RESET "\n", \
        _tm->tm_year+1900, _tm->tm_mon+1, _tm->tm_mday, \
        _tm->tm_hour, _tm->tm_min, _tm->tm_sec, \
        __FILE__, __func__, ##__VA_ARGS__); \
    printf("%s", _prz_log_buf); \
} while(0)
#else
#define PRZ_LOGP(fmt, ...) do{}while(0)
#endif

/* ---- PRZ_LOG 别名定义（兼容全称写法） ---- lancaigang 2026-03-25 */
/* 这些别名会自动继承上面定义的开关控制特性 */
#define PRZ_LOG_ERROR   PRZ_LOGE // 红色 - 始终开启
#define PRZ_LOG_WARN    PRZ_LOGW //黄色 - 受开关控制
#define PRZ_LOG_INFO    PRZ_LOGI //绿色 - 受开关控制
#define PRZ_LOG_DEBUG   PRZ_LOGD //蓝色 - 受开关控制
#define PRZ_LOG_VERBOSE PRZ_LOGV //青色 - 受开关控制
#define PRZ_LOG_IMPORT  PRZ_LOGM //紫色 - 受开关控制

#define PRZ_LOG_FATAL   PRZ_LOGF //加粗红色 - 始终开启
#define PRZ_LOG_NOTICE  PRZ_LOGN //亮蓝色 - 受开关控制
#define PRZ_LOG_SUCCESS PRZ_LOGS //加粗绿色 - 受开关控制
#define PRZ_LOG_TRACE   PRZ_LOGT // 灰色 - 受开关控制
#define PRZ_LOG_ORANGE  PRZ_LOGO // 橙色日志 - 受开关控制
#define PRZ_LOG_PINK    PRZ_LOGP // 粉色日志 - 受开关控制

extern int G_ota_client_fd;
extern int tcpserver_launch_single_instance(const char *path);
extern void tcpserver_send_json_response(int client_fd, const char *cmd, const char *message, cJSON *data);
extern void tcpserver_sigchld_handler(int sig);

//
#define UARTPHREAD 0X0000
#define WIFIPHREAD 0X0001
#define USBPHREAD 0X0002
#define WEBSOCKET 0X0003
#define POPUP 0X0004
#define TIME 0X0005

typedef struct
{
   int ui_state; //ui状态
   int state; //是否连接app
   char sn[64]; 
   char supplierCode[64]; 
   char uid[256]; 
   char user[256]; 
} APP_DATA;
extern APP_DATA G_app_data; 

typedef struct
{
   int new_version;     
   int update_state;  //是否需要升级
   int download_state; 
   int download_progress;
   char download_fullpath[256];
   int cancel_state; //是否取消
   int download_time; //下载倒计时，用作超时
   int ui_up;
} OTA_DATA;

extern OTA_DATA G_ota_data; // ota升级

extern int G_extern_return;
extern int G_HE_sensor ;
extern int G_filamen_ams_first;

typedef struct
{
   int state;      //开关风扇
   int temp_plan;  //根据预设温度来开关风扇
   int temp_actual; //实际温度
   int type;
} CHAMBER_FAN_DATA;
extern CHAMBER_FAN_DATA G_chamber_fan_data; // u盘复制到本都存储的文件名字


typedef struct
{
   int state;
   char printname[256];
} USB_COPY_LOCAL_DATA;
extern USB_COPY_LOCAL_DATA G_usb_copy_local_data; // u盘复制到本都存储的文件名字


typedef struct
{
   int DriveCode;
   int imageId;
   int hwVersion;
   int fwVersion;
   char identifier[60];
   int DriveId;

} version;

typedef struct
{
   int Auto;
   int Reson;
   int Temp;
   int state;
} Herdware_data;
extern Herdware_data G_herdware_data; // 检测信息状态，用于ui显示

typedef struct
{
   version v_ui;               // 陶晶池串口屏前台HMI固件
   version v_websocket_client; // 陶晶池串口屏后台子程序
   version v_AMS_SN1;          // AMS主板1固件-1 1 24045(24年04月第5次发布)
   version v_AMS_SN2;          // #    // AMS主板2固件-1 1
   version v_AMS_SN3;          // #    // AMS主板3固件-1 1
   version v_AMS_SN4;          // #    // AMS主板4固件-1 1
   version v_klipper_phrozen;  // klipper-phrozen插件-16 16
   version v_klipper_15;       // phrozen插件-15
   version v_klipper_5;        // phrozen插件-5
   version V_AMs_hub;          // 16色HUB板固件

   char V_Sum[20]; // 总版本号

} version_info;
extern version_info G_version_info; // 版本信息


extern int G_RESUME_ing;

typedef struct
{
   // int v_ui;               // 陶晶池串口屏前台HMI固件
   // int v_websocket_client; // 陶晶池串口屏后台子程序
   // int v_AMS_SN1;          // AMS主板1固件-1 1 24045(24年04月第5次发布)
   // int v_AMS_SN2;          // #    // AMS主板2固件-1 1
   // int v_AMS_SN3;          // #    // AMS主板3固件-1 1
   // int v_AMS_SN4;          // #    // AMS主板4固件-1 1
   // int v_klipper_phrozen;  // klipper-phrozen插件-16 16
   // int V_AMs_hub;          // 16色HUB板固件

   char v_ui[128];              // 陶晶池串口屏前台HMI固件
   char v_AMS_SN1[128];         // #    // AMS主板固件-1 1
   char v_klipper_phrozen[128]; // klipper-phrozen插件-16 16
   char V_AMs_hub[128];         // 16色HUB板固件

   int update[10]; // 按顺序更新
   int num;        // 更新到第几个
   int down;       // 下载到第几个
   int count;      // 需要更新的数量
   int DriveCode;  // 正在更新的固件

   int states; // 是否更新完      0：待更新 1： 已更新完成
} version_update;
extern version_update G_version_update; // 检测是否有更新文件

typedef struct
{
   int sec;
} Timedata;
extern Timedata G_timedata;

typedef struct
{
   char job_id[20];
   char name[64];
   char printname[64];
   int p_pic;       // 显示背景  250 存在 251不存在
   int hp_pic;      // 显示图标  35 灰标 111红标 灰标文件存在，红标文件不存在
   int status_pic;  // 256完成 258 取消 257异常
   int status_char; // 253完成 255 取消 254异常
   int Year;
   int Mon;
   int Day;
   int Hour;
   int Min;
   int Second;
   int usb_isststes; //1为U盘
} His_info;

typedef struct
{
   His_info his_info[200];
   char path[128];
   char relativepath[128];
   int sum;
   int paga;
   int printing;
} His_Name_Set;
extern His_Name_Set G_hisnameset;





typedef struct
{
   char name[128];  // 名字
   // char Pname[128]; // 路径加名字
   char Pname[256]; // 路径加名字，警告，改为256；
   int num;
   int stats;
   int total;  // lancaigang260330: 本次复制的总文件数,用于计算进度百分比;

} FileChooseDataST; // 被选择的数据
extern FileChooseDataST g_file_choose_data_st;





typedef struct
{
   int multi_fille_choosed[200]; // 记录哪个被选中
   int sum;
   int dele_now; // 每次删除得第几个

} MultiFileChooseST; // 多选
extern MultiFileChooseST g_file_choose_multi_history_file_st;   // 多选历史记录
extern MultiFileChooseST g_file_choose_multi_local_file_st; // 多选记录
extern MultiFileChooseST g_file_choose_multi_usb_file_st;   // 多选记录





typedef struct
{
   int id;
   int type; // 0：无按键 1：一个按键 2：两个按键
   char message[1024];

} PopupData; // 打印加载数据
extern PopupData G_popupdata;



typedef struct
{
   double time;           // 用于计算时间
   int estimated_time;    // 预估时间
   int remaining_time;    // 剩余时间
   int extruder;          // 固定喷头温度
   int extruder_data;     // 实时喷头温度
   int extruder_FahData;  // 实时喷头温度华氏度
   int extruder_target;   // 设置的喷头温度
   int extruder_data_sta; // 喷头加热状态
   int heater_target;     // 设置的热床温度
   int heater;            // 固定热床温度
   int heater_data;       // 实时热床温度
   int heater_FahData;    // 实时热床温度华氏度
   int chamber_temp_data;
   int speed;             // 风扇速度
   int assist_speed;      // 辅助风扇速度
   int max_velocity;      // 打印速度
   int total_duration;    // 打印总时间
   int print_duration;    // 打印时间
   int schedule;          // 进度
   int filament_used;     // 耗材毫米
   char Print_name[128];  // 打印名字
   int win_usb;           //  0是win 1是usb
   int out;               // 暂时退出打印界面
   int extrude_factor;    // 喷头流速
   double z_offset;       // 偏移

   int levelling_bed_temperature; //调平温度

   int requestedSpeed;     // 打印过程请求速度
   int Lo_speed;           // 用于计算
   double Lo_speed_factor; // 用于计算

   int motor_cooling_wait_time_count;       // 打印前休息60秒用于电机冷却
   int motor_cooling_wait_time_flag; // 打印前休息60秒用于电机冷却

   //
   char print_file_path[200];
   int file_position;
   double x_position;
   double y_position;
   double z_position;
   double e_position;
   bool absolute_e;
   //

   double live_extruder_velocity;
   double live_flow; // 打印时流量

   int print_test; // 0：没有打印测试 1：单色打印测试 2：多色打印测试

   double total_ram;
   double used_ram;
   double free_ram;

   int LED_STATES_Standby; // 1 待发送 0 不发送

   char print_data_Absolute_Path[256]; // 打印文件绝对路径

   int print_time_estimated_states;     // 打印预估时间状态
   int print_time_estimated_states_num; // 用于获取文件名字
   int print_time_remaining_H;          // 打印预估时间
   int print_time_remaining_M;          // 打印预估时间
   int print_total_filament_mm;         // 打印预计长度
   int print_time_total;
   int print_Lo_time; // 临时换算
   int print_filament_types_count;
   char print_filament_types[16][32];

} PrintingData; // 打印加载数据
extern PrintingData g_in_printing_data_st;



typedef struct
{
   bool if_need_reprint;      // 是否需要续打
   char print_file_name[128]; // 打印名字
   char print_file_path[200]; // 打印文件路径
   int file_position;         // 文件pos
   int extruder_target;       // 喷头温度
   int heater_bed_target;     // 热床温度
   double x_position;         // x值
   double y_position;         // y值
   double z_position;         // z值
   double e_position;         // e值
   bool absolute_e;           // e轴是否使用绝对坐标
   int states;
} MKS_REPRINT_DATA;
extern MKS_REPRINT_DATA plr_data;

typedef struct
{
   int entry_state;
   int park_state;
   int A1;        // 1 :表示有线材
   int A2;        //
   int A3;        //
   int A4;        //
   int choose;    // 被选中的
   int adc;       // 喷头是否有线材
   int adcchoose; // 是否有线材

   // char ams_wire[10]; //第几通道
   int ams; // 第几通道
   int com; // 进退线命令  0:非进退线状态
   int adc_val ;//具体哪根线
} AMSData;
extern AMSData G_AmsData;

extern int G_filament_com;

typedef struct
{

   int PthreadID; // 要处理数据的线程
   int Addr;      // 接收的地址
   int Data;      // 接收的数据
   int states;    // 处理状态  1：需要 0：不需要

} CMDData;
extern CMDData G_CmdData;

typedef struct
{
   char name[64];
   char type[16];
   int pic; // 显示图标  109文件夹，110普通文件，111 3d打印文件
} Word_Name;

typedef struct
{
   Word_Name usb_info[200];
   char path[128];
   char relativepath[128];
   int sum;
   int paga;
   int printing;
} Usb_Name_Set;
extern Usb_Name_Set G_usbnameset;

typedef struct
{
   Word_Name local_info[200];
   char path[128];
   char relativepath[128];
   int sum;
   int paga;
   int printing;
} Local_Name_Set;
extern Local_Name_Set G_localnameset;

typedef struct
{
   char name[64];
   char password[32];
   int namelength;
   int passlength;
   int fields;
   int is_open;
} Wifi_Name;

typedef struct
{
   Wifi_Name wifi_info[50];
   int sum;
   int paga;
   
   char nameing[64];
} Wifi_Name_Set;
extern Wifi_Name_Set G_wifinameset;



//lancaigang260330: 步进电机使能状态;
typedef struct
{
   int x;
   int y;
   int z;
} StepperEnableST;
extern StepperEnableST g_stepper_enable_st;




extern pthread_t g_time_find_5s_task_id;
extern pthread_t g_wifi_manage_pthread_id;
extern pthread_t g_uart_pthread;
extern pthread_t g_websocket_pthread_id;
extern pthread_t g_webreceive_pthread_id;
extern pthread_t G_Usb_pthread;
extern pthread_t g_picture_pthread;
extern pthread_t G_Popup_pthread;
extern pthread_t G_Time_pthread;
extern pthread_t g_log_states_pthread_id;
extern pthread_t g_tcpserver_pthread_id;

extern int G_First_print;



extern int G_headmovedata;
extern char G_UsbPath[128];
extern char G_ALLUpdatePath[128];
extern char G_LocalPath[128];
extern char G_PrintPath[10];
extern int g_printer_status_readfd;
extern int G_wifistates;
extern int G_usbstates;
extern int G_keyboard;
extern int g_websocket_clientfd;
extern int G_RET;
extern int g_uart_screen_fd;
extern char G_Updatepath[200];
extern char G_MachineName[32];
extern char g_moonraker_subscribe_printer_info[2048];
extern int g_dev_led_status;
extern int G_Language;
extern int G_Wifi_Refresh;

extern int G_Firstextruder; // 区分单色挤出机首次加热的状态

// extern int G_Suspend;   // 暂时用来区分暂停和错误
// extern int G_Resume;    // 暂时用来区分手动恢复和自动恢复

extern int G_PAUSE_order;
extern int G_PAUSE;  // 用来处理暂停恢复
extern int G_RESUME; // huifu

extern int G_printfinish; // 打印完成重启klipper标志

extern int g_klipper_abnormal_state_code;           // 断连后可以重连
extern int G_AMSstate;        // 是否连接多色
extern int G_AMSstate_states; // 是否进入多色页面
extern int g_print_task_ok;       // 是否发送打印成功
extern int G_Vibrate;         // 振动调频第几步
extern int g_thumb_picture_send_flag;         // 发缩略图
extern int G_Picsates;        // 是否有图片
extern int G_Passage;         // 第几通道
extern int G_Mode;            // 打印方式  usb/本地/历史
extern int G_Bedmesh;         // 是否调平 1：需要 0 ：不需要（默认）
extern int g_websocket_ready;         // 初始0 进入系统才1
extern int G_Nozzle;          // 统计切刀错误次数  每次打印不超过5次失败，不然提示切刀问题并且取消打印
extern int g_filelist_type_choose;          // 选择  1：usb 2:local
extern int g_screensaver_wait_time_count;        // 记录亮屏时间
extern int g_screensaver_set_wait_time;     // 设置待机时间
extern double G_z_offset;     // 设置的偏移
extern int G_calibration;     // 确认在做哪一个检测 0：调平加热 1：调平 2：振动测 3：pid
extern int G_First_calibrationNum;
extern int G_Cutting_blade_position; // 切刀位置
extern double G_Discharge_box_position; // 吐料位置
extern int G_tempunit;               // 温度单位 0：摄氏度 1：华氏度

extern int G_first_teach;        // 是否为第一次卡开机教学
extern int G_print_before_error; // 打印前错误

extern int G_printer_position_z;      // 打印机z轴位置
extern int G_printer_position_z_data; // 打印机z轴位置写入数值

extern int G_ams_ui_state;

extern int G_temp_real_time;

extern int Lo_countertime;

extern int G_set_temp;

extern int G_active_dev_id; // 多色温度是否超45

extern int G_printplan_states; // 打印前的选项用于返回
extern int G_print_cancel_states;

extern int G_ams_update_state; // 更新状态以及超时等
extern int G_ams_update_time;
extern int G_ams_update_value;
extern int g_upgrade_last_progress;    //lcg260407: 上次记录的升级进度值;
extern int g_upgrade_stalled_count;    //lcg260407: 进度停滞计数(每5秒+1);
//lcg260409: 升级UDS响应标志(通用), 用于超时检测;
extern volatile int g_upgrade_uds_response_received;

extern int G_print_pause_states;
extern int G_print_pause;

extern int G_print_cancel; // 打印取消计时

extern int G_check_print; //校正后打印

extern int G_printing_http;

extern int G_usb_copy_local;
extern int create_directory_if_not_exists(const char* path);
extern int copy_file_with_verification(const char* source_path, const char* dest_path);
extern const char* extract_filename(const char* path);
extern int replaceFirstInPlace(char* str, size_t bufferSize, const char* oldSubstr, const char* newSubstr);
extern void utis_pusbams_state();
extern int clear_directory(const char *dir_path);
extern char* get_slash_and_after(const char* input);
// extern char* replace_usb_path(const char* original_path);

extern int utils_fd_read_buffer_with_timeout(int fd, void *buf, size_t count, int timeout_ms);

extern void Usb_pthread_pic(const char *filename);

extern void utils_remove_newlines(char *str, size_t buf_size) ;

// 支持的数据类型
typedef enum {
    TYPE_INT,
    TYPE_DOUBLE
} value_type_t;

extern void modify_config_file_new(const char *filename, const char *key, value_type_t type, double value);

extern void UDSClient_skip_amsupdate();

extern char printer_gcode_macro_version[32]; // 对应 printer_gcode_macro.cfg
extern char printer_version[32];             // 对应 printer.cfg
extern int extract_version_from_file(const char *filename);

extern void wifi_manage_pthread_clear_all_exist_wifi();
extern void wifi_manage_pthread_select_wifi_scan();

extern void run_a_gcode(char *gcode);

// main
extern int main_uartinit();
extern int main_screen_fw_update(char path[]);
extern int main_judeg_first_user_config();
extern void main_init();
extern int main_system_save_user_config();
extern void main_file_abnormal_init();

extern int main_reset_firmware_update_config_file(int num);
extern int main_judeg_first_update_user_config();
// 线程锁
extern pthread_mutex_t g_uart_screen_lock;
extern pthread_mutex_t plr_file_mutex;

// 线程
extern void *time_find_5s_task_pthread(void *arg);

extern int utils_get_videosater();

extern void *wifi_manage_pthread_main(void *arg);                // wifi连接处理_线程
extern int wifi_manage_pthread_get_scan_wifi_result(void);                  // 接收扫描结果
extern int wifi_manage_pthread_scan_results_to_wifilist(char *scan_results); // 解析wifi名字等信息
extern void wifi_manage_pthread_wifilist_page_send(char pagetable[]); // 发送信息到屏幕
extern int wifi_manage_pthread_connect_encrypted_wifi(int num);           // 连接wifi
extern int wifi_manage_pthread_connect_open_wifi(int num) ;
extern int wifi_manage_pthread_close_current_wifi();
extern void wifi_manage_pthread_move_exchange_wifi(int num);
extern int wifi_manage_pthread_start_get_current_connected_wifi();

extern void *uart_pthread_init(void *arg);                                              // 串口线程
extern void uart_pthread_dispatch_cmd(char *cmd);                                           // 处理串口信息
extern void uart_pthread_cmddata_send(int pthread, int addr, int data, int states); // 填充全局数据结构体

extern void *websocket_pthread_main_init(void *arg);
extern void websocket_pthread_client_init();
extern void websocket_pthread_client_send(char qwe[]);

extern void *Usb_pthread(void *arg);
extern void Usb_pthread_usbSend(char pagetable[]);
extern void Usb_pthread_usbSkip(int num);
extern void Usb_pthread_localSkip(int num);
extern void Usb_pthread_localSend(char pagetable[]);
extern void Usb_pthread_hisSend(char pagetable[]);
extern void Usb_pthread_hisSkip(int num);
extern void usb_pthread_usbfile_choose_send(char pagetable[]);
extern void Usb_pthread_localchooseSend(char pagetable[]);
extern void Usb_pthread_hischooseSend(char pagetable[]);
extern int wifi_manage_pthread_reconnect_saved_wifi(void);

extern void *webreceive_pthread_main_init(void *arg);

extern void *picture_pthread_init(void *arg);
extern int picture_pthread_png_to_jpg(const char *png_file, const char *jpg_file);

extern void *Popup_pthread(void *arg);
extern void Popup_pthread_setdata(int id, int type, char message[]);

extern void *Time_pthread(void *arg);

extern void *reprint_pthread(void *arg);

extern void *log_states_pthread_main_init(void *arg);
extern void *tcpserver_pthread_main_init(void *arg);

extern void load_plr_data();

extern int copyFile(const char *srcPath, const char *dstPath);
extern int diag_export_to_usb(const char *usb_path);
extern void cfg_archive_snapshot(const char *reason);
extern int cfg_archive_copy_to(const char *dst);
extern void cfg_archive_start(void);

extern int utils_off_device_led();
extern int utils_on_device_led();
extern int Utils_on_usb_3();
extern int utils_get_led_status();
extern int utils_uart_setup_9600(int fd);
extern int utils_extractFilename(const char input[], char output[], size_t outputSize);
extern int utils_Filename(const char input[], char outputBuffer[], size_t outputSize);
extern int utils_FindVersionUpdate(char path[]);
extern void utils_bubbleSort(int arr[], int n);
extern int utils_UsbUpdateCFG(char path[]);
extern int utils_check_klipper_mcu_usb_by_id();

extern int utils_clear_system_cache(void);

extern void load_plr_data();
extern void clean_plr_data();
extern void start_plr_print();

extern int utils_amsdate(char input[]);
extern int utils_delete_hisdata(int hisdata_num);
extern int utils_delete_usb_localdata(int data_num, int choose);
extern int utils_check_copy_file_if_exist(int data_num, int choose);
extern int utils_copy_file_to_target(int data_num, int choose, int L_id, int num);

extern void main_version();

extern int main_reset_factory_default_config_file();

extern void modify_config_file(const char *filename, const char *key, int new_value);

extern int checkFile(const char *filename); // 检查文件是否存在

extern void utils_goto_polychrome(const char *filename);

extern void writeToJsonFile();

extern void normalize_path(char *path);

extern void writeToJsonFile_init();

extern int parse_print_time_from_file(const char *file_path);
extern int parse_format2(const char *line);
extern int parse_format1(const char *line);
extern int is_number(const char *str, double *value);
extern void print_time_estimated_start(int num);
extern void print_time_estimated_end(int states, int num);
extern int parse_filament_used(const char *line);
extern int parse_format3(const char *line);

extern int parse_filament_type_format1(const char *line);
extern int parse_filament_type_format2(const char *line);

extern int is_dark_color(const char *color_str);

extern int utils_get_amssater();

#define MAX_ROWS 11 // 假设最大行数为 11
#define MAX_COLS 11 // 假设最大列数为 11

#define POINTS_SIZE 100 // 固定大小的一维数组

extern double points[POINTS_SIZE];
extern double G_max_points_value;
extern double G_min_points_value;
// 函数声明
extern int read_bed_mesh_points(const char *filename, double points[POINTS_SIZE]);

// 定义转换模式
typedef enum
{
   HEX_TO_RGB_INT,
   RGB_INT_TO_HEX
} ConvertMode;

extern void color_convert(void *input, void *output, ConvertMode mode);

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_COLORS 16          // 最大支持颜色数量
#define COLOR_LEN 8            // 每个颜色字符串最大长度（包括 '\0'）
#define COLOR_BUFFER_SIZE 1024 // 颜色处理专用缓冲区大小

// 颜色集合结构体
typedef struct
{
   char colors[MAX_COLORS][COLOR_LEN]; // 固定二维数组
   int ui_colors[MAX_COLORS];          // ui现实的颜色格式
   int count;                          // 实际找到的颜色数量
   int Auto_Replace_state;             // 单色续打
   int Chroma_Kit_state;               // 多色状态
   int Chroma_Kit_num;                 // 已选多色颜色
   int Chroma_Kit_access[16];          // 多色通道
   int Channel_selected;               // 当前颜色通道
   int Channel_selected_num;           // 当前通道选择
} ColorSet;

extern ColorSet colorSet;
extern int extractColorsFromFile(const char *filename);

// lancaigang240402:添加uds功能
#include <stddef.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <netinet/in.h>
#include <time.h>
#include <syslog.h>
#include <poll.h>
#include <sys/un.h>
#include <errno.h>
#include <termios.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <ctype.h>
#include <errno.h>
#include <string.h>
#include <pthread.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <syslog.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/signal.h>
#include <sys/ioctl.h>
#include <poll.h>
#include <errno.h>
#include <time.h>
#include <pthread.h>
#include <syslog.h>
#include <termios.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <ctype.h>
#include <errno.h>
#include <string.h>
#include <pthread.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <syslog.h>
#include <pthread.h>
#include <sys/mman.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <poll.h>
#include <pthread.h>
#include <sys/signal.h>
#include <stdint.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <syslog.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <signal.h>
#include <semaphore.h>
typedef signed char int8;
typedef unsigned char uint8;
typedef signed short int16;
typedef unsigned short uint16;
typedef signed int int32;
typedef unsigned int uint32;
/* takes a byte out of a uint32 : var - uint32,  ByteNum - byte to take out (0 - 3) */
#define BREAK_UINT32(var, ByteNum) \
   (uint8)((uint32)(((var) >> ((ByteNum) * 8)) & 0x00FF))

#define BUILD_UINT32(Byte0, Byte1, Byte2, Byte3) \
   ((uint32)((uint32)((Byte0) & 0x00FF) + ((uint32)((Byte1) & 0x00FF) << 8) + ((uint32)((Byte2) & 0x00FF) << 16) + ((uint32)((Byte3) & 0x00FF) << 24)))

#define BUILD_UINT16(loByte, hiByte) \
   ((uint16)(((loByte) & 0x00FF) + (((hiByte) & 0x00FF) << 8)))

#define HI_UINT16(a) (((a) >> 8) & 0xFF)
#define LO_UINT16(a) ((a) & 0xFF)

#define BUILD_UINT8(hiByte, loByte) \
   ((uint8)(((loByte) & 0x0F) + (((hiByte) & 0x0F) << 4)))

#define HI_UINT8(a) (((a) >> 4) & 0x0F)
#define LO_UINT8(a) ((a) & 0x0F)

#define DEF_UNIXSOCKETCONNECTCNT 50 // 30*5s

extern uint16 G_UDSClientFd10;
extern uint16 G_UDSClientFd11;
extern uint16 G_UDSClientFdUpdateChannel;
extern uint16 G_UDSClientFd12;

extern pthread_t unixSocketConnectPollid;
extern pthread_t g_main_timer_poll_id;
extern uint16 unixSocketConnectToServerFlag;
extern int unixSocketClientConnectCount;
extern uint16 unixsocketHeartbeatNum;
extern uint16 unixsocketHeartbeatFlag;
extern pthread_mutex_t g_uart_screen_lock;
// lancaigang240408：添加标志位，升级过程中不允许其他线程收发串口屏数据
extern uint8_t g_updating_process_flag;

extern uint16 UDSClient_InitUDSSocket10(void);
extern uint16 UDSClient_InitUDSSocket11(void);
extern uint16 UDSClient_InitUDSSocket12(void);

extern void *UDSClient_unixSocketConnectPollThread(void *arg);
extern int UDSClient_Reconnect(void);
extern int UDSClient_ReconnectAfterUpgrade(void);

extern int UDSClient_HMIScreenTftUpdatePercent(uint16_t UDSClientFd, int Percent);
extern int UDSClient_HMIScreenVersionInfo(uint16_t UDSClientFd, uint16 HwVersion, uint16 ImageType, uint16 FwVersion);

extern void UDSClient_RxProcessVirtualApp(uint16_t UDSClientFd);

extern int UDSClient_VirtualAppSendJson(uint16 datalen, uint8 *data);

extern void UDSClient_filedown(void);

#endif