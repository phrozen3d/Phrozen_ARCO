#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdlib.h>
#include <pthread.h>
#include <ctype.h>
#include <signal.h>
#include <pthread.h>
#include "curl/curl.h"
#include "openssl/evp.h"
#include "cJSON.h"
#include "ota.h"
#include "MQTTClient.h"

#include <linux/socket.h>
#include <linux/if.h>
#include <linux/if_ether.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/ioctl.h>
#include <fcntl.h>

#ifdef PRZ_BUILD
#define DOWNLOAD_PATH "/tmp"
#define PRZ_CACERT "/etc/curlssl/cacert.pem"
#else
#define DOWNLOAD_PATH "/tmp"
#endif

int ams_dowm_states =0;
char G_ams_download_fullpath[256];

// #if TEST_VER
// #define Phrozen_URL_HEAD "/devicedev.phrozen3d.info"
// #else
// #define Phrozen_URL_HEAD "/device.phrozen3d.com"
// #endif

// #define Phrozen_OTA_URL_HEAD Phrozen_URL_HEAD"/mainboardVersionUpdate/getInfo.do7?"

int G_progress_states = 0;//

#define PROJ_NAME "Phrozen ARCO"
#define SW_VER  "16.16.25000"
#define HW_VER  "2.1.0"
#define Phrozen_OTA_URL_HEAD "/device.phrozen3d.com/mainboardVersionUpdate/getInfo.do7?"


void get_mac(const char *interface, char *out, int len)
{
    if (out == NULL || interface == NULL) return;

    unsigned char *ptr;
    struct ifreq ifr;
    int sock;
    strcpy(ifr.ifr_name, interface);
    strcpy(ifr.ifr_hwaddr.sa_data, "");
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (ioctl(sock, SIOCGIFHWADDR, &ifr) >= 0) {
        unsigned char *ptr = ifr.ifr_hwaddr.sa_data;
        snprintf(out, len, "%02x%02x%02x%02x%02x%02x", ptr[0],ptr[1],ptr[2],ptr[3],ptr[4],ptr[5]);
    }
    close(sock);
}

void get_ip(const char *interface, char *out, int len)
{
    if (out == NULL || interface == NULL) return;

    unsigned char *ptr;
    struct ifreq ifr;
    int sock;
    strcpy(ifr.ifr_name, interface);
    strcpy(ifr.ifr_hwaddr.sa_data, "");
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (ioctl(sock, SIOCGIFADDR, &ifr) >= 0) {
        unsigned char *ptr = ifr.ifr_hwaddr.sa_data;
        struct sockaddr_in saddr;
        memcpy(&saddr, &ifr.ifr_addr, sizeof(ifr.ifr_addr));
        snprintf(out, len, "%s", inet_ntoa(saddr.sin_addr));
    }
    close(sock);
}

void *ota = NULL;
void *report(void *argc)
{
    int *quit = (int *)argc;
    while (!(*quit)) {
        sleep(1);
        if (ota != NULL) {
            printf("\033[1A\033[K"); // 清除当前行
            printf("Download progress: %.2f%%\n", (double)ota_opt_get(ota, OTA_PROGRESS));
        }
    }
    return NULL;
}

#define ERROR_SM_SUCCESS 0           // 成功
#define ERROR_SM_INVALID_ARGUMENT -1 // 无效参数
#define ERROR_SM_OPENSSL_FAIL -2     // 失败
#define ERROR_SM_OPEN_FILE_FAIL -3   // 文件打开失败
int Base64Encode(const void *plaintext, size_t plainlen, char *ciphertext, size_t *cipherlen)
{
    if (!ciphertext) {
        *cipherlen = (plainlen + 2) / 3 * 4;
        return ERROR_SM_SUCCESS;
    }
    int nLen = EVP_EncodeBlock(ciphertext, (const unsigned char *)plaintext, (int)plainlen);
    if (nLen < 0) {
      return ERROR_SM_OPENSSL_FAIL;
    }
    *cipherlen = nLen;
    return ERROR_SM_SUCCESS;
}

