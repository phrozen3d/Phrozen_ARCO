/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
功能: OTA(Over-The-Air)升级核心API实现
      - 本文件是Phrozen ARCO 3D打印机OTA升级系统的核心库:
        1) OTA升级功能: 实现固件版本检测、下载、MD5校验
           - ota_init: 初始化OTA上下文，配置设备信息和回调
           - ota_update_check: 检查云端是否有新版本固件
           - ota_download_package: 下载固件包并进行MD5校验
           - ota_opt_set/ota_opt_get: 设置/获取OTA配置选项
        2) MQTT通信功能: 实现设备与云端的实时通信
           - mqtt_login: 连接MQTT服务器并订阅消息
           - mqtt_msg_recv: 处理MQTT接收的消息(绑定/解绑/控制)
           - ota_mqtt_publish: 发布MQTT消息
           - ota_mqtt_send_printerinfo: 上报打印机状态
           - ota_mqtt_send_devinfo/bindinfo: 上报设备/绑定信息
        3) HTTP/CURL网络功能: 封装HTTP请求
           - curl_get_func: 执行HTTP GET请求获取JSON数据
           - ota_post: 执行HTTP POST请求提交JSON数据
           - mqtt_photo_upload: 上传图片到云端(MIME格式)
           - mqtt_video_upload: 上传视频到云端(MIME格式)
        4) 安全加密功能: RSA签名和数据校验
           - prz_easy_rsa_sign: 使用SHA256+RSA生成签名
           - calculate_file_md5: 计算文件MD5哈希值
           - convert_base64: Base64编码转换
        5) 数据结构说明:
           - OTA_T: 核心上下文结构体，包含所有状态和配置
           - flags: 位标志，控制下载/MQTT/串流等状态
           - 设备信息: sn、model、supplierCode等
           - MQTT配置: mqttIp、mqttPort、userName、password等
        6) 回调机制:
           - OTA_CALLBACK_T: 事件回调函数类型
           - 支持的事件: 参数获取、MQTT连接/断开、绑定/解绑等
        7) 线程模型:
           - mqtt_thread: MQTT消息处理线程
           - 使用pthread_mutex保护共享状态
        8) 与外部库的集成:
           - libcurl: HTTP/HTTPS通信
           - OpenSSL: SSL加密、RSA签名、MD5计算
           - Paho MQTT: MQTT协议客户端
           - cJSON: JSON解析和构建
*****************************************************************
*/

#include "ota.h"
#include "curl/curl.h"
#include "openssl/evp.h"
#include "openssl/sha.h"
#include "openssl/rsa.h"
#include "openssl/pem.h"
#include "openssl/err.h"
#include "MQTTClient.h"
#include "cJSON.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/ioctl.h>
#include <net/if.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdio.h>
#include <stdint.h>  // lancaigang260320: for intptr_t


//lancaigang260320: CA证书验证开关，0=不验证，1=验证;
/* ------------------------------------------------------------------------
 * Device credentials
 * The OTA API token and the device signing key are provisioned on each
 * printer and are never stored in this source tree.
 *   token : $PRZ_OTA_TOKEN, else the file $PRZ_OTA_TOKEN_FILE (default below)
 *   key   : PEM file $PRZ_OTA_KEY_FILE (default below)
 * Without them, cloud update checks are rejected by the server; printing and
 * local (USB) updates are not affected.
 * ---------------------------------------------------------------------- */
#ifndef PRZ_OTA_TOKEN_FILE
#define PRZ_OTA_TOKEN_FILE "/etc/phrozen/ota_token"
#endif
#ifndef PRZ_OTA_KEY_FILE
#define PRZ_OTA_KEY_FILE "/etc/phrozen/ota_private_key.pem"
#endif

static char *prz_read_file(const char *path)
{
    FILE *f;
    long n;
    char *buf;
    if (!path || !*path || !(f = fopen(path, "rb"))) return NULL;
    if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) <= 0 || n > 65536) { fclose(f); return NULL; }
    rewind(f);
    buf = (char *)calloc(1, (size_t)n + 1);
    if (buf && fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); buf = NULL; }
    fclose(f);
    return buf;
}

static const char *prz_ota_token(void)
{
    static char *token = NULL;
    if (!token) {
        const char *env = getenv("PRZ_OTA_TOKEN");
        const char *file = getenv("PRZ_OTA_TOKEN_FILE");
        token = (env && *env) ? strdup(env) : prz_read_file((file && *file) ? file : PRZ_OTA_TOKEN_FILE);
        if (token) {
            size_t len = strlen(token);
            while (len && isspace((unsigned char)token[len - 1])) token[--len] = '\0';
            if (!len) { free(token); token = NULL; }
        }
    }
    return token;
}

static struct curl_slist *prz_append_token_header(struct curl_slist *headers)
{
    char line[512];
    const char *token = prz_ota_token();
    if (!token) {
        fprintf(stderr, "[OTA] API token not provisioned (" PRZ_OTA_TOKEN_FILE "); sending request without it\n");
        return headers;
    }
    snprintf(line, sizeof(line), "token:%s", token);
    return curl_slist_append(headers, line);
}

static const char *prz_private_key_pem(void)
{
    static char *pem = NULL;
    if (!pem) {
        const char *file = getenv("PRZ_OTA_KEY_FILE");
        pem = prz_read_file((file && *file) ? file : PRZ_OTA_KEY_FILE);
        if (!pem) fprintf(stderr, "[OTA] signing key not provisioned (" PRZ_OTA_KEY_FILE ")\n");
    }
    return pem;
}

#define CACERT_VERIFY (0)
//lancaigang260320: 测试版本标志，1=测试服务器，0=正式服务器;
#ifndef TEST_VER
#define TEST_VER 0 /* 1 = Phrozen staging server */
#endif

#ifdef PRZ_BUILD
//lancaigang260320: PRZ版本固件下载临时目录;
#define DOWNLOAD_PATH "/tmp"
//lancaigang260320: PRZ版本CA证书路径;
#define PRZ_CACERT "/etc/curlssl/cacert.pem"
#else
//lancaigang260320: 默认固件下载临时目录;
#define DOWNLOAD_PATH "/tmp"
#endif

//lancaigang260320: 首次下载备用路径;
#define DOWNLOAD_FIRST_PATH "/home/mks/"

//lancaigang260320: 首次下载标志，0=使用默认路径;
int G_first_dowm = 0;

#if TEST_VER
//lancaigang260320: 测试服务器URL前缀;
#define Phrozen_URL_HEAD "/devicedev.phrozen3d.info"
#else
//lancaigang260320: 正式服务器URL前缀;
#define Phrozen_URL_HEAD "/device.phrozen3d.com"
#endif

//lancaigang260320: OTA版本检查API地址;
#define Phrozen_OTA_URL_HEAD Phrozen_URL_HEAD"/mainboardVersionUpdate/getInfo.do7?"
//lancaigang260320: Token认证开关，1=使用Token;
#define TOKEN_USE 1

//lancaigang260320: MQTT发布主题前缀;
#define MQTT_PUBLISH_TOPIC_PREFIX   "/prozen/dev/client"
//lancaigang260320: MQTT订阅主题前缀;
#define MQTT_SUBSCRIBE_TOPIC_PREFIX "/prozen/dev/server"

//lancaigang260320: OTA核心上下文结构体，包含所有状态和配置;
typedef struct {
    //lancaigang260320: FLAGS_EXIT: 退出标志;
    #define FLAGS_EXIT                   (1 << 0)
    //lancaigang260320: FLAGS_DOWNLOADING: 下载中标志;
    #define FLAGS_DOWNLOADING            (1 << 1)
    //lancaigang260320: FLAGS_DOWNLOAD_STOP: 停止下载标志;
    #define FLAGS_DOWNLOAD_STOP          (1 << 2)
    //lancaigang260320: FLAGS_MQTT_DEVINFO_QUERY: 设备信息查询标志;
    #define FLAGS_MQTT_DEVINFO_QUERY     (1 << 3)
    //lancaigang260320: FLAGS_MQTT_BINDINFO_QUERY: 绑定信息查询标志;
    #define FLAGS_MQTT_BINDINFO_QUERY    (1 << 4)
    //lancaigang260320: FLAGS_MQTT_CAMERAINFO_QUERY: 摄像头信息查询标志;
    #define FLAGS_MQTT_CAMERAINFO_QUERY  (1 << 5)
    //lancaigang260320: FLAGS_MQTT_PRINTERINFO_QUERY: 打印机信息查询标志;
    #define FLAGS_MQTT_PRINTERINFO_QUERY (1 << 6)
    //lancaigang260320: FLAGS_MQTT_BIND: 已绑定标志;
    #define FLAGS_MQTT_BIND              (1 << 7)
    //lancaigang260320: FLAGS_MQTT_REGISTERED: 已注册标志;
    #define FLAGS_MQTT_REGISTERED        (1 << 8)
    //lancaigang260320: FLAGS_MQTT_LOGIN: 已登录标志;
    #define FLAGS_MQTT_LOGIN             (1 << 9)
    //lancaigang260320: FLAGS_MQTT_CHECKBIND: 检查绑定标志;
    #define FLAGS_MQTT_CHECKBIND         (1 << 10)
    //lancaigang260320: FLAGS_LIVE_REQ: 串流请求标志;
    #define FLAGS_LIVE_REQ               (1 << 11)
    //lancaigang260320: FLAGS_LIVE_STOP_REQ: 停止串流请求标志;
    #define FLAGS_LIVE_STOP_REQ          (1 << 12)
    //lancaigang260320: FLAGS_LIVE_STREAMING: 串流中标志;
    #define FLAGS_LIVE_STREAMING         (1 << 13)
    //lancaigang260320: FLAGS_THREAD_RUNNING: 线程运行中标志;
    #define FLAGS_THREAD_RUNNING         (1 << 30)
    //lancaigang260320: 状态标志位集合;
    uint32_t  flags;

    //lancaigang260320: 事件回调函数;
    OTA_CALLBACK_T cb;
    //lancaigang260320: 回调上下文指针;
    void *cbctxt;

    //lancaigang260320: 下载目录路径;
    char download_dir[128];
    //lancaigang260320: 版本检查URL头;
    char get_url_head[256];
    //lancaigang260320: 固件下载URL;
    char download_url[256];
    //lancaigang260320: MD5哈希值;
    char md5_hash[33];
    //lancaigang260320: 下载文件完整路径;
    char download_fullpath[256];
    //lancaigang260320: 下载文件名;
    char filename[128];
    //lancaigang260320: 升级策略，1=强制，2=授权;
    int  update_strategy;
    //lancaigang260320: 新版本号字符串;
    char new_version[128];

    //lancaigang260320: 固件类型;
    char firmwareType[128];
    //lancaigang260320: 语言代码;
    char lan[128];
    //lancaigang260320: 机器型号;
    char machineType[128];
    //lancaigang260320: 当前版本号;
    char version[128];
    //lancaigang260320: 嵌套路径;
    char nestedPath[128];

    //lancaigang260320: 设备序列号;
    char sn[32];
    //lancaigang260320: 设备型号;
    char model[32];
    //lancaigang260320: 供应商代码;
    char supplierCode[16];
    //lancaigang260320: 设备IP地址;
    char ip[16];
    //lancaigang260320: 硬件版本号;
    char hardware_version[32];
    //lancaigang260320: 显示器分辨率;
    char disp_w_h[16];

    //lancaigang260320: 串流UDID;
    char stream_udid[64];
    //lancaigang260320: 串流区域;
    char stream_region[64];
    //lancaigang260320: MQTT消息投递令牌;
    volatile MQTTClient_deliveryToken dt;
    //lancaigang260320: MQTT服务器IP;
    char mqttIp[256];
    //lancaigang260320: MQTT服务器端口;
    char mqttPort[17];
    //lancaigang260320: MQTT客户端ID;
    char clientId[17];
    //lancaigang260320: MQTT用户名;
    char userName[64];
    //lancaigang260320: MQTT密码;
    char password[64];
    //lancaigang260320: MQTT订阅主题;
    char subscribe_topic[64];
    //lancaigang260320: MQTT发布主题;
    char publish_topic[64];
    //lancaigang260320: 绑定用户名;
    char user[64];
    //lancaigang260320: 打印机名称;
    char printerName[64];
    //lancaigang260320: 绑定用户ID;
    char userId[16];
    //lancaigang260320: MQTT客户端句柄;
    MQTTClient client;
    //lancaigang260320: MQTT线程句柄;
    pthread_t mqtt_thread;
    //lancaigang260320: MQTT QoS级别;
    uint8_t qos;
    //lancaigang260320: MQTT操作互斥锁;
    pthread_mutex_t mqtt_lock;

    //lancaigang260320: 下载进度百分比;
    double progress;
} OTA_T;

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: write_callback
功能: CURL接收数据回调函数，将HTTP响应数据追加到缓冲区
参数:
  - contents : 接收到的数据指针
  - size     : 单个数据块大小
  - nmemb    : 数据块数量
  - userp    : 用户数据缓冲区指针
