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
#ifndef TEST_VER
#define TEST_VER 0 /* 1 = Phrozen staging server */
#endif

#ifdef PRZ_BUILD
#define DOWNLOAD_PATH "/tmp"
#define PRZ_CACERT "/etc/curlssl/cacert.pem"
#else
#define DOWNLOAD_PATH "/tmp"
#endif

#define DOWNLOAD_FIRST_PATH "/home/mks/"

int G_first_dowm = 0;

#if TEST_VER
#define Phrozen_URL_HEAD "/devicedev.phrozen3d.info"
#else
#define Phrozen_URL_HEAD "/device.phrozen3d.com"
#endif

#define Phrozen_OTA_URL_HEAD Phrozen_URL_HEAD"/mainboardVersionUpdate/getInfo.do7?"
#define TOKEN_USE 1

// MQTT
#define MQTT_PUBLISH_TOPIC_PREFIX   "/prozen/dev/client"
#define MQTT_SUBSCRIBE_TOPIC_PREFIX "/prozen/dev/server"

typedef struct {
    #define FLAGS_EXIT                   (1 << 0)
    #define FLAGS_DOWNLOADING            (1 << 1)
    #define FLAGS_DOWNLOAD_STOP          (1 << 2)
    #define FLAGS_MQTT_DEVINFO_QUERY     (1 << 3)
    #define FLAGS_MQTT_BINDINFO_QUERY    (1 << 4)
    #define FLAGS_MQTT_CAMERAINFO_QUERY  (1 << 5)
    #define FLAGS_MQTT_PRINTERINFO_QUERY (1 << 6)
    #define FLAGS_MQTT_BIND              (1 << 7)
    #define FLAGS_MQTT_REGISTERED        (1 << 8)
    #define FLAGS_MQTT_LOGIN             (1 << 9)
    #define FLAGS_MQTT_CHECKBIND         (1 << 10)
    #define FLAGS_LIVE_REQ               (1 << 11)
    #define FLAGS_LIVE_STOP_REQ          (1 << 12)
    #define FLAGS_LIVE_STREAMING         (1 << 13)
    #define FLAGS_THREAD_RUNNING         (1 << 30)
    uint32_t  flags;

    OTA_CALLBACK_T cb;
    void *cbctxt;

    char download_dir[128];
    char get_url_head[256];
    // 升级相关数据
    char download_url[256];
    char md5_hash[33];
    char download_fullpath[256];
    char filename[128];
    int  update_strategy; // 1 强制 2 授权
    char new_version[128];

    // init parameters
    char firmwareType[128];
    char lan[128];
    char machineType[128];
    char version[128];
    char nestedPath[128];

    // 设备信息
    char sn[32];
    char model[32];
    char supplierCode[16];
    char ip[16];
    char hardware_version[32];
    char disp_w_h[16];

    // 串流
    char stream_udid[64];
    char stream_region[64];
    // mqtt
    volatile MQTTClient_deliveryToken dt;
    char mqttIp[256];
    char mqttPort[17];
    char clientId[17];
    char userName[64];
    char password[64];
    char subscribe_topic[64];
    char publish_topic[64];
    char user[64];
    char printerName[64];
    char userId[16];
    MQTTClient client;
    pthread_t mqtt_thread;
    uint8_t qos;
    pthread_mutex_t mqtt_lock;

    double progress;
} OTA_T;

// 回调函数，用于接收返回的数据
size_t write_callback(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t total_size = size * nmemb;
    char *data = (char *)userp;
    strncat(data, (char *)contents, total_size);
    return total_size;
}

void flags_update(pthread_mutex_t *lock, uint32_t *flags, uint32_t set, uint32_t clear)
{
    if (lock) pthread_mutex_lock(lock);
    if (flags) {
        *flags |= set;
        *flags &= ~clear;
    }
    if (lock) pthread_mutex_unlock(lock);
}
int curl_get_func(char *url, char *recv, int len)
{
    printf("[DEBUG] Entering curl_get_func, url=%p, recv=%p, len=%d\n", (void*)url, (void*)recv, len);
    
    if (!url) {
        printf("[DEBUG] ERROR: url is NULL!\n");
        return -1;
    }
    printf("[DEBUG] url string: %s\n", url);

    CURL *curl;
    CURLcode res = CURLE_FAILED_INIT; // 初始化为失败状态
    int ret = 0;
    char response_data[4096] = {0};
    
    printf("[DEBUG] About to call curl_easy_init()\n");
    curl = curl_easy_init();
    if (!curl) {
        printf("[DEBUG] ERROR: curl_easy_init() returned NULL!\n");
        return -2;
    }
    printf("[DEBUG] curl_easy_init() succeeded.\n");

    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "GET");
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "https");
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    
    if (!CACERT_VERIFY) {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    }
#ifdef PRZ_BUILD
    if (CACERT_VERIFY) curl_easy_setopt(curl, CURLOPT_CAINFO, PRZ_CACERT);
#endif

    // 关键：打印回调缓冲区地址
    printf("[DEBUG] Setting WRITEDATA to buffer at %p (size=4096)\n", (void*)response_data);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, response_data);

    struct curl_slist *headers = NULL;
#if (TOKEN_USE == 1)
    headers = prz_append_token_header(headers);
