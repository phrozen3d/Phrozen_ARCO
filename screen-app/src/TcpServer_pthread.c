#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "Global.h"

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

int G_ota_client_fd;
int G_app_client_fd;
int G_pup_client_fd;

// 配置常量
#define PORT 8809                      // 服务器监听端口
#define MAX_EVENTS 10                  // epoll 最大事件数
#define BUFFER_SIZE 1024               // 缓冲区大小
#define MAX_JSON_LEN (BUFFER_SIZE - 1) // 最大 JSON 长度

OTA_DATA G_ota_data = {0};

// #define OTA_PROCESS "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/ota_control"

// 全局变量：保存当前运行的子进程 PID
pid_t current_child_pid = 0;

// SIGCHLD 处理器：自动回收已终止的子进程
void sigchld_handler(int sig)
{
    pid_t pid;
    int status;
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0)
    {
        if (pid == current_child_pid)
        {
            printf("【回收】旧进程 PID=%d 已清理\n", pid);
        }
        else
        {
            printf("【回收】子进程 PID=%d（非当前）\n", pid);
        }
        if (current_child_pid == pid)
        {
            current_child_pid = 0;
        }
    }
}

/**
 * @brief 拉起一个程序，如果已有实例在运行，则先 kill 掉
 * @param path 可执行文件的路径
 * @return 新进程 PID（>0 成功，-1 失败）
 */
int launch_single_instance(const char *path)
{
    pid_t target_pid = 0;

    // 如果已有进程在运行，先终止它
    if (current_child_pid > 0)
    {
        target_pid = current_child_pid; // ✅ FIXED: 保存副本，避免被 SIGCHLD 清零影响
        printf("发现正在运行的进程 PID=%d，准备终止...\n", target_pid);

        if (kill(target_pid, SIGTERM) == 0)
        {
            printf("已发送 SIGTERM 给 PID=%d\n", target_pid);
            usleep(500000); // 等待 0.5 秒

            // ✅ FIXED: 使用 target_pid，不是 current_child_pid
            if (kill(target_pid, 0) == 0)
            {
                printf("进程 %d 未响应，发送 SIGKILL\n", target_pid);
                kill(target_pid, SIGKILL);
            }
            else
            {
                printf("进程 %d 已自动退出\n", target_pid);
            }
        }
        else
        {
            if (errno == ESRCH)
            {
                printf("进程 %d 不存在，可能是已退出\n", target_pid);
            }
            else
            {
                perror("kill 失败");
            }
        }

        usleep(100000); // 等待回收
    }

    // 创建新进程
    pid_t pid = fork();

    if (pid < 0)
    {
        perror("fork 失败");
        return -1;
    }

    if (pid == 0)
    {
        // 子进程
        execl(path, path, (char *)NULL);
        perror("execl 失败");
        _exit(127);
    }

    // 父进程继续执行
    current_child_pid = pid;
    printf("✅ 新进程已启动，PID=%d\n", pid);
    return pid;
}
/**
 * @brief 安全写入所有数据（循环写，直到全部发送或出错）
 * @param fd 文件描述符
 * * @param buf 数据缓冲区
 * @param len 数据长度
 * @return 0 成功，-1 失败
 */
ssize_t write_all(int fd, const char *buf, size_t len)
{
    while (len > 0)
    {
        ssize_t sent = write(fd, buf, len);
        if (sent == -1)
        {
            if (errno == EINTR)
                continue; // 被信号中断，重试
            return -1;
        }
        buf += sent;
        len -= sent;
    }
    return 0;
}

/**
 * @brief 发送 JSON 格式响应给客户端
 *        响应中包含 "cmd" 字段，如果 msg 非空则包含 "msg"
 *        如果 data 非 NULL，则包含 "data" 对象
 *        例如：
 *        {
 *            "cmd": "ota_download_package",
 *            "data": {
 *                "new_version": "25184",
 *                "update_state": 1
 *            },
 *            "msg": "Update available"
 *        }
 *        即使 msg 或 data 为空，也会发送 { "cmd": "xxx" }
 *
 * @param client_fd 客户端文件描述符
 * @param cmd       对应的命令类型，如 "check_state_ack"
 * @param message   提示信息；若为 NULL 或空字符串，则不添加 "msg" 字段
 * @param data      cJSON 对象指针，表示 data 内容；若为 NULL，则不添加 "data" 字段
 */