返回值: size_t - 实际处理的数据字节数
说明:
  主逻辑:
  1) 计算本次接收的总字节数
  2) 将数据追加到用户缓冲区
  3) 返回处理的字节数供CURL确认
*****************************************************************
*/
size_t write_callback(void *contents, size_t size, size_t nmemb, void *userp) {
    //lancaigang260320: 计算本次接收的总字节数;
    size_t total_size = size * nmemb;
    char *data = (char *)userp;
    //lancaigang260320: 将接收数据追加到缓冲区;
    strncat(data, (char *)contents, total_size);
    return total_size;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: flags_update
功能: 线程安全地更新状态标志位
参数:
  - lock  : 互斥锁指针，可为NULL
  - flags : 标志位变量指针
  - set   : 要设置的标志位
  - clear : 要清除的标志位
返回值: void
说明:
  主逻辑:
  1) 若提供互斥锁则加锁
  2) 设置指定的标志位
  3) 清除指定的标志位
  4) 若提供互斥锁则解锁
*****************************************************************
*/
void flags_update(pthread_mutex_t *lock, uint32_t *flags, uint32_t set, uint32_t clear)
{
    //lancaigang260320: 若提供互斥锁则加锁;
    if (lock) pthread_mutex_lock(lock);
    if (flags) {
        //lancaigang260320: 设置指定标志位;
        *flags |= set;
        //lancaigang260320: 清除指定标志位;
        *flags &= ~clear;
    }
    //lancaigang260320: 若提供互斥锁则解锁;
    if (lock) pthread_mutex_unlock(lock);
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: curl_get_func
功能: 执行HTTP GET请求并获取响应数据
参数:
  - url  : 请求的URL地址
  - recv : 接收响应数据的缓冲区
  - len  : 缓冲区大小
返回值: int - 0成功，非0失败(HTTP状态码或错误码)
说明:
  主逻辑:
  1) 初始化CURL句柄并配置选项
  2) 设置SSL选项和超时时间
  3) 设置Token认证头
  4) 执行请求并检查响应码
  5) 将响应数据复制到输出缓冲区
  6) 清理资源并返回结果
*****************************************************************
*/
int curl_get_func(char *url, char *recv, int len)
{
    printf("[DEBUG] Entering curl_get_func, url=%p, recv=%p, len=%d\n", (void*)url, (void*)recv, len);
    
    //lancaigang260320: URL参数校验;
    if (!url) {
        printf("[DEBUG] ERROR: url is NULL!\n");
        return -1;
    }
    printf("[DEBUG] url string: %s\n", url);

    CURL *curl;
    CURLcode res = CURLE_FAILED_INIT;
    int ret = 0;
    char response_data[4096] = {0};
    
    //lancaigang260320: 初始化CURL句柄;
    printf("[DEBUG] About to call curl_easy_init()\n");
    curl = curl_easy_init();
    if (!curl) {
        printf("[DEBUG] ERROR: curl_easy_init() returned NULL!\n");
        return -2;
    }
    printf("[DEBUG] curl_easy_init() succeeded.\n");

    //lancaigang260320: 配置HTTP GET请求选项;
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "GET");
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "https");
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    
    //lancaigang260320: 根据配置决定是否验证SSL证书;
    if (!CACERT_VERIFY) {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    }
#ifdef PRZ_BUILD
    if (CACERT_VERIFY) curl_easy_setopt(curl, CURLOPT_CAINFO, PRZ_CACERT);
#endif

    //lancaigang260320: 设置数据接收回调;
    printf("[DEBUG] Setting WRITEDATA to buffer at %p (size=4096)\n", (void*)response_data);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, response_data);

    //lancaigang260320: 设置Token认证头;
    struct curl_slist *headers = NULL;
#if (TOKEN_USE == 1)
    headers = prz_append_token_header(headers);
#endif
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

    //lancaigang260320: 执行HTTP请求;
    printf("[DEBUG] Calling curl_easy_perform()...\n");
    res = curl_easy_perform(curl);
    printf("[DEBUG] curl_easy_perform() returned: %d (%s)\n", res, curl_easy_strerror(res));

    //lancaigang260320: 检查请求结果;
    if (res != CURLE_OK) {
        fprintf(stderr, "[ %s ] curl_easy_perform() failed: %s\n", __func__, curl_easy_strerror(res));
        ret = 1;
    } else {
        //lancaigang260320: 获取HTTP响应码;
        long response_code = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
        printf("[DEBUG] HTTP Response Code: %ld\n", response_code);
        if (response_code == 200 || response_code == 201) {
            printf("Response data (first 200 chars): %.200s\n", response_data);
            size_t real_len = strlen(response_data);
            printf("[DEBUG] Actual response length: %zu bytes\n", real_len);
            if (real_len >= 4095) {
                printf("[WARNING] Response may be TRUNCATED! Buffer full.\n");
            }
        } else {
            if (url) printf("[ MQTT GET URL ] %s\n", url);
            printf("[ MQTT-%s:%d ] Request failed with response code: %ld\n", __func__, __LINE__, response_code);
            ret = (int)response_code;
        }
    }

    //lancaigang260320: 清理CURL资源;
    printf("[DEBUG] Cleaning up curl handle...\n");
    curl_easy_cleanup(curl);
    curl_slist_free_all(headers);

    //lancaigang260320: 复制响应数据到输出缓冲区;
    if (recv) {
        printf("[DEBUG] Copying response to recv (len=%d)\n", len);
        strncpy(recv, response_data, len);
        if (len > 0) recv[len - 1] = '\0';
    }

    printf("[DEBUG] curl_get_func returning %d\n", ret);
    return ret;
}
// int curl_get_func(char *url, char *recv, int len)
// {
//     CURL *curl;
//     CURLcode res;
//     int ret = 0;
//     char response_data[4096] = {0}; // 存储返回的数据
//     curl = curl_easy_init();
//     if(curl) {
//         curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "GET");
//         curl_easy_setopt(curl, CURLOPT_URL, url);
//         curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
//         curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "https");
//         // 设置超时
//         curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
//         if (!CACERT_VERIFY) {
//             curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
//             curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
//         }
// #ifdef PRZ_BUILD
//         if (CACERT_VERIFY) curl_easy_setopt(curl, CURLOPT_CAINFO, PRZ_CACERT); // 设置CA证书路径
// #endif
//         // 设置回调函数，用于接收返回的数据
//         curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
//         curl_easy_setopt(curl, CURLOPT_WRITEDATA, response_data);
    
//         struct curl_slist *headers = NULL;
//         // headers = curl_slist_append(headers, "Cookie: Cookie=;Cookie={{Cookie}}");
// #if (TOKEN_USE == 1)
//         headers = prz_append_token_header(headers);
// #endif
//         curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
//         res = curl_easy_perform(curl);
//     }
//     // 检查请求是否成功
//     if (res != CURLE_OK) {
//         fprintf(stderr, "[ %s ] curl_easy_perform() failed: %s\n", __func__, curl_easy_strerror(res));
//         ret = 1;
//     } else {
//         long response_code;
//         curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
//         if (response_code == 200 || response_code == 201) {
//             printf("Response data: %s\n", response_data); // 打印返回的数据
//         } else {
//             if (url) printf("[ MQTT GET URL ] %s\n", url);
//             printf("[ MQTT-%s:%d ] Request failed with response code: %ld\n", __func__, __LINE__, response_code);
//             ret = response_code;
//         }
//     }

//     curl_easy_cleanup(curl);
//     if (recv) strncpy(recv, response_data, len); // 将接收到的数据复制到recv中
//     return ret;
// }


/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: calculate_file_md5
功能: 计算文件的MD5哈希值并与预期值比较
参数:
  - filename : 要计算MD5的文件路径
  - hash     : 预期的MD5哈希值字符串
返回值: int - 0表示匹配成功，非0表示失败或不匹配
说明:
  主逻辑:
  1) 打开文件并初始化EVP_MD_CTX
  2) 分块读取文件内容并更新MD5
  3) 获取最终哈希值并转换为十六进制字符串
  4) 与预期哈希值比较返回结果
*****************************************************************
*/
int calculate_file_md5(const char *filename, const char *hash) {
    int ret = 0;
    //lancaigang260320: 以二进制模式打开文件;
    FILE *file = fopen(filename, "rb");
    unsigned char md5_str[EVP_MAX_MD_SIZE] = { 0 };
    unsigned char md5_hash[EVP_MAX_MD_SIZE] = { 0 };
    int digest_len = 0;
    if (!file) {
        ret = 1;
        goto cal_failed;
    }
    //lancaigang260320: 创建EVP_MD_CTX上下文;
    EVP_MD_CTX *mdctx = EVP_MD_CTX_new();
    if (mdctx == NULL) {
        ret = 2;
        goto cal_failed;
    }
    //lancaigang260320: 初始化MD5摘要计算;
    if (EVP_DigestInit_ex(mdctx, EVP_md5(), NULL) != 1) {
        ret = 3;
        goto cal_failed;
    }
    
    //lancaigang260320: 分块读取文件并更新摘要;
    unsigned char buffer[1024];
    int bytes_read;
    while ((bytes_read = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        if (EVP_DigestUpdate(mdctx, buffer, bytes_read) != 1) {
            ret = 4;
            goto cal_failed;
        }
    }
    
    //lancaigang260320: 获取最终MD5摘要;
    if (EVP_DigestFinal_ex(mdctx, md5_hash, &digest_len) != 1) {
        ret = 5;
        goto cal_failed;
    }

    //lancaigang260320: 将MD5转换为十六进制字符串;
    for (int i = 0; i < digest_len; i++) {
        sprintf(&md5_str[i * 2 + 0], "%x", md5_hash[i] >> 4);
        sprintf(&md5_str[i * 2 + 1], "%x", md5_hash[i] & 0x0F);
    }

    //lancaigang260320: 与预期哈希值比较;
    ret = strcmp(hash, md5_str);
cal_failed:
    if (file) fclose(file);
    if (mdctx) EVP_MD_CTX_free(mdctx);
    return ret;
}

//lancaigang260320: 外部TCP socket描述符;
extern int G_sock;
//lancaigang260320: 外部消息发送函数声明;
extern int send_message(int sock_fd, const char *message);  // lancaigang260320
//lancaigang260320: 当前下载进度百分比;
int G_progress;
//lancaigang260320: 下载进度状态标志;
extern int G_progress_states;

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: download_progress_callback
功能: CURL下载进度回调函数，更新进度并发送到主程序
参数:
  - clientp : OTA上下文指针
  - dltotal : 下载总字节数
  - dlnow   : 已下载字节数
  - ultotal : 上传总字节数(未使用)
  - ulnow   : 已上传字节数(未使用)
返回值: int - 0继续下载，1取消下载
说明:
  主逻辑:
  1) 检查停止下载标志
  2) 计算下载进度百分比
  3) 每增加2%发送一次进度通知
  4) 通过TCP socket发送JSON格式进度
*****************************************************************
*/
int download_progress_callback(void *clientp, curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow) {
    OTA_T *ota = (OTA_T *)clientp;
    if (!ota) return 0;
    //lancaigang260320: 检查停止下载标志;
    if (ota->flags & FLAGS_DOWNLOAD_STOP) {
        return 1;
    }
    int Lo_progress = 0;
    if (dltotal > 0.5) 
    {
        //lancaigang260320: 计算下载进度百分比;
        ota->progress = dlnow / (double)dltotal * 100.0;
        Lo_progress = dlnow / (double)dltotal * 100.0;

        //lancaigang260320: 每增加2%发送进度通知;
        if(G_progress + 2 < Lo_progress)
        {
            G_progress = Lo_progress;
            if(G_progress_states == 1)
            {
                //lancaigang260320: 构建JSON格式进度消息;
                char json_str[512];
                snprintf(json_str, sizeof(json_str), "{\"cmd\":\"ota_download_progress\",\"sender\":\"PhrozenOTA\",\"data\":{\"progress\":%d}}", Lo_progress);
                send_message(G_sock,json_str);
            }
        }

    }
    return 0;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: extract_last_version
功能: 从版本字符串中提取最后一个数字字段
参数:
  - version_string : 输入版本字符串(如"16.16.25183")
  - out_value      : 输出提取的整数值
返回值: int - 0成功，-1失败
说明:
  主逻辑:
  1) 输入参数校验
  2) 查找版本字符串中的两个点
  3) 验证最后一段是否为纯数字
  4) 使用strtoul转换并检查溢出