#endif
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

    printf("[DEBUG] Calling curl_easy_perform()...\n");
    res = curl_easy_perform(curl);
    printf("[DEBUG] curl_easy_perform() returned: %d (%s)\n", res, curl_easy_strerror(res));

    // 检查请求结果
    if (res != CURLE_OK) {
        fprintf(stderr, "[ %s ] curl_easy_perform() failed: %s\n", __func__, curl_easy_strerror(res));
        ret = 1;
    } else {
        long response_code = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
        printf("[DEBUG] HTTP Response Code: %ld\n", response_code);
        if (response_code == 200 || response_code == 201) {
            printf("Response data (first 200 chars): %.200s\n", response_data);
            // 可选：打印实际长度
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

    printf("[DEBUG] Cleaning up curl handle...\n");
    curl_easy_cleanup(curl);
    curl_slist_free_all(headers); // 别忘了释放 header list！

    if (recv) {
        printf("[DEBUG] Copying response to recv (len=%d)\n", len);
        strncpy(recv, response_data, len);
        if (len > 0) recv[len - 1] = '\0'; // 确保 null 终止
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


// 一致返回 0
int calculate_file_md5(const char *filename, const char *hash) {
    int ret = 0;
    FILE *file = fopen(filename, "rb");
    unsigned char md5_str[EVP_MAX_MD_SIZE] = { 0 };
    unsigned char md5_hash[EVP_MAX_MD_SIZE] = { 0 };
    int digest_len = 0;
    if (!file) {
        ret = 1;
        goto cal_failed;
    }
    EVP_MD_CTX *mdctx = EVP_MD_CTX_new();
    if (mdctx == NULL) {
        ret = 2;
        goto cal_failed;
    }
    if (EVP_DigestInit_ex(mdctx, EVP_md5(), NULL) != 1) {
        ret = 3;
        goto cal_failed;
    }
    
    unsigned char buffer[1024];
    int bytes_read;
    while ((bytes_read = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        if (EVP_DigestUpdate(mdctx, buffer, bytes_read) != 1) {
            ret = 4;
            goto cal_failed;
        }
    }
    
    if (EVP_DigestFinal_ex(mdctx, md5_hash, &digest_len) != 1) {
        ret = 5;
        goto cal_failed;
    }

    for (int i = 0; i < digest_len; i++) {
        sprintf(&md5_str[i * 2 + 0], "%x", md5_hash[i] >> 4);
        sprintf(&md5_str[i * 2 + 1], "%x", md5_hash[i] & 0x0F);
    }

    ret = strcmp(hash, md5_str);
cal_failed:
    if (file) fclose(file);
    if (mdctx) EVP_MD_CTX_free(mdctx);
    return ret;
}

extern int G_sock;
int G_progress;
extern int G_progress_states;

int download_progress_callback(void *clientp, curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow) {
    OTA_T *ota = (OTA_T *)clientp;
    if (!ota) return 0;
    if (ota->flags & FLAGS_DOWNLOAD_STOP) {
        return 1;
    }
    int Lo_progress = 0;
    if (dltotal > 0.5) 
    {
        ota->progress = dlnow / (double)dltotal * 100.0;
        Lo_progress = dlnow / (double)dltotal * 100.0;
        //printf("Download Lo_progress: %.2f%%\n", Lo_progress);

        if(G_progress + 2 < Lo_progress)
        {
            G_progress = Lo_progress;
            if(G_progress_states == 1)
            {
                //printf("Download G_progress: %d%%\n", G_progress);
                char json_str[512];  // 缓冲区，用于存储生成的 JSON 字符串
                snprintf(json_str, sizeof(json_str), "{\"cmd\":\"ota_download_progress\",\"sender\":\"PhrozenOTA\",\"data\":{\"progress\":%d}}", Lo_progress);
                send_message(G_sock,json_str);
            }
        }

    }
    // printf("\033[1A\033[K"); // 清除当前行
    // printf("Download progress: %.2f%%\n", ota->progress);
    return 0; /* all is good */
}

/**
 * @brief 从形如 "16.16.25183" 的版本字符串中安全提取最后一个字段
 * @param version_string 输入版本字符串
 * @param out_value      输出：提取出的整数（仅在返回 0 时有效）
 * @return 0 成功，-1 失败（格式错误、溢出、非法字符等）
 */
int extract_last_version(const char *version_string, int *out_value)
{
    // 输入校验
    if (!version_string || !out_value) {
        return -1;
    }

    size_t len = strlen(version_string);
    if (len == 0 || len > 64) { // 限制最大长度，防超长输入
        return -1;
    }

    // 查找两个点
    const char *dot1 = strchr(version_string, '.');
    if (!dot1) return -1;

    const char *dot2 = strchr(dot1 + 1, '.');
    if (!dot2) return -1;

    const char *last_part = dot2 + 1;
    if (*last_part == '\0') return -1; // 点后面为空

    // 检查是否全为数字，且长度合理（最多10位，避免溢出）
    size_t num_len = strlen(last_part);
    if (num_len == 0 || num_len > 10) { // int 最多 10 位（2147483647）
        return -1;
    }

    for (const char *p = last_part; *p; p++) {
        if (!isdigit((unsigned char)*p)) {
            return -1;
        }
    }

    // 使用 strtoul 替代 atoi，支持溢出检测
    char *endptr = NULL;
    errno = 0;
    unsigned long val = strtoul(last_part, &endptr, 10);

    // 检查转换是否成功
    if (errno == ERANGE || val > INT_MAX || endptr == last_part || *endptr != '\0') {
        return -1;
    }

    *out_value = (int)val;
    return 0; // 成功
}

int G_new_version = 0;
char G_download_fullpath[256];

// return: 0表示成功，非0表示失败
int ota_download_package(void *ctxt, int md5_verify)
{
    G_progress = 0;
    OTA_T *ota = (OTA_T *)ctxt;
    if (!ota) {
        return 1;
    }
    int ret = 2;
    if (strlen(ota->download_url) < 10) return ret;
    CURL *curl;
    CURLcode res;
    FILE *fp = fopen(ota->download_fullpath, "wb"); // 打开文件以写入下载的数据
    if (!fp) {
        fprintf(stderr, "Failed to open file for writing\n");
        ret = 1;
        goto download_failed;
    }
    curl = curl_easy_init();
    if (!curl) {
        fprintf(stderr, "Failed to initialize curl\n");
        ret = 1;
        goto download_failed;
    }
    curl_easy_setopt(curl, CURLOPT_URL, ota->download_url); // 设置下载的URL
    if (!CACERT_VERIFY) {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    }
    struct curl_slist *headers = NULL;
    headers = curl_slist_append(headers, "Content-Type: application/json");
#if (TOKEN_USE == 1)
    headers = prz_append_token_header(headers);
#endif
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
#ifdef PRZ_BUILD
    if (CACERT_VERIFY) curl_easy_setopt(curl, CURLOPT_CAINFO, PRZ_CACERT); // 设置CA证书路径
#endif
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, fp);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);

    /* enable progress callback getting called */
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, ota);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, download_progress_callback);
    // curl_easy_setopt(curl, CURLOPT_PROGRESSFUNCTION, download_progress_callback);

    flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_DOWNLOADING, 0);
    res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        fprintf(stderr, "[ %s ] curl_easy_perform() failed: %s\n", __func__, curl_easy_strerror(res));
        if (ota->flags & FLAGS_DOWNLOAD_STOP) {
            flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_DOWNLOAD_STOP);
            unlink(ota->download_fullpath);
        }
        ret = 1;
    } else {
        printf("Download completed successfully.\n");
        ret = 0;
    }
    flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_DOWNLOADING);
