/*
*****************************************************************
作者: lancaigang260320
文件: main.c
功能: OTA(Over-The-Air)升级控制主程序
      - 本文件实现了Phrozen ARCO 3D打印机的OTA固件升级功能:
        1) OTA升级管理: 负责检测、下载和安装固件更新
           - 检测云端新版本可用性
           - 下载固件升级包到临时目录
           - 管理AMS(自动物料系统)固件更新
        2) 网络通信: 多种网络协议支持
           - TCP Socket: 与打印机主程序通信，接收升级指令
           - MQTT: 云端通信，支持设备绑定和状态上报
           - HTTP/CURL: 从服务器下载固件包
        3) 设备信息管理: 获取和管理设备标识
           - MAC地址获取: 用于生成设备唯一SN序列号
           - IP地址获取: 用于MQTT连接和本地通信
        4) 辅助功能:
           - Base64编码: 用于数据传输格式转换
           - URL编码: 处理特殊字符安全传输
           - ZIP文件检查: 验证升级包中的AMS固件
      - 升级流程概述:
        1) 启动时自动检查更新，预下载AMS固件到/tmp/update/
        2) 通过TCP Socket监听主程序的升级指令(端口8809)
        3) 收到ota_update_check指令后检测新版本
        4) 收到ota_download_package指令后下载完整升级包
        5) 下载完成后将路径和结果通过JSON返回给主程序
      - 支持的升级类型:
        - 主板固件升级: 完整的OTA包下载和验证
        - AMS固件升级: 从升级包中提取AMS .bin文件
      - 与其他模块的关系:
        - ota.h/ota.c: OTA核心库，提供版本检测和下载功能
        - MQTTClient: MQTT通信库，用于云端消息推送
        - cJSON: JSON解析和构建，处理通信数据格式
        - curl: HTTP下载库，获取固件升级包
      - 命令行参数: 无(独立后台运行)
      - TCP JSON指令协议:
        - ota_update_check: 检测是否有新版本
        - ota_update_nodowm_check: 仅检测不下载
        - ota_download_package: 下载升级包
        - ota_update_cancel_dowming: 取消正在进行的下载
*****************************************************************
*/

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
#include <stdint.h>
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
//lancaigang260320: PRZ版本固件下载临时目录;
#define DOWNLOAD_PATH "/tmp"
//lancaigang260320: PRZ版本SSL证书路径;
#define PRZ_CACERT "/etc/curlssl/cacert.pem"
#else
//lancaigang260320: 默认固件下载临时目录;
#define DOWNLOAD_PATH "/tmp"
#endif

//lancaigang260320: AMS固件下载状态，0=未下载，1=已下载;
int ams_dowm_states =0;
//lancaigang260320: AMS固件下载完整路径;
char G_ams_download_fullpath[256];

//lancaigang260320: 前向声明file_exists_in_zip函数;
int file_exists_in_zip(const char *zip_path, const char *filename);

// #if TEST_VER
// #define Phrozen_URL_HEAD "/devicedev.phrozen3d.info"
// #else
// #define Phrozen_URL_HEAD "/device.phrozen3d.com"
// #endif

// #define Phrozen_OTA_URL_HEAD Phrozen_URL_HEAD"/mainboardVersionUpdate/getInfo.do7?"

//lancaigang260320: 下载进度状态，0=未开始，1=进行中;
int G_progress_states = 0;

//lancaigang260320: 项目名称常量;
#define PROJ_NAME "Phrozen ARCO"
//lancaigang260320: 软件版本号;
#define SW_VER  "16.16.25099"



//lancaigang260320: 硬件版本号;
#define HW_VER  "2.1.0"
//lancaigang260320: Phrozen OTA服务器API地址;
#define Phrozen_OTA_URL_HEAD "/device.phrozen3d.com/mainboardVersionUpdate/getInfo.do7?"

/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: get_mac
功能: 获取指定网络接口的MAC地址
参数:
  - interface : 网络接口名称(如"eth0")
  - out       : 输出缓冲区，存储MAC地址字符串
  - len       : 输出缓冲区大小
返回值: void
说明:
  主逻辑:
  1) 参数有效性检查
  2) 创建socket并设置接口名称
  3) 通过ioctl获取硬件地址
  4) 将6字节MAC格式化为12位十六进制字符串
*****************************************************************
*/
void get_mac(const char *interface, char *out, int len)
{
    //lancaigang260320: 参数有效性检查;
    if (out == NULL || interface == NULL) return;

    unsigned char *ptr;
    struct ifreq ifr;
    int sock;
    //lancaigang260320: 设置要查询的网络接口名称;
    strcpy(ifr.ifr_name, interface);
    strcpy(ifr.ifr_hwaddr.sa_data, "");
    //lancaigang260320: 创建socket用于ioctl调用;
    sock = socket(AF_INET, SOCK_STREAM, 0);
    //lancaigang260320: 获取硬件地址(MAC);
    if (ioctl(sock, SIOCGIFHWADDR, &ifr) >= 0) {
        unsigned char *ptr = ifr.ifr_hwaddr.sa_data;
        //lancaigang260320: 格式化为12位十六进制字符串;
        snprintf(out, len, "%02x%02x%02x%02x%02x%02x", ptr[0],ptr[1],ptr[2],ptr[3],ptr[4],ptr[5]);
    }
    close(sock);
}