void send_json_response(int client_fd, const char *cmd, const char *message, cJSON *data)
{
    cJSON *root = NULL;
    char *rendered = NULL;

    root = cJSON_CreateObject();
    if (!root)
    {
        fprintf(stderr, "❌ Failed to create cJSON object\n");
        return;
    }

    // 必须字段：cmd
    cJSON_AddStringToObject(root, "cmd", cmd);

    // 可选字段：msg
    if (message != NULL && strlen(message) > 0)
    {
        cJSON_AddStringToObject(root, "msg", message);
    }

    // 可选字段：data (任意结构的 JSON 对象)
    if (data != NULL)
    {
        cJSON_AddItemToObject(root, "data", cJSON_Duplicate(data, 1)); // 深拷贝，安全
    }

    rendered = cJSON_PrintUnformatted(root);
    if (!rendered)
    {
        fprintf(stderr, "❌ Failed to generate JSON string\n");
        goto cleanup;
    }

    ssize_t len = strlen(rendered);
    if (write_all(client_fd, rendered, len) == -1)
    {
        perror("write_all");
    }
    else
    {
        printf("📤 Response sent to client %d: %s\n", client_fd, rendered);
    }

cleanup:
    if (rendered)
        free(rendered);
    if (root)
        cJSON_Delete(root); // 注意：root 删除会递归释放 data 的拷贝
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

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
/**
 * @brief 处理客户端发来的 JSON 消息
 *        解析并根据 cmd 执行不同操作
 * @param client_fd 客户端 socket 文件描述符
 * @param json_str 客户端发送的原始 JSON 字符串
 */
void handle_client_message(int client_fd, const char *json_str)
{
    cJSON *json = NULL;
    cJSON *cmd = NULL;
    cJSON *data = NULL;
    cJSON *sender = NULL;
    cJSON *sn = NULL;
    cJSON *supplierId = NULL;
    cJSON *uid = NULL;

    const char *cmd_str = NULL;

    const char *sender_str = NULL;
    const char *sn_str = "unknown";
    const char *supplierId_str = "unknown";
    const char *uid_str = "";

    const char *Lo_typedata = NULL;

    char Lo_send[256];

    printf("Received JSON from client %d: %s\n", client_fd, json_str);

    // 兼容老版本 cJSON：确保 cJSON_IsString 和 cJSON_IsObject 可用
#ifndef cJSON_IsString
#define cJSON_IsString(item) ((item) && (item)->type == cJSON_String)
#endif

#ifndef cJSON_IsObject
#define cJSON_IsObject(item) ((item) && (item)->type == cJSON_Object)
#endif

    json = cJSON_Parse(json_str);
    if (!json)
    {
        printf("❌ Error parsing JSON from client %d: %s\n", client_fd, cJSON_GetErrorPtr());
        send_json_response(client_fd, "error", "Invalid JSON", NULL);
        return;
    }

    // 使用 cJSON_GetObjectItem（老版本 API，区分大小写）
    cmd = cJSON_GetObjectItem(json, "cmd");
    data = cJSON_GetObjectItem(json, "data");
    sender = cJSON_GetObjectItem(json, "sender");

    // 校验 cmd 是否为字符串
    if (!cJSON_IsString(cmd) || !cmd->valuestring || strlen(cmd->valuestring) == 0)
    {
        send_json_response(client_fd, "error", "Missing or invalid 'cmd'", NULL);
        goto cleanup;
    }
    cmd_str = cmd->valuestring;

    // 校验 sender
    if (!cJSON_IsString(sender) || !sender->valuestring || strlen(sender->valuestring) == 0)
    {
        send_json_response(client_fd, "error", "Missing or invalid 'sender'", NULL);
        goto cleanup;
    }
    sender_str = sender->valuestring;

    if (strstr(sender_str, "unknown") != NULL)
    {
        printf("🔑 Invalid supplierId: %s\n", sender_str);
        goto cleanup;
    }
    else if (strstr(sender_str, "PhrozenOTA") != NULL)
    {
        if (strstr(cmd_str, "connect_success") != NULL)
        {
            G_ota_client_fd = client_fd;
            send_json_response(client_fd, "PhrozenOTA", "connect_success", NULL);

            printf("connect_success\n");
            sleep(2);
            // FW_VERSION
            //  构造 data 对象
            cJSON *data = cJSON_CreateObject();
            cJSON_AddNumberToObject(data, "old_version", FW_VERSION);
            // cJSON_AddNumberToObject(data, "ams_version", FW_VERSION);
            if (G_AMSstate == 1)
            {
                cJSON_AddNumberToObject(data, "ams_version", G_version_info.v_AMS_SN1.fwVersion); //
            }
            else
            {
                cJSON_AddNumberToObject(data, "ams_version", 0);
            }
            send_json_response(G_ota_client_fd, "ota_update_nodowm_check", NULL, data);
            cJSON_Delete(data); // 发送后释放 data

            // // FW_VERSION
            // //  构造 data 对象
            // cJSON *data = cJSON_CreateObject();
            // cJSON_AddNumberToObject(data, "old_version", FW_VERSION);
            // send_json_response(G_ota_client_fd, "ota_update_check", NULL, data);
            // cJSON_Delete(data); // 发送后释放 data
        }

        if (strstr(cmd_str, "ota_update_nodowm_check") != NULL)
        {
            printf("ota_update_nodowm_check\n");

            if (data != NULL)
            {
                cJSON *new_version = cJSON_GetObjectItem(data, "new_version");
                cJSON *update_state = cJSON_GetObjectItem(data, "update_state");
                if (new_version != NULL || update_state != NULL)
                {
                    G_ota_data.new_version = new_version->valueint;
                    G_ota_data.update_state = update_state->valueint;
                    printf("new_version: %d\n", G_ota_data.new_version);
                    printf("update_state: %d\n", G_ota_data.update_state);

                    // send_json_response(client_fd, "ota_update_check", "ok", NULL);
                }
            }
            sleep(2);

            if (G_ota_data.update_state == 2 || (G_ota_data.update_state == 1 && (G_ota_data.new_version > FW_VERSION))) //(G_ota_data.new_version != FW_VERSION)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "G_ota=1", strlen("G_ota=1"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "G_ota=0", strlen("G_ota=0"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
        }

        if (strstr(cmd_str, "ota_update_check") != NULL)
        {
            printf("ota_update_check\n");

            if (data != NULL)
            {
                cJSON *new_version = cJSON_GetObjectItem(data, "new_version");
                cJSON *update_state = cJSON_GetObjectItem(data, "update_state");
                if (new_version != NULL || update_state != NULL)
                {
                    G_ota_data.new_version = new_version->valueint;
                    G_ota_data.update_state = update_state->valueint;
                    printf("new_version: %d\n", G_ota_data.new_version);
                    printf("update_state: %d\n", G_ota_data.update_state);

                    // send_json_response(client_fd, "ota_update_check", "ok", NULL);
                }
            }
            sleep(2);

            if (G_ota_data.update_state == 2 || (G_ota_data.update_state == 1 && (G_ota_data.new_version > FW_VERSION)))
            {

                // FW_VERSION
                //  构造 data 对象
                cJSON *data = cJSON_CreateObject();
                cJSON_AddNumberToObject(data, "new_version", G_ota_data.new_version);
                send_json_response(G_ota_client_fd, "ota_download_package", NULL, data);
                cJSON_Delete(data); // 发送后释放 data

                G_ota_data.download_time = 40; // 倒计时40

                G_ota_data.ui_up = 1;
            }
            else if (G_ota_data.update_state == -1)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=27", strlen("pop_num.val=27"), 0, TRUE);
                usleep(10);
                // Utils_sendstring(G_Uartfd, "pop_txt.txt=\"未连接成功！\"", strlen("pop_txt.txt=\"未连接成功！\""), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=29", strlen("pop_num.val=29"), 0, TRUE);
                usleep(10);
                // Utils_sendstring(G_Uartfd, "pop_txt.txt=\"无新版本！\"", strlen("pop_txt.txt=\"无新版本！\""), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
        }
        if (strstr(cmd_str, "ota_download_package") != NULL)
        {
            printf("ota_download_package\n");

            if (data != NULL)
            {
                cJSON *new_version = cJSON_GetObjectItem(data, "new_version");
                cJSON *download_state = cJSON_GetObjectItem(data, "download_state");
                if (new_version != NULL || download_state != NULL)
                {
                    G_ota_data.download_time = 0;
                    G_ota_data.new_version = new_version->valueint;
                    G_ota_data.download_state = download_state->valueint;
                    printf("new_version: %d\n", G_ota_data.new_version);
                    printf("download_state: %d\n", G_ota_data.download_state);
                    sleep(1);
                    if (G_ota_data.cancel_state == 1) // 是否取消下载
                    {
                        // pthread_mutex_lock(&G_UartMute);
                        // Utils_sendstring(G_Uartfd, "page update_check", strlen("page update_check"), 0, TRUE);
                        // pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                        if (G_ota_data.download_state == 1)
                        {

                            cJSON *download_fullpath = cJSON_GetObjectItem(data, "download_fullpath");
                            if (download_fullpath != NULL)
                            {
                                memset(G_ota_data.download_fullpath, 0, sizeof(G_ota_data.download_fullpath));
                                strcpy(G_ota_data.download_fullpath, download_fullpath->valuestring);

                                printf("原始: %s\n", G_ota_data.download_fullpath);
                                shell_escape_filename(G_ota_data.download_fullpath, sizeof(G_ota_data.download_fullpath));
                                printf("原始: %s\n", G_ota_data.download_fullpath);
                                memset(Lo_send, 0, 256);
                                sprintf(Lo_send, "unzip %s -d /tmp/", G_ota_data.download_fullpath);
                                system(Lo_send);

                                sleep(2);

                                if (utils_FindVersionUpdate("/tmp/phrozen_dev") == 1)
                                {
                                    pthread_mutex_lock(&G_UartMute);
                                    Utils_sendstring(G_Uartfd, "page update", strlen("page update"), 0, TRUE);
                                    pthread_mutex_unlock(&G_UartMute);

                                    printf("G_version_update.count:%d\n", G_version_update.count);
                                    printf("G_version_update.update[0]:%d\n", G_version_update.update[0]);
                                    printf("G_version_update.update[1]:%d\n", G_version_update.update[1]);
                                    printf("G_version_update.update[2]:%d\n", G_version_update.update[2]);
                                    printf("G_version_update.update[3]:%d\n", G_version_update.update[3]);

                                    printf("G_UsbPath\n");

                                    memset(G_ALLUpdatePath, 0, 128);
                                    // strcat(G_ALLUpdatePath, G_UsbPath);
                                    strcat(G_ALLUpdatePath, "/tmp/phrozen_dev/");

                                    sleep(1);

                                    utils_UsbUpdateCFG(G_ALLUpdatePath);

                                    sleep(1);

                                    system("sync");
                                    usleep(10);

                                    printf("1\n");

                                    G_version_update.num = 0;

                                    if (G_version_update.count > 0)
                                    {
                                        if (G_version_update.update[G_version_update.num] == 1)
                                        {

                                            uint8_t frameData_payload_dataJSON1[512] = {0};

                                            pthread_mutex_lock(&G_UartMute);
                                            Utils_sendstring(G_Uartfd, "page update", strlen("page update"), 0, TRUE);
                                            memset(Lo_send, 0, 256);
                                            sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
                                            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                                            pthread_mutex_unlock(&G_UartMute);

                                            G_version_update.num++;

                                            G_webreadfd = 0xa;

                                            G_version_update.DriveCode = 7;

                                            G_version_update.states = 1;
                                            // main_Systemsave();
                                            printf("升级第一个----------------\n");

                                            sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":7}}", G_version_update.V_AMs_hub, G_ALLUpdatePath);
                                            // 模拟升级AMS主板固件；json数据
                                            UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
                                        }
                                        else if (G_version_update.update[G_version_update.num] == 2)
                                        {
                                            G_UpdateInProcessFlag = 1;

                                            G_ams_update_state = 1;
                                            G_ams_update_time = 0;
                                            G_ams_update_value = 0;

                                            pthread_mutex_lock(&G_UartMute);
                                            Utils_sendstring(G_Uartfd, "page update", strlen("page update"), 0, TRUE);
                                            memset(Lo_send, 0, 256);
                                            sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
                                            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                                            pthread_mutex_unlock(&G_UartMute);

                                            uint8_t frameData_payload_dataJSON1[512] = {0};

                                            G_version_update.num++;

                                            G_webreadfd = 0xa;

                                            G_version_update.DriveCode = 1;

                                            G_version_update.states = 1;
                                            // main_Systemsave();

                                            printf("升级第2个----------------\n");

                                            sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":1}}", G_version_update.v_AMS_SN1, G_ALLUpdatePath);
                                            UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
                                        }
                                        else if (G_version_update.update[G_version_update.num] == 3)
                                        {

                                            pthread_mutex_lock(&G_UartMute);
                                            Utils_sendstring(G_Uartfd, "page update", strlen("page update"), 0, TRUE);
                                            memset(Lo_send, 0, 256);
                                            sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
                                            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                                            pthread_mutex_unlock(&G_UartMute);

                                            uint8_t frameData_payload_dataJSON1[512] = {0};

                                            G_version_update.num++;

                                            G_webreadfd = 0xa;

                                            G_version_update.DriveCode = 11;

                                            G_version_update.states = 1;
                                            // main_Systemsave();

                                            printf("升级第3个----------------\n");

                                            sleep(2);

                                            sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":11}}", G_version_update.v_ui, G_ALLUpdatePath);
                                            UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
                                        }
                                        else if (G_version_update.update[G_version_update.num] == 4)
                                        {

                                            pthread_mutex_lock(&G_UartMute);
                                            Utils_sendstring(G_Uartfd, "page update", strlen("page update"), 0, TRUE);
                                            memset(Lo_send, 0, 256);
                                            sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
                                            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                                            pthread_mutex_unlock(&G_UartMute);

                                            // 定义要执行的shell命令
                                            char L_path[256] = {0};
                                            sprintf(L_path, "cp %s%s  /tmp/", G_ALLUpdatePath, G_version_update.v_klipper_phrozen);
                                            const char *command = L_path; //"cp /home/mks/printer_data/gcodes/USB/phrozen_dev/phrozen_dev.zip /tmp/";
                                            printf("command:%s\n", command);

                                            // 执行shell命令
                                            int result = system(command);

                                            system("sync");
                                            sleep(1);
                                            // 检查命令是否成功执行
                                            if (result == -1)
                                            {
                                                // 如果system返回-1，则表示有错误发生（比如找不到/bin/sh）
                                                perror("Error executing command");
                                            }
                                            else if (WIFEXITED(result) && WEXITSTATUS(result) != 0)
                                            {
                                                // 如果命令执行完毕但退出状态非0，通常意味着命令执行失败
                                                printf("Command did not execute successfully. Exit status: %d\n", WEXITSTATUS(result));
                                            }
                                            else
                                            {
                                                // 命令执行成功
                                                printf("Command executed successfully.\n");
                                            }

                                            uint8_t frameData_payload_dataJSON1[512] = {0};

                                            G_version_update.num++;

                                            G_webreadfd = 0xa;

                                            G_version_update.DriveCode = 16;

                                            G_version_update.states = 1;
                                            // main_Systemsave();

                                            printf("升级v_klipper_phrozen----------------\n");

                                            // pthread_mutex_lock(&G_UartMute);
                                            // Utils_sendstring(G_Uartfd, "update.j0.val=30", strlen("update.j0.val=30"), 0, TRUE);
                                            // pthread_mutex_unlock(&G_UartMute);

                                            pthread_mutex_lock(&G_UartMute);
                                            Utils_sendstring(G_Uartfd, "update.dev.val=1", strlen("update.dev.val=1"), 0, TRUE);
                                            pthread_mutex_unlock(&G_UartMute);

                                            usleep(500);

                                            sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":507,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"/tmp/\"}}", G_version_update.v_klipper_phrozen); // G_ALLUpdatePath%s
                                            UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
                                        }
                                        else
                                        {
                                            pthread_mutex_lock(&G_UartMute);
                                            Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                                            pthread_mutex_unlock(&G_UartMute);

                                            G_webreadfd = 1;
                                        }
                                    }
                                }
                                else
                                {
                                    pthread_mutex_lock(&G_UartMute);
                                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                                    usleep(10);
                                    Utils_sendstring(G_Uartfd, "pop_num.val=28", strlen("pop_num.val=28"), 0, TRUE);
                                    usleep(10);
                                    // Utils_sendstring(G_Uartfd, "pop_txt.txt=\"下载文件错误\"", strlen("pop_txt.txt=\"下载文件错误\""), 0, TRUE);
                                    pthread_mutex_unlock(&G_UartMute);
                                }
                            }
                        }
                        else
                        {
                            pthread_mutex_lock(&G_UartMute);
                            Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                            usleep(10);
                            Utils_sendstring(G_Uartfd, "pop_num.val=28", strlen("pop_num.val=28"), 0, TRUE);
                            usleep(10);
                            // Utils_sendstring(G_Uartfd, "pop_txt.txt=\"下载文件错误\"", strlen("pop_txt.txt=\"下载文件错误\""), 0, TRUE);
                            pthread_mutex_unlock(&G_UartMute);
                        }
                    }
                    // send_json_response(client_fd, "ota_update_check", "ok", NULL);
                }
            }
        }

        if (strstr(cmd_str, "ota_download_progress") != NULL)
        {
            printf("ota_download_progress\n");

            if (data != NULL)
            {
                cJSON *progress = cJSON_GetObjectItem(data, "progress");
                if (progress != NULL)
                {

                    G_ota_data.download_progress = progress->valueint;

                    if (G_ota_data.ui_up == 1)
                    {
                        G_ota_data.ui_up = 0;
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "wait.wait_data.val=1", strlen("wait.wait_data.val=1"), 0, TRUE);
                        usleep(10);
                        Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                        // usleep(10);
                        // Utils_sendstring(G_Uartfd, "update_check.update_j.val=1", strlen("update_check.update_j.val=1"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                    }

                    printf("progress: %d\n", G_ota_data.download_progress);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "wait.update_j.val=%d", G_ota_data.download_progress);
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
            }
        }
    }
    else if (strstr(sender_str, "PhrozenGo") != NULL)
    {
        if (cmd_str != NULL && strstr(cmd_str, "boot") != NULL)
        {

            if (G_app_client_fd != -1)
            {
                G_app_client_fd = client_fd;
                printf("G_app_client_fd: %d\n", G_app_client_fd);
                send_json_response(G_app_client_fd, "connect", "OK", NULL);
            }

            if (data != NULL)
            {
                cJSON *sn = cJSON_GetObjectItem(data, "sn");
                cJSON *uid = cJSON_GetObjectItem(data, "uid");
                cJSON *supplierCode = cJSON_GetObjectItem(data, "supplierId");
                if (sn != NULL)
                {
                    memset(G_app_data.sn, 0, 64);
                    snprintf(G_app_data.sn, 64, "%s", sn->valuestring);
                }
                if (supplierCode != NULL)
                {
                    memset(G_app_data.supplierCode, 0, 256);
                    snprintf(G_app_data.supplierCode, 256, "%s", supplierCode->valuestring);
                }
                memset(G_app_data.uid, 0, 256);
                if (uid != NULL && uid->valuestring != NULL)
                {
                    snprintf(G_app_data.uid, 256, "%s", uid->valuestring);
                    G_app_data.state = 1;
                    printf("uid len:%s-%d\n", G_app_data.uid, strlen(G_app_data.uid));
                    if (strlen(G_app_data.uid) == 0)
                    {
                        G_app_data.state = 0;
                    }
                }
                else
                {
                    G_app_data.state = 0;
                }

                printf("=== G_app_data Content ===\n");
                printf("sn           : \"%s\"\n", G_app_data.sn);
                printf("uid          : \"%s\"\n", G_app_data.uid);
                printf("supplierCode : \"%s\"\n", G_app_data.supplierCode);
                printf("state        : %d\n", G_app_data.state);
                printf("user         : %d\n", G_app_data.user);
                printf("===========================\n");
            }

            cJSON *data = cJSON_CreateObject();
            send_json_response(G_app_client_fd, "check_state", NULL, NULL);
            sleep(1);
            cJSON_Delete(data); // 发送后释放 data
        }

        if (cmd_str != NULL && strstr(cmd_str, "bind") != NULL && strstr(cmd_str, "unbind") == NULL)
        {
            if (data != NULL)
            {
                cJSON *user = cJSON_GetObjectItem(data, "user");
                cJSON *uid = cJSON_GetObjectItem(data, "uid");
                if (user != NULL)
                {
                    memset(G_app_data.user, 0, 256);
                    snprintf(G_app_data.user, 256, "%s", user->valuestring);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "popup1.conn_name.txt=\"%s\"", G_app_data.user);
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
                memset(G_app_data.uid, 0, 256);
                if (uid != NULL && uid->valuestring != NULL)
                {
                    snprintf(G_app_data.uid, 256, "%s", uid->valuestring);
                    G_app_data.state = 1;
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "G_appconnect=1", strlen("G_appconnect=1"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "popup1.conn_use.txt=\"%s\"", G_app_data.uid);
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else
                {
                    G_app_data.state = 0;
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "G_appconnect=0", strlen("G_appconnect=0"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }

                if (G_app_data.ui_state == 1)
                {

                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "popup1.pop_num.val=36", strlen("popup1.pop_num.val=36"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);
                }

                printf("=== G_app_data Content ===\n");
                printf("sn           : \"%s\"\n", G_app_data.sn);
                printf("uid          : \"%s\"\n", G_app_data.uid);
                printf("supplierCode : \"%s\"\n", G_app_data.supplierCode);
                printf("state        : %d\n", G_app_data.state);
                printf("user         : %d\n", G_app_data.user);
                printf("===========================\n");
            }
        }

        if (cmd_str != NULL && strstr(cmd_str, "bind_already") != NULL)
        {
            if (data != NULL)
            {
                cJSON *user = cJSON_GetObjectItem(data, "user");
                cJSON *uid = cJSON_GetObjectItem(data, "uid");
                if (user != NULL)
                {
                    memset(G_app_data.user, 0, 256);
                    snprintf(G_app_data.user, 256, "%s", user->valuestring);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "popup1.conn_name.txt=\"%s\"", G_app_data.user);
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
                memset(G_app_data.uid, 0, 256);
                if (uid != NULL && uid->valuestring != NULL)
                {
                    snprintf(G_app_data.uid, 256, "%s", uid->valuestring);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "popup1.conn_use.txt=\"%s\"", G_app_data.uid);
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }

                printf("=== G_app_data bind_already ===\n");
                printf("sn           : \"%s\"\n", G_app_data.sn);
                printf("uid          : \"%s\"\n", G_app_data.uid);
                printf("supplierCode : \"%s\"\n", G_app_data.supplierCode);
                printf("state        : %d\n", G_app_data.state);
                printf("user         : %d\n", G_app_data.user);
                printf("===========================\n");
            }

            G_app_data.state = 0;
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "G_appconnect=0", strlen("G_appconnect=0"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            if (G_app_data.ui_state == 1)
            {

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "popup1.pop_num.val=37", strlen("popup1.pop_num.val=37"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&G_UartMute);
            }
        }
        if (cmd_str != NULL && strstr(cmd_str, "bind_failed") != NULL)
        {
            G_app_data.state = 0;
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "G_appconnect=0", strlen("G_appconnect=0"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            if (G_app_data.ui_state == 1)
            {

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "popup1.pop_num.val=35", strlen("popup1.pop_num.val=35"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&G_UartMute);
            }
        }

        if (cmd_str != NULL && strstr(cmd_str, "unbind") != NULL)
        {

            G_app_data.state = 0;

            memset(G_app_data.user, 0, 256);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "G_appconnect=0", strlen("G_appconnect=0"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            printf("=== G_app_data Content ===\n");
            printf("sn           : \"%s\"\n", G_app_data.sn);
            printf("uid          : \"%s\"\n", G_app_data.uid);
            printf("supplierCode : \"%s\"\n", G_app_data.supplierCode);
            printf("state        : %d\n", G_app_data.state);
            printf("user         : %d\n", G_app_data.user);
            printf("===========================\n");
        }

        if (cmd_str != NULL && strstr(cmd_str, "check_state") != NULL)
        {

            if (data != NULL)
            {
                cJSON *sn = cJSON_GetObjectItem(data, "sn");
                cJSON *uid = cJSON_GetObjectItem(data, "uid");
                cJSON *supplierCode = cJSON_GetObjectItem(data, "supplierId");
                if (sn != NULL)
                {
                    memset(G_app_data.sn, 0, 64);
                    snprintf(G_app_data.sn, 64, "%s", sn->valuestring);
                }
                if (supplierCode != NULL)
                {
                    memset(G_app_data.supplierCode, 0, 256);
                    snprintf(G_app_data.supplierCode, 256, "%s", supplierCode->valuestring);
                }
                memset(G_app_data.uid, 0, 256);
                if (uid != NULL && uid->valuestring != NULL)
                {
                    snprintf(G_app_data.uid, 256, "%s", uid->valuestring);
                    G_app_data.state = 1;
                }
                else
                {
                    G_app_data.state = 0;
                }

                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "connapp.sn.txt=\"%s\"", G_app_data.sn);
                // pthread_mutex_lock(&G_UartMute);
                // printf("Lo_send:%s\n", Lo_send);
                // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                // pthread_mutex_unlock(&G_UartMute);

                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "connapp.sucode.txt=\"%s\"", G_app_data.supplierCode);
                // pthread_mutex_lock(&G_UartMute);
                // printf("Lo_send:%s\n", Lo_send);
                // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                // pthread_mutex_unlock(&G_UartMute);

                printf("=== G_app_data Content ===\n");
                printf("sn           : \"%s\"\n", G_app_data.sn);
                printf("uid          : \"%s\"\n", G_app_data.uid);
                printf("supplierCode : \"%s\"\n", G_app_data.supplierCode);
                printf("state        : %d\n", G_app_data.state);
                printf("user         : %d\n", G_app_data.user);
                printf("===========================\n");
            }
        }

        if (cmd_str != NULL && strstr(cmd_str, "change_shield_setting") != NULL)
        {

            if (data != NULL)
            {
                cJSON *setting = cJSON_GetObjectItem(data, "setting");
                if (setting != NULL)
                {
                    Lo_typedata = setting->valuestring;
                    if (Lo_typedata != NULL && strstr(Lo_typedata, "PLA") != NULL)
                    {
                        G_chamber_fan_data.state = 1; // PLA
                        G_chamber_fan_data.type = 1;
                        G_chamber_fan_data.temp_plan = 20;
                    }
                    else if (Lo_typedata != NULL && strstr(Lo_typedata, "PETG") != NULL)
                    {
                        G_chamber_fan_data.state = 1; // PETG
                        G_chamber_fan_data.type = 2;
                        G_chamber_fan_data.temp_plan = 25;
                    }
                    else if (Lo_typedata != NULL && strstr(Lo_typedata, "TPU") != NULL)
                    {
                        G_chamber_fan_data.state = 1; // TPU
                        G_chamber_fan_data.type = 4;
                        G_chamber_fan_data.temp_plan = 20;
                    }
                    else if (Lo_typedata != NULL && strstr(Lo_typedata, "TPE") != NULL)
                    {
                        G_chamber_fan_data.state = 1; // TPE
                        G_chamber_fan_data.type = 5;
                        G_chamber_fan_data.temp_plan = 20;
                    }
                    else
                    {
                        G_chamber_fan_data.state = 0;
                        G_chamber_fan_data.type = 0;
                        run_a_gcode("M106 P3 S0");
                    }
                }
            }
        }

        if (cmd_str != NULL && strstr(cmd_str, "check_shield") != NULL && strstr(cmd_str, "change_shield_setting") == NULL)
        {
            cJSON *data = cJSON_CreateObject();

            if (G_chamber_fan_data.state == 1)
            {
                if (G_chamber_fan_data.type == 1)
                {
                    cJSON_AddStringToObject(data, "setting", "PLA");
                }
                else if (G_chamber_fan_data.type == 2)
                {
                    cJSON_AddStringToObject(data, "setting", "PETG");
                }
                else if (G_chamber_fan_data.type == 4)
                {
                    cJSON_AddStringToObject(data, "setting", "TPU");
                }
                else if (G_chamber_fan_data.type == 5)
                {
                    cJSON_AddStringToObject(data, "setting", "TPE");
                }
            }
            else
            {
                cJSON_AddStringToObject(data, "setting", " ");
            }

            if (G_chamber_fan_data.temp_actual > -20)
            {
                cJSON_AddBoolToObject(data, "connected", true);
            }
            else
            {
                cJSON_AddBoolToObject(data, "connected", false);
            }

            send_json_response(G_app_client_fd, "shield_status", NULL, data);
            sleep(1);
            cJSON_Delete(data); // 发送后释放 data
        }

        if (cmd_str != NULL && strstr(cmd_str, "check_name") != NULL)
        {
            G_app_client_fd = client_fd;
            printf("G_app_client_fd: %d\n", G_app_client_fd);

            cJSON *data = cJSON_CreateObject();
            cJSON_AddStringToObject(data, "name", G_MachineName);
            send_json_response(G_app_client_fd, "device_name", NULL, data);
            sleep(1);
            cJSON_Delete(data); // 发送后释放 data
        }

        if (cmd_str != NULL && strstr(cmd_str, "change_device_name") != NULL)
        {

            if (data != NULL)
            {
                cJSON *name = cJSON_GetObjectItem(data, "name");

                if (name != NULL && name->valuestring != NULL)
                {
                    memset(G_MachineName, 0, 256);
                    snprintf(G_MachineName, 32, "%s", name->valuestring);
                }
                utils_Global_Control(G_MachineName, strlen(G_MachineName), 2, 2); // 更新所有页面的机台名字

                printf("=== data ==================\n");
                printf("user         : %s\n", G_MachineName);
                printf("===========================\n");
            }
        }

        if (cmd_str != NULL && strstr(cmd_str, "check_version") != NULL)
        {
            G_app_client_fd = client_fd;
            printf("G_app_client_fd: %d\n", G_app_client_fd);

            cJSON *data = cJSON_CreateObject();
            cJSON_AddStringToObject(data, "hardVersion", HARDVERSION_DATA);
            cJSON_AddStringToObject(data, "softVersion", SOFTVERSION_DATA);

            send_json_response(G_app_client_fd, "version", NULL, data);
            sleep(1);
            cJSON_Delete(data); // 发送后释放 data
        }
    }

cleanup:
    cJSON_Delete(json); // 安全释放
}

/**
 * @brief 设置文件描述符为非阻塞模式
 * @param fd 文件描述符
 * @return 0 成功，-1 失败
 */
int set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1)
        return -1;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