download_failed:
    if (fp)  fclose(fp);
    if (curl) curl_easy_cleanup(curl);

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



int ota_update_check(void *ctxt)
{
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
    char get_url[4096] = "";
    char recv_data[4096] = {0}; // 存储返回的数据
    char firmwareType[256] = "";
    char lan[256] = "";
    char machineId[256] = "";
    char machineType[256] = "";
    char machineType_trans[256] = "";
    char version[256] = "";
    char nestedPath[256] = "";
    if (strlen(ota->firmwareType) > 0) sprintf(firmwareType, "firmwareType=%s&", ota->firmwareType);
    if (strlen(ota->lan) > 0) sprintf(lan, "lan=%s&", ota->lan);
    sprintf(machineId, "machineId=%s&", ota->sn);
    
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
    int respone_code = curl_get_func(get_url, recv_data, sizeof(recv_data));
    if (respone_code) {
        printf("[ %s-ERR ] HTTP-GET failed\n", __func__);
        ret = respone_code;
        goto check_failed;
    }
    printf("get_url1: %s\n", get_url);
    info = cJSON_Parse(recv_data);
    cJSON *data = cJSON_GetObjectItem(info, "data");
    if (data) {
        cJSON *packageUrl = cJSON_GetObjectItem(data, "packageUrl");
        if (packageUrl) sprintf(ota->download_url, "%s", cJSON_GetStringValue(packageUrl));
        if (strrchr(ota->download_url, '/')) {
            sprintf(ota->filename, "%s", strrchr(ota->download_url, '/') + 1);
        }

        cJSON *packageHash = cJSON_GetObjectItem(data, "packageHash");
        if (packageHash) {
            snprintf(ota->download_fullpath, sizeof(ota->download_fullpath), "%s/%s", ota->download_dir, ota->filename); // 设置下载文件的路径和名称
            printf("download_fullpath: %s\n", ota->download_fullpath);
            memset(G_download_fullpath,0,256);
            sprintf(G_download_fullpath,"%s",ota->download_fullpath);
            printf("G_download_fullpath: %s\n", G_download_fullpath);
            sprintf(ota->md5_hash, "%s", cJSON_GetStringValue(packageHash));
            printf("packageHash: %s\n", ota->md5_hash);
        }

        cJSON *updateStrategy = cJSON_GetObjectItem(data, "updateStrategy");
        if (updateStrategy) ota->update_strategy = cJSON_GetNumberValue(updateStrategy);

        cJSON *version = cJSON_GetObjectItem(data, "version");
        if (version) {
            strncpy(ota->new_version, cJSON_GetStringValue(version), sizeof(ota->new_version) - 1);
            printf("version: %s\n", ota->new_version);
            extract_last_version(ota->new_version,&G_new_version);

        }
        cJSON *update = cJSON_GetObjectItem(data, "update");
        if (update && cJSON_IsFalse(update)) {
            ret = -2;
        }
    } else {
        printf("data not found\n");
        ret = -1;
    }
check_failed:
    if (info) cJSON_Delete(info);
    return ret;
}

void mqtt_get_bind_qrcode(void *ctxt, char *qrcode_msg, int len)
{
    OTA_T *ota = (OTA_T*)ctxt;
    if (!ota || !qrcode_msg) return;
    cJSON *root = cJSON_CreateObject();
    cJSON *kind = cJSON_AddStringToObject(root, "kind", "bind");
    cJSON *data = cJSON_AddObjectToObject(root, "data");
    cJSON_AddStringToObject(data, "sn", ota->sn);
    cJSON_AddStringToObject(data, "supplierCode", ota->supplierCode);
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
int ota_post(char *surl, char *postdata, int postlen, char *recvdata, int recvlen)
{
    int  ret = 1;
    CURL *curl = NULL;
    CURLcode res;
    char response_data[4096] = {0};
    char *url = "https://devicedev.phrozen3d.info/prod-api/printer/public/device_register";
    if (!url) return ret;
    curl = curl_easy_init();
    if(!curl) return ret;

    curl_easy_setopt(curl, CURLOPT_URL, url);
    // 新增输出完整URL以进行调试
    printf("[DEBUG] Full URL: %s\n", url);

    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    // 移除或注释掉非标准选项CURLOPT_DEFAULT_PROTOCOL
    // curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "https");
    struct curl_slist *headers = NULL;
    headers = curl_slist_append(headers, "Content-Type: application/json");
#if (TOKEN_USE == 1)
    headers = prz_append_token_header(headers);
#endif
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    if (postdata) {
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, postdata);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, postlen);
    }
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, response_data);
    // 设置不验证ssl证书
    if (!CACERT_VERIFY) {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    }
#ifdef PRZ_BUILD
    if (CACERT_VERIFY) curl_easy_setopt(curl, CURLOPT_CAINFO, PRZ_CACERT); // 设置CA证书路径
#endif
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20);

    res = curl_easy_perform(curl);
    if(res != CURLE_OK) {
        fprintf(stderr, "[ %s ] curl_easy_perform() failed: %s  -- %d \n", __func__, curl_easy_strerror(res),res);
        ret = res;
    } else {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &ret);
        if (ret != 200 && ret != 201) {
            if (postdata) {
                printf("[ MQTT ] post[%s]\n", postdata);
            }
            //printf("[MQTT-%s:%d] Request failed with response code: %ld\n", __func__, __LINE__, ret);
        } else ret = 0;
    }

    // 清理HTTP头列表
    if(headers) curl_slist_free_all(headers);
    if (curl) curl_easy_cleanup(curl);
    if (recvdata) snprintf(recvdata, recvlen, "%s", response_data);
    return ret;
}