/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: get_ip
功能: 获取指定网络接口的IP地址
参数:
  - interface : 网络接口名称(如"eth0")
  - out       : 输出缓冲区，存储IP地址字符串
  - len       : 输出缓冲区大小
返回值: void
说明:
  主逻辑:
  1) 参数有效性检查
  2) 创建socket并设置接口名称
  3) 通过ioctl获取接口地址
  4) 将网络字节序地址转换为点分十进制字符串
*****************************************************************
*/
void get_ip(const char *interface, char *out, int len)
{
    //lancaigang260320: 参数有效性检查;
    if (out == NULL || interface == NULL) return;

    unsigned char *ptr;
    struct ifreq ifr;
    int sock;
    //lancaigang260320: 设置要查询的网络接口名称;
    strcpy(ifr.ifr_name, interface);
    strcpy(ifr.ifr_hwaddr.sa_data, "");
    //lancaigang260320: 创建socket用于ioctl调用;
    sock = socket(AF_INET, SOCK_STREAM, 0);
    //lancaigang260320: 获取接口IP地址;
    if (ioctl(sock, SIOCGIFADDR, &ifr) >= 0) {
        unsigned char *ptr = ifr.ifr_hwaddr.sa_data;
        struct sockaddr_in saddr;
        memcpy(&saddr, &ifr.ifr_addr, sizeof(ifr.ifr_addr));
        //lancaigang260320: 转换为点分十进制格式;
        snprintf(out, len, "%s", inet_ntoa(saddr.sin_addr));
    }
    close(sock);
}

//lancaigang260320: OTA实例句柄(report线程使用);
void *ota = NULL;

/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: report
功能: 下载进度报告线程，周期性打印下载百分比
参数:
  - argc : 退出标志指针(int*)
返回值: void* - NULL
说明:
  主逻辑:
  1) 循环等待直到退出标志置位
  2) 每秒清除当前行并打印下载进度
  3) 退出时返回NULL
*****************************************************************
*/
void *report(void *argc)
{
    int *quit = (int *)argc;
    //lancaigang260320: 循环直到退出标志置位;
    while (!(*quit)) {
        sleep(1);
        if (ota != NULL) {
            //lancaigang260320: 清除当前行并打印进度;
            printf("\033[1A\033[K");
            printf("Download progress: %.2f%%\n", (double)ota_opt_get(ota, OTA_PROGRESS));
        }
    }
    return NULL;
}

//lancaigang260320: 错误码定义-成功;
#define ERROR_SM_SUCCESS 0
//lancaigang260320: 错误码定义-无效参数;
#define ERROR_SM_INVALID_ARGUMENT -1
//lancaigang260320: 错误码定义-OpenSSL操作失败;
#define ERROR_SM_OPENSSL_FAIL -2
//lancaigang260320: 错误码定义-文件打开失败;
#define ERROR_SM_OPEN_FILE_FAIL -3

/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: Base64Encode
功能: 将二进制数据编码为Base64字符串
参数:
  - plaintext  : 输入的原始二进制数据
  - plainlen   : 原始数据长度
  - ciphertext : 输出的Base64字符串缓冲区
  - cipherlen  : 输入时为缓冲区大小，输出时为实际长度
返回值: int - ERROR_SM_SUCCESS成功，ERROR_SM_OPENSSL_FAIL失败
说明:
  主逻辑:
  1) 若ciphertext为NULL，计算所需缓冲区大小
  2) 调用EVP_EncodeBlock执行Base64编码
  3) 返回编码后的长度
*****************************************************************
*/
int Base64Encode(const void *plaintext, size_t plainlen, char *ciphertext, size_t *cipherlen)
{
    //lancaigang260320: 仅计算所需缓冲区大小;
    if (!ciphertext) {
        *cipherlen = (plainlen + 2) / 3 * 4;
        return ERROR_SM_SUCCESS;
    }
    //lancaigang260320: 执行Base64编码;
    int nLen = EVP_EncodeBlock(ciphertext, (const unsigned char *)plaintext, (int)plainlen);
    if (nLen < 0) {
      return ERROR_SM_OPENSSL_FAIL;
    }
    *cipherlen = nLen;
    return ERROR_SM_SUCCESS;
}

/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: url_encode
功能: 对字符串进行URL编码，将特殊字符转换为%XX格式
参数:
  - src      : 源字符串
  - dest     : 目标缓冲区
  - dest_len : 目标缓冲区大小
返回值: void
说明:
  主逻辑:
  1) 遍历源字符串每个字符
  2) 字母数字字符直接复制
  3) 特殊字符转换为%XX格式
  4) 添加字符串结束符