*****************************************************************
*/
int extract_last_version(const char *version_string, int *out_value)
{
    //lancaigang260320: 输入参数校验;
    if (!version_string || !out_value) {
        return -1;
    }

    size_t len = strlen(version_string);
    //lancaigang260320: 限制最大长度防止超长输入;
    if (len == 0 || len > 64) {
        return -1;
    }

    //lancaigang260320: 查找第一个点;
    const char *dot1 = strchr(version_string, '.');
    if (!dot1) return -1;

    //lancaigang260320: 查找第二个点;
    const char *dot2 = strchr(dot1 + 1, '.');
    if (!dot2) return -1;

    //lancaigang260320: 获取最后一段;
    const char *last_part = dot2 + 1;
    if (*last_part == '\0') return -1;

    //lancaigang260320: 检查长度是否合理;
    size_t num_len = strlen(last_part);
    if (num_len == 0 || num_len > 10) {
        return -1;
    }

    //lancaigang260320: 验证是否全为数字;
    for (const char *p = last_part; *p; p++) {
        if (!isdigit((unsigned char)*p)) {
            return -1;
        }
    }

    //lancaigang260320: 使用strtoul转换并检查溢出;
    char *endptr = NULL;
    errno = 0;
    unsigned long val = strtoul(last_part, &endptr, 10);

    if (errno == ERANGE || val > INT_MAX || endptr == last_part || *endptr != '\0') {
        return -1;
    }

    *out_value = (int)val;
    return 0;
}

//lancaigang260320: 提取的新版本号整数值;
int G_new_version = 0;
//lancaigang260320: 下载文件完整路径(全局);
char G_download_fullpath[256];

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: ota_download_package
功能: 下载OTA升级包并进行MD5校验
参数:
  - ctxt       : OTA上下文指针
  - md5_verify : 是否进行MD5校验(1=校验，0=不校验)
返回值: int - 0成功，非0失败
说明:
  主逻辑:
  1) 检查下载URL有效性
  2) 打开本地文件准备写入
  3) 初始化CURL并配置下载选项
  4) 设置进度回调函数
  5) 执行下载并处理停止请求
  6) 下载完成后进行MD5校验
*****************************************************************
*/
int ota_download_package(void *ctxt, int md5_verify)
{
    G_progress = 0;
    OTA_T *ota = (OTA_T *)ctxt;
    if (!ota) {
        return 1;
    }
    int ret = 2;
    //lancaigang260320: 检查下载URL有效性;
    if (strlen(ota->download_url) < 10) return ret;
    CURL *curl;
    CURLcode res;
    //lancaigang260320: 打开文件准备写入下载数据;
    FILE *fp = fopen(ota->download_fullpath, "wb");
    if (!fp) {
        fprintf(stderr, "Failed to open file for writing\n");
        ret = 1;
        goto download_failed;
    }
    //lancaigang260320: 初始化CURL句柄;
    curl = curl_easy_init();
    if (!curl) {
        fprintf(stderr, "Failed to initialize curl\n");
        ret = 1;
        goto download_failed;
    }
    //lancaigang260320: 配置CURL下载选项;
    curl_easy_setopt(curl, CURLOPT_URL, ota->download_url);
    if (!CACERT_VERIFY) {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    }
    //lancaigang260320: 设置HTTP头;
    struct curl_slist *headers = NULL;
    headers = curl_slist_append(headers, "Content-Type: application/json");
#if (TOKEN_USE == 1)
    headers = prz_append_token_header(headers);
#endif
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
#ifdef PRZ_BUILD
    if (CACERT_VERIFY) curl_easy_setopt(curl, CURLOPT_CAINFO, PRZ_CACERT);
#endif
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, fp);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);

    //lancaigang260320: 启用进度回调;
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, ota);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, download_progress_callback);

    //lancaigang260320: 设置下载中标志;
    flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_DOWNLOADING, 0);
    //lancaigang260320: 执行下载;
    res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        fprintf(stderr, "[ %s ] curl_easy_perform() failed: %s\n", __func__, curl_easy_strerror(res));
        //lancaigang260320: 处理用户取消下载;
        if (ota->flags & FLAGS_DOWNLOAD_STOP) {
            flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_DOWNLOAD_STOP);
            unlink(ota->download_fullpath);
        }
        ret = 1;
    } else {
        printf("Download completed successfully.\n");
        ret = 0;
    }
    //lancaigang260320: 清除下载中标志;
    flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_DOWNLOADING);
download_failed:
    if (fp)  fclose(fp);
    if (curl) curl_easy_cleanup(curl);

    //lancaigang260320: 进行MD5校验;
    if (ret == 0 && md5_verify) {
        if (!calculate_file_md5(ota->download_fullpath, ota->md5_hash)) {
            printf("[ prz-ota ] md5_verify successful \n");
        } else {
            printf("[ prz-ota ] md5_verify failed\n");
            ret = 1;
        }
    }

    return ret;
}

//lancaigang260320: 默认网络接口名称;
//lancaigang260325: 机台通过无线网络连接，使用wlan0接口获取本地IP;
#define ETH_NAME "wlan0"

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: utils_get_local_ip
功能: 获取本地网络接口的IP地址
参数: 无
返回值: char* - IP地址字符串(调用者负责释放)，失败返回NULL
说明:
  主逻辑:
  1) 创建socket用于ioctl调用
  2) 通过SIOCGIFADDR获取接口地址
  3) 检查IP地址有效性
  4) 转换为点分十进制字符串并返回
*****************************************************************
*/
char *utils_get_local_ip()
{
  int sock;
  struct sockaddr_in sin;
  struct ifreq ifr;

  //lancaigang260320: 创建socket;
  sock = socket(AF_INET, SOCK_DGRAM, 0);
  if (sock == -1)
  {
    perror("socket");
    return NULL;
  }

  //lancaigang260320: 设置网络接口名称;
  strncpy(ifr.ifr_name, ETH_NAME, IFNAMSIZ);
  ifr.ifr_name[IFNAMSIZ - 1] = '\0';

  //lancaigang260320: 获取接口地址;
  if (ioctl(sock, SIOCGIFADDR, &ifr) < 0)
  {
    perror("ioctl");
    close(sock);
    return NULL;
  }

  memcpy(&sin, &ifr.ifr_addr, sizeof(sin));

  //lancaigang260320: 检查IP地址有效性;
  if (sin.sin_addr.s_addr == INADDR_ANY)
  {
    fprintf(stderr, "IP address is not assigned on interface %s\n", ETH_NAME);
    close(sock);
    return NULL;
  }

  //lancaigang260320: 转换为字符串并复制;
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
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: ota_update_check
功能: 检查云端是否有新版本固件可用
参数:
  - ctxt : OTA上下文指针
返回值: int - 0有更新，-1无更新或失败，-2明确无更新
说明:
  主逻辑:
  1) 获取本地IP确认网络可用
  2) 构建版本检查URL(含设备参数)
  3) 执行HTTP GET获取版本信息JSON
  4) 解析响应获取下载URL、MD5、版本号等
  5) 更新全局变量存储新版本信息
*****************************************************************
*/
int ota_update_check(void *ctxt)
{
    //lancaigang260320: 获取本地IP确认网络可用;
    char *local_ip;
    local_ip = utils_get_local_ip();
    if (local_ip == NULL)
    {
        return -1;
    }


    OTA_T *ota = (OTA_T *)ctxt;
    cJSON *info = NULL;
    int   ret = 0;

    if (!ota) {
        printf("[ %s-ERR ] ota context is NULL, quit.\n", __func__);
        ret = -1;
        goto check_failed;
    }
    //lancaigang260320: 构建版本检查URL;
    char get_url[4096] = "";
    char recv_data[4096] = {0};
    char firmwareType[256] = "";
    char lan[256] = "";
    char machineId[256] = "";
    char machineType[256] = "";
    char machineType_trans[256] = "";
    char version[256] = "";
    char nestedPath[256] = "";
    //lancaigang260320: 组装URL参数;
    if (strlen(ota->firmwareType) > 0) sprintf(firmwareType, "firmwareType=%s&", ota->firmwareType);
    if (strlen(ota->lan) > 0) sprintf(lan, "lan=%s&", ota->lan);
    sprintf(machineId, "machineId=%s&", ota->sn);
    
    //lancaigang260320: 对机器型号进行URL编码;
    sprintf(machineType, "machineType=%s&", ota->machineType);
    int i, j;
    for (i = 0, j = 0; i < strlen(machineType); i++) {
        if (machineType[i] == ' ') {
            machineType_trans[j++] = '%';
            machineType_trans[j++] = '2';
            machineType_trans[j++] = '0';
        } else {
            machineType_trans[j++] = machineType[i];
        }
    }
    machineType_trans[j] = '\0';

    sprintf(version, "version=%s", ota->version);
    if (strlen(ota->nestedPath) > 0) sprintf(nestedPath, "&nestedPath=%s", ota->nestedPath);
    snprintf(get_url, sizeof(get_url), "%s%s%s%s%s%s%s", ota->get_url_head, firmwareType, lan, machineId, machineType_trans, version, nestedPath);
    printf("get_url: %s\n", get_url);
    //lancaigang260320: 执行HTTP GET请求;
    int respone_code = curl_get_func(get_url, recv_data, sizeof(recv_data));
    if (respone_code) {
        printf("[ %s-ERR ] HTTP-GET failed\n", __func__);
        ret = respone_code;
        goto check_failed;
    }
    printf("get_url1: %s\n", get_url);
    //lancaigang260320: 解析JSON响应;
    info = cJSON_Parse(recv_data);
    cJSON *data = cJSON_GetObjectItem(info, "data");
    if (data) {
        //lancaigang260320: 获取下载URL;
        cJSON *packageUrl = cJSON_GetObjectItem(data, "packageUrl");
        if (packageUrl) sprintf(ota->download_url, "%s", cJSON_GetStringValue(packageUrl));
        if (strrchr(ota->download_url, '/')) {
            sprintf(ota->filename, "%s", strrchr(ota->download_url, '/') + 1);
        }

        //lancaigang260320: 获取MD5哈希值;
        cJSON *packageHash = cJSON_GetObjectItem(data, "packageHash");
        if (packageHash) {
            snprintf(ota->download_fullpath, sizeof(ota->download_fullpath), "%s/%s", ota->download_dir, ota->filename);
            printf("download_fullpath: %s\n", ota->download_fullpath);
            memset(G_download_fullpath,0,256);
            sprintf(G_download_fullpath,"%s",ota->download_fullpath);
            printf("G_download_fullpath: %s\n", G_download_fullpath);
            sprintf(ota->md5_hash, "%s", cJSON_GetStringValue(packageHash));
            printf("packageHash: %s\n", ota->md5_hash);
        }

        //lancaigang260320: 获取升级策略;
        cJSON *updateStrategy = cJSON_GetObjectItem(data, "updateStrategy");
        if (updateStrategy) ota->update_strategy = cJSON_GetNumberValue(updateStrategy);

        //lancaigang260320: 获取新版本号;
        cJSON *version = cJSON_GetObjectItem(data, "version");
        if (version) {
            strncpy(ota->new_version, cJSON_GetStringValue(version), sizeof(ota->new_version) - 1);
            printf("version: %s\n", ota->new_version);
            extract_last_version(ota->new_version,&G_new_version);

        }
        //lancaigang260320: 检查是否有更新;
        cJSON *update = cJSON_GetObjectItem(data, "update");
        if (update && cJSON_IsFalse(update)) {
            //lancaigang260320: 无更新；返回0；
            //ret = -2;
            ret = 0;
        }
    } 
    else {
        printf("data not found\n");
        ret = -1;
    }
check_failed:
    if (info) cJSON_Delete(info);
    return ret;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: mqtt_get_bind_qrcode
功能: 生成设备绑定二维码JSON数据
参数:
  - ctxt       : OTA上下文指针
  - qrcode_msg : 输出二维码JSON字符串
  - len        : 缓冲区大小
返回值: void
说明:
  主逻辑:
  1) 创建JSON对象
  2) 添加kind、sn、supplierCode字段
  3) 格式化输出到缓冲区
*****************************************************************
*/
void mqtt_get_bind_qrcode(void *ctxt, char *qrcode_msg, int len)
{
    OTA_T *ota = (OTA_T*)ctxt;
    if (!ota || !qrcode_msg) return;
    //lancaigang260320: 创建JSON对象;
    cJSON *root = cJSON_CreateObject();
    cJSON *kind = cJSON_AddStringToObject(root, "kind", "bind");
    cJSON *data = cJSON_AddObjectToObject(root, "data");
    cJSON_AddStringToObject(data, "sn", ota->sn);
    cJSON_AddStringToObject(data, "supplierCode", ota->supplierCode);
    //lancaigang260320: 格式化输出;
    char *cjson_data = cJSON_Print(root);
    snprintf(qrcode_msg, len, "%s", cjson_data);
    free(cjson_data);
    cJSON_Delete(root);
    return;
}