#define CURL_MIME_FILL(part, mime, key, value) { part = curl_mime_addpart(mime); curl_mime_name(part, key); curl_mime_data(part, value, CURL_ZERO_TERMINATED); }
#define PHOTO_URL Phrozen_URL_HEAD"/prod-api/printer/public/device_image"
int mqtt_photo_upload(void *ctxt, char *filepath, char *recvdata, int recvlen, int starttime, int layer_cur, int layer_total)
{
    OTA_T *ota = (OTA_T *)ctxt;

    int  ret = 1;
    CURL *curl;
    CURLcode res;
    char response_data[4096] = { 0 };
    curl = curl_easy_init();
    if(!curl) return ret;

    char filename[128];
    if (strrchr(filepath, '/')) sprintf(filename, "%s", strrchr(filepath, '/') + 1);
    else sprintf(filename, "%s", filepath);

    curl_mime *mime = curl_mime_init(curl);
    curl_mimepart *part = NULL;

    part = curl_mime_addpart(mime);
    curl_mime_name(part, "file");
    curl_mime_filename(part, filename);
    curl_mime_type(part, "image/jpeg");
    curl_mime_filedata(part, filepath);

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
    
    curl_easy_setopt(curl, CURLOPT_URL, PHOTO_URL);
    curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);
    curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "https");
    struct curl_slist *headers = NULL;
    // headers = curl_slist_append(headers, "Content-Type: application/json");
#if (TOKEN_USE == 1)
    headers = prz_append_token_header(headers);
#endif
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, response_data);
    // 设置不验证ssl证书
    if (!CACERT_VERIFY) {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    }
#ifdef PRZ_BUILD
    if (CACERT_VERIFY) curl_easy_setopt(curl, CURLOPT_CAINFO, PRZ_CACERT); // 设置CA证书路径
#endif
    res = curl_easy_perform(curl);
    if(res != CURLE_OK) {
        fprintf(stderr, "[ %s ] curl_easy_perform() failed: %s\n", __func__, curl_easy_strerror(res));
    } else {
        int response_code = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
        if (response_code != 200 && response_code != 201) {
            //printf("[MQTT-%s:%d] Request failed with response code: %ld\n", __func__, __LINE__, response_code);
            ret = response_code;
        } else ret = 0;
    }
post_failed:
    curl_mime_free(mime);
    curl_easy_cleanup(curl);
    if (recvdata) snprintf(recvdata, recvlen, "%s", response_data);
    return ret;
}
#define VIDEO_URL Phrozen_URL_HEAD"/prod-api/printer/public/device_video"
int mqtt_video_upload(void *ctxt, char *filepath, char *recvdata, int recvlen, int printId)
{
    OTA_T *ota = (OTA_T *)ctxt;

    int  ret = 1;
    CURL *curl;
    CURLcode res;
    char response_data[4096] = { 0 };
    curl = curl_easy_init();
    if(!curl) return ret;

    char filename[128];
    if (strrchr(filepath, '/')) sprintf(filename, "%s", strrchr(filepath, '/') + 1);
    else sprintf(filename, "%s", filepath);

    curl_mime *mime = curl_mime_init(curl);
    curl_mimepart *part = NULL;

    part = curl_mime_addpart(mime);
    curl_mime_name(part, "file");
    curl_mime_filename(part, filename);
    if (strstr(filepath, "avi")) curl_mime_type(part, "video/x-msvideo");
    else curl_mime_type(part, "video/mp4");
    curl_mime_filedata(part, filepath);

    CURL_MIME_FILL(part, mime, "sn", ota->sn);
    CURL_MIME_FILL(part, mime, "username", ota->userName);
    CURL_MIME_FILL(part, mime, "password", ota->password);
    char value[32] = "";
    sprintf(value, "%d", printId);
    CURL_MIME_FILL(part, mime, "printId", value);

    curl_easy_setopt(curl, CURLOPT_URL, VIDEO_URL);
    curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);
    curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "https");
    struct curl_slist *headers = NULL;
    // headers = curl_slist_append(headers, "Content-Type: application/json");
#if (TOKEN_USE == 1)
    headers = prz_append_token_header(headers);
#endif
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, response_data);
    // 设置不验证ssl证书
    if (!CACERT_VERIFY) {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    }
#ifdef PRZ_BUILD
    if (CACERT_VERIFY) curl_easy_setopt(curl, CURLOPT_CAINFO, PRZ_CACERT); // 设置CA证书路径
#endif
    res = curl_easy_perform(curl);
    if(res != CURLE_OK) {
        fprintf(stderr, "[ %s ] curl_easy_perform() failed: %s\n", __func__, curl_easy_strerror(res));
    } else {
        int response_code = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
        if (response_code != 200 && response_code != 201) {
            //printf("[MQTT-%s:%d] Request failed with response code: %ld\n", __func__, __LINE__, response_code);
        } else ret = 0;
    }
post_failed:
    curl_mime_free(mime);
    curl_easy_cleanup(curl);
    if (recvdata) snprintf(recvdata, recvlen, "%s", response_data);
    return ret;
}