*****************************************************************
*/
void url_encode(char *src, char *dest, int dest_len)
{
    char *p = dest;
    //lancaigang260320: 遍历源字符串;
    for (int i = 0; src[i] != '\0' && (p - dest) < dest_len - 3; i++) {
        //lancaigang260320: 字母数字直接复制;
        if (isalnum(src[i])) {
            *p++ = src[i];
        } else {
            //lancaigang260320: 特殊字符转换为%XX;
            snprintf(p, 4, "%%%02X", (unsigned char)src[i]);
            p += 3;
        }
    }
    *p = '\0';
}

//lancaigang260320: Phrozen设备注册API地址;
const char PRZ_URL[] = "devicedev.phrozen3d.info/prod-api/printer/public/device_register";
//lancaigang260320: 设备序列号(默认值);
char PRZ_SN[] = "000000155de1658f";
//lancaigang260320: 模块标识;
char PRZ_MODULE[] = "11";
//lancaigang260320: 供应商代码;
char supplierCode[] = "CBD299";

//lancaigang260320: 程序退出标志;
int exitflag = 0;

/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: signal_handle
功能: 信号处理函数，捕获终止信号设置退出标志
参数:
  - sig : 接收到的信号编号
返回值: void
说明:
  主逻辑:
  1) 打印接收到的信号
  2) 若为KILL/TERM/INT信号，设置退出标志
*****************************************************************
*/
void signal_handle(int sig)
{
    printf("[ %s ] %d\n", __func__, sig);
    //lancaigang260320: 终止信号处理;
    if (sig == SIGKILL || sig == SIGTERM || sig == SIGINT) {
        exitflag = 1;
    }
    return;
}

//lancaigang260320: 打印机状态码;
state_code_t print_state;
//lancaigang260320: 当前打印文件名;
char printing_file[256];
//lancaigang260320: 当前层数;
int layer_cur;
//lancaigang260320: 总层数;
int layer_total;
//lancaigang260320: 总打印时间(秒);
int time_total;
//lancaigang260320: 已用时间(秒);
int time_use;
//lancaigang260320: 打印开始时间(毫秒);
int time_start;
//lancaigang260320: 打印任务ID;
int print_id;

//lancaigang260320: 测试用照片路径;
#define TEST_PHOTO "/home/acen/workspace/fish.jpg"

/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: ota_callback
功能: OTA事件回调函数，处理各种OTA相关事件
参数:
  - ctxt   : OTA上下文句柄
  - cbctxt : 回调上下文(未使用)
  - event  : 事件代码
  - data   : 事件相关数据(未使用)
返回值: void
说明:
  主逻辑:
  1) 根据事件类型分支处理
  2) EVENT_PARAM_GET: 设置设备参数
  3) EVENT_MQTT_CONNECT: 获取并设置本地IP
  4) EVENT_TAKE_PHOTO: 上传照片
  5) EVENT_PRINTERINFO_QUERY: 发送打印机状态
  6) EVENT_PRINT_STOP: 更新打印状态为停止
*****************************************************************
*/
void ota_callback(void *ctxt, void *cbctxt, EVENT_CODE_T event, void *data)
{
    printf("EVENT CB: %d\n", event);
    void *ota = ctxt;
    //lancaigang260320: 根据事件类型分支处理;
    switch (event) {
        case EVENT_PARAM_GET:
            //lancaigang260320: 设置设备参数信息;
            ota_opt_set(ota, OTA_DISP_AREA_WH, "1280x720");
            ota_opt_set(ota, OTA_DOWNLOAD_DIR, DOWNLOAD_PATH);
            ota_opt_set(ota, OTA_VERSION, SW_VER);
            ota_opt_set(ota, OTA_HARDWARE_VERSION, HW_VER);
            ota_opt_set(ota, OTA_DEVICE_SUPPLIER, supplierCode);
            break;
        case EVENT_MQTT_CONNECT:
        {
            //lancaigang260320: 获取本地IP并设置;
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
            //lancaigang260320: 拍照上传到云端;
            char recvdata[256] = "";
            mqtt_photo_upload(ota, TEST_PHOTO, recvdata, sizeof(recvdata), time_start, layer_cur, layer_total);
            printf("photo post: recvdata: \n%s\n", recvdata);
            break;
        }
        case EVENT_PRINTERINFO_QUERY:
            //lancaigang260320: 发送打印机状态信息;
            ota_mqtt_send_printerinfo(ctxt, print_state, printing_file, layer_cur, layer_total, time_use, time_total, time_start, print_id);
            break;
        case EVENT_PRINT_STOP:
            //lancaigang260320: 更新打印状态为停止;
            print_state = STATE_STOP;
            break;
        default:
            break;
    }
}


//lancaigang260320: TCP服务器端口;
#define PORT 8809
//lancaigang260320: 接收缓冲区大小;
#define BUFFER_SIZE 1024

//lancaigang260320: 函数声明;
int connect_to_server(const char *ip, int port);
int send_message(int sock_fd, const char *message);