// int ota_post(char *url, char *postdata, int postlen, char *recvdata, int recvlen)
// {
//     int  ret = 1;
//     CURL *curl = NULL;
//     CURLcode res;
//     char response_data[4096] = { 0 };
//     if (!url) return ret;
//     curl = curl_easy_init();
//     if(!curl) return ret;

//     curl_easy_setopt(curl, CURLOPT_URL, url);
//     curl_easy_setopt(curl, CURLOPT_POST, 1L);
//     curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "https");
//     struct curl_slist *headers = NULL;
//     headers = curl_slist_append(headers, "Content-Type: application/json");
// #if (TOKEN_USE == 1)
//     headers = prz_append_token_header(headers);
// #endif
//     curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
//     if (postdata) {
//         curl_easy_setopt(curl, CURLOPT_POSTFIELDS, postdata);
//         curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, postlen);
//     }
//     curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
//     curl_easy_setopt(curl, CURLOPT_WRITEDATA, response_data);
//     // 设置不验证ssl证书
//     if (!CACERT_VERIFY) {
//         curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
//         curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
//     }
// #ifdef PRZ_BUILD
//     if (CACERT_VERIFY) curl_easy_setopt(curl, CURLOPT_CAINFO, PRZ_CACERT); // 设置CA证书路径
// #endif
//     curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20);
//        // printf("curl: %s\n", curl);
//     res = curl_easy_perform(curl);
//     if(res != CURLE_OK) {
//         fprintf(stderr, "[ %s ] curl_easy_perform() failed: %s  -- %d \n", __func__, curl_easy_strerror(res),res);
//         ret = res;
//     } else {
//         curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &ret);
//         if (ret != 200 && ret != 201) {
//             if (postdata) {
//                 printf("[ MQTT ] post[%s]\n", postdata);
//             }
//             printf("[MQTT-%s:%d] Request failed with response code: %ld\n", __func__, __LINE__, ret);
//         } else ret = 0;
//     }
// post_failed:
//     if (curl) curl_easy_cleanup(curl);
//     if (recvdata) snprintf(recvdata, recvlen, "%s", response_data);
//     return ret;
// }

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: ota_post
功能: 执行HTTP POST请求发送JSON数据
参数:
  - surl     : 请求URL(参数未使用，使用固定URL)
  - postdata : POST数据
  - postlen  : POST数据长度
  - recvdata : 接收响应数据缓冲区
  - recvlen  : 响应缓冲区大小
返回值: int - 0成功，非0失败
说明:
  主逻辑:
  1) 初始化CURL并配置POST选项
  2) 设置JSON Content-Type头
  3) 配置SSL和超时选项
  4) 执行请求并检查响应码
  5) 清理资源并返回结果
*****************************************************************
*/
int ota_post(char *surl, char *postdata, int postlen, char *recvdata, int recvlen)
{
    int  ret = 1;
    CURL *curl = NULL;
    CURLcode res;
    char response_data[4096] = {0};
    //lancaigang260320: 固定设备注册URL;
    char *url = "https://devicedev.phrozen3d.info/prod-api/printer/public/device_register";
    if (!url) return ret;
    //lancaigang260320: 初始化CURL句柄;
    curl = curl_easy_init();
    if(!curl) return ret;

    //lancaigang260320: 配置POST请求选项;
    curl_easy_setopt(curl, CURLOPT_URL, url);
    printf("[DEBUG] Full URL: %s\n", url);

    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    //lancaigang260320: 设置HTTP头;
    struct curl_slist *headers = NULL;
    headers = curl_slist_append(headers, "Content-Type: application/json");
#if (TOKEN_USE == 1)
    headers = prz_append_token_header(headers);
#endif
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    //lancaigang260320: 设置POST数据;
    if (postdata) {
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, postdata);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, postlen);
    }
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, response_data);
    //lancaigang260320: 配置SSL选项;
    if (!CACERT_VERIFY) {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    }
#ifdef PRZ_BUILD
    if (CACERT_VERIFY) curl_easy_setopt(curl, CURLOPT_CAINFO, PRZ_CACERT);
#endif
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20);

    //lancaigang260320: 执行HTTP请求;
    res = curl_easy_perform(curl);
    if(res != CURLE_OK) {
        fprintf(stderr, "[ %s ] curl_easy_perform() failed: %s  -- %d \n", __func__, curl_easy_strerror(res),res);
        ret = res;
    } else {
        //lancaigang260320: 获取HTTP响应码;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &ret);
        if (ret != 200 && ret != 201) {
            if (postdata) {
                printf("[ MQTT ] post[%s]\n", postdata);
            }
        } else ret = 0;
    }

    //lancaigang260320: 清理资源;
    if(headers) curl_slist_free_all(headers);
    if (curl) curl_easy_cleanup(curl);
    if (recvdata) snprintf(recvdata, recvlen, "%s", response_data);
    return ret;
}



//lancaigang260320: CURL MIME填充宏，简化表单字段添加;
#define CURL_MIME_FILL(part, mime, key, value) { part = curl_mime_addpart(mime); curl_mime_name(part, key); curl_mime_data(part, value, CURL_ZERO_TERMINATED); }
//lancaigang260320: 图片上传API地址;
#define PHOTO_URL Phrozen_URL_HEAD"/prod-api/printer/public/device_image"

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: mqtt_photo_upload
功能: 上传打印过程图片到云端
参数:
  - ctxt       : OTA上下文指针
  - filepath   : 图片文件路径
  - recvdata   : 接收响应数据缓冲区
  - recvlen    : 响应缓冲区大小
  - starttime  : 打印开始时间
  - layer_cur  : 当前层数
  - layer_total: 总层数
返回值: int - 0成功，非0失败
说明:
  主逻辑:
  1) 初始化CURL MIME表单
  2) 添加图片文件和打印参数
  3) 执行POST上传请求
  4) 检查响应码并返回结果
*****************************************************************
*/
int mqtt_photo_upload(void *ctxt, char *filepath, char *recvdata, int recvlen, int starttime, int layer_cur, int layer_total)
{
    OTA_T *ota = (OTA_T *)ctxt;

    int  ret = 1;
    CURL *curl;
    CURLcode res;
    char response_data[4096] = { 0 };
    //lancaigang260320: 初始化CURL句柄;
    curl = curl_easy_init();
    if(!curl) return ret;

    //lancaigang260320: 提取文件名;
    char filename[128];
    if (strrchr(filepath, '/')) sprintf(filename, "%s", strrchr(filepath, '/') + 1);
    else sprintf(filename, "%s", filepath);

    //lancaigang260320: 初始化MIME表单;
    curl_mime *mime = curl_mime_init(curl);
    curl_mimepart *part = NULL;

    //lancaigang260320: 添加图片文件;
    part = curl_mime_addpart(mime);
    curl_mime_name(part, "file");
    curl_mime_filename(part, filename);
    curl_mime_type(part, "image/jpeg");
    curl_mime_filedata(part, filepath);

    //lancaigang260320: 添加设备和打印参数;
    CURL_MIME_FILL(part, mime, "sn", ota->sn);
    CURL_MIME_FILL(part, mime, "username", ota->userName);
    CURL_MIME_FILL(part, mime, "password", ota->password);
    CURL_MIME_FILL(part, mime, "Mode", "auto");
    char value[32] = "";
    sprintf(value, "%d", starttime);
    CURL_MIME_FILL(part, mime, "startTime", value);
    sprintf(value, "%d", layer_cur);
    CURL_MIME_FILL(part, mime, "currentLay", value);
    sprintf(value, "%d", layer_total);
    CURL_MIME_FILL(part, mime, "totalLays", value);
    getCurrentTime(value, sizeof(value));
    CURL_MIME_FILL(part, mime, "ts", value);
    CURL_MIME_FILL(part, mime, "format", "jpg");
    
    //lancaigang260320: 配置CURL选项;
    curl_easy_setopt(curl, CURLOPT_URL, PHOTO_URL);
    curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);
    curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "https");
    struct curl_slist *headers = NULL;
#if (TOKEN_USE == 1)
    headers = prz_append_token_header(headers);
#endif
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, response_data);
    //lancaigang260320: 配置SSL选项;
    if (!CACERT_VERIFY) {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    }
#ifdef PRZ_BUILD
    if (CACERT_VERIFY) curl_easy_setopt(curl, CURLOPT_CAINFO, PRZ_CACERT);
#endif
    //lancaigang260320: 执行上传请求;
    res = curl_easy_perform(curl);
    if(res != CURLE_OK) {
        fprintf(stderr, "[ %s ] curl_easy_perform() failed: %s\n", __func__, curl_easy_strerror(res));
    } else {
        //lancaigang260320: 检查响应码;
        int response_code = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
        if (response_code != 200 && response_code != 201) {
            ret = response_code;
        } else ret = 0;
    }
post_failed:
    //lancaigang260320: 清理资源;
    curl_mime_free(mime);
    curl_easy_cleanup(curl);
    if (recvdata) snprintf(recvdata, recvlen, "%s", response_data);
    return ret;
}

//lancaigang260320: 视频上传API地址;
#define VIDEO_URL Phrozen_URL_HEAD"/prod-api/printer/public/device_video"

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: mqtt_video_upload
功能: 上传打印延时视频到云端
参数:
  - ctxt     : OTA上下文指针
  - filepath : 视频文件路径
  - recvdata : 接收响应数据缓冲区
  - recvlen  : 响应缓冲区大小
  - printId  : 打印任务ID
返回值: int - 0成功，非0失败
说明:
  主逻辑:
  1) 初始化CURL MIME表单
  2) 根据文件扩展名设置MIME类型
  3) 添加视频文件和认证参数
  4) 执行POST上传请求
*****************************************************************
*/
int mqtt_video_upload(void *ctxt, char *filepath, char *recvdata, int recvlen, int printId)
{
    OTA_T *ota = (OTA_T *)ctxt;

    int  ret = 1;
    CURL *curl;
    CURLcode res;
    char response_data[4096] = { 0 };
    //lancaigang260320: 初始化CURL句柄;
    curl = curl_easy_init();
    if(!curl) return ret;

    //lancaigang260320: 提取文件名;
    char filename[128];
    if (strrchr(filepath, '/')) sprintf(filename, "%s", strrchr(filepath, '/') + 1);
    else sprintf(filename, "%s", filepath);

    //lancaigang260320: 初始化MIME表单;
    curl_mime *mime = curl_mime_init(curl);
    curl_mimepart *part = NULL;

    //lancaigang260320: 添加视频文件;
    part = curl_mime_addpart(mime);
    curl_mime_name(part, "file");
    curl_mime_filename(part, filename);
    //lancaigang260320: 根据扩展名设置MIME类型;
    if (strstr(filepath, "avi")) curl_mime_type(part, "video/x-msvideo");
    else curl_mime_type(part, "video/mp4");
    curl_mime_filedata(part, filepath);

    //lancaigang260320: 添加认证和打印参数;
    CURL_MIME_FILL(part, mime, "sn", ota->sn);
    CURL_MIME_FILL(part, mime, "username", ota->userName);
    CURL_MIME_FILL(part, mime, "password", ota->password);
    char value[32] = "";
    sprintf(value, "%d", printId);
    CURL_MIME_FILL(part, mime, "printId", value);

    //lancaigang260320: 配置CURL选项;
    curl_easy_setopt(curl, CURLOPT_URL, VIDEO_URL);
    curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);
    curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "https");
    struct curl_slist *headers = NULL;
#if (TOKEN_USE == 1)
    headers = prz_append_token_header(headers);
#endif
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, response_data);
    //lancaigang260320: 配置SSL选项;
    if (!CACERT_VERIFY) {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    }
#ifdef PRZ_BUILD
    if (CACERT_VERIFY) curl_easy_setopt(curl, CURLOPT_CAINFO, PRZ_CACERT);
#endif
    //lancaigang260320: 执行上传请求;
    res = curl_easy_perform(curl);
    if(res != CURLE_OK) {
        fprintf(stderr, "[ %s ] curl_easy_perform() failed: %s\n", __func__, curl_easy_strerror(res));
    } else {
        //lancaigang260320: 检查响应码;
        int response_code = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
        if (response_code != 200 && response_code != 201) {
        } else ret = 0;
    }