void *mqtt_thread(void *arg)
{
    OTA_T *ota = (OTA_T *)arg;
    if (!ota || (ota->flags & FLAGS_THREAD_RUNNING)) return NULL;
    flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_THREAD_RUNNING | FLAGS_MQTT_CHECKBIND, 0);
    
    // // 返回值为真 表示 MQTT 连接正常
    int disconnect_cnt = 0;
    while (ota->flags & FLAGS_MQTT_CHECKBIND) {
        if (mqtt_http_checkBind(ota) == 0) flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_MQTT_CHECKBIND);
        else sleep(1);
    }
    printf("[ MQTT ] CheckBind finished\n");
    flags_update(&ota->mqtt_lock, &ota->flags, (FLAGS_MQTT_DEVINFO_QUERY | FLAGS_MQTT_BINDINFO_QUERY | FLAGS_MQTT_PRINTERINFO_QUERY | FLAGS_MQTT_LOGIN), 0);

    char bind[256];

    while (!(ota->flags & FLAGS_EXIT)) {
        if (MQTTClient_isConnected(ota->client)) {
            if (ota->flags & FLAGS_MQTT_DEVINFO_QUERY) {
                flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_MQTT_DEVINFO_QUERY);
                ota_mqtt_send_devinfo(ota);
            }
            if (ota->flags & FLAGS_MQTT_BINDINFO_QUERY) {
                flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_MQTT_BINDINFO_QUERY);
                ota_mqtt_send_bindinfo(ota);
            }
            if (ota->flags & FLAGS_MQTT_PRINTERINFO_QUERY) {
                flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_MQTT_PRINTERINFO_QUERY);
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_PRINTERINFO_QUERY, NULL);
            }
        } else {
            printf("[ MQTT ] mqtt not connect yet! try again\n");
            if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_MQTT_DISCONNECT, NULL);
            break;
        }
        usleep(200 * 1000);
    }
    flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_MQTT_LOGIN);
    ota->flags &= ~FLAGS_MQTT_LOGIN;
    MQTTClient_unsubscribe(ota->client, ota->subscribe_topic);
    MQTTClient_disconnect(ota->client, 1000);
    MQTTClient_destroy(&ota->client);
    ota->client = NULL;
    flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_THREAD_RUNNING);
    printf("[ MQTT ] thread exit\n");
    return NULL;
}

void mqtt_connect_lost(void *context, char *cause)
{
    OTA_T *ota = (OTA_T *)context;
    printf("[ MQTT CONNECT LOST ] Connect Lost, cause: %s\n", cause);
    if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_MQTT_DISCONNECT, NULL);
    if (ota) flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_EXIT, 0);
}

int mqtt_msg_recv(void *ctxt, char *topic, int topic_len, MQTTClient_message *message)
{
    OTA_T *ota = (OTA_T*)ctxt;
    char msg[message->payloadlen + 1];
    memcpy(msg, message->payload, message->payloadlen);
    msg[message->payloadlen] = '\0';

    cJSON *root = cJSON_Parse(msg);
    char *cjson_data = cJSON_Print(root);
    printf("msg_recv:\n%s\n", cjson_data);
    if (!root || !cJSON_HasObjectItem(root, "kind")) {
        if (root) cJSON_Delete(root);
        MQTTClient_freeMessage(&message);
        MQTTClient_free(topic);
        free(cjson_data);
        return 0;
    }
    cJSON *kind = cJSON_GetObjectItem(root, "kind");
    char *kind_str = cJSON_GetStringValue(kind);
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
    } else if (!strcmp(kind_str, "devInfo")) {
        flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_MQTT_DEVINFO_QUERY, 0);
    } else if (!strcmp(kind_str, "bindInfo")) {
        // 服务器返回绑定信息，由设备端请求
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
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_BINDINFO_GET, (void*)(uid_str[0] != '0' ? 1 : 0));
            } else {
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_BINDINFO_GET, (void*)0);
            }
        }
    } else if (!strcmp(kind_str, "printer")) {
        cJSON *data = cJSON_GetObjectItem(root, "data");
        if (data) {
            cJSON *ac = cJSON_GetObjectItem(data, "ac");
            char *ac_str;
            if (ac) ac_str = cJSON_GetStringValue(ac);
            if (!strcmp(ac_str, "stop")) { // 停止打印机
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_PRINT_STOP, NULL);
            } else if (!strcmp(ac_str, "state")) { // 查询打印机状态
                flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_MQTT_PRINTERINFO_QUERY, 0);
            } else if (!strcmp(ac_str, "image")) { // 拍照
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_TAKE_PHOTO, NULL);
            } else if (!strcmp(ac_str, "live")) { // 串流开始
                cJSON *udid = cJSON_GetObjectItem(data, "udid");
                if (udid) sprintf(ota->stream_udid, "%s", udid);
                cJSON *region = cJSON_GetObjectItem(data, "region");
                if (region) sprintf(ota->stream_region, "%s", region);
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_LIVE_START, NULL);
                flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_LIVE_REQ, 0);
            } else if (!strcmp(ac_str, "stopLive")) { // 串流结束
                if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_LIVE_STOP, NULL);
                flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_LIVE_STOP_REQ, FLAGS_LIVE_REQ);
            }
        }

    } else if (!strcmp(kind_str, "")) {

    }
    cJSON_Delete(root);
    
	MQTTClient_freeMessage(&message);
	MQTTClient_free(topic);
    free(cjson_data);
    return 1; // 返回 非零表示信息已被处理
}

void mqtt_msg_delivered(void *ctxt, MQTTClient_deliveryToken dt)
{
    OTA_T *ota = (OTA_T*)ctxt;
    if (ota) ota->dt = dt;
}

void traceCb(enum MQTTCLIENT_TRACE_LEVELS level, char* message)
{
    if (message) printf("[TRACE] message:%s\n", message);
}