/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: connect_to_server
功能: 创建TCP连接到指定服务器
参数:
  - ip   : 服务器IP地址
  - port : 服务器端口
返回值: int - 成功返回socket描述符，失败返回-1
说明:
  主逻辑:
  1) 创建TCP socket
  2) 配置服务器地址结构
  3) 执行connect连接
  4) 连接成功打印信息并返回socket
*****************************************************************
*/
int connect_to_server(const char *ip, int port) {
    int sock_fd;
    struct sockaddr_in server_addr;

    //lancaigang260320: 创建TCP socket;
    if ((sock_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1) {
        perror("socket");
        return -1;
    }

    //lancaigang260320: 配置服务器地址;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);

    //lancaigang260320: 转换IP地址格式;
    if (inet_pton(AF_INET, ip, &server_addr.sin_addr) <= 0) {
        perror("inet_pton");
        close(sock_fd);
        return -1;
    }

    //lancaigang260320: 执行连接;
    if (connect(sock_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("connect");
        close(sock_fd);
        return -1;
    }

    printf("Connected to server at %s:%d\n", ip, port);
    return sock_fd;
}

/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: send_message
功能: 通过TCP socket发送消息
参数:
  - sock_fd : socket描述符
  - message : 要发送的消息字符串
返回值: int - 成功返回0，失败返回-1
说明:
  主逻辑:
  1) 调用send发送消息
  2) 发送失败打印错误信息
  3) 发送成功打印确认信息
*****************************************************************
*/
int send_message(int sock_fd, const char *message) {
    //lancaigang260320: 发送消息;
    if (send(sock_fd, message, strlen(message), 0) == -1) {
        perror("send");
        return -1;
    }
    printf("Sent: %s\n", message);
    return 0;
}

//lancaigang260320: 全局socket描述符;
int G_sock = 0;
//lancaigang260320: 全局OTA实例句柄;
void *G_ota = NULL;
//lancaigang260320: OTA数据下载实例句柄;
void *ota_data= NULL;
//lancaigang260320: 安装状态标志;
int G_install_sates = 0;

/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: printer_thread
功能: 打印机通信线程，接收并处理主程序的JSON指令
参数:
  - argc : 线程参数(未使用)
返回值: void* - 0
说明:
  主逻辑:
  1) 等待10秒后连接本地主程序TCP服务器
  2) 发送连接确认消息
  3) 循环接收JSON指令并解析
  4) 处理ota_update_check: 检测新版本
  5) 处理ota_update_nodowm_check: 仅检测不下载
  6) 处理ota_download_package: 触发下载
  7) 处理ota_update_cancel_dowming: 取消下载