post_failed:
    //lancaigang260320: 清理资源;
    curl_mime_free(mime);
    curl_easy_cleanup(curl);
    if (recvdata) snprintf(recvdata, recvlen, "%s", response_data);
    return ret;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: mqtt_thread
功能: MQTT消息处理线程主函数
参数:
  - arg : OTA上下文指针
返回值: void* - NULL
说明:
  主逻辑:
  1) 等待绑定检查完成
  2) 设置查询标志位
  3) 循环检查MQTT连接状态
  4) 处理设备/绑定/打印机信息查询
  5) 连接断开时触发回调并退出
  6) 清理MQTT资源
*****************************************************************
*/
void *mqtt_thread(void *arg)
{
    OTA_T *ota = (OTA_T *)arg;
    //lancaigang260320: 防止重复启动线程;
    if (!ota || (ota->flags & FLAGS_THREAD_RUNNING)) return NULL;
    //lancaigang260320: 设置线程运行标志和绑定检查标志;
    flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_THREAD_RUNNING | FLAGS_MQTT_CHECKBIND, 0);
    
    //lancaigang260320: 等待绑定检查完成;
    int disconnect_cnt = 0;
    while (ota->flags & FLAGS_MQTT_CHECKBIND) {
        if (mqtt_http_checkBind(ota) == 0) flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_MQTT_CHECKBIND);
        else sleep(1);
    }
    printf("[ MQTT ] CheckBind finished\n");
    //lancaigang260320: 设置初始查询标志;
    flags_update(&ota->mqtt_lock, &ota->flags, (FLAGS_MQTT_DEVINFO_QUERY | FLAGS_MQTT_BINDINFO_QUERY | FLAGS_MQTT_PRINTERINFO_QUERY | FLAGS_MQTT_LOGIN), 0);

    char bind[256];

    //lancaigang260320: 主循环处理MQTT消息;
    while (!(ota->flags & FLAGS_EXIT)) {
        if (MQTTClient_isConnected(ota->client)) {
            //lancaigang260320: 发送设备信息;
            if (ota->flags & FLAGS_MQTT_DEVINFO_QUERY) {
                flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_MQTT_DEVINFO_QUERY);
                ota_mqtt_send_devinfo(ota);
            }
            //lancaigang260320: 发送绑定信息;
            if (ota->flags & FLAGS_MQTT_BINDINFO_QUERY) {
                flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_MQTT_BINDINFO_QUERY);
                ota_mqtt_send_bindinfo(ota);
            }
            //lancaigang260320: 查询打印机信息;
            if (ota->flags & FLAGS_MQTT_PRINTERINFO_QUERY) {
                flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_MQTT_PRINTERINFO_QUERY);
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_PRINTERINFO_QUERY, NULL);
            }
        } else {
            //lancaigang260320: MQTT连接断开;
            printf("[ MQTT ] mqtt not connect yet! try again\n");
            if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_MQTT_DISCONNECT, NULL);
            break;
        }
        usleep(200 * 1000);
    }
    //lancaigang260320: 清除登录标志;
    flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_MQTT_LOGIN);
    ota->flags &= ~FLAGS_MQTT_LOGIN;
    //lancaigang260320: 清理MQTT资源;
    MQTTClient_unsubscribe(ota->client, ota->subscribe_topic);
    MQTTClient_disconnect(ota->client, 1000);
    MQTTClient_destroy(&ota->client);
    ota->client = NULL;
    flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_THREAD_RUNNING);
    printf("[ MQTT ] thread exit\n");
    return NULL;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: mqtt_connect_lost
功能: MQTT连接丢失回调函数
参数:
  - context : OTA上下文指针
  - cause   : 断开原因字符串
返回值: void
说明:
  主逻辑:
  1) 打印断开原因
  2) 触发断开事件回调
  3) 设置退出标志
*****************************************************************
*/
void mqtt_connect_lost(void *context, char *cause)
{
    OTA_T *ota = (OTA_T *)context;
    printf("[ MQTT CONNECT LOST ] Connect Lost, cause: %s\n", cause);
    //lancaigang260320: 触发断开事件回调;
    if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_MQTT_DISCONNECT, NULL);
    //lancaigang260320: 设置退出标志;
    if (ota) flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_EXIT, 0);
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: mqtt_msg_recv
功能: MQTT消息接收回调函数，处理各种云端指令
参数:
  - ctxt      : OTA上下文指针
  - topic     : 消息主题
  - topic_len : 主题长度
  - message   : 消息内容
返回值: int - 1消息已处理，0消息未处理
说明:
  主逻辑:
  1) 解析JSON消息获取kind字段
  2) 根据kind分发处理不同类型消息
  3) bind: 处理设备绑定
  4) unbind: 处理设备解绑
  5) printer: 处理打印机控制指令
  6) 释放消息资源
*****************************************************************
*/
int mqtt_msg_recv(void *ctxt, char *topic, int topic_len, MQTTClient_message *message)
{
    OTA_T *ota = (OTA_T*)ctxt;
    //lancaigang260320: 提取消息内容;
    char msg[message->payloadlen + 1];
    memcpy(msg, message->payload, message->payloadlen);
    msg[message->payloadlen] = '\0';

    //lancaigang260320: 解析JSON消息;
    cJSON *root = cJSON_Parse(msg);
    char *cjson_data = cJSON_Print(root);
    printf("msg_recv:\n%s\n", cjson_data);
    //lancaigang260320: 检查消息格式有效性;
    if (!root || !cJSON_HasObjectItem(root, "kind")) {
        if (root) cJSON_Delete(root);
        MQTTClient_freeMessage(&message);
        MQTTClient_free(topic);
        free(cjson_data);
        return 0;
    }
    //lancaigang260320: 获取消息类型;
    cJSON *kind = cJSON_GetObjectItem(root, "kind");
    char *kind_str = cJSON_GetStringValue(kind);
    //lancaigang260320: 处理绑定消息;
    if (!strcmp(kind_str, "bind")) {
        flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_MQTT_BIND, 0);
        cJSON *data = cJSON_GetObjectItem(root, "data");
        cJSON *user = cJSON_GetObjectItem(data, "user");
        cJSON *sn = cJSON_GetObjectItem(data, "sn");
        cJSON *msg = cJSON_GetObjectItem(data, "msg");
        char *msg_str = cJSON_GetStringValue(msg);
        if (msg_str) {
            if (!strcmp(msg_str, "success") && !strcmp(ota->sn, cJSON_GetStringValue(sn))) {
                sprintf(ota->user, "%s", cJSON_GetStringValue(user));
                printf("[ SERVER ] bind success\n");
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_BIND_SUCCESS, NULL);
            } else if (!strcmp(msg_str, "alreadyBind")) {
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_BIND_ALREADY, NULL);
            }
        }
    //lancaigang260320: 处理解绑消息;
    } else if (!strcmp(kind_str, "unbind")) {
        cJSON *data = cJSON_GetObjectItem(root, "data");
        if (data) {
            cJSON *code = cJSON_GetObjectItem(data, "code");
            int code_val = 0;
            if (code) code_val = cJSON_GetNumberValue(code);
            if (code_val == 200) {
                flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_MQTT_BIND);
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_UNBIND, NULL);
                printf("[ SERVER ] unbind success\n");
            }
            if (!(ota->flags & FLAGS_MQTT_BIND)) {
            }
        }
    //lancaigang260320: 处理设备信息查询;
    } else if (!strcmp(kind_str, "devInfo")) {
        flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_MQTT_DEVINFO_QUERY, 0);
    //lancaigang260320: 处理绑定信息返回;
    } else if (!strcmp(kind_str, "bindInfo")) {
        cJSON *data = cJSON_GetObjectItem(root, "data");
        if (data) {
            cJSON *uid = cJSON_GetObjectItem(data, "uid");
            if (uid) {
                char *uid_str = cJSON_GetStringValue(uid);
                if (uid_str[0] != '0') {
                    flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_MQTT_BIND, 0);
                    cJSON *user = cJSON_GetObjectItem(data, "user");
                    cJSON *sn = cJSON_GetObjectItem(data, "sn");
                    if (strcmp(ota->sn, cJSON_GetStringValue(sn)) == 0) {
                        sprintf(ota->user, "%s", cJSON_GetStringValue(user));
                    }
                }
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_BINDINFO_GET, (void*)(intptr_t)(uid_str[0] != '0' ? 1 : 0));  // lancaigang260320
            } else {
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_BINDINFO_GET, (void*)(intptr_t)0);  // lancaigang260320
            }
        }
    //lancaigang260320: 处理打印机控制消息;
    } else if (!strcmp(kind_str, "printer")) {
        cJSON *data = cJSON_GetObjectItem(root, "data");
        if (data) {
            cJSON *ac = cJSON_GetObjectItem(data, "ac");
            char *ac_str;
            if (ac) ac_str = cJSON_GetStringValue(ac);
            //lancaigang260320: 停止打印;
            if (!strcmp(ac_str, "stop")) {
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_PRINT_STOP, NULL);
            //lancaigang260320: 查询打印状态;
            } else if (!strcmp(ac_str, "state")) {
                flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_MQTT_PRINTERINFO_QUERY, 0);
            //lancaigang260320: 拍照请求;
            } else if (!strcmp(ac_str, "image")) {
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_TAKE_PHOTO, NULL);
            //lancaigang260320: 开始串流;
            } else if (!strcmp(ac_str, "live")) {
                cJSON *udid = cJSON_GetObjectItem(data, "udid");
                /* if (udid) sprintf(ota->stream_udid, "%s", udid); */  // lancaigang260320
                if (udid) sprintf(ota->stream_udid, "%s", cJSON_GetStringValue(udid));  // lancaigang260320
                cJSON *region = cJSON_GetObjectItem(data, "region");
                /* if (region) sprintf(ota->stream_region, "%s", region); */  // lancaigang260320
                if (region) sprintf(ota->stream_region, "%s", cJSON_GetStringValue(region));  // lancaigang260320
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_LIVE_START, NULL);
                flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_LIVE_REQ, 0);
            //lancaigang260320: 停止串流;
            } else if (!strcmp(ac_str, "stopLive")) {
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_LIVE_STOP, NULL);
                flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_LIVE_STOP_REQ, FLAGS_LIVE_REQ);
            }
        }

    } else if (!strcmp(kind_str, "")) {

    }
    //lancaigang260320: 释放JSON和消息资源;
    cJSON_Delete(root);
    
	MQTTClient_freeMessage(&message);
	MQTTClient_free(topic);
    free(cjson_data);
    return 1;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: mqtt_msg_delivered
功能: MQTT消息投递完成回调函数
参数:
  - ctxt : OTA上下文指针
  - dt   : 投递令牌
返回值: void
说明:
  主逻辑:
  1) 更新OTA上下文中的投递令牌
*****************************************************************
*/
void mqtt_msg_delivered(void *ctxt, MQTTClient_deliveryToken dt)
{
    OTA_T *ota = (OTA_T*)ctxt;
    //lancaigang260320: 记录投递令牌;
    if (ota) ota->dt = dt;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: traceCb
功能: MQTT调试跟踪回调函数
参数:
  - level   : 跟踪级别
  - message : 跟踪消息
返回值: void
说明:
  主逻辑:
  1) 打印MQTT跟踪消息
*****************************************************************
*/
void traceCb(enum MQTTCLIENT_TRACE_LEVELS level, char* message)
{
    if (message) printf("[TRACE] message:%s\n", message);
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: mqtt_login
功能: 连接MQTT服务器并订阅消息主题
参数:
  - ctxt : OTA上下文指针
返回值: int - 0成功，非0失败
说明:
  主逻辑:
  1) 检查MQTT配置参数有效性
  2) 创建MQTT客户端
  3) 配置SSL/TLS选项
  4) 设置回调函数
  5) 连接服务器并订阅主题
  6) 创建MQTT处理线程