int mqtt_login(void *ctxt)
{
    int ret = 0;
    OTA_T *ota = (OTA_T *)ctxt;
    if (!ota) return -1;
    if (strlen(ota->userName) == 0 || strlen(ota->password) == 0 || strlen(ota->mqttIp) == 0 || strlen(ota->mqttPort) == 0)
    {
        return -2;
    } else if (ota->client) {
        return 0;
    }
    flags_update(&ota->mqtt_lock, &ota->flags, 0, FLAGS_EXIT);
    MQTTClient_connectOptions connect_opt = MQTTClient_connectOptions_initializer;
    char server_url[300];
    sprintf(server_url, "ssl://%s:%s", ota->mqttIp, ota->mqttPort);
    sprintf(ota->subscribe_topic, "%s/%s", MQTT_SUBSCRIBE_TOPIC_PREFIX, ota->sn);
    sprintf(ota->publish_topic, "%s/%s", MQTT_PUBLISH_TOPIC_PREFIX, ota->sn);
    int rc = 0;
    int ch = 0;

    if ((rc = MQTTClient_create(&ota->client, server_url, ota->clientId, MQTTCLIENT_PERSISTENCE_NONE, NULL)) != MQTTCLIENT_SUCCESS) {
        ret = rc;
        goto login_failed;
    }
    connect_opt.keepAliveInterval = 60;
    connect_opt.cleansession = 1;
    connect_opt.username = ota->userName;
    connect_opt.password = ota->password;
    MQTTClient_SSLOptions prz_ssl = MQTTClient_SSLOptions_initializer;
    prz_ssl.sslVersion = MQTT_SSL_VERSION_TLS_1_2;
    prz_ssl.enableServerCertAuth = 0;
    prz_ssl.verify = 0;
    connect_opt.ssl = &prz_ssl;

    MQTTClient_setCallbacks(ota->client, ota, mqtt_connect_lost, mqtt_msg_recv, mqtt_msg_delivered);

    if ((rc = MQTTClient_connect(ota->client, &connect_opt)) != MQTTCLIENT_SUCCESS) {
        printf("[ MQTT ] Connect failed: %d\n", rc);
        MQTTClient_destroy(&ota->client);
        ret = 3;
        goto login_failed;
    }
    printf("[ MQTT ] Connected.\n");
    if (ota->cb) ota->cb(ota, ota->cbctxt, EVENT_MQTT_CONNECT, NULL);

    MQTTClient_subscribe(ota->client, ota->subscribe_topic, MQTTREASONCODE_GRANTED_QOS_1);
    pthread_create(&ota->mqtt_thread, NULL, mqtt_thread, ota);
login_failed:
    return ret;
}

int mqtt_unbind(void *ctxt)
{
    OTA_T *ota = (OTA_T *)ctxt;
    if (!ota) return -1;
    
    printf("unbind\n");
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "kind", "unbind");
    cJSON_AddStringToObject(root, "supplierCode", ota->supplierCode);
    cJSON *data = cJSON_AddObjectToObject(root, "data");
    cJSON_AddStringToObject(data, "supplierCode", ota->supplierCode);
    cJSON_AddStringToObject(root, "sn", ota->sn);
    char timestr[32];
    getCurrentTime(timestr, sizeof(timestr));
    cJSON_AddStringToObject(root, "ts", timestr);
    char *cjson_data = cJSON_Print(root);
    printf("unbind: \n%s\n", cjson_data);
    ota_mqtt_publish(ota, cjson_data);
    printf("unbind done\n");
    free(cjson_data);
    cJSON_Delete(root);
}

#define REGISTER_URL Phrozen_URL_HEAD"/prod-api/printer/public/device_register"
int ota_mqtt_register(void *ctxt, char *sn, char *model, char *supplierCode)
{
    OTA_T *ota = (OTA_T *)ctxt;
    if (!ota) return -1;
    int  ret = 0;
    char postdata[4096] = {0};
    char recvdata[4096] = {0};
    char sign[512] = {0};
    char timestamp[64] = "";

    // 获取当前时间戳
    getCurrentTime(timestamp, sizeof(timestamp));
    sprintf(ota->sn, "%s", sn);
    sprintf(ota->model, "%s", model);
    sprintf(ota->supplierCode, "%s", supplierCode);

    // 计算签名
    prz_easy_rsa_sign(sn, model, supplierCode, timestamp, sign, sizeof(sign));

    // 构建 JSON 数据
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "sn", sn);
    cJSON_AddStringToObject(json, "model", model);
    cJSON_AddStringToObject(json, "supplierCode", supplierCode);
    cJSON_AddStringToObject(json, "ts", timestamp);
    cJSON_AddStringToObject(json, "sig", sign);

    char *cjson_data = cJSON_Print(json);
    sprintf(postdata, "%s", cjson_data);
    printf("postdata: %s\n", postdata);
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

#define CHECKBIND_URL Phrozen_URL_HEAD"/prod-api/printer/public/checkBind"
int mqtt_http_checkBind(void *ctxt)
{
    OTA_T *ota = (OTA_T *)ctxt;
    if (!ota) return -1;

    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "sn", ota->sn);
    cJSON_AddStringToObject(root, "password", ota->password);
    cJSON_AddStringToObject(root, "supplierCode", ota->supplierCode);
    
    char recvdata[512] = "";
    char *cjson_data = cJSON_Print(root);
    ota_post(CHECKBIND_URL, cjson_data, strlen(cjson_data), recvdata, sizeof(recvdata));
    cJSON *parse_root = cJSON_Parse(recvdata);
    int code = cJSON_GetNumberValue(cJSON_GetObjectItem(parse_root, "code"));
    cJSON *data = cJSON_GetObjectItem(parse_root, "data");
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

void ota_mqtt_send_devinfo(void *ctxt)
{
    OTA_T *ota = (OTA_T*)ctxt;
    if (!ota) return;

    char timestamp_str[17];
    getCurrentTime(timestamp_str, sizeof(timestamp_str));
    cJSON *root = cJSON_CreateObject();
    cJSON *data = cJSON_AddObjectToObject(root, "data");
    cJSON_AddStringToObject(root, "kind", "devInfo");
    cJSON_AddStringToObject(root, "sn", ota->sn);
    cJSON_AddStringToObject(root, "uId", ota->clientId);
    cJSON_AddStringToObject(root, "ts", timestamp_str);
    cJSON_AddStringToObject(root, "supplierCode", ota->supplierCode);
    
    cJSON_AddStringToObject(data, "model", ota->model);
    cJSON_AddStringToObject(data, "hardVersion", ota->hardware_version);
    cJSON_AddStringToObject(data, "softVersion", ota->version);
    cJSON_AddStringToObject(data, "wifi", ota->ip);
    cJSON_AddStringToObject(data, "screenSize", ota->disp_w_h);

    char *cjson_data = cJSON_Print(root);
    ota_mqtt_publish(ota, cjson_data);
    free(cjson_data);
    cJSON_Delete(root);
}