*****************************************************************
*/
void *printer_thread(void *argc)
{
    //lancaigang260320: 等待主程序启动完成;
    sleep(10);

    const char *server_ip = "127.0.0.1";
    //lancaigang260325: 循环重试连接, 直到连接成功, 避免主程序尚未就绪导致连接失败后 exit;
    int sock_fd = -1;
    while (sock_fd == -1) {
        sock_fd = connect_to_server(server_ip, PORT);
        if (sock_fd == -1) {
            fprintf(stderr, "Failed to connect to server, retrying in 5s...\n");
            sleep(5);
        }
    }
    G_sock = sock_fd;

    //lancaigang260320: 发送连接确认;
    send_message(sock_fd, "{\"cmd\":\"connect_success\",\"sender\":\"PhrozenOTA\"}");

    char buffer[BUFFER_SIZE];
    char Lo_data[200];
    cJSON *json;
    const char *cmd;
    int old_version;
    int ams_version;
    int update_state_check;

    //lancaigang260320: 获取设备MAC生成SN;
    char sn[32] = "";
    char mac[20] = ""; 
    get_mac("eth0", mac, sizeof(mac));
    sprintf(sn, "0000%s", mac);


    cJSON *root ;
    cJSON *data ;

    printf("Waiting for JSON commands from server...\n");

    //lancaigang260320: 主循环接收处理指令;
    while (1) {
        ssize_t bytes_received = recv(sock_fd, buffer, BUFFER_SIZE - 1, 0);

        if (bytes_received > 0) {
            //lancaigang260320: 确保字符串结束;
            buffer[bytes_received] = '\0';

            //lancaigang260320: 解析JSON;
            json = cJSON_Parse(buffer);
            if (json == NULL) {
                printf("❌ Invalid JSON received, skipping:\n%s\n", buffer);
                continue;
            }

            printf("buffer: %s\n", buffer);

            //lancaigang260320: 提取cmd字段;
            cJSON *cmd_obj = cJSON_GetObjectItem(json, "cmd");
            if (cJSON_IsString(cmd_obj) && (cmd_obj->valuestring != NULL)) {
                cmd = cmd_obj->valuestring;
                printf("✅ Received command: %s\n", cmd);

                //lancaigang260320: 处理ota_update_check指令;
                if (strcmp(cmd, "ota_update_check") == 0) {

                    //lancaigang260320: 停止正在进行的下载;
                    /* ota_opt_set(G_ota, OTA_DOWNLOAD_STOP, 1); */  // lancaigang260320
                    ota_opt_set(G_ota, OTA_DOWNLOAD_STOP, (void*)(intptr_t)1);  // lancaigang260320
                    /* ota_opt_set(ota_data, OTA_DOWNLOAD_STOP, 1); */  // lancaigang260320
                    ota_opt_set(ota_data, OTA_DOWNLOAD_STOP, (void*)(intptr_t)1);  // lancaigang260320
                    printf("ota_opt_set state...\n");
                    sleep(1);

                    printf("👉 Executing: Check system state...\n");
                    cJSON *data_obj = cJSON_GetObjectItem(json, "data");
                    
                    if (cJSON_IsObject(data_obj)) {
                    //lancaigang260320: 获取old_version和ams_version;
                    cJSON *old_version_obj = cJSON_GetObjectItem(data_obj, "old_version");
                    cJSON *ams_version_obj = cJSON_GetObjectItem(data_obj, "ams_version");
        
                   if (cJSON_IsNumber(old_version_obj)&&cJSON_IsNumber(ams_version_obj)) {
                    old_version = old_version_obj->valueint;
                    printf("✅ Old version: %d\n", old_version);
                    ams_version = ams_version_obj->valueint;
                    printf("✅ Old version: %d\n", old_version);
                    update_state_check = 0;

                    //lancaigang260320: 构造JSON响应;
                    root = cJSON_CreateObject();
                    data = cJSON_CreateObject();

                    //lancaigang260320: 添加命令和发送者字段;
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
                    //lancaigang260320: 初始化OTA并检查更新;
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
                    //lancaigang260320: 检查AMS固件是否存在于下载包中;
                    if(ams_version != 0 && ams_dowm_states == 1)
                    {
                        printf("file_exists_in_zip: %d\n", ams_version);
                        memset(Lo_data,0,200);
                        sprintf(Lo_data,"%d.bin",ams_version);
                        if(file_exists_in_zip(G_ams_download_fullpath,Lo_data)==0)
                        {
                            printf("update_state_check: %d\n", 2);
                            update_state_check =2;
                        }
                    }
                    //lancaigang260320: 根据检查结果构建响应;
                    if (update_state_check == 1 || update_state_check == 2) {
                        
                       
                        cJSON_AddNumberToObject(data, "new_version", G_new_version);
                        cJSON_AddNumberToObject(data, "update_state", update_state_check);
                        cJSON_AddItemToObject(root, "data", data);
                        

                    }else if (update_state_check == -1) {
                        
                       
                        cJSON_AddNumberToObject(data, "new_version", G_new_version);
                        cJSON_AddNumberToObject(data, "update_state", update_state_check);
                        cJSON_AddItemToObject(root, "data", data);
                        

                    }else
                    {
                        
                        cJSON_AddNumberToObject(data, "new_version", G_new_version);
                        cJSON_AddNumberToObject(data, "update_state", 0);
                        cJSON_AddItemToObject(root, "data", data);

                    }

                    //lancaigang260320: 生成并发送JSON响应;
                    char *json_string = cJSON_PrintUnformatted(root);
                    if (json_string) {
                        send_message(sock_fd,json_string);
                        free(json_string);
                    }
                    //lancaigang260320: 释放JSON对象;
                    cJSON_Delete(root);

                    } else {
                    printf("⚠️ Warning: 'old_version' not found or not a number\n");
                    }
                    }

                //lancaigang260320: 处理ota_update_nodowm_check指令;
                } else if (strcmp(cmd, "ota_update_nodowm_check") == 0) {
                    printf("👉 Executing: Check system state...\n");
                    cJSON *data_obj = cJSON_GetObjectItem(json, "data");
                    
                    if (cJSON_IsObject(data_obj)) {
                    //lancaigang260320: 获取版本信息;
                    cJSON *old_version_obj = cJSON_GetObjectItem(data_obj, "old_version");
                    cJSON *ams_version_obj = cJSON_GetObjectItem(data_obj, "ams_version");
        
                    if (cJSON_IsNumber(old_version_obj)&&cJSON_IsNumber(ams_version_obj)) {
                    old_version = old_version_obj->valueint;
                    printf("✅ Old version: %d\n", old_version);
                    ams_version = ams_version_obj->valueint;
                    printf("✅ Old version: %d\n", old_version);
                    update_state_check = 0;

                    //lancaigang260320: 构造JSON响应;
                    root = cJSON_CreateObject();
                    data = cJSON_CreateObject();

                    //lancaigang260320: 添加命令和发送者;
                    cJSON_AddItemToObject(root, "cmd", cJSON_CreateString("ota_update_nodowm_check"));
                    cJSON_AddItemToObject(root, "sender", cJSON_CreateString("PhrozenOTA"));

                    // char sn[32] = "";
                    // char mac[20] = ""; 
                    // get_mac("eth0", mac, sizeof(mac));
                    // sprintf(sn, "0000%s", mac);
                    // void *ota = ota_init(sn, PROJ_NAME, SW_VER, NULL, ota_callback);

                    // ams_states  =  file_exists_in_zip(G_download_fullpath,"V25291.bin");
                    // printf("ams_states:%d\n",ams_states);


                    //lancaigang260320: 初始化OTA并检查;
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
                    //lancaigang260320: 检查AMS固件状态;
                    if(ams_version != 0 && ams_dowm_states == 1)  
                    {
                        printf("file_exists_in_zip: %d\n", ams_version);
                        memset(Lo_data,0,200);
                        sprintf(Lo_data,"%d.bin",ams_version);
                        if(file_exists_in_zip(G_ams_download_fullpath,Lo_data)==0)
                        {
                            printf("update_state_check: %d\n", 2);
                            update_state_check =2;
                        }
                    }
                    //lancaigang260320: 构建响应数据;
                    if (update_state_check == 1 || update_state_check == 2) {
                        
                       
                        cJSON_AddNumberToObject(data, "new_version", G_new_version);
                        cJSON_AddNumberToObject(data, "update_state", update_state_check);
                        cJSON_AddItemToObject(root, "data", data);
                        

                    }else
                    {
                        
                        cJSON_AddNumberToObject(data, "new_version", G_new_version);
                        cJSON_AddNumberToObject(data, "update_state", 0);
                        cJSON_AddItemToObject(root, "data", data);

                    }

                    //lancaigang260320: 发送响应;
                    char *json_string = cJSON_PrintUnformatted(root);
                    if (json_string) {
                        send_message(sock_fd,json_string);
                        free(json_string);
                    }
                    //lancaigang260320: 释放JSON对象;
                    cJSON_Delete(root);

                    } else {
                    printf("⚠️ Warning: 'old_version' not found or not a number\n");
                    }
                    }

                //lancaigang260320: 处理ota_download_package指令;
                } else if (strcmp(cmd, "ota_download_package") == 0) {

                    printf("update needed\n");
                    //lancaigang260320: 设置安装状态触发下载;
                    G_install_sates = 1;
                   

                //lancaigang260320: 处理ota_update_cancel_dowming指令;
                }else if (strcmp(cmd, "ota_update_cancel_dowming") == 0) {

                    //lancaigang260320: 取消下载;
                    G_install_sates = 0;
                    /* ota_opt_set(G_ota, OTA_DOWNLOAD_STOP, 1); */  // lancaigang260320
                    ota_opt_set(G_ota, OTA_DOWNLOAD_STOP, (void*)(intptr_t)1);  // lancaigang260320
                    printf("ota_update_cancel_dowming state...\n");
                    sleep(1);

                }else {
                    printf("buffer: %s\n", buffer);
                    printf("⚠️ Unknown command: %s\n", cmd);
                }
            } else {
                printf("❌ Missing or invalid 'cmd' field in JSON.\n");
            }

            //lancaigang260320: 释放JSON对象;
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


//lancaigang260320: AMS下载状态倒计时初始值;
int amsota_state_dowm = 300;

/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: printer_thread_dowm
功能: AMS固件后台下载线程，周期性检查并下载AMS更新
参数:
  - argc : 线程参数(未使用)
返回值: void* - 0
说明:
  主逻辑:
  1) 循环等待下载条件满足
  2) 当ams_dowm_states=0且倒计时到0时检查更新
  3) 检测到更新后下载到/tmp/update/
  4) 下载成功后设置ams_dowm_states=1
  5) 倒计时递减控制检查频率