*****************************************************************
*/
int mqtt_login(void *ctxt)
{
    int ret = 0;
    OTA_T *ota = (OTA_T *)ctxt;
    if (!ota) return -1;
    //lancaigang260320: 检查MQTT配置参数;
    if (strlen(ota->userName) == 0 || strlen(ota->password) == 0 || strlen(ota->mqttIp) == 0 || strlen(ota->mqttPort) == 0)
    {
        return -2;
    } else if (ota->client) {
        return 0;
    }
    //lancaigang260320: 清除退出标志;
    flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_EXIT);
    MQTTClient_connectOptions connect_opt = MQTTClient_connectOptions_initializer;
    //lancaigang260320: 构建服务器URL;
    char server_url[300];
    sprintf(server_url, "ssl://%s:%s", ota->mqttIp, ota->mqttPort);
    sprintf(ota->subscribe_topic, "%s/%s", MQTT_SUBSCRIBE_TOPIC_PREFIX, ota->sn);
    sprintf(ota->publish_topic, "%s/%s", MQTT_PUBLISH_TOPIC_PREFIX, ota->sn);
    int rc = 0;
    int ch = 0;

    //lancaigang260320: 创建MQTT客户端;
    if ((rc = MQTTClient_create(&ota->client, server_url, ota->clientId, MQTTCLIENT_PERSISTENCE_NONE, NULL)) != MQTTCLIENT_SUCCESS) {
        ret = rc;
        goto login_failed;
    }
    //lancaigang260320: 配置连接选项;
    connect_opt.keepAliveInterval = 60;
    connect_opt.cleansession = 1;
    connect_opt.username = ota->userName;
    connect_opt.password = ota->password;
    //lancaigang260320: 配置SSL选项;
    MQTTClient_SSLOptions prz_ssl = MQTTClient_SSLOptions_initializer;
    prz_ssl.sslVersion = MQTT_SSL_VERSION_TLS_1_2;
    prz_ssl.enableServerCertAuth = 0;
    prz_ssl.verify = 0;
    connect_opt.ssl = &prz_ssl;

    //lancaigang260320: 设置回调函数;
    MQTTClient_setCallbacks(ota->client, ota, mqtt_connect_lost, mqtt_msg_recv, mqtt_msg_delivered);

    //lancaigang260320: 连接MQTT服务器;
    if ((rc = MQTTClient_connect(ota->client, &connect_opt)) != MQTTCLIENT_SUCCESS) {
        printf("[ MQTT ] Connect failed: %d\n", rc);
        MQTTClient_destroy(&ota->client);
        ret = 3;
        goto login_failed;
    }
    printf("[ MQTT ] Connected.\n");
    //lancaigang260320: 触发连接成功回调;
    if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_MQTT_CONNECT, NULL);

    //lancaigang260320: 订阅消息主题;
    MQTTClient_subscribe(ota->client, ota->subscribe_topic, MQTTREASONCODE_GRANTED_QOS_1);
    //lancaigang260320: 创建MQTT处理线程;
    pthread_create(&ota->mqtt_thread, NULL, mqtt_thread, ota);
login_failed:
    return ret;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: mqtt_unbind
功能: 发送设备解绑请求到云端
参数:
  - ctxt : OTA上下文指针
返回值: int - 无明确返回值
说明:
  主逻辑:
  1) 创建解绑JSON消息
  2) 添加kind、supplierCode、sn、ts字段
  3) 通过MQTT发布解绑消息
*****************************************************************
*/
int mqtt_unbind(void *ctxt)
{
    OTA_T *ota = (OTA_T *)ctxt;
    if (!ota) return -1;
    
    printf("unbind\n");
    //lancaigang260320: 创建解绑JSON消息;
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "kind", "unbind");
    cJSON_AddStringToObject(root, "supplierCode", ota->supplierCode);
    cJSON *data = cJSON_AddObjectToObject(root, "data");
    cJSON_AddStringToObject(data, "supplierCode", ota->supplierCode);
    cJSON_AddStringToObject(root, "sn", ota->sn);
    //lancaigang260320: 添加时间戳;
    char timestr[32];
    getCurrentTime(timestr, sizeof(timestr));
    cJSON_AddStringToObject(root, "ts", timestr);
    //lancaigang260320: 发布解绑消息;
    char *cjson_data = cJSON_Print(root);
    printf("unbind: \n%s\n", cjson_data);
    ota_mqtt_publish(ota, cjson_data);
    printf("unbind done\n");
    free(cjson_data);
    cJSON_Delete(root);
}

//lancaigang260320: 设备注册API地址;
#define REGISTER_URL Phrozen_URL_HEAD"/prod-api/printer/public/device_register"

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: ota_mqtt_register
功能: 向云端注册设备并获取MQTT连接信息
参数:
  - ctxt         : OTA上下文指针
  - sn           : 设备序列号
  - model        : 设备型号
  - supplierCode : 供应商代码
返回值: int - 0成功，非0失败
说明:
  主逻辑:
  1) 获取时间戳并计算RSA签名
  2) 构建注册JSON数据
  3) 执行HTTP POST注册请求
  4) 解析响应获取MQTT连接信息
  5) 存储mqttIp、mqttPort、userName、password等
*****************************************************************
*/
int ota_mqtt_register(void *ctxt, char *sn, char *model, char *supplierCode)
{
    OTA_T *ota = (OTA_T *)ctxt;
    if (!ota) return -1;
    int  ret = 0;
    char postdata[4096] = {0};
    char recvdata[4096] = {0};
    char sign[512] = {0};
    char timestamp[64] = "";

    //lancaigang260320: 获取当前时间戳;
    getCurrentTime(timestamp, sizeof(timestamp));
    sprintf(ota->sn, "%s", sn);
    sprintf(ota->model, "%s", model);
    sprintf(ota->supplierCode, "%s", supplierCode);

    //lancaigang260320: 计算RSA签名;
    prz_easy_rsa_sign(sn, model, supplierCode, timestamp, sign, sizeof(sign));

    //lancaigang260320: 构建注册JSON数据;
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "sn", sn);
    cJSON_AddStringToObject(json, "model", model);
    cJSON_AddStringToObject(json, "supplierCode", supplierCode);
    cJSON_AddStringToObject(json, "ts", timestamp);
    cJSON_AddStringToObject(json, "sig", sign);

    char *cjson_data = cJSON_Print(json);
    sprintf(postdata, "%s", cjson_data);
    printf("postdata: %s\n", postdata);
    //lancaigang260320: 执行注册请求;
    ret = ota_post(REGISTER_URL, postdata, strlen(postdata), recvdata, sizeof(recvdata));
    printf("recvdata: %s\n", recvdata);
    if (ret != 0) {
        free(cjson_data);
        cJSON_Delete(json);
        return ret;
    }
    free(cjson_data);
    cJSON_Delete(json);
    json = NULL;
    //lancaigang260320: 解析响应JSON;
     printf("recvdata: %s\n", recvdata);
    json = cJSON_Parse(recvdata);
    if (json) {
        cJSON *code = cJSON_GetObjectItem(json, "code");
        if (!code) {
            printf("don't have code\n");
            ret = -2;
            goto ota_register_failed;
        }
        int code_val = cJSON_GetNumberValue(code);
        if (code_val != 200) {
            ret = code_val;
        } else {
            ret = code_val;
            //lancaigang260320: 提取MQTT连接信息;
            cJSON *msg = cJSON_GetObjectItem(json, "msg");
            cJSON *data = cJSON_GetObjectItem(json, "data");
            cJSON *mqttIp = cJSON_GetObjectItem(data, "mqttIp");
            cJSON *mqttPort = cJSON_GetObjectItem(data, "mqttPort");
            cJSON *userName = cJSON_GetObjectItem(data, "userName");
            cJSON *clientId = cJSON_GetObjectItem(data, "clientId");
            cJSON *password = cJSON_GetObjectItem(data, "password");
            if (mqttIp) sprintf(ota->mqttIp, "%s", cJSON_GetStringValue(mqttIp));
            if (mqttPort) sprintf(ota->mqttPort, "%s", cJSON_GetStringValue(mqttPort));
            if (clientId) sprintf(ota->clientId, "%s", cJSON_GetStringValue(clientId));
            if (userName) sprintf(ota->userName, "%s", cJSON_GetStringValue(userName));
            if (password) sprintf(ota->password, "%s", cJSON_GetStringValue(password));
            ret = 0;
        }
    } else {
        ret = -2; 
        goto ota_register_failed;
    }


ota_register_failed:
    if (json) cJSON_Delete(json);
    return ret;
}

//lancaigang260320: 检查绑定状态API地址;
#define CHECKBIND_URL Phrozen_URL_HEAD"/prod-api/printer/public/checkBind"

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: mqtt_http_checkBind
功能: 通过HTTP检查设备绑定状态
参数:
  - ctxt : OTA上下文指针
返回值: int - 0成功，-1失败
说明:
  主逻辑:
  1) 构建检查绑定JSON请求
  2) 执行HTTP POST请求
  3) 解析响应获取绑定用户ID
  4) 根据响应码返回结果
*****************************************************************
*/
int mqtt_http_checkBind(void *ctxt)
{
    OTA_T *ota = (OTA_T *)ctxt;
    if (!ota) return -1;

    //lancaigang260320: 构建检查绑定JSON请求;
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "sn", ota->sn);
    cJSON_AddStringToObject(root, "password", ota->password);
    cJSON_AddStringToObject(root, "supplierCode", ota->supplierCode);
    
    char recvdata[512] = "";
    char *cjson_data = cJSON_Print(root);
    //lancaigang260320: 执行HTTP POST请求;
    ota_post(CHECKBIND_URL, cjson_data, strlen(cjson_data), recvdata, sizeof(recvdata));
    //lancaigang260320: 解析响应;
    cJSON *parse_root = cJSON_Parse(recvdata);
    int code = cJSON_GetNumberValue(cJSON_GetObjectItem(parse_root, "code"));
    cJSON *data = cJSON_GetObjectItem(parse_root, "data");
    //lancaigang260320: 获取绑定用户ID;
    if (cJSON_IsString(cJSON_GetObjectItem(data, "bindUserId"))) {
        char *bindUserId = cJSON_GetStringValue(cJSON_GetObjectItem(data, "bindUserId"));
        if (bindUserId && bindUserId[0] != '0') {
            sprintf(ota->userId, "%s", bindUserId);
        }
    }
    free(cjson_data);
    cJSON_Delete(parse_root);
    cJSON_Delete(root);

    return code == 200 ? 0 : -1;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: ota_mqtt_send_devinfo
功能: 通过MQTT发送设备信息到云端
参数:
  - ctxt : OTA上下文指针
返回值: void
说明:
  主逻辑:
  1) 获取当前时间戳
  2) 构建设备信息JSON
  3) 添加型号、硬件版本、软件版本、IP等字段
  4) 通过MQTT发布消息
*****************************************************************
*/
void ota_mqtt_send_devinfo(void *ctxt)
{
    OTA_T *ota = (OTA_T*)ctxt;
    if (!ota) return;

    //lancaigang260320: 获取时间戳;
    char timestamp_str[17];
    getCurrentTime(timestamp_str, sizeof(timestamp_str));
    //lancaigang260320: 构建设备信息JSON;
    cJSON *root = cJSON_CreateObject();
    cJSON *data = cJSON_AddObjectToObject(root, "data");
    cJSON_AddStringToObject(root, "kind", "devInfo");
    cJSON_AddStringToObject(root, "sn", ota->sn);
    cJSON_AddStringToObject(root, "uId", ota->clientId);
    cJSON_AddStringToObject(root, "ts", timestamp_str);
    cJSON_AddStringToObject(root, "supplierCode", ota->supplierCode);
    
    //lancaigang260320: 添加设备详细信息;
    cJSON_AddStringToObject(data, "model", ota->model);
    cJSON_AddStringToObject(data, "hardVersion", ota->hardware_version);
    cJSON_AddStringToObject(data, "softVersion", ota->version);
    cJSON_AddStringToObject(data, "wifi", ota->ip);
    cJSON_AddStringToObject(data, "screenSize", ota->disp_w_h);

    //lancaigang260320: 发布消息;
    char *cjson_data = cJSON_Print(root);
    ota_mqtt_publish(ota, cjson_data);
    free(cjson_data);
    cJSON_Delete(root);
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: ota_mqtt_send_bindinfo
功能: 通过MQTT请求获取设备绑定信息
参数:
  - ctxt : OTA上下文指针
返回值: void
说明:
  主逻辑:
  1) 获取当前时间戳
  2) 构建绑定信息查询JSON
  3) 通过MQTT发布查询请求
*****************************************************************
*/
void ota_mqtt_send_bindinfo(void *ctxt)
{
    OTA_T *ota = (OTA_T*)ctxt;
    if (!ota) return;

    //lancaigang260320: 获取时间戳;
    char timestamp_str[17];
    getCurrentTime(timestamp_str, sizeof(timestamp_str));
    //lancaigang260320: 构建绑定信息查询JSON;
    cJSON *root = cJSON_CreateObject();
    cJSON *data = cJSON_AddObjectToObject(root, "data");
    cJSON_AddStringToObject(root, "kind", "bindInfo");
    cJSON_AddStringToObject(root, "sn", ota->sn);
    cJSON_AddStringToObject(root, "ts", timestamp_str);
    cJSON_AddStringToObject(root, "supplierCode", ota->supplierCode);
    cJSON_AddStringToObject(data, "supplierCode", ota->supplierCode);

    //lancaigang260320: 发布查询请求;
    char *cjson_data = cJSON_Print(root);
    ota_mqtt_publish(ota, cjson_data);
    free(cjson_data);
    cJSON_Delete(root);
}