void ota_mqtt_send_bindinfo(void *ctxt)
{
    OTA_T *ota = (OTA_T*)ctxt;
    if (!ota) return;

    char timestamp_str[17];
    getCurrentTime(timestamp_str, sizeof(timestamp_str));
    cJSON *root = cJSON_CreateObject();
    cJSON *data = cJSON_AddObjectToObject(root, "data");
    cJSON_AddStringToObject(root, "kind", "bindInfo");
    cJSON_AddStringToObject(root, "sn", ota->sn);
    cJSON_AddStringToObject(root, "ts", timestamp_str);
    cJSON_AddStringToObject(root, "supplierCode", ota->supplierCode);
    cJSON_AddStringToObject(data, "supplierCode", ota->supplierCode);

    char *cjson_data = cJSON_Print(root);
    ota_mqtt_publish(ota, cjson_data);
    free(cjson_data);
    cJSON_Delete(root);
}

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

int ota_mqtt_send_printerinfo(void *ctxt, state_code_t state, char *file_printing, int layer_cur, int layer_num, int time_use, int time_total, int time_start, int print_id)
{
    OTA_T *ota = (OTA_T*)ctxt;
    if (!ota) return -1;

    char timestamp_str[17];
    getCurrentTime(timestamp_str, sizeof(timestamp_str));
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "kind", "printer");
    cJSON_AddStringToObject(root, "supplierCode", ota->supplierCode);
    cJSON *data = cJSON_AddObjectToObject(root, "data");
    cJSON_AddStringToObject(data, "ac", "printInfo");
    cJSON_AddStringToObject(data, "state", state_str[state % STATE_MAX]);
    cJSON_AddStringToObject(data, "exception", "0");
    
    cJSON *printdata = cJSON_AddObjectToObject(data, "printData");
    cJSON_AddStringToObject(printdata, "file", file_printing);
    cJSON_AddStringToObject(printdata, "name", ota->printerName);
    cJSON *progData = cJSON_AddObjectToObject(printdata, "progData");
    cJSON_AddNumberToObject(progData, "currentNum", layer_cur);
    cJSON_AddNumberToObject(progData, "totalNum", layer_num);
    cJSON_AddNumberToObject(progData, "currentTime", time_use);
    cJSON_AddNumberToObject(progData, "totalTime", time_total);
    cJSON_AddNumberToObject(progData, "startTime", time_start);
    if (state == STATE_DONE) {
        char id[32] = "";
        sprintf(id, "%d", print_id);
        cJSON_AddStringToObject(progData, "printId", id);
    }
    cJSON_AddStringToObject(root, "sn", ota->sn);
    cJSON_AddStringToObject(root, "ts", timestamp_str);
    cJSON_AddStringToObject(root, "uId", ota->clientId);

    // printf("[ LOG ] [ %s ]: %s \n", __func__, cJSON_Print(root));
    char *cjson_data = cJSON_Print(root);
    int ret = ota_mqtt_publish(ota, cjson_data);
    free(cjson_data);
    cJSON_Delete(root);
    return ret;
}

int ota_mqtt_publish(void *ctxt, char *msg)
{
    OTA_T *ota = (OTA_T*)ctxt;
    if (!ota || !msg || !MQTTClient_isConnected(ota->client)) return -1;

    MQTTClient_message pubmsg = MQTTClient_message_initializer;
    MQTTClient_deliveryToken token;

    pubmsg.qos = ota->qos;
    pubmsg.retained = 0;
    pubmsg.payload = msg;
    pubmsg.payloadlen = strlen(msg);

    int rc = 0;
    rc = MQTTClient_publishMessage(ota->client, ota->publish_topic, &pubmsg, &token);
    return rc;
}

void *ota_init(char* sn, char* machineType, char *version, void *cbctxt, OTA_CALLBACK_T callback)
{
    OTA_T *ota = malloc(sizeof(OTA_T));
    if (!ota) {
        printf("malloc failed\n");
        return NULL;
    }
    memset(ota, 0, sizeof(OTA_T));
    sprintf(ota->get_url_head, Phrozen_OTA_URL_HEAD);
    
    if (sn) strncpy(ota->sn, sn, sizeof(ota->sn) - 1);
    else {
        printf("[ %s-ERR ] machineId needed, quit.\n", __func__);
        free(ota);
        return NULL;
    }
    if (machineType) strncpy(ota->machineType, machineType, sizeof(ota->machineType) - 1);
    else {
        printf("[ %s-ERR ] machineType needed, quit.\n", __func__);
        free(ota);
        return NULL;
    }
    if (version) strncpy(ota->version, version, sizeof(ota->version) - 1);
    else {
        printf("[ %s-ERR ] version needed, quit.\n", __func__);
        free(ota);
        return NULL;
    }

    // if(G_first_dowm==0)
    // {
         sprintf(ota->download_dir, DOWNLOAD_PATH);
    // }else{
       // sprintf(ota->download_dir, DOWNLOAD_FIRST_PATH);
  //  }
    


    // MQTT
    ota->qos = MQTTREASONCODE_GRANTED_QOS_1;
    pthread_mutex_init(&ota->mqtt_lock, NULL);

    if (callback) {
        ota->cb = callback;
        ota->cb(ota, ota->cbctxt, EVENT_PARAM_GET, NULL);
    }
    if (cbctxt) ota->cbctxt;
    return ota;
}

void ota_exit(void *ctxt)
{
    OTA_T *ota = (OTA_T*)ctxt;
    if (!ota) return;
    pthread_mutex_lock(&ota->mqtt_lock);
    flags_update(&ota->mqtt_lock, &ota->flags, FLAGS_EXIT, 0);
    pthread_mutex_unlock(&ota->mqtt_lock);
    if (ota->mqtt_thread) {
        pthread_join(ota->mqtt_thread, NULL);
        printf("mqtt thread joined\n");
    }
    pthread_mutex_destroy(&ota->mqtt_lock);
    free(ota);
    printf("[ OTA EXIT ] done\n");
}

int ota_opt_set(void *ctxt, char *opt, void *val)
{
    OTA_T *ota = (OTA_T *)ctxt;
    if (!ota) return -1;

    int ret = 0;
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

long ota_opt_get(void *ctxt, char *opt)
{
    OTA_T *ota = (OTA_T *)ctxt;
    if (!ota) return -1;

    int ret = 0;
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
        if (ota->client && MQTTClient_isConnected(ota->client)) ret = 1;
        else ret = 0;
    }
    return ret;
}

/* SHA256 RSA */
/* The device signing key is provisioned on the printer at runtime (see prz_private_key_pem). */