*****************************************************************
*/
void *printer_thread_dowm(void *argc)
{
    //lancaigang260320: 主循环;
    while(1)
    {

        //lancaigang260320: 条件满足时执行下载;
        if(ams_dowm_states == 0 && amsota_state_dowm == 0)
        {
            //lancaigang260320: 停止之前的下载;
            /* ota_opt_set(ota_data, OTA_DOWNLOAD_STOP, 1); */  // lancaigang260320
            ota_opt_set(ota_data, OTA_DOWNLOAD_STOP, (void*)(intptr_t)1);  // lancaigang260320
            sleep(1);
            //lancaigang260320: 重置倒计时;
            amsota_state_dowm = 300;

            //lancaigang260320: 检查并下载更新;
            if (ota_update_check(ota_data) == 0) {

            printf("update needed\n");
            G_progress_states = 0;

            printf("G_download_fullpath:%s\n",G_download_fullpath);

            //lancaigang260320: 保存AMS下载路径;
            memset(G_ams_download_fullpath,0,256);
            sprintf(G_ams_download_fullpath,"%s",G_download_fullpath);
            printf("G_ams_download_fullpath: %s\n", G_ams_download_fullpath);

            //lancaigang260320: 执行下载;
            if(ota_download_package(ota_data, 1)==0)
            {
                ams_dowm_states = 1;
            }
            }

        }

        //lancaigang260320: 倒计时递减;
        if(amsota_state_dowm > 0)
        {
            amsota_state_dowm--;
        }

        sleep(1);
    }
    return 0;

}