//lancaigang260320: 打印机状态码对应的字符串数组;
const char state_str[STATE_MAX][32] = {
    [ STATE_IDLE  ] = "idle",
    [ STATE_PRINT ] = "print",
    [ STATE_PAUSE ] = "pause",
    [ STATE_STOP  ] = "stop",
    [ STATE_CANCEL] = "cancel",
    [ STATE_DONE  ] = "done",
    [ STATE_ERROR ] = "error",
    [ STATE_FOREIGNOBJECT_DETECT  ] = "foreignObjectDetect",
    [ STATE_HIGHFAILURE_DETECT    ] = "highFailureDetect",
    [ STATE_RESIN_CONTAINER_FULL  ] = "resinContainerFull",
    [ STATE_RESIN_CONTAINER_EMPTY ] = "resinContainerEmpty",
};

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: ota_mqtt_send_printerinfo
功能: 通过MQTT发送打印机状态信息
参数:
  - ctxt          : OTA上下文指针
  - state         : 打印状态码
  - file_printing : 当前打印文件名
  - layer_cur     : 当前层数
  - layer_num     : 总层数
  - time_use      : 已用时间
  - time_total    : 总时间
  - time_start    : 开始时间
  - print_id      : 打印任务ID
返回值: int - MQTT发布返回值
说明:
  主逻辑:
  1) 获取时间戳并构建打印机信息JSON
  2) 添加状态、文件名、层数、时间等字段
  3) 打印完成时添加printId
  4) 通过MQTT发布状态信息
*****************************************************************
*/
int ota_mqtt_send_printerinfo(void *ctxt, state_code_t state, char *file_printing, int layer_cur, int layer_num, int time_use, int time_total, int time_start, int print_id)
{
    OTA_T *ota = (OTA_T*)ctxt;
    if (!ota) return -1;

    //lancaigang260320: 获取时间戳;
    char timestamp_str[17];
    getCurrentTime(timestamp_str, sizeof(timestamp_str));
    //lancaigang260320: 构建打印机信息JSON;
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "kind", "printer");
    cJSON_AddStringToObject(root, "supplierCode", ota->supplierCode);
    cJSON *data = cJSON_AddObjectToObject(root, "data");
    cJSON_AddStringToObject(data, "ac", "printInfo");
    cJSON_AddStringToObject(data, "state", state_str[state % STATE_MAX]);
    cJSON_AddStringToObject(data, "exception", "0");
    
    //lancaigang260320: 添加打印进度数据;
    cJSON *printdata = cJSON_AddObjectToObject(data, "printData");
    cJSON_AddStringToObject(printdata, "file", file_printing);
    cJSON_AddStringToObject(printdata, "name", ota->printerName);
    cJSON *progData = cJSON_AddObjectToObject(printdata, "progData");
    cJSON_AddNumberToObject(progData, "currentNum", layer_cur);
    cJSON_AddNumberToObject(progData, "totalNum", layer_num);
    cJSON_AddNumberToObject(progData, "currentTime", time_use);
    cJSON_AddNumberToObject(progData, "totalTime", time_total);
    cJSON_AddNumberToObject(progData, "startTime", time_start);
    //lancaigang260320: 打印完成时添加printId;
    if (state == STATE_DONE) {
        char id[32] = "";
        sprintf(id, "%d", print_id);
        cJSON_AddStringToObject(progData, "printId", id);
    }
    cJSON_AddStringToObject(root, "sn", ota->sn);
    cJSON_AddStringToObject(root, "ts", timestamp_str);
    cJSON_AddStringToObject(root, "uId", ota->clientId);

    //lancaigang260320: 发布状态信息;
    char *cjson_data = cJSON_Print(root);
    int ret = ota_mqtt_publish(ota, cjson_data);
    free(cjson_data);
    cJSON_Delete(root);
    return ret;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: ota_mqtt_publish
功能: 通过MQTT发布消息到云端
参数:
  - ctxt : OTA上下文指针
  - msg  : 要发布的消息字符串
返回值: int - MQTT发布返回值，-1表示参数错误
说明:
  主逻辑:
  1) 检查参数和连接状态
  2) 初始化MQTT消息结构
  3) 设置QoS级别和消息内容
  4) 调用MQTTClient_publishMessage发布
*****************************************************************
*/
int ota_mqtt_publish(void *ctxt, char *msg)
{
    OTA_T *ota = (OTA_T*)ctxt;
    //lancaigang260320: 检查参数和连接状态;
    if (!ota || !msg || !MQTTClient_isConnected(ota->client)) return -1;

    //lancaigang260320: 初始化MQTT消息;
    MQTTClient_message pubmsg = MQTTClient_message_initializer;
    MQTTClient_deliveryToken token;

    pubmsg.qos = ota->qos;
    pubmsg.retained = 0;
    pubmsg.payload = msg;
    pubmsg.payloadlen = strlen(msg);

    //lancaigang260320: 发布消息;
    int rc = 0;
    rc = MQTTClient_publishMessage(ota->client, ota->publish_topic, &pubmsg, &token);
    return rc;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: ota_init
功能: 初始化OTA上下文并配置基本参数
参数:
  - sn          : 设备序列号
  - machineType : 机器型号
  - version     : 当前版本号
  - cbctxt      : 回调上下文
  - callback    : 事件回调函数
返回值: void* - OTA上下文指针，失败返回NULL
说明:
  主逻辑:
  1) 分配并清零OTA_T结构体
  2) 设置URL头和下载目录
  3) 存储sn、machineType、version
  4) 初始化MQTT互斥锁
  5) 触发参数获取回调
*****************************************************************
*/
void *ota_init(char* sn, char* machineType, char *version, void *cbctxt, OTA_CALLBACK_T callback)
{
    //lancaigang260320: 分配OTA上下文内存;
    OTA_T *ota = malloc(sizeof(OTA_T));
    if (!ota) {
        printf("malloc failed\n");
        return NULL;
    }
    memset(ota, 0, sizeof(OTA_T));
    //lancaigang260320: 设置URL头;
    sprintf(ota->get_url_head, Phrozen_OTA_URL_HEAD);
    
    //lancaigang260320: 存储设备序列号;
    if (sn) strncpy(ota->sn, sn, sizeof(ota->sn) - 1);
    else {
        printf("[ %s-ERR ] machineId needed, quit.\n", __func__);
        free(ota);
        return NULL;
    }
    //lancaigang260320: 存储机器型号;
    if (machineType) strncpy(ota->machineType, machineType, sizeof(ota->machineType) - 1);
    else {
        printf("[ %s-ERR ] machineType needed, quit.\n", __func__);
        free(ota);
        return NULL;
    }
    //lancaigang260320: 存储版本号;
    if (version) strncpy(ota->version, version, sizeof(ota->version) - 1);
    else {
        printf("[ %s-ERR ] version needed, quit.\n", __func__);
        free(ota);
        return NULL;
    }

    //lancaigang260320: 设置下载目录;
    sprintf(ota->download_dir, DOWNLOAD_PATH);

    //lancaigang260320: 初始化MQTT QoS和互斥锁;
    ota->qos = MQTTREASONCODE_GRANTED_QOS_1;
    pthread_mutex_init(&ota->mqtt_lock, NULL);

    //lancaigang260320: 触发参数获取回调;
    if (callback) {
        ota->cb = callback;
        ota->cb(ota, ota->cbctxt, EVENT_PARAM_GET, NULL);
    }
    if (cbctxt) ota->cbctxt;
    return ota;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: ota_exit
功能: 释放OTA上下文资源并清理
参数:
  - ctxt : OTA上下文指针
返回值: void
说明:
  主逻辑:
  1) 设置退出标志
  2) 等待MQTT线程结束
  3) 销毁互斥锁
  4) 释放OTA上下文内存
*****************************************************************
*/
void ota_exit(void *ctxt)
{
    OTA_T *ota = (OTA_T*)ctxt;
    if (!ota) return;
    //lancaigang260320: 设置退出标志;
    pthread_mutex_lock(&ota->mqtt_lock);
    flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_EXIT, 0);
    pthread_mutex_unlock(&ota->mqtt_lock);
    //lancaigang260320: 等待MQTT线程结束;
    if (ota->mqtt_thread) {
        pthread_join(ota->mqtt_thread, NULL);
        printf("mqtt thread joined\n");
    }
    //lancaigang260320: 销毁互斥锁并释放内存;
    pthread_mutex_destroy(&ota->mqtt_lock);
    free(ota);
    printf("[ OTA EXIT ] done\n");
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: ota_opt_set
功能: 设置OTA配置选项
参数:
  - ctxt : OTA上下文指针
  - opt  : 选项名称字符串
  - val  : 选项值
返回值: int - 0成功，-1失败
说明:
  主逻辑:
  1) 检查上下文有效性
  2) 根据选项名称匹配对应字段
  3) 将值复制到OTA上下文相应字段
  4) 支持的选项包括固件类型、语言、设备信息、MQTT配置等
*****************************************************************
*/
int ota_opt_set(void *ctxt, char *opt, void *val)
{
    OTA_T *ota = (OTA_T *)ctxt;
    if (!ota) return -1;

    int ret = 0;
    //lancaigang260320: 根据选项名设置对应字段;
    if (!strcmp(opt, OTA_FIRMWARE_TYPE)) {
        if (val) strncpy(ota->firmwareType, val, sizeof(ota->firmwareType) - 1);
    } else if (!strcmp(opt, OTA_LAN)) {
        if (val) strncpy(ota->lan, val, sizeof(ota->lan) - 1);
    } else if (!strcmp(opt, OTA_MACHINE_TYPE)) {
        if (val) strncpy(ota->machineType, val, sizeof(ota->machineType) - 1);
    } else if (!strcmp(opt, OTA_VERSION)) {
        if (val) strncpy(ota->version, val, sizeof(ota->version) - 1);
    } else if (!strcmp(opt, OTA_NESTED_PATH)) {
        if (val) strncpy(ota->nestedPath, val, sizeof(ota->nestedPath) - 1);
    } else if (!strcmp(opt, OTA_DOWNLOAD_DIR)) {
        if (val) strncpy(ota->download_dir, val, sizeof(ota->download_dir) - 1);
    } else if (!strcmp(opt, OTA_GET_URL_HEAD)) {
        if (val) strncpy(ota->get_url_head, val, sizeof(ota->get_url_head) - 1);
    } else if (!strcmp(opt, OTA_DOWNLOAD_STOP)) {
        //lancaigang260320: 设置停止下载标志;
        if (val && ota->flags & FLAGS_DOWNLOADING) flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_DOWNLOAD_STOP, 0);
    } else if (!strcmp(opt, OTA_DEVICE_SN)) {
        if (val) sprintf(ota->sn, "%s", (char*)val);
    } else if (!strcmp(opt, OTA_DEVICE_MODEL)) {
        if (val) sprintf(ota->model, "%s", (char*)val);
    } else if (!strcmp(opt, OTA_DEVICE_SUPPLIER)) {
        if (val) sprintf(ota->supplierCode, "%s", (char*)val);
    } else if (!strcmp(opt, OTA_DISP_AREA_WH)) {
        if (val) sprintf(ota->disp_w_h, "%s", (char*)val);
    } else if (!strcmp(opt, OTA_PRINTER_NAME)) {
        if (val) sprintf(ota->printerName, "%s", (char*)val);
    } else if (!strcmp(opt, OTA_USERNAME)) {
        if (val) sprintf(ota->userName, "%s", (char*)val);
    } else if (!strcmp(opt, OTA_PASSWORD)) {
        if (val) sprintf(ota->password, "%s", (char*)val);
    } else if (!strcmp(opt, OTA_MQTT_IP)) {
        if (val) sprintf(ota->mqttIp, "%s", (char*)val);
    } else if (!strcmp(opt, OTA_MQTT_PORT)) {
        if (val) sprintf(ota->mqttPort, "%s", (char*)val);
    } else if (!strcmp(opt, OTA_LOCAL_IP)) {
        if (val) snprintf(ota->ip, sizeof(ota->ip),"%s", (char*)val);
    } else ret = -1;
    return ret;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: ota_opt_get
功能: 获取OTA配置选项值
参数:
  - ctxt : OTA上下文指针
  - opt  : 选项名称字符串
返回值: long - 选项值(数值或指针转long)，-1失败
说明:
  主逻辑:
  1) 检查上下文有效性
  2) 根据选项名称匹配对应字段
  3) 返回字段值(字符串返回指针，数值直接返回)
  4) 支持获取进度、版本信息、MQTT配置等