void url_encode(char *src, char *dest, int dest_len)
{
    char *p = dest;
    for (int i = 0; src[i] != '\0' && (p - dest) < dest_len - 3; i++) {
        if (isalnum(src[i])) {
            *p++ = src[i];
        } else {
            snprintf(p, 4, "%%%02X", (unsigned char)src[i]);
            p += 3;
        }
    }
    *p = '\0';
}

const char PRZ_URL[] = "devicedev.phrozen3d.info/prod-api/printer/public/device_register";
char PRZ_SN[] = "000000155de1658f";
char PRZ_MODULE[] = "11";
char supplierCode[] = "CBD299";

int exitflag = 0;

void signal_handle(int sig)
{
    printf("[ %s ] %d\n", __func__, sig);
    if (sig == SIGKILL || sig == SIGTERM || sig == SIGINT) {
        exitflag = 1;
    }
    return;
}

state_code_t print_state;
char printing_file[256];
int layer_cur;
int layer_total;
int time_total;
int time_use;
int time_start; // ms
int print_id; // 打印任务 ID

#define TEST_PHOTO "/home/acen/workspace/fish.jpg"

void ota_callback(void *ctxt, void *cbctxt, EVENT_CODE_T event, void *data)
{
    printf("EVENT CB: %d\n", event);
    void *ota = ctxt;
    switch (event) {
        case EVENT_PARAM_GET:
            ota_opt_set(ota, OTA_DISP_AREA_WH, "1280x720");
            ota_opt_set(ota, OTA_DOWNLOAD_DIR, DOWNLOAD_PATH);
            ota_opt_set(ota, OTA_VERSION, SW_VER);
            ota_opt_set(ota, OTA_HARDWARE_VERSION, HW_VER);
            ota_opt_set(ota, OTA_DEVICE_SUPPLIER, supplierCode);
            break;
        case EVENT_MQTT_CONNECT:
        {
            char local_ip[32];
            get_ip("eth0", local_ip, sizeof(local_ip));
            printf("local_ip:%s\n", local_ip);
            ota_opt_set(ota, OTA_LOCAL_IP, local_ip);
            break;
        }
        case EVENT_BIND_SUCCESS:
            break;
        case EVENT_UNBIND:
            break;
        case EVENT_TAKE_PHOTO:
        {
            char recvdata[256] = "";
            mqtt_photo_upload(ota, TEST_PHOTO, recvdata, sizeof(recvdata), time_start, layer_cur, layer_total);
            printf("photo post: recvdata: \n%s\n", recvdata);
            break;
        }
        case EVENT_PRINTERINFO_QUERY:
            ota_mqtt_send_printerinfo(ctxt, print_state, printing_file, layer_cur, layer_total, time_use, time_total, time_start, print_id);
            break;
        case EVENT_PRINT_STOP:
            print_state = STATE_STOP;
            break;
        default:
            break;
    }
}


////////////////////////////////////////////
#define PORT 8809
#define BUFFER_SIZE 1024

// 函数声明
int connect_to_server(const char *ip, int port);
int send_message(int sock_fd, const char *message);

/**
 * 连接到服务器
 */