#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

//lancaigang260320: 命令行最大长度;
#define MAX_CMD_LEN 4096

/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: is_safe_string
功能: 检查字符串是否只包含安全字符(当前始终返回1)
参数:
  - str : 要检查的字符串
返回值: int - 1安全，0不安全
说明:
  主逻辑:
  1) 当前实现直接返回1(安全)
  2) 注释掉的代码检查字母数字和路径字符
*****************************************************************
*/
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

/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: main_shell_escape_filename
功能: 对文件名进行Shell转义，使用反斜杠转义特殊字符
参数:
  - str      : 输入输出缓冲区，存放文件名
  - buf_size : 缓冲区总大小
返回值: int - 0成功，-1失败
说明:
  主逻辑:
  1) 参数有效性检查
  2) 分配临时缓冲区(最坏情况每字符加反斜杠)
  3) 遍历字符串，特殊字符前加反斜杠
  4) 检查结果长度不超出目标缓冲区
  5) 复制结果并释放临时缓冲区
*****************************************************************
*/
int main_shell_escape_filename(char *str, size_t buf_size)
{
    //lancaigang260320: 参数有效性检查;
    if (!str || buf_size == 0)
        return -1;
    if (str[0] == '\0')
        return 0;

    size_t len = strlen(str);
    if (len >= buf_size)
        return -1;

    //lancaigang260320: 分配临时缓冲区;
    char *temp = (char *)malloc(len * 2 + 1);
    if (!temp)
        return -1;

    char *out_ptr = temp;
    //lancaigang260320: 遍历并转义特殊字符;
    for (size_t i = 0; i < len; i++)
    {
        unsigned char c = str[i];

        //lancaigang260320: 需要转义的特殊字符;
        if (c == ' ' || c == '(' || c == ')' || c == '[' || c == ']' ||
            c == '{' || c == '}' || c == '*' || c == '?' || c == '$' ||
            c == '`' || c == '\\' || c == '"' || c == '\'' ||
            c == '|' || c == '&' || c == ';' || c == '<' || c == '>')
        {

            if (out_ptr - temp + 2 >= (int)(len * 2 + 1))
                break;
            *out_ptr++ = '\\';
            *out_ptr++ = c;
        }
        else
        {
            *out_ptr++ = c;
        }
    }
    *out_ptr = '\0';

    //lancaigang260320: 检查长度是否超出目标缓冲区;
    size_t new_len = strlen(temp);
    if (new_len >= buf_size)
    {
        free(temp);
        return -1;
    }

    strcpy(str, temp);
    free(temp);
    return 0;
}


/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: file_exists_in_zip
功能: 检查ZIP压缩包中是否存在指定文件
参数:
  - Lo_zip_path : ZIP文件路径
  - Lo_filename : 要查找的文件名
返回值: int - 1存在，0不存在，-1错误
说明:
  主逻辑:
  1) 复制参数到本地缓冲区
  2) 进行输入验证
  3) 检查ZIP文件是否存在且可读
  4) 构建unzip命令并执行
  5) 根据grep返回值判断文件是否存在
*****************************************************************
*/
int file_exists_in_zip(const char *Lo_zip_path, const char *Lo_filename) {

    char zip_path[200];
    char filename[200];

    //lancaigang260320: 复制参数到本地缓冲区;
    memset(zip_path,0,200);
    memset(filename,0,200);

    strcat(zip_path,Lo_zip_path);
    strcat(filename,Lo_filename);

    printf("filename:%s\n",filename);
    printf("zip_path:%s\n",zip_path);


    // main_shell_escape_filename(zip_path,sizeof(zip_path));
    // main_shell_escape_filename(filename,sizeof(filename));
    printf("filename:%s\n",filename);
    printf("zip_path:%s\n",zip_path);

    //lancaigang260320: 输入验证;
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

    //lancaigang260320: 检查ZIP文件是否存在且可读;
    printf("DEBUG: Checking if zip file '%s' exists and is readable...\n", zip_path);
    if (access(zip_path, R_OK) != 0) {
        perror("DEBUG: access() failed");
        printf("DEBUG: Zip file not accessible: %s\n", zip_path);
        return -1;
    }
    printf("DEBUG: Zip file is accessible.\n");

    //lancaigang260320: 构建unzip命令;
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

    //lancaigang260320: 执行命令检查文件;
    printf("DEBUG: Executing system command...\n");
    int ret = system(command);
    printf("DEBUG: system() returned: %d\n", ret);

    //lancaigang260320: 根据返回值判断结果;
    if (ret == 0) {
        printf("DEBUG: File '%s' FOUND in zip archive.\n", filename);
        return 1;
    } else {
        printf("DEBUG: File '%s' NOT found in zip archive (or error occurred).\n", filename);
        return 0;
    }
}

//lancaigang260320: 首次下载标志(外部定义);
extern int G_first_dowm;