*****************************************************************
*/
long ota_opt_get(void *ctxt, char *opt)
{
    OTA_T *ota = (OTA_T *)ctxt;
    if (!ota) return -1;

    int ret = 0;
    //lancaigang260320: 根据选项名返回对应值;
    if (strcmp(opt, OTA_PROGRESS) == 0) {
        return ota->progress;
    } else if (strcmp(opt, OTA_FIRMWARE_TYPE) == 0) {
        return (long)ota->firmwareType;
    } else if (strcmp(opt, OTA_LAN) == 0) {
        return (long)ota->lan;
    } else if (strcmp(opt, OTA_MACHINE_TYPE) == 0) {
        return (long)ota->machineType;
    } else if (strcmp(opt, OTA_VERSION) == 0) {
        return (long)ota->version;
    } else if (strcmp(opt, OTA_NESTED_PATH) == 0) {
        return (long)ota->nestedPath;
    } else if (strcmp(opt, OTA_DOWNLOAD_DIR) == 0) {
        return (long)ota->download_dir;
    } else if (strcmp(opt, OTA_GET_URL_HEAD) == 0) {
        return (long)ota->get_url_head;
    } else if (strcmp(opt, OTA_DOWNLOAD_URL) == 0) {
        return (long)ota->download_url;
    } else if (strcmp(opt, OTA_MD5_HASH) == 0) {
        return (long)ota->md5_hash;
    } else if (strcmp(opt, OTA_DOWNLOAD_FULLPATH) == 0) {
        return (long)ota->download_fullpath;
    } else if (strcmp(opt, OTA_UPDATE_STRATEGY) == 0) {
        return ota->update_strategy;
    } else if (strcmp(opt, OTA_NEW_VERSION) == 0) {
        return (long)ota->new_version;
    } else if (!strcmp(opt, OTA_DEVICE_SN)) {
        return (long)ota->sn;
    } else if (!strcmp(opt, OTA_MQTT_USER)) {
        return (long)ota->user;
    } else if (!strcmp(opt, OTA_USERNAME)) {
        return (long)ota->userName;
    } else if (!strcmp(opt, OTA_PASSWORD)) {
        return (long)ota->password;
    } else if (!strcmp(opt, OTA_MQTT_IP)) {
        return (long)ota->mqttIp;
    } else if (!strcmp(opt, OTA_MQTT_PORT)) {
        return (long)ota->mqttPort;
    } else if (!strcmp(opt, OTA_MQTT_CONNECT)) {
        //lancaigang260320: 检查MQTT连接状态;
        if (ota->client && MQTTClient_isConnected(ota->client)) ret = 1;
        else ret = 0;
    }
    return ret;
}

//lancaigang260320: RSA私钥PEM格式字符串(用于设备注册签名);
/* The device signing key is provisioned on the printer at runtime (see prz_private_key_pem). */


/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: convert_base64
功能: 将二进制数据转换为Base64编码字符串
参数:
  - src      : 源数据缓冲区
  - src_len  : 源数据长度
  - dest     : 目标Base64字符串缓冲区
  - dest_len : 目标缓冲区大小
返回值: void
说明:
  主逻辑:
  1) 创建Base64 BIO链
  2) 设置不添加换行符标志
  3) 写入数据并刷新
  4) 获取Base64结果并复制到目标
  5) 释放BIO资源
*****************************************************************
*/
void convert_base64(char *src, int src_len, char *dest, int dest_len)
{
    if (!dest) return;
    //lancaigang260320: 创建Base64 BIO链;
    BIO *b64 = BIO_new(BIO_f_base64());
    BIO *mem = BIO_new(BIO_s_mem());
    //lancaigang260320: 设置不添加换行符;
    BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL);
    b64 = BIO_push(b64, mem);
    //lancaigang260320: 写入数据并刷新;
    BIO_write(b64, src, src_len);
    BIO_flush(b64);
    //lancaigang260320: 获取Base64结果;
    char *base64_sig;
    long base64_len = BIO_get_mem_data(mem, &base64_sig);
    snprintf(dest, dest_len, "%.*s", (int)base64_len, base64_sig);
    //lancaigang260320: 释放BIO资源;
    BIO_free(b64);
    BIO_free(mem);
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: ReadPrivateKeyFromString
功能: 从PEM格式字符串读取RSA私钥
参数:
  - p_KeyString : PEM格式私钥字符串
返回值: RSA* - RSA私钥结构指针，失败返回NULL
说明:
  主逻辑:
  1) 从字符串创建内存BIO
  2) 调用PEM_read_bio_RSAPrivateKey解析
  3) 失败时打印OpenSSL错误
  4) 释放BIO并返回RSA指针
*****************************************************************
*/
RSA* ReadPrivateKeyFromString(char *p_KeyString)
{
    RSA *priRsa = NULL;
    //lancaigang260320: 从字符串创建内存BIO;
    BIO *bio = BIO_new_mem_buf(p_KeyString, -1);
    if (bio == NULL) {
        return NULL;
    }

    //lancaigang260320: 读取RSA私钥;
    priRsa = PEM_read_bio_RSAPrivateKey(bio, &priRsa, NULL, NULL);
    if (priRsa == NULL) {
        ERR_print_errors_fp(stderr);
        BIO_free_all(bio);
        return NULL;
    }

    BIO_free_all(bio);

    return priRsa;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: load_private_key
功能: 从PEM格式字符串加载EVP_PKEY私钥
参数:
  - pem_key : PEM格式私钥字符串
返回值: EVP_PKEY* - EVP私钥结构指针，失败返回NULL
说明:
  主逻辑:
  1) 从字符串创建内存BIO
  2) 调用PEM_read_bio_PrivateKey解析
  3) 失败时打印OpenSSL错误
*****************************************************************
*/
EVP_PKEY* load_private_key(const char* pem_key) {
    //lancaigang260320: 从字符串创建内存BIO;
    BIO* bio = BIO_new_mem_buf(pem_key, -1);
    if (!bio) {
        fprintf(stderr, "BIO_new_mem_buf failed\n");
        return NULL;
    }

    //lancaigang260320: 读取EVP私钥;
    EVP_PKEY* pkey = PEM_read_bio_PrivateKey(bio, NULL, NULL, NULL);
    BIO_free(bio);
    if (!pkey) {
        fprintf(stderr, "PEM_read_bio_PrivateKey failed:\n");
        ERR_print_errors_fp(stderr);
    }
    return pkey;
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: getCurrentTime
功能: 获取当前Unix时间戳字符串
参数:
  - time_str : 输出时间戳字符串缓冲区
  - len      : 缓冲区大小
返回值: void
说明:
  主逻辑:
  1) 调用time()获取当前时间
  2) 格式化为字符串输出
*****************************************************************
*/
void getCurrentTime(char *time_str, int len)
{
    //lancaigang260320: 获取当前时间并格式化;
    time_t now = time(NULL);
    snprintf(time_str, len, "%ld", now);
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: prz_easy_rsa_sign
功能: 使用RSA私钥对设备信息进行SHA256签名
参数:
  - sn           : 设备序列号
  - model        : 设备型号
  - supplierCode : 供应商代码
  - timestamp    : 时间戳字符串
  - result       : 输出Base64签名结果
  - len          : 结果缓冲区大小
返回值: void
说明:
  主逻辑:
  1) 拼接签名原文(sn+model+supplierCode+timestamp)
  2) 计算SHA256哈希值
  3) 使用RSA私钥对哈希值签名
  4) 将签名结果转换为Base64格式
*****************************************************************
*/
void prz_easy_rsa_sign(char *sn, char *model, char * supplierCode, char *timestamp, char *result, int len)
{
    char str[1024];
    unsigned int sig_len = 512;
    unsigned char sign[512];
    char sign_base64[4096] = {0};
    unsigned char hash[SHA256_DIGEST_LENGTH] = {0};

    //lancaigang260320: 拼接签名原文;
    sprintf(str, "%s%s%s%s", sn, model, supplierCode, timestamp);
    //lancaigang260320: 计算SHA256哈希;
    SHA256(str, strlen(str), hash);
    //lancaigang260320: 读取RSA私钥;
    RSA *rsa = (prz_private_key_pem() ? ReadPrivateKeyFromString((char*)prz_private_key_pem()) : NULL);
    if (!rsa) {
        ERR_print_errors_fp(stderr);
        return;
    }
    //lancaigang260320: 执行RSA签名;
    if (RSA_sign(NID_sha256, hash, SHA256_DIGEST_LENGTH, sign, &sig_len, rsa) != 1) {
        printf("RSA_sign failed\n");
        ERR_print_errors_fp(stderr);
        RSA_free(rsa);
        return;
    }
    //lancaigang260320: 转换为Base64格式;
    convert_base64(sign, sig_len < sizeof(sign) ? sig_len : sizeof(sign), sign_base64, sizeof(sign_base64));
    if (result) snprintf(result, len, "%s", sign_base64);

    RSA_free(rsa);
}

/*
*****************************************************************
作者: lancaigang260320
文件: ota.c
函数: PRZ_rsa_sign
功能: 使用OpenSSL新版EVP接口进行RSA签名(备用实现)
参数:
  - sn           : 设备序列号
  - model        : 设备型号
  - supplierCode : 供应商代码
  - result       : 输出签名结果
  - len          : 结果缓冲区大小
返回值: int - 0成功，1失败
说明:
  主逻辑:
  1) 获取时间戳并拼接签名原文
  2) 计算SHA256哈希
  3) 使用EVP_DigestSign进行签名
  4) 转换为Base64并构建JSON
  注意: 此实现结果与RSA_sign不一致，仅作备用参考
*****************************************************************
*/
int PRZ_rsa_sign(char *sn, char *model, char * supplierCode, char *result, int len)
{
    char data[4096] = "";
    char postbody[4096] = "";
    char str[1024];
    unsigned char hash[SHA256_DIGEST_LENGTH] = {0};
    char time_str[32];
    //lancaigang260320: 获取时间戳;
    getCurrentTime(time_str, sizeof(time_str));
    //lancaigang260320: 拼接签名原文并计算SHA256;
    sprintf(str, "%s%s%s%s", sn, model, supplierCode, time_str);
    SHA256(str, strlen(str), hash);
    //lancaigang260320: 创建EVP_MD_CTX;
    EVP_MD_CTX *md_ctx = EVP_MD_CTX_new();
    if (!md_ctx) { return 1; }
    //lancaigang260320: 加载私钥;
    EVP_PKEY *privKey = (prz_private_key_pem() ? load_private_key((char*)prz_private_key_pem()) : NULL);
    if (privKey == NULL) {
        printf("load_private_key failed\n");
        ERR_print_errors_fp(stderr);
        EVP_MD_CTX_free(md_ctx);
        return 1;
    }
    //lancaigang260320: 初始化签名操作;
    EVP_PKEY_CTX *keyctx = NULL;
    if (EVP_DigestSignInit(md_ctx, NULL, EVP_sha256(), NULL, privKey) != 1) {
        printf("EVP_DigestSignInit failed\n");
        ERR_print_errors_fp(stderr);
        EVP_MD_CTX_free(md_ctx);
        EVP_PKEY_free(privKey);
        return 1;
    }
    
    //lancaigang260320: 获取签名长度并执行签名;
    size_t sig_len = 0;
    EVP_DigestSign(md_ctx, NULL, &sig_len, hash, SHA256_DIGEST_LENGTH);
    unsigned char sign[sig_len+1];
    printf("\nsig_len:%ld\n",sig_len);
    memset(sign, 0, sizeof(sign));
    if (EVP_DigestSign(md_ctx, sign, &sig_len, hash, SHA256_DIGEST_LENGTH) != 1) {
        printf("EVP_DigestSign failed\n");
        ERR_print_errors_fp(stderr);
        EVP_MD_CTX_free(md_ctx);
        EVP_PKEY_free(privKey);
        return 1;
    }
    EVP_MD_CTX_free(md_ctx);
    EVP_PKEY_free(privKey);
    //lancaigang260320: 打印签名十六进制;
    printf("sig:\n");
    for (int i = 0; i < sig_len; i++) {
        printf("%02x", sign[i]);
    }
    printf("\n");

    //lancaigang260320: 转换为Base64;
    char sign_base64[4096] = {0};
    convert_base64(sign, sig_len, sign_base64, sizeof(sign_base64) / sizeof(sign_base64[0]));

    //lancaigang260320: 构建JSON数据;
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "sn", sn);
    cJSON_AddStringToObject(json, "module", model);
    cJSON_AddStringToObject(json, "supplierCode", supplierCode);
    cJSON_AddStringToObject(json, "ts", time_str);
    cJSON_AddStringToObject(json, "sig", sign);
    char *cjson_data = cJSON_Print(json);
    sprintf(postbody, "%s", cjson_data);
    free(cjson_data);
    cJSON_Delete(json);
    return 0;
}