void *TcpServer_pthread(void *arg)
{
    int server_fd = -1;
    int epoll_fd = -1;
    int client_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_addr_len;
    struct epoll_event event, events[MAX_EVENTS];
    char buffer[BUFFER_SIZE];

    // 初始化全局客户端 fd
    G_ota_client_fd = -1;
    G_pup_client_fd = -1;
    G_app_client_fd = -1;

    // // 忽略 SIGPIPE（可选但推荐）
    // signal(SIGPIPE, SIG_IGN);
    // 处理子进程（可选）
    signal(SIGCHLD, sigchld_handler);

    printf("mPid=%d\n", getpid());

    // 创建 socket
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1)
    {
        perror("socket");
        goto cleanup;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1)
    {
        perror("bind");
        goto cleanup;
    }

    if (listen(server_fd, 5) == -1)
    {
        perror("listen");
        goto cleanup;
    }

    printf("✅ Server listening on port %d...\n", PORT);

    // 创建 epoll 实例
    if ((epoll_fd = epoll_create1(0)) == -1)
    {
        perror("epoll_create1");
        goto cleanup;
    }

    event.events = EPOLLIN;
    event.data.fd = server_fd;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, server_fd, &event) == -1)
    {
        perror("epoll_ctl");
        goto cleanup;
    }

    int Lo_i = 0;

    // 主循环
    while (1)
    {
        int nfds = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);
        if (nfds == -1)
        {
            if (errno == EINTR)
                continue; // 被信号中断，继续
            perror("epoll_wait");
            break; // 跳出主循环，进入 cleanup
        }

        for (int i = 0; i < nfds; i++)
        {
            // 新连接
            if (events[i].data.fd == server_fd)
            {
                client_addr_len = sizeof(client_addr);
                client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_addr_len);
                if (client_fd == -1)
                {
                    perror("accept");
                    continue;
                }

                printf("🔗 New connection from %s:%d (fd=%d)\n",
                       inet_ntoa(client_addr.sin_addr),
                       ntohs(client_addr.sin_port),
                       client_fd);

                // 设置非阻塞
                if (set_nonblocking(client_fd) == -1)
                {
                    perror("fcntl");
                    close(client_fd);
                    continue;
                }

                event.events = EPOLLIN | EPOLLET;
                event.data.fd = client_fd;
                if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &event) == -1)
                {
                    perror("epoll_ctl (add client)");
                    close(client_fd);
                    continue;
                }
            }
            // 数据到达（已连接的客户端）
            else
            {
                client_fd = events[i].data.fd;
                ssize_t total = 0;
                ssize_t n;
                while ((n = read(client_fd, buffer + total, BUFFER_SIZE - 1 - total)) > 0)
                {
                    total += n;
                    if (total >= MAX_JSON_LEN)
                    {
                        printf("⚠️ Client %d sent oversized message\n", client_fd);
                        goto close_client;
                    }
                    // 非阻塞 + ET 模式下，必须读到 EAGAIN
                }

                if (n == 0)
                {
                    // 客户端关闭连接
                    goto close_client;
                }
                else if (n == -1)
                {
                    if (errno != EAGAIN && errno != EWOULDBLOCK)
                    {
                        perror("read");
                    }
                    // 否则只是暂时无数据
                }

                // 成功读取数据，处理消息
                if (total > 0)
                {
                    buffer[total] = '\0';
                    handle_client_message(client_fd, buffer);
                }
                continue;

            close_client:
                // 清理全局 fd 引用
                if (G_ota_client_fd == client_fd)
                    G_ota_client_fd = -1;
                if (G_pup_client_fd == client_fd)
                    G_pup_client_fd = -1;
                if (G_app_client_fd == client_fd)
                    G_app_client_fd = -1;

                printf("🔚 Client %d disconnected\n", client_fd);
                close(client_fd);
                epoll_ctl(epoll_fd, EPOLL_CTL_DEL, client_fd, NULL);
            }

            usleep(10000); // 可选：降低 CPU 占用
        }

        usleep(10000); // 可选
    }

cleanup:
    // 关闭资源
    if (epoll_fd != -1)
    {
        close(epoll_fd);
    }
    if (server_fd != -1)
    {
        close(server_fd);
    }

    printf("🛑 TCP Server thread exiting safely.\n");
    return NULL;
}