/*
*****************************************************************
作者: lancaigang260320
文件: main.c
函数: main
功能: OTA升级控制主程序入口
参数: 无
返回值: int - 0正常退出
说明:
  主逻辑:
  1) 创建/tmp/update/临时目录
  2) 获取MAC地址生成设备SN
  3) 初始化OTA实例并设置下载目录
  4) 创建printer_thread线程处理TCP指令
  5) 创建printer_thread_dowm线程后台下载AMS
  6) 启动时自动检查并预下载固件
  7) 主循环等待G_install_sates标志触发下载
  8) 下载完成后构建JSON响应返回结果
*****************************************************************
*/
int main()
{
    sleep(1);
    cJSON *root ;
    cJSON *data ;

    // MQTTClient_init_options mqtt_opt;
    // mqtt_opt.do_openssl_init = 1;
    // MQTTClient_global_init(&mqtt_opt);

    //lancaigang260320: 创建临时下载目录;
    system("mkdir /tmp/update");
    sleep(1);
    system("sync");

    int ams_states = 0;

    //lancaigang260320: 获取MAC地址生成设备SN;
    char sn[32] = "";
    char mac[20] = ""; 
    get_mac("eth0", mac, sizeof(mac));
    sprintf(sn, "0000%s", mac);
    
    //lancaigang260320: 初始化OTA数据实例;
    ota_data = ota_init(sn, PROJ_NAME, SW_VER, NULL, ota_callback);
    ota_opt_set(ota_data, OTA_DOWNLOAD_DIR, "/tmp/update/");

    char local_ip[32];
    get_ip("eth0", local_ip, sizeof(local_ip));
    //lancaigang260320: 创建TCP通信线程;
    pthread_t pid;
    pthread_create(&pid, NULL, printer_thread, ota);

    //lancaigang260320: 创建后台下载线程;
    pthread_t pid2;
    pthread_create(&pid2, NULL, printer_thread_dowm, ota);

    //lancaigang260320: 启动时自动检查并预下载;
    if (ota_update_check(ota_data) == 0) {

        printf("update needed\n");
        G_progress_states = 0;

        printf("G_download_fullpath:%s\n",G_download_fullpath);

        //lancaigang260320: 保存AMS下载路径;
        memset(G_ams_download_fullpath,0,256);
        sprintf(G_ams_download_fullpath,"%s",G_download_fullpath);
        printf("G_ams_download_fullpath: %s\n", G_ams_download_fullpath);

        //lancaigang260320: 执行预下载;
        if(ota_download_package(ota_data, 1)==0)
        {
            ams_dowm_states = 1;
        }

    }

    sleep(5);

    //lancaigang260320: 主循环等待下载指令;
    while(1)
    {
        sleep(1);
        //lancaigang260320: 收到下载指令;
        if(G_install_sates == 1)
        {
            G_install_sates = 0;
            //lancaigang260320: 初始化OTA并检查更新;
             G_ota = ota_init(sn, PROJ_NAME, SW_VER, NULL, ota_callback);
                    if (ota_update_check(G_ota) == 0) {
                        G_progress_states = 1;
                        //lancaigang260320: 执行下载;
                        if(ota_download_package(G_ota, 1) == 0)
                        {
                            //lancaigang260320: 下载成功，构建响应;
                            root = cJSON_CreateObject();
                            data = cJSON_CreateObject();
                            cJSON_AddItemToObject(root, "cmd", cJSON_CreateString("ota_download_package"));
                            cJSON_AddItemToObject(root, "sender", cJSON_CreateString("PhrozenOTA"));
                            cJSON_AddNumberToObject(data, "new_version", G_new_version);
                            cJSON_AddNumberToObject(data, "download_state", 1);  
                            cJSON_AddStringToObject(data,"download_fullpath",G_download_fullpath);

                            cJSON_AddItemToObject(root, "data", data);
                            //lancaigang260320: 发送响应;
                            char *json_string = cJSON_PrintUnformatted(root);
                            if (json_string) {
                                send_message(G_sock,json_string);
                                free(json_string);
                            }
                            cJSON_Delete(root);

                        }else{

                            //lancaigang260320: 下载失败，构建失败响应;
                            root = cJSON_CreateObject();
                            data = cJSON_CreateObject();
                            cJSON_AddItemToObject(root, "cmd", cJSON_CreateString("ota_download_package"));
                            cJSON_AddItemToObject(root, "sender", cJSON_CreateString("PhrozenOTA"));
                            cJSON_AddNumberToObject(data, "new_version", G_new_version);
                            cJSON_AddNumberToObject(data, "download_state", 0);  

                            cJSON_AddItemToObject(root, "data", data);
                            //lancaigang260320: 发送失败响应;
                            char *json_string = cJSON_PrintUnformatted(root);
                            if (json_string) {
                                send_message(G_sock,json_string);
                                free(json_string);
                            }
                            cJSON_Delete(root);


                        }
                    }
        }
    }
    ota_exit(ota);
    return 0;
}