void convert_base64(char *src, int src_len, char *dest, int dest_len)
{
    if (!dest) return;
    BIO *b64 = BIO_new(BIO_f_base64());
    BIO *mem = BIO_new(BIO_s_mem());
    BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL); // 不添加换行符
    b64 = BIO_push(b64, mem);
    BIO_write(b64, src, src_len);
    BIO_flush(b64);
    char *base64_sig;
    long base64_len = BIO_get_mem_data(mem, &base64_sig);
    snprintf(dest, dest_len, "%.*s", (int)base64_len, base64_sig);
    // printf("[ BASE64 ] free b64\n");
    BIO_free(b64); // base64_sig 在这里会被释放变成野指针. mem 也会被释放
    // BIO_free_all(b64); // base64_sig 在这里会被释放变成野指针. mem 也会被释放
    // printf("[ BASE64 ] free b64 done\n");
    // printf("[ BASE64 ] free mem\n");
    BIO_free(mem);
    // printf("[ BASE64 ] free mem done\n");
}

RSA* ReadPrivateKeyFromString(char *p_KeyString)
{
    RSA *priRsa = NULL;
    BIO *bio = BIO_new_mem_buf(p_KeyString, -1);
    if (bio == NULL) {
        return NULL;
    }

    priRsa = PEM_read_bio_RSAPrivateKey(bio, &priRsa, NULL, NULL);
    if (priRsa == NULL) {
        ERR_print_errors_fp(stderr);
        BIO_free_all(bio);
        return NULL;
    }

    BIO_free_all(bio);

    return priRsa;
}

/**
 * 从 PEM 格式字符串加载私钥
 */
EVP_PKEY* load_private_key(const char* pem_key) {
    BIO* bio = BIO_new_mem_buf(pem_key, -1); // -1 表示自动计算长度
    if (!bio) {
        fprintf(stderr, "BIO_new_mem_buf failed\n");
        return NULL;
    }

    EVP_PKEY* pkey = PEM_read_bio_PrivateKey(bio, NULL, NULL, NULL);
    BIO_free(bio);
    if (!pkey) {
        fprintf(stderr, "PEM_read_bio_PrivateKey failed:\n");
        ERR_print_errors_fp(stderr);
    }
    return pkey;
}

void getCurrentTime(char *time_str, int len)
{
    time_t now = time(NULL);
    snprintf(time_str, len, "%ld", now);
}

void prz_easy_rsa_sign(char *sn, char *model, char * supplierCode, char *timestamp, char *result, int len)
{
    char str[1024];
    unsigned int sig_len = 512;
    unsigned char sign[512];
    char sign_base64[4096] = {0};
    unsigned char hash[SHA256_DIGEST_LENGTH] = {0};

    sprintf(str, "%s%s%s%s", sn, model, supplierCode, timestamp);
    // 提取 SHA256 哈希值
    SHA256(str, strlen(str), hash);
    // 从字符串中提取 RSA 秘钥
    RSA *rsa = (prz_private_key_pem() ? ReadPrivateKeyFromString((char*)prz_private_key_pem()) : NULL);
    if (!rsa) {
        ERR_print_errors_fp(stderr);
        return;
    }
    // 根据前面提取的 哈希值 和 秘钥，进行 RSA 签名
    if (RSA_sign(NID_sha256, hash, SHA256_DIGEST_LENGTH, sign, &sig_len, rsa) != 1) {
        printf("RSA_sign failed\n");
        ERR_print_errors_fp(stderr);
        RSA_free(rsa);
        return;
    }
    // 转换成 base64 格式
    convert_base64(sign, sig_len < sizeof(sign) ? sig_len : sizeof(sign), sign_base64, sizeof(sign_base64));
    if (result) snprintf(result, len, "%s", sign_base64);

    RSA_free(rsa);
}

// OPENSSL 新版本接口，但是结果与 RSA_sign 不符，目前当做错误内容，看以后有没有可能完善
int PRZ_rsa_sign(char *sn, char *model, char * supplierCode, char *result, int len)
{
    char data[4096] = "";
    char postbody[4096] = "";
    char str[1024];
    unsigned char hash[SHA256_DIGEST_LENGTH] = {0};
    // unsigned char sign[4096] = "";
    // size_t sig_len = sizeof(sign) / sizeof(sign[0]);
    char time_str[32];
    getCurrentTime(time_str, sizeof(time_str));
    sprintf(str, "%s%s%s%s", sn, model, supplierCode, time_str);
    SHA256(str, strlen(str), hash);
    EVP_MD_CTX *md_ctx = EVP_MD_CTX_new();
    if (!md_ctx) { return 1; }
    EVP_PKEY *privKey = (prz_private_key_pem() ? load_private_key((char*)prz_private_key_pem()) : NULL);
    if (privKey == NULL) {
        printf("load_private_key failed\n");
        ERR_print_errors_fp(stderr);
        EVP_MD_CTX_free(md_ctx);
        return 1;
    }
    // 初始化签名操作
    EVP_PKEY_CTX *keyctx = NULL;
    if (EVP_DigestSignInit(md_ctx, NULL, EVP_sha256(), NULL, privKey) != 1) {
    // if (EVP_DigestSignInit(md_ctx, NULL, "SHA256", NULL, privKey) != 1) {
        printf("EVP_DigestSignInit failed\n");
        ERR_print_errors_fp(stderr);
        EVP_MD_CTX_free(md_ctx);
        EVP_PKEY_free(privKey);
        return 1;
    }
    
    // 执行签名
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
    printf("sig:\n");
    for (int i = 0; i < sig_len; i++) {
        printf("%02x", sign[i]);
    }
    printf("\n");

    // RSA *rsa = (prz_private_key_pem() ? ReadPrivateKeyFromString((char*)prz_private_key_pem()) : NULL);
    // RSA_sign(NID_sha256, hash, SHA256_DIGEST_LENGTH, sign, &sig_len, rsa);

/* Base64 */
    char sign_base64[4096] = {0};
    convert_base64(sign, sig_len, sign_base64, sizeof(sign_base64) / sizeof(sign_base64[0]));
/* Base64 */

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