int connect_to_server(const char *ip, int port) {
    int sock_fd;
    struct sockaddr_in server_addr;

    if ((sock_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1) {
        perror("socket");
        return -1;
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);

    if (inet_pton(AF_INET, ip, &server_addr.sin_addr) <= 0) {
        perror("inet_pton");
        close(sock_fd);
        return -1;
    }

    if (connect(sock_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("connect");
        close(sock_fd);
        return -1;
    }

    printf("Connected to server at %s:%d\n", ip, port);
    return sock_fd;
}

/**
 * 发送消息（可选）
 */
int send_message(int sock_fd, const char *message) {
    if (send(sock_fd, message, strlen(message), 0) == -1) {
        perror("send");
        return -1;
    }
    printf("Sent: %s\n", message);
    return 0;
}
////////////////////////////////////////////
int G_sock = 0;
void *G_ota = NULL;
void *ota_data= NULL;
int G_install_sates = 0;

void *printer_thread(void *argc)
{
    sleep(10);

    const char *server_ip = "127.0.0.1";
    int sock_fd = connect_to_server(server_ip, PORT);
    if (sock_fd == -1) {
        fprintf(stderr, "Failed to connect to server.\n");
        exit(EXIT_FAILURE);
    }
    G_sock = sock_fd;

    // 可选：发送连接确认
    send_message(sock_fd, "{\"cmd\":\"connect_success\",\"sender\":\"PhrozenOTA\"}");

    char buffer[BUFFER_SIZE];
    char Lo_data[200];
    cJSON *json;
    const char *cmd;
    //const char *data;
    int old_version;
    int ams_version;
    int update_state_check;

    char sn[32] = "";
    char mac[20] = ""; 
    get_mac("eth0", mac, sizeof(mac));
    sprintf(sn, "0000%s", mac);


    cJSON *root ;
    cJSON *data ;

    printf("Waiting for JSON commands from server...\n");

    while (1) {
        ssize_t bytes_received = recv(sock_fd, buffer, BUFFER_SIZE - 1, 0);

        if (bytes_received > 0) {
            buffer[bytes_received] = '\0';  // 确保字符串结束

            // 尝试解析 JSON
            json = cJSON_Parse(buffer);
            if (json == NULL) {
                printf("❌ Invalid JSON received, skipping:\n%s\n", buffer);
                continue;  // 解析失败，丢弃
            }

            printf("buffer: %s\n", buffer);

            // 提取 "cmd" 字段
            cJSON *cmd_obj = cJSON_GetObjectItem(json, "cmd");
            if (cJSON_IsString(cmd_obj) && (cmd_obj->valuestring != NULL)) {
                cmd = cmd_obj->valuestring;
                printf("✅ Received command: %s\n", cmd);

                // 根据 cmd 做处理（示例）
                if (strcmp(cmd, "ota_update_check") == 0) {

                    ota_opt_set(G_ota, OTA_DOWNLOAD_STOP, 1);
                    ota_opt_set(ota_data, OTA_DOWNLOAD_STOP, 1);
                    printf("ota_opt_set state...\n");
                    sleep(1);

                    printf("👉 Executing: Check system state...\n");
                    cJSON *data_obj = cJSON_GetObjectItem(json, "data");
                    
                    if (cJSON_IsObject(data_obj)) {
                    // 从 data 对象中获取 old_version（它是一个数字）
                    cJSON *old_version_obj = cJSON_GetObjectItem(data_obj, "old_version");
                    cJSON *ams_version_obj = cJSON_GetObjectItem(data_obj, "ams_version");
        
                   if (cJSON_IsNumber(old_version_obj)&&cJSON_IsNumber(ams_version_obj)) {
                    old_version = old_version_obj->valueint;
                    printf("✅ Old version: %d\n", old_version); // 使用 %d 打印整数
                    ams_version = ams_version_obj->valueint;
                    printf("✅ Old version: %d\n", old_version); // 使用 %d 打印整数
                    update_state_check = 0;

                    // --- 开始构造 JSON ---
                    root = cJSON_CreateObject();
                    data = cJSON_CreateObject();

                    // 添加到根对象
                    cJSON_AddItemToObject(root, "cmd", cJSON_CreateString("ota_update_check"));
                    cJSON_AddItemToObject(root, "sender", cJSON_CreateString("PhrozenOTA"));

                    // char sn[32] = "";
                    // char mac[20] = ""; 
                    // get_mac("eth0", mac, sizeof(mac));
                    // sprintf(sn, "0000%s", mac);
                    // void *ota = ota_init(sn, PROJ_NAME, SW_VER, NULL, ota_callback);
                    // ota = ota_init(sn, PROJ_NAME, SW_VER, NULL, ota_callback);
                    // if (ota_update_check(ota) == 0) {
                    //     // 构建 data 对象
                    //     cJSON_AddNumberToObject(data, "new_version", G_new_version);
                    //     cJSON_AddNumberToObject(data, "update_state", 1);  // 1 = 有更新
                    //     cJSON_AddItemToObject(root, "data", data);

                    // }else
                    // {
                    //     cJSON_AddNumberToObject(data, "new_version", G_new_version);
                    //     cJSON_AddNumberToObject(data, "update_state", 0);  // 1 = 有更新
                    //     cJSON_AddItemToObject(root, "data", data);

                    // }
                    G_ota = ota_init(sn, PROJ_NAME, SW_VER, NULL, ota_callback);
                    if (ota_update_check(G_ota) == 0) {
                        // if(ams_version==0)
                        // {

                        // }
                        // 构建 data 对象
                        // cJSON_AddNumberToObject(data, "new_version", G_new_version);
                        // cJSON_AddNumberToObject(data, "update_state", 1);  // 1 = 有更新
                        // cJSON_AddItemToObject(root, "data", data);
                        update_state_check = 1;

                    }else
                    {
                        update_state_check = -1;
                        // cJSON_AddNumberToObject(data, "new_version", G_new_version);
                        // cJSON_AddNumberToObject(data, "update_state", 0);  // 1 = 有更新
                        // cJSON_AddItemToObject(root, "data", data);

                    }
                    printf("ams_dowm_states: %d\n", ams_dowm_states);
                    printf("G_ams_download_fullpath: %s\n", G_ams_download_fullpath);
                    if(ams_version != 0 && ams_dowm_states == 1)
                    {
                        printf("file_exists_in_zip: %d\n", ams_version);
                        memset(Lo_data,0,200);
                        sprintf(Lo_data,"%d.bin",ams_version);
                        if(file_exists_in_zip(G_ams_download_fullpath,Lo_data)==0)   ///////feizifuv
                        {
                            printf("update_state_check: %d\n", 2);
                            update_state_check =2;
                        }
                    }
                    if (update_state_check == 1 || update_state_check == 2) {
                        
                       
                        cJSON_AddNumberToObject(data, "new_version", G_new_version);
                        cJSON_AddNumberToObject(data, "update_state", update_state_check);  // 1 = 有更新
                        cJSON_AddItemToObject(root, "data", data);
                        

                    }else if (update_state_check == -1) {
                        
                       
                        cJSON_AddNumberToObject(data, "new_version", G_new_version);
                        cJSON_AddNumberToObject(data, "update_state", update_state_check);  // 1 = 有更新
                        cJSON_AddItemToObject(root, "data", data);
                        

                    }else
                    {
                        
                        cJSON_AddNumberToObject(data, "new_version", G_new_version);
                        cJSON_AddNumberToObject(data, "update_state", 0);  // 1 = 有更新
                        cJSON_AddItemToObject(root, "data", data);

                    }

                                        // 生成紧凑格式字符串（无空格、换行）
                    char *json_string = cJSON_PrintUnformatted(root);
                    if (json_string) {
                        // 发送出去
                        send_message(sock_fd,json_string);
                        free(json_string);  // cJSON_Print 分配的内存必须 free
                    }
                    // 释放 cJSON 对象（会自动释放 data）
                    cJSON_Delete(root);
                    // --- 结束 ---

                    } else {
                    printf("⚠️ Warning: 'old_version' not found or not a number\n");
                    }
                    }

                } else if (strcmp(cmd, "ota_update_nodowm_check") == 0) {
                    printf("👉 Executing: Check system state...\n");
                    cJSON *data_obj = cJSON_GetObjectItem(json, "data");
                    
                    if (cJSON_IsObject(data_obj)) {
                    // 从 data 对象中获取 old_version（它是一个数字）
                    cJSON *old_version_obj = cJSON_GetObjectItem(data_obj, "old_version");
                    cJSON *ams_version_obj = cJSON_GetObjectItem(data_obj, "ams_version");
        
                    if (cJSON_IsNumber(old_version_obj)&&cJSON_IsNumber(ams_version_obj)) {
                    old_version = old_version_obj->valueint;
                    printf("✅ Old version: %d\n", old_version); // 使用 %d 打印整数
                    ams_version = ams_version_obj->valueint;
                    printf("✅ Old version: %d\n", old_version); // 使用 %d 打印整数
                    update_state_check = 0;

                    // --- 开始构造 JSON ---
                    root = cJSON_CreateObject();
                    data = cJSON_CreateObject();

                    // 添加到根对象
                    cJSON_AddItemToObject(root, "cmd", cJSON_CreateString("ota_update_nodowm_check"));
                    cJSON_AddItemToObject(root, "sender", cJSON_CreateString("PhrozenOTA"));

                    // char sn[32] = "";
                    // char mac[20] = ""; 
                    // get_mac("eth0", mac, sizeof(mac));
                    // sprintf(sn, "0000%s", mac);
                    // void *ota = ota_init(sn, PROJ_NAME, SW_VER, NULL, ota_callback);

                    // ams_states  =  file_exists_in_zip(G_download_fullpath,"V25291.bin");
                    // printf("ams_states:%d\n",ams_states);


                    G_ota = ota_init(sn, PROJ_NAME, SW_VER, NULL, ota_callback);

                    printf("ota_opt_get(ota, OTA_NEW_VERSION);:\n");
                    printf("ota_opt_get(ota, OTA_NEW_VERSION);:%ld\n",ota_opt_get(G_ota, OTA_NEW_VERSION));

                    if (ota_update_check(G_ota) == 0) {
                        // if(ams_version==0)
                        // {

                        // }
                        // 构建 data 对象
                        // cJSON_AddNumberToObject(data, "new_version", G_new_version);
                        // cJSON_AddNumberToObject(data, "update_state", 1);  // 1 = 有更新
                        // cJSON_AddItemToObject(root, "data", data);
                        update_state_check = 1;

                    }else
                    {
                        update_state_check = 0;
                        // cJSON_AddNumberToObject(data, "new_version", G_new_version);
                        // cJSON_AddNumberToObject(data, "update_state", 0);  // 1 = 有更新
                        // cJSON_AddItemToObject(root, "data", data);

                    }
                    if(ams_version != 0 && ams_dowm_states == 1)  
                    {
                        printf("file_exists_in_zip: %d\n", ams_version);
                        memset(Lo_data,0,200);
                        sprintf(Lo_data,"%d.bin",ams_version);
                        if(file_exists_in_zip(G_ams_download_fullpath,Lo_data)==0)   ///////feizifuv
                        {
                            printf("update_state_check: %d\n", 2);
                            update_state_check =2;
                        }
                    }
                    if (update_state_check == 1 || update_state_check == 2) {
                        
                       
                        cJSON_AddNumberToObject(data, "new_version", G_new_version);
                        cJSON_AddNumberToObject(data, "update_state", update_state_check);  // 1 = 有更新
                        cJSON_AddItemToObject(root, "data", data);
                        

                    }else
                    {
                        
                        cJSON_AddNumberToObject(data, "new_version", G_new_version);
                        cJSON_AddNumberToObject(data, "update_state", 0);  // 1 = 有更新
                        cJSON_AddItemToObject(root, "data", data);

                    }

                                        // 生成紧凑格式字符串（无空格、换行）
                    char *json_string = cJSON_PrintUnformatted(root);
                    if (json_string) {
                        // 发送出去
                        send_message(sock_fd,json_string);
                        free(json_string);  // cJSON_Print 分配的内存必须 free
                    }
                    // 释放 cJSON 对象（会自动释放 data）
                    cJSON_Delete(root);
                    // --- 结束 ---

                    } else {
                    printf("⚠️ Warning: 'old_version' not found or not a number\n");
                    }
                    }

                } else if (strcmp(cmd, "ota_download_package") == 0) {

                    printf("update needed\n");
                    G_install_sates = 1;
                   

                }else if (strcmp(cmd, "ota_update_cancel_dowming") == 0) {

                    G_install_sates = 0;
                    ota_opt_set(G_ota, OTA_DOWNLOAD_STOP, 1);
                    printf("ota_update_cancel_dowming state...\n");
                    sleep(1);

                }else {
                    printf("buffer: %s\n", buffer);
                    printf("⚠️ Unknown command: %s\n", cmd);
                }
            } else {
                printf("❌ Missing or invalid 'cmd' field in JSON.\n");
            }

            // 释放 cJSON 对象
            cJSON_Delete(json);

        } else if (bytes_received == 0) {
            printf("Server disconnected.\n");
            exit(1);
            break;
        } else {
            perror("recv");
            break;
        }
        usleep(1000);
    }

    close(sock_fd);
    printf("Connection closed.\n");
    return 0;

}


int amsota_state_dowm = 300;
void *printer_thread_dowm(void *argc)
{
    while(1)
    {

        if(ams_dowm_states == 0 && amsota_state_dowm == 0)
        {
            ota_opt_set(ota_data, OTA_DOWNLOAD_STOP, 1);
            sleep(1);
            amsota_state_dowm = 300;

            if (ota_update_check(ota_data) == 0) {

            printf("update needed\n");
            G_progress_states = 0;

            printf("G_download_fullpath:%s\n",G_download_fullpath);

            memset(G_ams_download_fullpath,0,256);
            sprintf(G_ams_download_fullpath,"%s",G_download_fullpath);
            printf("G_ams_download_fullpath: %s\n", G_ams_download_fullpath);

            
            if(ota_download_package(ota_data, 1)==0)
            {
                ams_dowm_states = 1;
            }
            }

        }

        if(amsota_state_dowm > 0)
        {
            amsota_state_dowm--;
            //printf("amsota_state_dowm:%d\n",amsota_state_dowm);
        }

        sleep(1);
    }
    return 0;

}



#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAX_CMD_LEN 4096

// 检查字符串是否只包含安全字符
int is_safe_string(const char *str) {
    // if (!str || strlen(str) == 0) return 0;
    // for (int i = 0; str[i]; i++) {
    //     char c = str[i];
    //     if (!((c >= 'a' && c <= 'z') ||
    //           (c >= 'A' && c <= 'Z') ||
    //           (c >= '0' && c <= '9') ||
    //           c == '/' || c == '.' || c == '_' || c == '-' || c == '\\')) {
    //         return 0;
    //     }
    // }
    return 1;
}

// int file_exists_in_zip(const char *zip_path, const char *filename) {
//     // 输入验证
//     if (!zip_path || !filename || !is_safe_string(filename) || !is_safe_string(zip_path)) {
//         return -1;
//     }

//     // 检查文件是否存在且可读
//     if (access(zip_path, R_OK) != 0) {
//         return -1;
//     }

//     char command[MAX_CMD_LEN];
//     int len = snprintf(command, sizeof(command),
//              "unzip -Z1 \"%s\" | grep -Fxq \"%s\"",
//              zip_path, filename);

//     if (len < 0 || len >= MAX_CMD_LEN) {
//         return -1; // 格式化失败或溢出
//     }

//     int ret = system(command);
//     return (ret == 0) ? 1 : 0;
// }

/**
 * 安全地对文件名进行 Shell 转义，只使用反斜杠 \ 转义特殊字符
 * 结果可以直接用于 system("unzip ...")
 *
 * @param str: 可写缓冲区，存放文件名
 * @param buf_size: 缓冲区总大小
 * @return: 0 成功，-1 失败
 */
int shell_escape_filename(char *str, size_t buf_size)
{
    if (!str || buf_size == 0)
        return -1;
    if (str[0] == '\0')
        return 0;

    size_t len = strlen(str);
    if (len >= buf_size)
        return -1; // 非法输入

    // 最坏情况：每个字符都要加
    char *temp = (char *)malloc(len * 2 + 1);
    if (!temp)
        return -1;

    char *out_ptr = temp;
    for (size_t i = 0; i < len; i++)
    {
        unsigned char c = str[i];

        // 需要转义的字符：空格、括号、引号、$、`、\、|、&、;、<、> 等
        if (c == ' ' || c == '(' || c == ')' || c == '[' || c == ']' ||
            c == '{' || c == '}' || c == '*' || c == '?' || c == '$' ||
            c == '`' || c == '\\' || c == '"' || c == '\'' ||
            c == '|' || c == '&' || c == ';' || c == '<' || c == '>')
        {

            if (out_ptr - temp + 2 >= (int)(len * 2 + 1))
                break; // 安全检查
            *out_ptr++ = '\\';
            *out_ptr++ = c;
        }
        else
        {
            *out_ptr++ = c;
        }
    }
    *out_ptr = '\0';

    // 检查长度是否超出目标缓冲区
    size_t new_len = strlen(temp);
    if (new_len >= buf_size)
    {
        free(temp);
        return -1; // 目标缓冲区太小
    }

    strcpy(str, temp);
    free(temp);
    return 0;
}



int file_exists_in_zip(const char *Lo_zip_path, const char *Lo_filename) {

    char zip_path[200];
    char filename[200];

    
    memset(zip_path,0,200);
    memset(filename,0,200);

    strcat(zip_path,Lo_zip_path);
    strcat(filename,Lo_filename);

    printf("filename:%s\n",filename);
    printf("zip_path:%s\n",zip_path);


    // shell_escape_filename(zip_path,sizeof(zip_path));
    // shell_escape_filename(filename,sizeof(filename));
    printf("filename:%s\n",filename);
    printf("zip_path:%s\n",zip_path);

    // 输入验证
    printf("DEBUG: Checking input parameters...\n");
    if (!zip_path || !filename) {
        printf("DEBUG: zip_path or filename is NULL.\n");
        return -1;
    }
    if (!is_safe_string(filename)) {
        printf("DEBUG: filename failed safety check.\n");
        return -1;
    }
    if (!is_safe_string(zip_path)) {
        printf("DEBUG: zip_path failed safety check.\n");
        return -1;
    }
    printf("DEBUG: Input validation passed.\n");

    // 检查文件是否存在且可读
    printf("DEBUG: Checking if zip file '%s' exists and is readable...\n", zip_path);
    if (access(zip_path, R_OK) != 0) {
        perror("DEBUG: access() failed");
        printf("DEBUG: Zip file not accessible: %s\n", zip_path);
        return -1;
    }
    printf("DEBUG: Zip file is accessible.\n");

    char command[MAX_CMD_LEN];
    printf("DEBUG: Preparing unzip command for file '%s' in '%s'...\n", filename, zip_path);
    int len = snprintf(command, sizeof(command),
             "unzip -Z1 \"%s\" | grep -Fq \"%s\"",
             zip_path, filename);

    if (len < 0) {
        printf("DEBUG: snprintf failed (return < 0)\n");
        return -1;
    }
    if (len >= MAX_CMD_LEN) {
        printf("DEBUG: Command too long (len=%d, MAX_CMD_LEN=%d)\n", len, MAX_CMD_LEN);
        return -1;
    }
    printf("DEBUG: Command prepared: %s\n", command);

    printf("DEBUG: Executing system command...\n");
    int ret = system(command);
    printf("DEBUG: system() returned: %d\n", ret);

    if (ret == 0) {
        printf("DEBUG: File '%s' FOUND in zip archive.\n", filename);
        return 1;
    } else {
        printf("DEBUG: File '%s' NOT found in zip archive (or error occurred).\n", filename);
        return 0;
    }
}

extern int G_first_dowm;



int main()
{
    sleep(1);
    cJSON *root ;
    cJSON *data ;

    // MQTTClient_init_options mqtt_opt;
    // mqtt_opt.do_openssl_init = 1;
    // MQTTClient_global_init(&mqtt_opt);

    system("mkdir /tmp/update");
    sleep(1);
    system("sync");

    int ams_states = 0;

    char sn[32] = "";
    char mac[20] = ""; 
    get_mac("eth0", mac, sizeof(mac));
    sprintf(sn, "0000%s", mac);
    //G_first_dowm =0;
    
    ota_data = ota_init(sn, PROJ_NAME, SW_VER, NULL, ota_callback);
    ota_opt_set(ota_data, OTA_DOWNLOAD_DIR, "/tmp/update/");

    char local_ip[32];
    get_ip("eth0", local_ip, sizeof(local_ip));
    pthread_t pid;
    pthread_create(&pid, NULL, printer_thread, ota);

    pthread_t pid2;
    pthread_create(&pid2, NULL, printer_thread_dowm, ota);

    if (ota_update_check(ota_data) == 0) {

        printf("update needed\n");
        G_progress_states = 0;

        printf("G_download_fullpath:%s\n",G_download_fullpath);

        memset(G_ams_download_fullpath,0,256);
        sprintf(G_ams_download_fullpath,"%s",G_download_fullpath);
        printf("G_ams_download_fullpath: %s\n", G_ams_download_fullpath);

       
        if(ota_download_package(ota_data, 1)==0)
        {
            ams_dowm_states = 1;
        }

    }

    sleep(5);

    while(1)
    {
        sleep(1);
        if(G_install_sates == 1)
        {
            G_install_sates = 0;
             G_ota = ota_init(sn, PROJ_NAME, SW_VER, NULL, ota_callback);
                    if (ota_update_check(G_ota) == 0) {
                        G_progress_states = 1;
                        if(ota_download_package(G_ota, 1) == 0)
                        {
                            // --- 开始构造 JSON ---
                            root = cJSON_CreateObject();
                            data = cJSON_CreateObject();
                            // 添加到根对象
                            cJSON_AddItemToObject(root, "cmd", cJSON_CreateString("ota_download_package"));
                            cJSON_AddItemToObject(root, "sender", cJSON_CreateString("PhrozenOTA"));
                            // 构建 data 对象
                            cJSON_AddNumberToObject(data, "new_version", G_new_version);
                            cJSON_AddNumberToObject(data, "download_state", 1);  
                            cJSON_AddStringToObject(data,"download_fullpath",G_download_fullpath);

                            cJSON_AddItemToObject(root, "data", data);
                            // 生成紧凑格式字符串（无空格、换行）
                            char *json_string = cJSON_PrintUnformatted(root);
                            if (json_string) {
                                // 发送出去
                                send_message(G_sock,json_string);
                                free(json_string);  // cJSON_Print 分配的内存必须 free
                            }
                            // 释放 cJSON 对象（会自动释放 data）
                            cJSON_Delete(root);
                            // --- 结束 ---

                        }else{

                            // --- 开始构造 JSON ---
                            root = cJSON_CreateObject();
                            data = cJSON_CreateObject();
                            // 添加到根对象
                            cJSON_AddItemToObject(root, "cmd", cJSON_CreateString("ota_download_package"));
                            cJSON_AddItemToObject(root, "sender", cJSON_CreateString("PhrozenOTA"));
                            // 构建 data 对象
                            cJSON_AddNumberToObject(data, "new_version", G_new_version);
                            cJSON_AddNumberToObject(data, "download_state", 0);  

                            cJSON_AddItemToObject(root, "data", data);
                            // 生成紧凑格式字符串（无空格、换行）
                            char *json_string = cJSON_PrintUnformatted(root);
                            if (json_string) {
                                // 发送出去
                                send_message(G_sock,json_string);
                                free(json_string);  // cJSON_Print 分配的内存必须 free
                            }
                            // 释放 cJSON 对象（会自动释放 data）
                            cJSON_Delete(root);
                            // --- 结束 ---


                        }
                    }
        }
    }
    ota_exit(ota);
    return 0;
}