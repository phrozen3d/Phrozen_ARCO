/*
*********************************************************************
作者: lancaigang260324
文件: TcpServer_pthread.c
功能: ARCO300 主板 TCP 服务器线程模块
       本文件实现基于 epoll + ET 边沿触发模式的 TCP 服务器,
       监听端口 8809, 支持多客户端并发连接与 JSON 协议消息分发。
       核心职责:
         - 启动 tcpserver_pthread_main_init 线程, 创建 TCP 监听 socket
         - 使用 epoll 高效管理连接和读事件
         - 接收客户端 JSON 消息, 按 sender + cmd 字段路由分发:
             PhrozenOTA : OTA 升级流程 (版本检查/下载/安装/进度推送)
             PhrozenGo  : App 客户端管理 (绑定/解绑/状态查询/设备名/版本)
         - OTA 升级完整链路:
             1. 连接握手 (connect_success) → 上报当前 FW/AMS 版本
             2. 无下载检查 (ota_update_nodowm_check) → 对比版本, 决定是否推升级提示
             3. 有下载检查 (ota_update_check) → 下发下载指令或弹窗提示
             4. 下载完成 (ota_download_package) → unzip 解压到 /tmp/, 执行多组件升级序列
                  DriveCode=7  : AMS Hub 固件
                  DriveCode=1  : AMS SN1 固件
                  DriveCode=11 : UI 串口屏固件
                  DriveCode=16 : Klipper phrozen_dev 插件包
             5. 下载进度 (ota_download_progress) → 实时同步进度条到串口屏
         - App 绑定链路:
             boot → 握手, 上报 sn/uid/supplierCode
             bind / unbind / bind_already / bind_failed → 绑定状态同步到串口屏
             check_state → 刷新绑定状态
             check_shield / change_shield_setting → 腔室风扇材料设置 (PLA/PETG/TPU/TPE)
             check_name / change_device_name → 设备名查询与修改
             check_version → 硬件/软件版本查询
       辅助功能:
         - tcpserver_sigchld_handler        : 自动回收 OTA 子进程, 防止僵尸进程
         - tcpserver_launch_single_instance : 单实例进程启动, 防止重复拉起
         - tcpserver_write_all              : 循环写, 确保数据完整发送
         - tcpserver_send_json_response     : 构造并发送 JSON 响应帧
         - tcpserver_shell_escape_filename  : 文件名 Shell 转义, 防止命令注入
         - tcpserver_set_nonblocking        : 设置 fd 非阻塞模式
*********************************************************************
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/epoll.h>
#include <errno.h>
#include <pthread.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <signal.h>
#include <ctype.h>
#include "Global.h"

/*
*********************************************************************
作者: lancaigang260324
文件: TcpServer_pthread.c
说明: 全局客户端文件描述符
       G_ota_client_fd : OTA 升级服务 (PhrozenOTA) 的客户端 fd
       G_app_client_fd : App 客户端 (PhrozenGo) 的 fd
       G_pup_client_fd : 预留客户端 fd (暂未使用)
*********************************************************************
*/
int G_ota_client_fd; // lancaigang260324: OTA 客户端 socket fd, 握手后赋值;
int G_app_client_fd; // lancaigang260324: App 客户端 socket fd, 握手后赋值;
int G_pup_client_fd; // lancaigang260324: 预留客户端 fd, 当前未使用;

/* lancaigang260324: TCP 服务器配置常量 */
#define PORT        8809               // lancaigang260324: 服务器监听端口号;
#define MAX_EVENTS  10                 // lancaigang260324: epoll 单次最大返回事件数;
#define BUFFER_SIZE 1024               // lancaigang260324: 单次 read 缓冲区大小(字节);
#define MAX_JSON_LEN (BUFFER_SIZE - 1) // lancaigang260324: JSON 消息最大允许长度;

// lancaigang260324: OTA 数据全局结构体, 存储版本号/下载状态/下载路径等;
OTA_DATA G_ota_data = {0};

/*
*********************************************************************
作者: lcg260409
文件: TcpServer_pthread.c
函数: tcpserver_upgrade_uds_timeout_recovery
功能: UDS升级命令超时恢复机制
       发送Command 504后等待UDS响应, 超时则kill并重启phrozen_master,
       重连TDS后重发命令.
参数:
  - driveCode : 升级组件编号 (7=AMS Hub, 1=AMS SN1, 11=HMI)
  - sendJson  : 要发送的JSON字符串
  - sendJsonLen: JSON字符串长度
返回值: int
  - 0  : 收到响应(正常)
  - 1  : 超时但恢复成功并已重发
  - -1 : 恢复失败
*********************************************************************
*/
static int tcpserver_upgrade_uds_timeout_recovery(int driveCode, char *sendJson, int sendJsonLen)
{
    //lcg260409: 清零标志, 等待30秒;
    g_upgrade_uds_response_received = 0;
    int wait_timeout = 30;
    while (wait_timeout > 0 && g_upgrade_uds_response_received == 0) {
        sleep(1);
        wait_timeout--;
    }

    if (g_upgrade_uds_response_received != 0) {
        //lcg260409: 收到响应, 正常返回;
        return 0;
    }

    utils_upgrade_log("[WARN] Upgrade UDS no response after 30s, DriveCode=%d, killing phrozen_master...", driveCode);

    //lcg260409: kill phrozen_master;
    FILE *fp_pid = popen("pidof phrozen_master", "r");
    if (fp_pid) {
        char pid_buf[32] = {0};
        if (fgets(pid_buf, sizeof(pid_buf), fp_pid) != NULL) {
            int pm_pid = atoi(pid_buf);
            if (pm_pid > 0) {
                kill(pm_pid, SIGKILL);
                utils_upgrade_log("Killed phrozen_master pid=%d, DriveCode=%d", pm_pid, driveCode);
            }
        }
        pclose(fp_pid);
    }

    sleep(2);

    //lcg260409: 重启phrozen_master(后台运行, fork+execl避免阻塞主线程);
    utils_upgrade_log("Restarting phrozen_master for DriveCode=%d...", driveCode);
    pid_t child = fork();
    if (child == 0) {
        setsid();
        //lcg260409: 必须切换到phrozen_master所在目录, 否则可能启动失败;
        if (chdir("/home/mks/klipper/klippy/extras/phrozen_dev/frp-oms/") != 0) {
            FILE *errlog = fopen("/tmp/phrozen_master_restart.log", "a");
            if (errlog) { fprintf(errlog, "chdir failed: %s\n", strerror(errno)); fclose(errlog); }
        }
        execl("/home/mks/klipper/klippy/extras/phrozen_dev/frp-oms/phrozen_master",
              "phrozen_master", (char *)NULL);
        FILE *errlog = fopen("/tmp/phrozen_master_restart.log", "a");
        if (errlog) { fprintf(errlog, "execl failed: %s\n", strerror(errno)); fclose(errlog); }
        _exit(1);
    } else if (child > 0) {
        //lcg260409: 父进程等待并验证phrozen_master是否启动成功;
        sleep(5);
        FILE *fp = popen("pidof phrozen_master", "r");
        int master_started = 0;
        if (fp) {
            char pid_buf[32] = {0};
            if (fgets(pid_buf, sizeof(pid_buf), fp) != NULL && atoi(pid_buf) > 0) {
                master_started = 1;
                utils_upgrade_log("phrozen_master started successfully, pid=%s, DriveCode=%d", pid_buf, driveCode);
            }
            pclose(fp);
        }

        if (!master_started) {
            //lcg260409: execl方式失败, 尝试shell方式启动;
            utils_upgrade_log("[WARN] phrozen_master execl start failed, trying shell fallback, DriveCode=%d", driveCode);
            pid_t child2 = fork();
            if (child2 == 0) {
                setsid();
                execlp("sh", "sh", "-c",
                       "cd /home/mks/klipper/klippy/extras/phrozen_dev/frp-oms/ && ./phrozen_master &",
                       (char *)NULL);
                _exit(1);
            }
            sleep(5);

            fp = popen("pidof phrozen_master", "r");
            if (fp) {
                char pid_buf2[32] = {0};
                if (fgets(pid_buf2, sizeof(pid_buf2), fp) != NULL && atoi(pid_buf2) > 0) {
                    utils_upgrade_log("phrozen_master shell fallback started, pid=%s, DriveCode=%d", pid_buf2, driveCode);
                    master_started = 1;
                }
                pclose(fp);
            }

            if (!master_started) {
                utils_upgrade_log("[ERROR] phrozen_master failed to start by both methods, DriveCode=%d!", driveCode);
            }
        }
    }

    //lcg260409: kill phrozen_master后必须关闭旧fd并重建socket, 否则重连持续失败;
    utils_upgrade_log("Closing old UDS fds before reconnect: fd10=%d, fd11=%d, fd12=%d, DriveCode=%d",
        G_UDSClientFd10, G_UDSClientFd11, G_UDSClientFd12, driveCode);
    if (G_UDSClientFd10 > 0) { close(G_UDSClientFd10); G_UDSClientFd10 = -1; }
    if (G_UDSClientFd11 > 0) { close(G_UDSClientFd11); G_UDSClientFd11 = -1; }
    if (G_UDSClientFd12 > 0) { close(G_UDSClientFd12); G_UDSClientFd12 = -1; }
    unixSocketConnectToServerFlag = 0;
    utils_upgrade_log("Old UDS fds closed, triggering reconnect, DriveCode=%d", driveCode);

    //lcg260409: 触发UDS重连;
    UDSClient_ReconnectAfterUpgrade();

    //lcg260409: 等待UDS重连成功(最多60秒);
    int reconnect_wait = 60;
    while (reconnect_wait > 0) {
        if (unixSocketConnectToServerFlag == 1 && G_UDSClientFd12 > 0) {
            utils_upgrade_log("UDS reconnected OK: fd10=%d, fd11=%d, fd12=%d, elapsed=%ds, DriveCode=%d",
                G_UDSClientFd10, G_UDSClientFd11, G_UDSClientFd12, 60 - reconnect_wait, driveCode);
            break;
        }
        sleep(1);
        reconnect_wait--;
    }

    if (reconnect_wait <= 0) {
        utils_upgrade_log("[ERROR] UDS reconnect failed after 60s, fd10=%d, fd11=%d, fd12=%d, flag=%d, DriveCode=%d",
            G_UDSClientFd10, G_UDSClientFd11, G_UDSClientFd12, unixSocketConnectToServerFlag, driveCode);
        return -1;
    }

    //lcg260409: 重新发送Command 504;
    utils_upgrade_log("Resending Command 504 for DriveCode=%d...", driveCode);
    g_upgrade_uds_response_received = 0;
    int resend_ret = UDSClient_VirtualAppSendJson(sendJsonLen, sendJson);
    utils_upgrade_log("Resend result: ret=%d, DriveCode=%d", resend_ret, driveCode);
    return 1;
}

// lancaigang260324: 当前正在运行的 OTA 子进程 PID, 0 表示无子进程;
pid_t current_child_pid = 0;






/*
*********************************************************************
作者: lancaigang260324
文件: TcpServer_pthread.c
函数: tcpserver_set_nonblocking
功能: 将指定文件描述符设置为非阻塞模式
参数:
  - fd : 目标文件描述符
返回值: int
  - 0  : 设置成功
  - -1 : fcntl 调用失败
说明:
  使用 fcntl 读取当前标志并叠加 O_NONBLOCK;
  epoll ET 模式要求客户端 fd 必须设置为非阻塞.
*********************************************************************
*/
int tcpserver_set_nonblocking(int fd)
{
    // lancaigang260324: 读取当前文件描述符标志位;
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1)
        return -1;
    // lancaigang260324: 叠加 O_NONBLOCK 标志并应用;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}




/*
*********************************************************************
作者: lancaigang260324
文件: TcpServer_pthread.c
函数: tcpserver_sigchld_handler
功能: SIGCHLD 信号处理器, 自动回收已终止的子进程, 防止僵尸进程积累
参数:
  - sig : 信号编号(固定为 SIGCHLD, 本函数内未直接使用)
返回值: 无
说明:
  使用 WNOHANG 非阻塞方式循环调用 waitpid, 回收所有已退出子进程。
  若退出进程为当前 OTA 子进程, 则将 current_child_pid 清零。
*********************************************************************
*/
void tcpserver_sigchld_handler(int sig)
{
    pid_t pid;
    int status;
    // lancaigang260324: 循环回收所有已退出子进程, WNOHANG 不阻塞;
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0){
        if (pid == current_child_pid){
            printf("【回收】旧进程 PID=%d 已清理\n", pid);
        }
        else{
            printf("【回收】子进程 PID=%d（非当前）\n", pid);
        }
        // lancaigang260324: 清零全局 PID, 标记无活跃子进程;
        if (current_child_pid == pid){
            current_child_pid = 0;
        }
    }
}

/*
*********************************************************************
作者: lancaigang260324
文件: TcpServer_pthread.c
函数: tcpserver_launch_single_instance
功能: 单实例进程启动器, 确保指定可执行文件同时只有一个实例运行
参数:
  - path : 可执行文件的完整路径字符串
返回值:
  - >0 : 新子进程 PID, 启动成功
  - -1 : fork 失败
说明:
  1) 若 current_child_pid > 0, 先向旧进程发送 SIGTERM, 等待 0.5s
  2) 若旧进程仍存活则补发 SIGKILL 强制终止
  3) fork 新子进程, 调用 execl 拉起目标程序
  4) 父进程记录新 PID 到 current_child_pid
*********************************************************************
*/
int tcpserver_launch_single_instance(const char *path)
{
    pid_t target_pid = 0;
    // lancaigang260324: 若已有子进程在运行, 先终止旧进程;
    if (current_child_pid > 0){
        // lancaigang260324: 保存 PID 副本, 防止 SIGCHLD 异步将 current_child_pid 清零;
        target_pid = current_child_pid;
        printf("发现正在运行的进程 PID=%d，准备终止...\n", target_pid);
        if (kill(target_pid, SIGTERM) == 0){
            printf("已发送 SIGTERM 给 PID=%d\n", target_pid);
            usleep(500000); // lancaigang260324: 等待 0.5s 让旧进程自行退出;
            // lancaigang260324: 用 kill(pid, 0) 探活, 若仍存在则强杀;
            if (kill(target_pid, 0) == 0){
                printf("进程 %d 未响应，发送 SIGKILL\n", target_pid);
                kill(target_pid, SIGKILL);
            }
            else{
                printf("进程 %d 已自动退出\n", target_pid);
            }
        }
        else{
            if (errno == ESRCH){
                // lancaigang260324: ESRCH 表示进程已不存在, 无需处理;
                printf("进程 %d 不存在，可能是已退出\n", target_pid);
            }
            else{
                perror("kill 失败");
            }
        }
        usleep(100000); // lancaigang260324: 额外等待 0.1s, 确保 SIGCHLD 已回收;
    }
    // lancaigang260324: fork 子进程拉起目标程序;
    pid_t pid = fork();
    if (pid < 0){
        perror("fork 失败");
        return -1;
    }
    if (pid == 0){
        // lancaigang260324: 子进程路径: 替换进程映像为目标可执行文件;
        execl(path, path, (char *)NULL);
        perror("execl 失败");
        _exit(127);
    }
    // lancaigang260324: 父进程记录新子进程 PID;
    current_child_pid = pid;
    printf("✅ 新进程已启动，PID=%d\n", pid);
    return pid;
}

/*
*********************************************************************
作者: lancaigang260324
文件: TcpServer_pthread.c
函数: tcpserver_write_all
功能: 安全完整写入, 循环调用 write 直到全部数据发送完毕或出错
参数:
  - fd  : 目标文件描述符
  - buf : 待发送数据缓冲区指针
  - len : 待发送数据字节数
返回值:
  -  0 : 全部发送成功
  - -1 : 写入出错(非 EINTR 错误)
说明:
  EINTR(被信号中断)时自动重试, 其余错误直接返回 -1。
  适用于 TCP socket 确保消息不丢包。
*********************************************************************
*/
ssize_t tcpserver_write_all(int fd, const char *buf, size_t len)
{
    while (len > 0){
        ssize_t sent = write(fd, buf, len);
        if (sent == -1){
            if (errno == EINTR)
                continue; // lancaigang260324: 被信号中断, 重试;
            return -1;
        }
        buf += sent;
        len -= sent;
    }
    return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: TcpServer_pthread.c
函数: tcpserver_send_json_response
功能: 构造 JSON 响应帧并通过 tcpserver_write_all 发送给指定客户端
参数:
  - client_fd : 目标客户端 socket 文件描述符
  - cmd       : 响应命令字符串, 写入 JSON "cmd" 字段(必填)
  - message   : 附加消息字符串, 写入 JSON "msg" 字段; NULL 或空串则不添加
  - data      : cJSON 对象指针, 写入 JSON "data" 字段(深拷贝); NULL 则不添加
返回值: 无
说明:
  响应格式示例:
    { "cmd": "ota_download_package", "data": {...}, "msg": "..." }
  data 会被深拷贝后挂入 root, root 在函数结束时统一 cJSON_Delete 释放。
  调用方的 data 对象由调用方负责释放, 本函数不会释放传入的 data。
*********************************************************************
*/
void tcpserver_send_json_response(int client_fd, const char *cmd, const char *message, cJSON *data)
{
    cJSON *root = NULL;
    char *rendered = NULL;

    PRZ_LOG_ORANGE("client_fd=%d, app_client_fd=%d, ota_client_fd=%d", client_fd, G_app_client_fd, G_ota_client_fd);
    PRZ_LOG_ORANGE("cmd=%s, message=%s, data=%p", cmd, message, data);

    root = cJSON_CreateObject();
    if (!root){
        fprintf(stderr, "❌ Failed to create cJSON object\n");
        return;
    }
    // lancaigang260324: 必填字段 cmd;
    cJSON_AddStringToObject(root, "cmd", cmd);
    // lancaigang260324: 可选字段 msg, 为空则跳过;
    if (message != NULL && strlen(message) > 0){
        cJSON_AddStringToObject(root, "msg", message);
    }
    // lancaigang260324: 可选字段 data, 深拷贝后挂入 root, 由 root 统一释放;
    if (data != NULL){
        cJSON_AddItemToObject(root, "data", cJSON_Duplicate(data, 1));
    }
    rendered = cJSON_PrintUnformatted(root);
    if (!rendered){
        fprintf(stderr, "❌ Failed to generate JSON string\n");
        goto cleanup;
    }
    ssize_t len = strlen(rendered);
    if (tcpserver_write_all(client_fd, rendered, len) == -1){
        perror("tcpserver_write_all");
    }
    else{
        printf("📤 Response sent to client %d: %s\n", client_fd, rendered);
    }

cleanup:
    if (rendered)
        free(rendered);
    if (root)
        cJSON_Delete(root); // lancaigang260324: root 递归释放, 包含 data 深拷贝;
}

/*
*********************************************************************
作者: lancaigang260324
文件: TcpServer_pthread.c
函数: tcpserver_shell_escape_filename
功能: 对文件名字符串进行 Shell 反斜杠转义, 防止注入风险
参数:
  - str      : 存放文件名的可写缓冲区(原地修改)
  - buf_size : 缓冲区总大小(字节), 含末尾 '\0'
返回值:
  -  0 : 转义成功
  - -1 : 参数非法或目标缓冲区空间不足
说明:
  需要转义的特殊字符: 空格 () [] {} * ? $ ` \ " ' | & ; < >
  转义方式为在字符前添加 '\', 结果可直接拼入 system("unzip ...") 命令。
  若转义后长度超出 buf_size 则返回 -1, 原缓冲区内容不变。
*********************************************************************
*/
int tcpserver_shell_escape_filename(char *str, size_t buf_size)
{
    if (!str || buf_size == 0)
        return -1;
    if (str[0] == '\0')
        return 0;
    size_t len = strlen(str);
    if (len >= buf_size)
        return -1; // lancaigang260324: 非法输入, 原始长度已超界;
    // lancaigang260324: 最坏情况每个字符都需加转义符, 申请 2 倍长度临时缓冲;
    char *temp = (char *)malloc(len * 2 + 1);
    if (!temp)
        return -1;
    char *out_ptr = temp;
    for (size_t i = 0; i < len; i++){
        unsigned char c = str[i];
        // lancaigang260324: 判断是否为需要转义的 Shell 特殊字符;
        if (c == ' ' || c == '(' || c == ')' || c == '[' || c == ']' ||
            c == '{' || c == '}' || c == '*' || c == '?' || c == '$' ||
            c == '`' || c == '\\' || c == '"' || c == '\'' ||
            c == '|' || c == '&' || c == ';' || c == '<' || c == '>'){
            if (out_ptr - temp + 2 >= (int)(len * 2 + 1))
                break; // lancaigang260324: 安全上界检查, 防止越界写;
            *out_ptr++ = '\\';
            *out_ptr++ = c;
        }
        else{
            *out_ptr++ = c;
        }
    }
    *out_ptr = '\0';
    // lancaigang260324: 检查转义后长度是否超出目标缓冲区;
    size_t new_len = strlen(temp);
    if (new_len >= buf_size){
        free(temp);
        return -1;
    }
    strcpy(str, temp);
    free(temp);
    return 0;
}



/*
*********************************************************************
作者: lancaigang260325
文件: TcpServer_pthread.c
函数: tcpserver_kill_port_occupier
功能: 检测并释放被占用的TCP端口
参数:
  - port : 需要检查的端口号
返回值: void
说明:
  主逻辑:
  1) 使用fuser命令检测端口是否被占用
  2) 如果端口被占用，使用fuser -k强制释放
  3) 等待短暂时间确保端口完全释放
*********************************************************************
*/
static void tcpserver_kill_port_occupier(int port)
{
    char cmd[128];
    // lancaigang260325: 使用fuser检测端口是否被占用;
    snprintf(cmd, sizeof(cmd), "fuser %d/tcp > /dev/null 2>&1", port);
    int ret = system(cmd);
    if (ret == 0) {
        // lancaigang260325: 端口被占用，使用fuser -k强制终止占用进程;
        printf("[WARN] Port %d is occupied, killing occupier...\n", port);
        snprintf(cmd, sizeof(cmd), "fuser -k %d/tcp > /dev/null 2>&1", port);
        system(cmd);
        // lancaigang260325: 等待500ms确保进程完全退出和端口释放;
        usleep(500000);
        printf("[INFO] Port %d released.\n", port);
    }
}


/*
*********************************************************************
作者: lancaigang260324
文件: TcpServer_pthread.c
函数: tcpserver_handle_client_rx_message
功能: 解析客户端发来的 JSON 消息, 按 sender + cmd 字段路由分发处理
参数:
  - client_fd : 发送消息的客户端 socket 文件描述符
  - json_str  : 客户端发送的原始 JSON 字符串(以 '\0' 结尾)
返回值: 无
说明:
  消息格式: { "sender": "...", "cmd": "...", "data": {...} }
  sender 路由:
    "PhrozenOTA" : OTA 升级流程分支
      - connect_success         : 握手, 上报当前 FW 版本和 AMS 版本
      - ota_update_nodowm_check : 无需下载的版本检查, 推升级提示给串口屏
      - ota_update_check        : 带下载的版本检查, 下发下载指令或弹窗
      - ota_download_package    : 下载完成, 解压并依次升级各组件
      - ota_download_progress   : 下载进度同步到串口屏进度条
    "PhrozenGo" : App 客户端分支
      - boot              : App 启动握手, 上报 sn/uid/supplierCode
      - bind              : 绑定成功, 更新 uid/user 并通知串口屏
      - unbind            : 解绑, 清空 uid/user
      - bind_already      : 已在其他设备绑定, 弹窗提示
      - bind_failed       : 绑定失败, 弹窗提示
      - check_state       : 查询绑定状态
      - change_shield_setting : 设置腔室风扇材料类型 (PLA/PETG/TPU/TPE)
      - check_shield      : 查询当前腔室风扇设置及温度连接状态
      - check_name        : 查询设备名称
      - change_device_name: 修改设备名称
      - check_version     : 查询硬件/软件版本
  OTA 升级序列 (download_state==1 时):
    update[num]==1 → DriveCode=7  : AMS Hub 固件 (UDS Command 504)
    update[num]==2 → DriveCode=1  : AMS SN1 固件 (UDS Command 504)
    update[num]==3 → DriveCode=11 : UI 串口屏固件 (UDS Command 504)
    update[num]==4 → DriveCode=16 : Klipper phrozen_dev 插件 (UDS Command 507)
*********************************************************************
*/
void tcpserver_handle_client_rx_message(int client_fd, const char *json_str)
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
    char Lo_send[512]; // lancaigang260324: 串口屏命令拼接缓冲区, 512 字节防溢出;
    printf("Received JSON from client %d: %s\n", client_fd, json_str);
    PRZ_LOG_ORANGE("TCPSERVER RX DATA: %d: %s", client_fd, json_str);
    // lancaigang260324: 兼容老版本 cJSON, 补充 cJSON_IsString / cJSON_IsObject 宏;
    #ifndef cJSON_IsString
    #define cJSON_IsString(item) ((item) && (item)->type == cJSON_String)
    #endif
    #ifndef cJSON_IsObject
    #define cJSON_IsObject(item) ((item) && (item)->type == cJSON_Object)
    #endif
    json = cJSON_Parse(json_str);
    if (!json){
        printf("❌ Error parsing JSON from client %d: %s\n", client_fd, cJSON_GetErrorPtr());
        tcpserver_send_json_response(client_fd, "error", "Invalid JSON", NULL);
        PRZ_LOG_ERROR("Invalid JSON");
        return;
    }
    // lancaigang260324: 提取 cmd / data / sender 三个顶层字段;
    //命令
    cmd    = cJSON_GetObjectItem(json, "cmd");
    //数据
    data   = cJSON_GetObjectItem(json, "data");
    //发送者
    sender = cJSON_GetObjectItem(json, "sender");
    // lancaigang260324: cmd 必须为非空字符串, 否则报错返回;
    if (!cJSON_IsString(cmd) || !cmd->valuestring || strlen(cmd->valuestring) == 0){
        tcpserver_send_json_response(client_fd, "error", "Missing or invalid 'cmd'", NULL);
        PRZ_LOG_ERROR("Missing or invalid 'cmd'");
        goto cleanup;
    }
    //命令
    cmd_str = cmd->valuestring;
    // lancaigang260324: sender 必须为非空字符串, 否则报错返回;
    if (!cJSON_IsString(sender) || !sender->valuestring || strlen(sender->valuestring) == 0){
        tcpserver_send_json_response(client_fd, "error", "Missing or invalid 'sender'", NULL);
        PRZ_LOG_ERROR("Missing or invalid 'sender'");
        goto cleanup;
    }
    //发送者
    sender_str = sender->valuestring;
    // lancaigang260324: sender 含 "unknown" 视为无效客户端, 直接丢弃;
    if (strstr(sender_str, "unknown") != NULL){
        printf("🔑 Invalid supplierId: %s\n", sender_str);
        PRZ_LOG_ERROR("🔑 Invalid supplierId: %s", sender_str);
        goto cleanup;
    }
    //=====OTA升级进程
    else if (strstr(sender_str, "PhrozenOTA") != NULL){
        PRZ_LOG_ORANGE("=====PhrozenOTA;");
        // lancaigang260324: 握手成功, 记录 OTA 客户端 fd 并上报当前版本;
        if (strstr(cmd_str, "connect_success") != NULL){
            G_ota_client_fd = client_fd;
            tcpserver_send_json_response(client_fd, "PhrozenOTA", "connect_success", NULL);
            PRZ_LOG_INFO("=====PhrozenOTA;handshake success;fd=%d",client_fd);
            sleep(2);
            // lancaigang260324: 构造版本信息 data, 上报主板固件版本和 AMS 版本;
            cJSON *data = cJSON_CreateObject();
            cJSON_AddNumberToObject(data, "old_version", FW_VERSION);
            if (G_AMSstate == 1){
                // lancaigang260324: AMS 已连接, 上报真实版本号;
                cJSON_AddNumberToObject(data, "ams_version", G_version_info.v_AMS_SN1.fwVersion);
            }
            else{
                // lancaigang260324: AMS 未连接, 版本号填 0;
                cJSON_AddNumberToObject(data, "ams_version", 0);
            }
            tcpserver_send_json_response(G_ota_client_fd, "ota_update_nodowm_check", NULL, data);
            cJSON_Delete(data);
        }

        // lancaigang260324: 无需下载的版本检查: 对比版本号, 通知串口屏是否弹升级提示;
        if (strstr(cmd_str, "ota_update_nodowm_check") != NULL){
            PRZ_LOG_ORANGE("ota_update_nodowm_check");
            if (data != NULL){
                cJSON *new_version = cJSON_GetObjectItem(data, "new_version");
                cJSON *update_state = cJSON_GetObjectItem(data, "update_state");
                if (new_version != NULL || update_state != NULL){
                    G_ota_data.new_version = new_version->valueint;
                    G_ota_data.update_state = update_state->valueint;
                    printf("new_version: %d\n", G_ota_data.new_version);
                    printf("update_state: %d\n", G_ota_data.update_state);
                }
            }
            sleep(2);
            // lancaigang260324: update_state==2(强制升级) 或 update_state==1 且有新版本时推升级通知;
            if (G_ota_data.update_state == 2 || (G_ota_data.update_state == 1 && (G_ota_data.new_version > FW_VERSION))){
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "G_ota=1", strlen("G_ota=1"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else{
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "G_ota=0", strlen("G_ota=0"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
        }

        // lancaigang260324: 带下载的版本检查: 有新版本则下发下载指令, 无则弹窗提示;
        if (strstr(cmd_str, "ota_update_check") != NULL){
            PRZ_LOG_ORANGE("ota_update_check");
            if (data != NULL){
                cJSON *new_version = cJSON_GetObjectItem(data, "new_version");
                cJSON *update_state = cJSON_GetObjectItem(data, "update_state");
                if (new_version != NULL || update_state != NULL){
                    G_ota_data.new_version = new_version->valueint;
                    G_ota_data.update_state = update_state->valueint;
                    printf("new_version: %d\n", G_ota_data.new_version);
                    printf("update_state: %d\n", G_ota_data.update_state);
                }
            }
            sleep(2);
            if (G_ota_data.update_state == 2 || (G_ota_data.update_state == 1 && (G_ota_data.new_version > FW_VERSION))){
                // lancaigang260324: 有新版本, 下发下载指令并启动倒计时;
                cJSON *data = cJSON_CreateObject();
                cJSON_AddNumberToObject(data, "new_version", G_ota_data.new_version);
                tcpserver_send_json_response(G_ota_client_fd, "ota_download_package", NULL, data);
                cJSON_Delete(data);
                G_ota_data.download_time = 40; // lancaigang260324: 下载等待倒计时 40s;
                G_ota_data.ui_up = 1;
            }
            else if (G_ota_data.update_state == -1){
                // lancaigang260324: 网络连接失败, 弹窗 pop_num=27;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=27", strlen("pop_num.val=27"), 0, TRUE);
                usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "pop_txt.txt=\"\u672a\u8fde\u63a5\u6210\u529f\uff01\"", strlen("pop_txt.txt=\"\u672a\u8fde\u63a5\u6210\u529f\uff01\""), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else{
                // lancaigang260324: 无新版本, 弹窗 pop_num=29;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=29", strlen("pop_num.val=29"), 0, TRUE);
                usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "pop_txt.txt=\"\u65e0\u65b0\u7248\u672c\uff01\"", strlen("pop_txt.txt=\"\u65e0\u65b0\u7248\u672c\uff01\""), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
        }

        // lancaigang260324: 固件包下载完成, 解压并依次升级各组件;
        if (strstr(cmd_str, "ota_download_package") != NULL){
            PRZ_LOG_ORANGE("ota_download_package");
            if (data != NULL){
                cJSON *new_version = cJSON_GetObjectItem(data, "new_version");
                cJSON *download_state = cJSON_GetObjectItem(data, "download_state");
                if (new_version != NULL || download_state != NULL){
                    G_ota_data.download_time   = 0;
                    G_ota_data.new_version     = new_version->valueint;
                    G_ota_data.download_state  = download_state->valueint;
                    printf("new_version: %d\n", G_ota_data.new_version);
                    printf("download_state: %d\n", G_ota_data.download_state);
                    //lcg260407: OTA升级开始日志;
                    utils_upgrade_log("=== OTA upgrade started, new_version=%d, download_state=%d ===", G_ota_data.new_version, G_ota_data.download_state);
                    sleep(1);
                    // lancaigang260324: 用户未取消时才执行后续升级动作;
                    if (G_ota_data.cancel_state != 1){
                        if (G_ota_data.download_state == 1){
                            cJSON *download_fullpath = cJSON_GetObjectItem(data, "download_fullpath");
                            if (download_fullpath != NULL){
                                // lancaigang260324: 获取下载完整路径并做 Shell 转义后解压;
                                memset(G_ota_data.download_fullpath, 0, sizeof(G_ota_data.download_fullpath));
                                strcpy(G_ota_data.download_fullpath, download_fullpath->valuestring);
                                printf("原始: %s\n", G_ota_data.download_fullpath);
                                tcpserver_shell_escape_filename(G_ota_data.download_fullpath, sizeof(G_ota_data.download_fullpath));
                                printf("转义后: %s\n", G_ota_data.download_fullpath);
                                //lcg260407: 升级前清理/tmp残留升级文件, 避免空间不足导致升级卡住;
                                system("rm -rf /tmp/phrozen_dev 2>/dev/null; rm -f /tmp/phrozen_dev.zip 2>/dev/null");
                                //lcg260407: 清理 /tmp 日志;
                                utils_upgrade_log("Cleaning /tmp: rm -rf /tmp/phrozen_dev, rm -f /tmp/phrozen_dev.zip");
                                system("sync");
                                //lcg260407: 加-o参数强制覆盖已存在文件, 避免unzip等待用户输入导致卡死;
                                memset(Lo_send, 0, sizeof(Lo_send));
                                snprintf(Lo_send, sizeof(Lo_send), "unzip -o %s -d /tmp/", G_ota_data.download_fullpath);
                                //lcg260409: 解压失败重试机制, 防止瞬态fork失败导致误判;
                                int Lo_unzip_ret = -1;
                                int unzip_retry = 0;
                                int unzip_max_retry = 3;
                                for (unzip_retry = 0; unzip_retry < unzip_max_retry; unzip_retry++) {
                                    utils_upgrade_log("Unzip attempt %d/%d: %s", unzip_retry + 1, unzip_max_retry, Lo_send);
                                    Lo_unzip_ret = system(Lo_send);
                                    utils_upgrade_log("Unzip attempt %d result: ret=%d", unzip_retry + 1, Lo_unzip_ret);
                                    if (Lo_unzip_ret == 0) {
                                        break;
                                    }
                                    if (unzip_retry < unzip_max_retry - 1) {
                                        utils_upgrade_log("[WARN] Unzip failed (ret=%d), retrying in 2s...", Lo_unzip_ret);
                                        sleep(2);
                                    }
                                }
                                if (Lo_unzip_ret != 0) {
                                    utils_upgrade_log("[ERROR] Unzip failed after %d attempts, ret=%d", unzip_max_retry, Lo_unzip_ret);
                                    printf("[OTA ERROR] unzip failed after %d attempts, ret=%d, file=%s\n", unzip_max_retry, Lo_unzip_ret, G_ota_data.download_fullpath);
                                    goto ota_unzip_failed;
                                }
                                sleep(2);
                                if (utils_FindVersionUpdate("/tmp/phrozen_dev") == 1){
                                    //lcg260407: 版本包验证通过日志;
                                    utils_upgrade_log("Version check: utils_FindVersionUpdate=1, count=%d", G_version_update.count);
                                    // lancaigang260324: 版本包有效, 切换到升级页面并依次升级;
                                    pthread_mutex_lock(&g_uart_screen_lock);
                                    utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
                                    pthread_mutex_unlock(&g_uart_screen_lock);
                                    printf("G_version_update.count:%d\n",    G_version_update.count);
                                    printf("G_version_update.update[0]:%d\n", G_version_update.update[0]);
                                    printf("G_version_update.update[1]:%d\n", G_version_update.update[1]);
                                    printf("G_version_update.update[2]:%d\n", G_version_update.update[2]);
                                    printf("G_version_update.update[3]:%d\n", G_version_update.update[3]);
                                    memset(G_ALLUpdatePath, 0, 128);
                                    strcat(G_ALLUpdatePath, "/tmp/phrozen_dev/");
                                    sleep(1);
                                    utils_UsbUpdateCFG(G_ALLUpdatePath);
                                    sleep(1);
                                    system("sync");
                                    usleep(10);
                                    printf("1\n");
                                    G_version_update.num = 0;
                                    //lcg260408: 升级前实时检测UDS连接状态, 不依赖后台健康检查;
                                    {
                                        struct sockaddr_un peer_addr;
                                        socklen_t peer_len = sizeof(peer_addr);
                                        int uds_alive = 1;

                                        // 对三个通道做实时检测
                                        if (G_UDSClientFd10 <= 0 || getpeername(G_UDSClientFd10, (struct sockaddr *)&peer_addr, &peer_len) != 0) {
                                            uds_alive = 0;
                                        }
                                        peer_len = sizeof(peer_addr);
                                        if (G_UDSClientFd11 <= 0 || getpeername(G_UDSClientFd11, (struct sockaddr *)&peer_addr, &peer_len) != 0) {
                                            uds_alive = 0;
                                        }
                                        peer_len = sizeof(peer_addr);
                                        if (G_UDSClientFd12 <= 0 || getpeername(G_UDSClientFd12, (struct sockaddr *)&peer_addr, &peer_len) != 0) {
                                            uds_alive = 0;
                                        }

                                        if (!uds_alive) {
                                            utils_uds_log("[OTA-UPG] 实时检测UDS已断连, 立即触发重连");
                                            printf("[OTA-UPG] 实时检测UDS已断连, 立即触发重连\n");
                                            unixSocketConnectToServerFlag = 0;
                                            UDSClient_ReconnectAfterUpgrade();
                                        }
                                    }

                                    //lcg260408: 升级前检查UDS连接, 未连接则主动触发重连(最长60秒);
                                    if (unixSocketConnectToServerFlag != 1) {
                                        utils_upgrade_log("[OTA] UDS未连接, 主动触发重连...");
                                        printf("[OTA] UDS未连接, 主动触发重连...\n");
                                        UDSClient_ReconnectAfterUpgrade();
                                        if (unixSocketConnectToServerFlag != 1) {
                                            utils_upgrade_log("[OTA] UDS重连失败, 终止升级");
                                            printf("[OTA ERROR] UDS重连失败, 终止升级\n");
                                            //lcg260408: 跳转到首页, 提示升级失败;
                                            pthread_mutex_lock(&g_uart_screen_lock);
                                            memset(Lo_send, 0, sizeof(Lo_send));
                                            sprintf(Lo_send, "page home");
                                            utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                                            pthread_mutex_unlock(&g_uart_screen_lock);
                                            g_updating_process_flag = 0;  //lcg260408: 重置升级标志;
                                            //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                                            utis_pusbams_state();
                                            goto ota_unzip_failed;
                                        }
                                    }
                                    if (G_version_update.count > 0){
                                        if (G_version_update.update[G_version_update.num] == 1){
                                            // lancaigang260324: 升级 AMS Hub 固件, DriveCode=7, UDS Command=504;
                                            uint8_t frameData_payload_dataJSON1[512] = {0};
                                            //lcg260407: 升级组件 AMS Hub 日志;
                                            utils_upgrade_log("Upgrade component %d/%d: AMS Hub (DriveCode=7)", G_version_update.num + 1, G_version_update.count);
                                            pthread_mutex_lock(&g_uart_screen_lock);
                                            utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
                                            memset(Lo_send, 0, sizeof(Lo_send));
                                            snprintf(Lo_send, sizeof(Lo_send), "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
                                            utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                                            pthread_mutex_unlock(&g_uart_screen_lock);
                                            G_version_update.num++;
                                            g_printer_status_readfd = 0xa;
                                            G_version_update.DriveCode = 7;
                                            G_version_update.states = 1;
                                            g_updating_process_flag = 1;           //lcg260407: HUB升级期间禁止其他线程发送UART数据;
                                            g_upgrade_last_progress = -1;          //lcg260407: 重置升级进度监控;
                                            g_upgrade_stalled_count = 0;           //lcg260407: 重置停滞计数;
                                            printf("升级第一个----------------\n");
                                            sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":7}}", G_version_update.V_AMs_hub, G_ALLUpdatePath);
                                            // lancaigang260324: 通过 UDS 发送升级 AMS Hub 固件指令;
                                            UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
                                            //lcg260409: AMS升级由Klipper直接处理, 不走DataID=0x06回调, 不需要超时恢复机制;
                                            //           超时恢复仅适用于HMI(DriveCode=11), HMI需要voronFDM收到0x06后本地执行串口屏刷写;
                                        }
                                        else if (G_version_update.update[G_version_update.num] == 2){
                                            // lancaigang260324: 升级 AMS SN1 固件, DriveCode=1, UDS Command=504;
                                            //lcg260407: 升级组件 AMS SN1 日志;
                                            utils_upgrade_log("Upgrade component %d/%d: AMS SN1 (DriveCode=1)", G_version_update.num + 1, G_version_update.count);
                                            g_updating_process_flag = 1;
                                            G_ams_update_state = 1;
                                            G_ams_update_time  = 0;
                                            G_ams_update_value = 0;
                                            g_upgrade_last_progress = -1;          //lcg260407: 重置升级进度监控;
                                            g_upgrade_stalled_count = 0;           //lcg260407: 重置停滞计数;
                                            pthread_mutex_lock(&g_uart_screen_lock);
                                            utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
                                            memset(Lo_send, 0, sizeof(Lo_send));
                                            snprintf(Lo_send, sizeof(Lo_send), "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
                                            utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                                            pthread_mutex_unlock(&g_uart_screen_lock);
                                            uint8_t frameData_payload_dataJSON1[512] = {0};
                                            G_version_update.num++;
                                            g_printer_status_readfd = 0xa;
                                            G_version_update.DriveCode = 1;
                                            G_version_update.states = 1;
                                            printf("升级第2个----------------\n");
                                            sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":1}}", G_version_update.v_AMS_SN1, G_ALLUpdatePath);
                                            UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
                                            //lcg260409: AMS升级由Klipper直接处理, 不走DataID=0x06回调, 不需要超时恢复机制;
                                            //           超时恢复仅适用于HMI(DriveCode=11), HMI需要voronFDM收到0x06后本地执行串口屏刷写;
                                        }
                                        else if (G_version_update.update[G_version_update.num] == 3){
                                            // lancaigang260324: 升级 UI 串口屏固件, DriveCode=11, UDS Command=504;
                                            g_updating_process_flag = 1;  //lcg260407: HMI升级期间禁止其他线程发送UART数据, 避免write()阻塞卡死;
                                            //lcg260407: 升级组件 HMI 屏日志;
                                            utils_upgrade_log("Upgrade component %d/%d: HMI Screen (DriveCode=11), g_updating_process_flag=%d", G_version_update.num + 1, G_version_update.count, g_updating_process_flag);
                                            g_upgrade_last_progress = -1;          //lcg260407: 重置升级进度监控;
                                            g_upgrade_stalled_count = 0;           //lcg260407: 重置停滞计数;
                                            pthread_mutex_lock(&g_uart_screen_lock);
                                            utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
                                            memset(Lo_send, 0, sizeof(Lo_send));
                                            snprintf(Lo_send, sizeof(Lo_send), "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
                                            utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                                            pthread_mutex_unlock(&g_uart_screen_lock);
                                            uint8_t frameData_payload_dataJSON1[512] = {0};
                                            G_version_update.num++;
                                            g_printer_status_readfd = 0xa;
                                            G_version_update.DriveCode = 11;
                                            G_version_update.states = 1;
                                            printf("升级第3个----------------\n");
                                            sleep(2);
                                            //lcg260409: 诊断日志-检查UDS连接状态和发送Command 504;
                                            utils_upgrade_log("HMI upgrade UDS send: fd=%d, DriveCode=11, ImageName=%s, ImagePath=%s",
                                                G_UDSClientFd12, G_version_update.v_ui, G_ALLUpdatePath);
                                            sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":11}}", G_version_update.v_ui, G_ALLUpdatePath);
                                            int send_ret = UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
                                            //lcg260409: 诊断日志-UDS发送结果;
                                            utils_upgrade_log("HMI upgrade UDS send result: ret=%d, json=%s", send_ret, frameData_payload_dataJSON1);
                                            if (send_ret < 0) {
                                                utils_upgrade_log("[ERROR] HMI upgrade UDS send failed! fd=%d", G_UDSClientFd12);
                                            }

                                            //lcg260409: HMI升级UDS超时恢复机制;
                                            tcpserver_upgrade_uds_timeout_recovery(11, frameData_payload_dataJSON1, strlen(frameData_payload_dataJSON1));
                                        }
                                        else if (G_version_update.update[G_version_update.num] == 4){
                                            // lancaigang260324: 升级 Klipper phrozen_dev 插件, DriveCode=16, UDS Command=507;
                                            //lcg260407: 升级组件 Klipper 日志;
                                            utils_upgrade_log("Upgrade component %d/%d: Klipper (DriveCode=16)", G_version_update.num + 1, G_version_update.count);
                                            pthread_mutex_lock(&g_uart_screen_lock);
                                            utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
                                            memset(Lo_send, 0, sizeof(Lo_send));
                                            snprintf(Lo_send, sizeof(Lo_send), "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
                                            utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                                            pthread_mutex_unlock(&g_uart_screen_lock);
                                            // lancaigang260324: 将 phrozen_dev.zip 复制到 /tmp/ 后再触发 UDS 升级;
                                            char L_path[512] = {0};
                                            snprintf(L_path, sizeof(L_path), "cp %s%s  /tmp/", G_ALLUpdatePath, G_version_update.v_klipper_phrozen);
                                            const char *command = L_path;
                                            printf("command:%s\n", command);
                                            int result = system(command);
                                            //lcg260407: Klipper 文件复制结果日志;
                                            utils_upgrade_log("Klipper cp result: command='%s', ret=%d", command, result);
                                            system("sync");
                                            sleep(1);
                                            if (result == -1){
                                                perror("Error executing command");
                                            }
                                            else if (WIFEXITED(result) && WEXITSTATUS(result) != 0){
                                                printf("Command did not execute successfully. Exit status: %d\n", WEXITSTATUS(result));
                                            }
                                            else{
                                                printf("Command executed successfully.\n");
                                            }
                                            uint8_t frameData_payload_dataJSON1[512] = {0};
                                            G_version_update.num++;
                                            g_printer_status_readfd = 0xa;
                                            G_version_update.DriveCode = 16;
                                            G_version_update.states = 1;
                                            g_updating_process_flag = 1;           //lcg260407: Klipper升级期间禁止其他线程发送UART数据;
                                            g_upgrade_last_progress = -1;          //lcg260407: 重置升级进度监控;
                                            g_upgrade_stalled_count = 0;           //lcg260407: 重置停滞计数;
                                            printf("升级v_klipper_phrozen----------------\n");
                                            pthread_mutex_lock(&g_uart_screen_lock);
                                            utils_uart_send_string(g_uart_screen_fd, "update.dev.val=1", strlen("update.dev.val=1"), 0, TRUE);
                                            pthread_mutex_unlock(&g_uart_screen_lock);
                                            usleep(500);
                                            sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":507,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"/tmp/\"}}", G_version_update.v_klipper_phrozen);
                                            UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
                                        }
                                        else{
                                            // lancaigang260324: 所有组件升级完毕, 返回主页;
                                            //lcg260407: 升级全部完成日志;
                                            utils_upgrade_log("=== All upgrades completed, returning to home ===");
                                            pthread_mutex_lock(&g_uart_screen_lock);
                                            utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                                            pthread_mutex_unlock(&g_uart_screen_lock);
                                            g_updating_process_flag = 0;  //lcg260407: OTA升级完成后重置标志, 恢复websocket正常处理;
                                            //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                                            utis_pusbams_state();
                                            g_printer_status_readfd = 1;
                                        }
                                    }
                                }
                                else{
                                    // lancaigang260324: 版本包无效(未找到 phrozen_dev), 弹窗 pop_num=28;
                                    pthread_mutex_lock(&g_uart_screen_lock);
                                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                                    usleep(10);
                                    utils_uart_send_string(g_uart_screen_fd, "pop_num.val=28", strlen("pop_num.val=28"), 0, TRUE);
                                    usleep(10);
                                    // utils_uart_send_string(g_uart_screen_fd, "pop_txt.txt=\"\u4e0b\u8f7d\u6587\u4ef6\u9519\u8bef\"", strlen("pop_txt.txt=\"\u4e0b\u8f7d\u6587\u4ef6\u9519\u8bef\""), 0, TRUE);
                                    pthread_mutex_unlock(&g_uart_screen_lock);
                                }
                            }
                            ota_unzip_failed:;
                        }
                        else{
                            // lancaigang260324: download_state != 1, 下载失败, 弹窗 pop_num=28;
                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                            usleep(10);
                            utils_uart_send_string(g_uart_screen_fd, "pop_num.val=28", strlen("pop_num.val=28"), 0, TRUE);
                            usleep(10);
                            // utils_uart_send_string(g_uart_screen_fd, "pop_txt.txt=\"\u4e0b\u8f7d\u6587\u4ef6\u9519\u8bef\"", strlen("pop_txt.txt=\"\u4e0b\u8f7d\u6587\u4ef6\u9519\u8bef\""), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                    }
                }
            }
        }
    
        // lancaigang260324: 下载进度推送: 实时同步进度值到串口屏进度条控件;
        if (strstr(cmd_str, "ota_download_progress") != NULL){
            PRZ_LOG_ORANGE("ota_download_progress");
            if (data != NULL){
                cJSON *progress = cJSON_GetObjectItem(data, "progress");
                if (progress != NULL){
                    G_ota_data.download_progress = progress->valueint;
                    // lancaigang260324: 首次收到进度时切换到下载等待页面;
                    if (G_ota_data.ui_up == 1){
                        G_ota_data.ui_up = 0;
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "wait.wait_data.val=1", strlen("wait.wait_data.val=1"), 0, TRUE);
                        usleep(10);
                        utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                        //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                        utis_pusbams_state();
                    }
                    printf("progress: %d\n", G_ota_data.download_progress);
                    memset(Lo_send, 0, sizeof(Lo_send));
                    snprintf(Lo_send, sizeof(Lo_send), "wait.update_j.val=%d", G_ota_data.download_progress);
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
            }
        }
    }

    //=====APP进程
    else if (strstr(sender_str, "PhrozenGo") != NULL){
        PRZ_LOG_ORANGE("=====PhrozenGo;");
        /* -------------------------------------------------------
         * PhrozenGo 分支: App 客户端
         * ------------------------------------------------------- */
        // lancaigang260324: App 启动握手, 记录 fd 并更新 sn/uid/supplierCode 信息;
        //lancaigang260324: boot 命令才记录 fd;
        if (cmd_str != NULL && strstr(cmd_str, "boot") != NULL){
            PRZ_LOG_ORANGE("=====PhrozenGo;boot;");
            //lancaigang260324: client_fd不为 -1 时才记录 fd；
            //if (G_app_client_fd != -1){
            if (client_fd != -1){
                G_app_client_fd = client_fd;
                printf("G_app_client_fd: %d\n", G_app_client_fd);
                PRZ_LOG_INFO("=====PhrozenGo;handshake success;fd=%d",client_fd);
                tcpserver_send_json_response(G_app_client_fd, "connect", "OK", NULL);
            }
            if (data != NULL){
                cJSON *sn           = cJSON_GetObjectItem(data, "sn");
                cJSON *uid          = cJSON_GetObjectItem(data, "uid");
                cJSON *supplierCode = cJSON_GetObjectItem(data, "supplierId");
                if (sn != NULL){
                    memset(G_app_data.sn, 0, 64);
                    snprintf(G_app_data.sn, 64, "%s", sn->valuestring);
                }
                if (supplierCode != NULL){
                    memset(G_app_data.supplierCode, 0, 256);
                    snprintf(G_app_data.supplierCode, 256, "%s", supplierCode->valuestring);
                }
                memset(G_app_data.uid, 0, 256);
                if (uid != NULL && uid->valuestring != NULL){
                    snprintf(G_app_data.uid, 256, "%s", uid->valuestring);
                    G_app_data.state = 1;
                    printf("uid len:%s-%zu\n", G_app_data.uid, strlen(G_app_data.uid));
                    if (strlen(G_app_data.uid) == 0){
                        // lancaigang260324: uid 为空字符串视为未绑定;
                        G_app_data.state = 0;
                    }
                }
                else{
                    G_app_data.state = 0;
                }
                printf("=== G_app_data Content ===\n");
                printf("sn           : \"%s\"\n", G_app_data.sn);
                printf("uid          : \"%s\"\n", G_app_data.uid);
                printf("supplierCode : \"%s\"\n", G_app_data.supplierCode);
                printf("state        : %d\n",     G_app_data.state);
                printf("user         : %s\n",     G_app_data.user);
                printf("===========================\n");
            }
            cJSON *data = cJSON_CreateObject();
            tcpserver_send_json_response(G_app_client_fd, "check_state", NULL, NULL);

            // lancaigang260324: App 已绑定时通知串口屏 App 已连接;
            if(G_app_data.state == 1){
                // lancaigang260324: 通知串口屏 App 已连接;
                pthread_mutex_lock(&g_uart_screen_lock);
                //lancaigang260324: 通知串口屏 App 已连接;
                utils_uart_send_string(g_uart_screen_fd, "G_appconnect=1", strlen("G_appconnect=1"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                
                memset(Lo_send, 0, sizeof(Lo_send));
                snprintf(Lo_send, sizeof(Lo_send), "popup1.conn_use.txt=\"%s\"", G_app_data.uid);
                pthread_mutex_lock(&g_uart_screen_lock);
                //lancaigang260324: 通知串口屏更新用户名;
                utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else {
                //lcg260409: state=0时同步通知串口屏APP未连接;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "G_appconnect=0", strlen("G_appconnect=0"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }


            sleep(1);
            cJSON_Delete(data);
        }
        // lancaigang260324: App 绑定, 记录 user/uid/supplierId 信息;
        if (cmd_str != NULL && strstr(cmd_str, "bind") != NULL && strstr(cmd_str, "unbind") == NULL){
            PRZ_LOG_ORANGE("=====PhrozenGo;bind;");
            if (data != NULL){
                //lancaigang260324: user 不为 NULL 时才记录 user;
                cJSON *user = cJSON_GetObjectItem(data, "user");
                //lancaigang260324: uid 不为 NULL 时才记录 uid;
                cJSON *uid = cJSON_GetObjectItem(data, "uid");
                //lancaigang260324: supplierId 不为 NULL 时才记录 supplierId;
                cJSON *supplierId = cJSON_GetObjectItem(data, "supplierId");
                //lancaigang260324: user 不为 NULL 时才记录 user;
                if (user != NULL){
                    memset(G_app_data.user, 0, 256);
                    snprintf(G_app_data.user, 256, "%s", user->valuestring);
                    // lancaigang260324: 更新串口屏显示的用户名;
                    memset(Lo_send, 0, sizeof(Lo_send));
                    snprintf(Lo_send, sizeof(Lo_send), "popup1.conn_name.txt=\"%s\"", G_app_data.user);
                    pthread_mutex_lock(&g_uart_screen_lock);
                    //lancaigang260324: 通知串口屏更新用户名;
                    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                memset(G_app_data.uid, 0, 256);
                //lancaigang260324: uid 不为 NULL 时才记录 uid;
                if (uid != NULL && uid->valuestring != NULL){
                    snprintf(G_app_data.uid, 256, "%s", uid->valuestring);
                    G_app_data.state = 1;
                    // lancaigang260324: 通知串口屏 App 已连接;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    //lancaigang260324: 通知串口屏 App 已连接;
                    utils_uart_send_string(g_uart_screen_fd, "G_appconnect=1", strlen("G_appconnect=1"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);

                    memset(Lo_send, 0, sizeof(Lo_send));
                    snprintf(Lo_send, sizeof(Lo_send), "popup1.conn_use.txt=\"%s\"", G_app_data.uid);
                    pthread_mutex_lock(&g_uart_screen_lock);
                    //lancaigang260324: 通知串口屏更新用户名;
                    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                else{
                    // lancaigang260324: uid 为 NULL, 标记未绑定;
                    G_app_data.state = 0;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    //lancaigang260324: 通知串口屏 App 未连接;
                    utils_uart_send_string(g_uart_screen_fd, "G_appconnect=0", strlen("G_appconnect=0"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                // lancaigang260324: 若当前在绑定 UI 页面, 弹窗显示绑定成功 pop_num=36;
                if (G_app_data.ui_state == 1){
                    pthread_mutex_lock(&g_uart_screen_lock);
                    //lancaigang260324: 通知串口屏显示绑定成功弹窗;
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    //lancaigang260324: 通知串口屏显示绑定成功弹窗;
                    utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=36", strlen("popup1.pop_num.val=36"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                printf("=== G_app_data Content ===\n");
                printf("sn           : \"%s\"\n", G_app_data.sn);
                printf("uid          : \"%s\"\n", G_app_data.uid);
                printf("supplierCode : \"%s\"\n", G_app_data.supplierCode);
                printf("state        : %d\n",     G_app_data.state);
                printf("user         : %s\n",     G_app_data.user);
                printf("===========================\n");
            }
        }
        // lancaigang260324: 设备已在其他账号绑定, 清空本地状态并弹窗提示 pop_num=37;
        if (cmd_str != NULL && strstr(cmd_str, "bind_already") != NULL){
            PRZ_LOG_ORANGE("=====PhrozenGo;bind_already;");
            if (data != NULL){
                cJSON *user = cJSON_GetObjectItem(data, "user");
                cJSON *uid  = cJSON_GetObjectItem(data, "uid");
                if (user != NULL){
                    memset(G_app_data.user, 0, 256);
                    snprintf(G_app_data.user, 256, "%s", user->valuestring);
                    memset(Lo_send, 0, sizeof(Lo_send));
                    snprintf(Lo_send, sizeof(Lo_send), "popup1.conn_name.txt=\"%s\"", G_app_data.user);
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                memset(G_app_data.uid, 0, 256);
                if (uid != NULL && uid->valuestring != NULL){
                    snprintf(G_app_data.uid, 256, "%s", uid->valuestring);
                    memset(Lo_send, 0, sizeof(Lo_send));
                    snprintf(Lo_send, sizeof(Lo_send), "popup1.conn_use.txt=\"%s\"", G_app_data.uid);
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                printf("=== G_app_data bind_already ===\n");
                printf("sn           : \"%s\"\n", G_app_data.sn);
                printf("uid          : \"%s\"\n", G_app_data.uid);
                printf("supplierCode : \"%s\"\n", G_app_data.supplierCode);
                printf("state        : %d\n",     G_app_data.state);
                printf("user         : %s\n",     G_app_data.user);
                printf("===========================\n");
            }
            // lancaigang260324: 已绑定其他账号, 本地标记未绑定并弹窗 pop_num=37;
            G_app_data.state = 0;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "G_appconnect=0", strlen("G_appconnect=0"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            if (G_app_data.ui_state == 1){
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=37", strlen("popup1.pop_num.val=37"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
        }
        // lancaigang260324: 绑定失败, 清空状态并弹窗 pop_num=35;
        if (cmd_str != NULL && strstr(cmd_str, "bind_failed") != NULL){
            PRZ_LOG_ORANGE("=====PhrozenGo;bind_failed;");
            G_app_data.state = 0;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "G_appconnect=0", strlen("G_appconnect=0"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            if (G_app_data.ui_state == 1){
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=35", strlen("popup1.pop_num.val=35"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
        }
        // lancaigang260324: App 解绑, 清空 user/uid 并通知串口屏断开连接;
        if (cmd_str != NULL && strstr(cmd_str, "unbind") != NULL){
            PRZ_LOG_ORANGE("=====PhrozenGo;unbind;");
            G_app_data.state = 0;
            memset(G_app_data.user, 0, 256);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "G_appconnect=0", strlen("G_appconnect=0"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            printf("=== G_app_data Content ===\n");
            printf("sn           : \"%s\"\n", G_app_data.sn);
            printf("uid          : \"%s\"\n", G_app_data.uid);
            printf("supplierCode : \"%s\"\n", G_app_data.supplierCode);
            printf("state        : %d\n",     G_app_data.state);
            printf("user         : %s\n",     G_app_data.user);
            printf("===========================\n");
        }
        // lancaigang260324: 查询当前绑定状态, 刷新 sn/uid/supplierCode;
        if (cmd_str != NULL && strstr(cmd_str, "check_state") != NULL){
            PRZ_LOG_ORANGE("=====PhrozenGo;check_state;");
            if (data != NULL){
                cJSON *sn           = cJSON_GetObjectItem(data, "sn");
                cJSON *uid          = cJSON_GetObjectItem(data, "uid");
                cJSON *supplierCode = cJSON_GetObjectItem(data, "supplierId");
                if (sn != NULL){
                    memset(G_app_data.sn, 0, 64);
                    snprintf(G_app_data.sn, 64, "%s", sn->valuestring);
                }
                if (supplierCode != NULL){
                    memset(G_app_data.supplierCode, 0, 256);
                    snprintf(G_app_data.supplierCode, 256, "%s", supplierCode->valuestring);
                }
                memset(G_app_data.uid, 0, 256);
                if (uid != NULL && uid->valuestring != NULL){
                    snprintf(G_app_data.uid, 256, "%s", uid->valuestring);
                    G_app_data.state = 1;
                }
                else{
                    G_app_data.state = 0;
                }
                printf("=== G_app_data Content ===\n");
                printf("sn           : \"%s\"\n", G_app_data.sn);
                printf("uid          : \"%s\"\n", G_app_data.uid);
                printf("supplierCode : \"%s\"\n", G_app_data.supplierCode);
                printf("state        : %d\n",     G_app_data.state);
                printf("user         : %s\n",     G_app_data.user);
                printf("===========================\n");
            }
            //lcg260409: check_state时同步G_appconnect状态到串口屏;
            if (G_app_data.state == 1) {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "G_appconnect=1", strlen("G_appconnect=1"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            } else {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "G_appconnect=0", strlen("G_appconnect=0"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
        }
        // # PhrozenGo查詢鎧甲狀態 (新功能)
        // PhrozenGo -> UI
        // ```json
        // {
        //     "cmd": "check_shield",
        //     "sender": "PhrozenGo"
        // }
        // ```
        // # 鎧甲狀態變更時 & PhrozenGo查詢鎧甲狀態時 (新功能)
        // UI -> PhrozenGo
        // ```json
        // {
        //     "cmd": "shield_status",
        //     "data": {
        //         "connected": true, // 是否連接鎧甲
        //         "setting": "PLA", // 材料設定 PLA, PETG, TPE, TPU, 若未連接則為空 ""
        //     },
        // }
        // ```
        // # 使用者從App修改鎧甲設定 (新功能)
        // PhrozenGo -> UI
        // ```json
        // {
        //     "cmd": "change_shield_setting",
        //     "data": {
        //         "setting": "PETG", // 材料設定 PLA, PETG, TPE, TPU
        //     },
        // }
        // ```
        // lancaigang260324: 设置耗材护罩风扇模式, 根据 setting 字段判断耗材类型;
        if (cmd_str != NULL && strstr(cmd_str, "change_shield_setting") != NULL){
            PRZ_LOG_ORANGE("=====PhrozenGo;change_shield_setting;");
            if (data != NULL){
                cJSON *setting = cJSON_GetObjectItem(data, "setting");
                if (setting != NULL){
                    Lo_typedata = setting->valuestring;
                    // lancaigang260324: PLA 耗材, 风扇模式1, 目标腔温20°C;
                    if (Lo_typedata != NULL && strstr(Lo_typedata, "PLA") != NULL){
                        G_chamber_fan_data.state = 1;
                        G_chamber_fan_data.type = 1;
                        G_chamber_fan_data.temp_plan = 20;
                    }
                    // lancaigang260324: PETG 耗材, 风扇模式2, 目标腔温25°C;
                    else if (Lo_typedata != NULL && strstr(Lo_typedata, "PETG") != NULL){
                        G_chamber_fan_data.state = 1;
                        G_chamber_fan_data.type = 2;
                        G_chamber_fan_data.temp_plan = 25;
                    }
                    // lancaigang260324: TPU 耗材, 风扇模式4, 目标腔温20°C;
                    else if (Lo_typedata != NULL && strstr(Lo_typedata, "TPU") != NULL){
                        G_chamber_fan_data.state = 1;
                        G_chamber_fan_data.type = 4;
                        G_chamber_fan_data.temp_plan = 20;
                    }
                    // lancaigang260324: TPE 耗材, 风扇模式5, 目标腔温20°C;
                    else if (Lo_typedata != NULL && strstr(Lo_typedata, "TPE") != NULL){
                        G_chamber_fan_data.state = 1;
                        G_chamber_fan_data.type = 5;
                        G_chamber_fan_data.temp_plan = 20;
                    }
                    // lancaigang260324: 未知耗材, 关闭护罩风扇 (M106 P3 S0);
                    else{
                        G_chamber_fan_data.state = 0;
                        G_chamber_fan_data.type = 0;
                        //lancaigang260324：关闭铠甲风扇；
                        run_a_gcode("M106 P3 S0");
                    }
                }
            }
        }

        // lancaigang260324: 查询护罩状态, 构建 shield_status 响应包含 setting 和 connected 字段;
        if (cmd_str != NULL && strstr(cmd_str, "check_shield") != NULL 
            && strstr(cmd_str, "change_shield_setting") == NULL){
            PRZ_LOG_ORANGE("=====PhrozenGo;check_shield;");
            cJSON *data = cJSON_CreateObject();
            // lancaigang260324: 根据护罩风扇类型写入耗材字符串;
            if (G_chamber_fan_data.state == 1){
                if (G_chamber_fan_data.type == 1){
                    cJSON_AddStringToObject(data, "setting", "PLA");
                }
                else if (G_chamber_fan_data.type == 2){
                    cJSON_AddStringToObject(data, "setting", "PETG");
                }
                else if (G_chamber_fan_data.type == 4){
                    cJSON_AddStringToObject(data, "setting", "TPU");
                }
                else if (G_chamber_fan_data.type == 5){
                    cJSON_AddStringToObject(data, "setting", "TPE");
                }
            }
            else{
                cJSON_AddStringToObject(data, "setting", " ");
            }
            // lancaigang260324: 检测腔温传感器是否在线 (>-20 则连接正常);
            if (G_chamber_fan_data.temp_actual > -20){
                cJSON_AddBoolToObject(data, "connected", true);
            }
            else{
                cJSON_AddBoolToObject(data, "connected", false);
            }
            tcpserver_send_json_response(G_app_client_fd, "shield_status", NULL, data);
            sleep(1);
            // lancaigang260324: 发送后释放 data 对象;
            cJSON_Delete(data);
        }
        // lancaigang260324: 查询设备名称, 回复 device_name 帧;
        if (cmd_str != NULL && strstr(cmd_str, "check_name") != NULL){
            PRZ_LOG_ORANGE("=====PhrozenGo;check_name;");
            G_app_client_fd = client_fd;
            printf("G_app_client_fd: %d\n", G_app_client_fd);
            cJSON *data = cJSON_CreateObject();
            cJSON_AddStringToObject(data, "name", G_MachineName);
            tcpserver_send_json_response(G_app_client_fd, "device_name", NULL, data);
            sleep(1);
            // lancaigang260324: 发送后释放 data 对象;
            cJSON_Delete(data);
        }
        // lancaigang260324: 修改设备名称, 并将新名称同步到所有页面;
        if (cmd_str != NULL && strstr(cmd_str, "change_device_name") != NULL){
            PRZ_LOG_ORANGE("=====PhrozenGo;change_device_name;");
            if (data != NULL){
                cJSON *name = cJSON_GetObjectItem(data, "name");
                if (name != NULL && name->valuestring != NULL){
                    // lancaigang260324: 清空旧名称并写入新名称 (最多32字节);
                    memset(G_MachineName, 0, 256);
                    snprintf(G_MachineName, 32, "%s", name->valuestring);
                }
                // lancaigang260324: 通知串口屏刷新所有页面机台名称;
                utils_Global_Control(G_MachineName, strlen(G_MachineName), 2, 2);
                printf("=== data ==================\n");
                printf("user         : %s\n", G_MachineName);
                printf("===========================\n");
            }
        }
        // lancaigang260324: 查询硬件版本号和软件版本号, 回复 version 帧;
        if (cmd_str != NULL && strstr(cmd_str, "check_version") != NULL){
            PRZ_LOG_ORANGE("=====PhrozenGo;check_version;");
            G_app_client_fd = client_fd;
            printf("G_app_client_fd: %d\n", G_app_client_fd);
            cJSON *data = cJSON_CreateObject();
            // lancaigang260324: 写入硬件版本和软件版本;
            cJSON_AddStringToObject(data, "hardVersion", HARDVERSION_DATA);
            cJSON_AddStringToObject(data, "softVersion", SOFTVERSION_DATA);
            tcpserver_send_json_response(G_app_client_fd, "version", NULL, data);
            sleep(1);
            // lancaigang260324: 发送后释放 data 对象;
            cJSON_Delete(data);
        }
    }

cleanup:
    // lancaigang260324: 函数出口统一释放 json 对象, 防止内存泄漏;
    cJSON_Delete(json);
}





/*
*********************************************************************
作者: lancaigang260324
文件: TcpServer_pthread.c
函数: tcpserver_pthread_main_init
功能: TCP 服务器主线程入口, 基于 epoll ET 模式实现多客户端并发接入
参数:
  - arg : pthread 传入参数 (未使用)
返回值: void*
  - NULL : 线程退出
说明:
  初始化 socket 并监听端口 PORT (8809);
  创建 epoll 实例并注册服务端 fd;
  主循环调用 epoll_wait 处理新连接和客户端数据;
  新客户端接入时设置非阻塞 + EPOLLET 模式;
  收到数据后调用 tcpserver_handle_client_rx_message 解析 JSON 分发;
  客户端断开时清理全局 fd 引用.
*********************************************************************
*/
void *tcpserver_pthread_main_init(void *arg)
{
    int lo_tcpserver_fd = -1;
    int lo_epoll_fd = -1;
    int lo_client_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_addr_len;
    struct epoll_event event, events[MAX_EVENTS];
    char buffer[BUFFER_SIZE];
    // lancaigang260324: 初始化全局客户端 fd 为无效状态;
    G_ota_client_fd = -1;
    G_pup_client_fd = -1;
    G_app_client_fd = -1;
    // lancaigang260324: 注册 SIGCHLD 处理函数, 防止僵尸进程;
    signal(SIGCHLD, tcpserver_sigchld_handler);
    //lcg260409: 程序版本验证标记;
    utils_upgrade_log("=== voronFDM build: %s %s ===", __DATE__, __TIME__);
    printf("mPid=%d\n", getpid());
    // lancaigang260325: 启动前检查并释放被占用的端口;
    tcpserver_kill_port_occupier(PORT);
    // lancaigang260325: 创建TCP socket;
    if ((lo_tcpserver_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1) {
        perror("socket");
        PRZ_LOG_ERROR("tcp server socket error");
        goto cleanup;
    }
    PRZ_LOG_INFO("tcp server socket success"); // lancaigang260325: 创建TCP socket成功;
    // lancaigang260325: 设置SO_REUSEADDR允许TIME_WAIT状态下重用地址;
    int opt = 1;
    if (setsockopt(lo_tcpserver_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        perror("setsockopt SO_REUSEADDR");
        PRZ_LOG_ERROR("tcp server setsockopt SO_REUSEADDR error");
    }
    // lancaigang260325: 设置SO_REUSEPORT允许多个socket绑定同一端口(Linux 3.9+);
    #ifdef SO_REUSEPORT
    if (setsockopt(lo_tcpserver_fd, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt)) == -1) {
        perror("setsockopt SO_REUSEPORT");
        PRZ_LOG_ERROR("tcp server setsockopt SO_REUSEPORT error");
    }
    #endif
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);
    // lancaigang260325: 带重试机制的端口绑定，最多重试3次;
    int bind_success = 0;
    int max_retries = 3;
    for (int attempt = 1; attempt <= max_retries; attempt++) {
        if (bind(lo_tcpserver_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == 0) {
            bind_success = 1;
            PRZ_LOG_INFO("tcp server bind success");
            break;
        }
        if (attempt < max_retries) {
            // lancaigang260325: 绑定失败，等待2秒后重试;
            PRZ_LOG_WARN("tcp server bind failed (attempt %d/%d): %s, retrying...", attempt, max_retries, strerror(errno));
            sleep(2);
            // lancaigang260325: 重试前再次尝试释放端口;
            tcpserver_kill_port_occupier(PORT);
        }
    }
    if (!bind_success) {
        // lancaigang260325: 所有重试均失败，放弃绑定;
        perror("bind");
        PRZ_LOG_ERROR("tcp server bind error");
        goto cleanup;
    }
    // lancaigang260324: 开始监听, 最大5 个连接排队;
    if (listen(lo_tcpserver_fd, 5) == -1){
        perror("listen");
        PRZ_LOG_ERROR("tcp server listen error");
        goto cleanup;
    }
    printf("✅ Server listening on port %d...\n", PORT);
    PRZ_LOG_INFO("tcp server listening on port %d", PORT);
    // lancaigang260324: 创建 epoll 实例;
    if ((lo_epoll_fd = epoll_create1(0)) == -1){
        perror("epoll_create1");
        PRZ_LOG_ERROR("tcp server epoll_create1 error");
        goto cleanup;
    }
    // lancaigang260324: 将服务端 fd 注册到 epoll, 监听可读事件;
    event.events = EPOLLIN;
    event.data.fd = lo_tcpserver_fd;
    if (epoll_ctl(lo_epoll_fd, EPOLL_CTL_ADD, lo_tcpserver_fd, &event) == -1){
        perror("epoll_ctl");
        PRZ_LOG_ERROR("tcp server epoll_ctl error");
        goto cleanup;
    }
    int Lo_i = 0;
    // lancaigang260324: 服务器主循环, 持续处理客户端事件;
    while (1){
        // lancaigang260324: 阻塞等待事件, -1 表示无超时;
        int nfds = epoll_wait(lo_epoll_fd, events, MAX_EVENTS, -1);
        if (nfds == -1){
            // lancaigang260324: 被信号中断则继续等待;
            if (errno == EINTR){
                PRZ_LOG_WARN("epoll_wait interrupted by signal, continuing..."); // lancaigang260324: 被信号中断则继续等待;
                continue; // lancaigang260324: 被信号中断则继续等待;
            }
            perror("epoll_wait");
            PRZ_LOG_ERROR("tcp server epoll_wait error");
            // lancaigang260324: 其他错误跳出循环进入清理流程;
            break;
        }
        // lancaigang260324: 遍历就绪事件;
        for (int i = 0; i < nfds; i++){
            // lancaigang260324: 服务端 fd 触发, 接入新客户端;
            if (events[i].data.fd == lo_tcpserver_fd){
                client_addr_len = sizeof(client_addr);
                lo_client_fd = accept(lo_tcpserver_fd, (struct sockaddr *)&client_addr, &client_addr_len);
                if (lo_client_fd == -1){
                    perror("accept");
                    PRZ_LOG_ERROR("tcp server accept error");
                    continue;
                }
                printf("🔗 New connection from %s:%d (fd=%d)\n",
                       inet_ntoa(client_addr.sin_addr),
                       ntohs(client_addr.sin_port),
                       lo_client_fd);
                PRZ_LOG_INFO("tcp server new connection from %s:%d (fd=%d)", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port), lo_client_fd);
                // lancaigang260324: 新客户端 fd 设置为非阻塞模式 (ET 要求);
                if (tcpserver_set_nonblocking(lo_client_fd) == -1){
                    perror("fcntl");
                    PRZ_LOG_ERROR("tcp server fcntl error");
                    close(lo_client_fd);
                    continue;
                }
                // lancaigang260324: 注册客户端 fd 到 epoll, 使用 ET 边沿触发模式;
                event.events = EPOLLIN | EPOLLET;
                event.data.fd = lo_client_fd;
                if (epoll_ctl(lo_epoll_fd, EPOLL_CTL_ADD, lo_client_fd, &event) == -1){
                    perror("epoll_ctl (add client)");
                    PRZ_LOG_ERROR("tcp server epoll_ctl (add client) error");
                    close(lo_client_fd);
                    continue;
                }
            }
            // lancaigang260324: 已连接客户端有数据到达;
            else{
                lo_client_fd = events[i].data.fd;
                ssize_t total = 0;
                ssize_t n;
                // lancaigang260324: ET 模式必须循环读到 EAGAIN 才能保证数据完整;
                while ((n = read(lo_client_fd, buffer + total, BUFFER_SIZE - 1 - total)) > 0){
                    total += n;
                    // lancaigang260324: 防止客户端发送超大数据包;
                    if (total >= MAX_JSON_LEN){
                        printf("⚠️ Client %d sent oversized message\n", lo_client_fd);
                        PRZ_LOG_WARN("tcp server client %d sent oversized message", lo_client_fd);
                        goto close_client;
                    }
                }
                if (n == 0){
                    PRZ_LOG_INFO("tcp server client %d disconnected", lo_client_fd);
                    // lancaigang260324: read 返回 0 表示客户端主动断开;
                    goto close_client;
                }
                else if (n == -1){
                    if (errno != EAGAIN && errno != EWOULDBLOCK){
                        perror("read");
                        PRZ_LOG_ERROR("tcp server read error");
                    }
                    // lancaigang260324: EAGAIN 表示当前暂无数据, 等待下次触发;
                }
                // lancaigang260324: 数据读取成功, 调用消息处理函数;
                if (total > 0){
                    buffer[total] = '\0';
                    // lancaigang260324: 调用消息处理函数;
                    tcpserver_handle_client_rx_message(lo_client_fd, buffer);
                }
                continue;
            close_client:
                // lancaigang260324: 客户端断开时清理全局 fd 引用;
                if (G_ota_client_fd == lo_client_fd)
                    G_ota_client_fd = -1;
                if (G_pup_client_fd == lo_client_fd)
                    G_pup_client_fd = -1;
                if (G_app_client_fd == lo_client_fd) {
                    G_app_client_fd = -1;
                    //lcg260409: APP TCP断开时重置状态并通知串口屏;
                    G_app_data.state = 0;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "G_appconnect=0", strlen("G_appconnect=0"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                printf("🔚 Client %d disconnected\n", lo_client_fd);
                PRZ_LOG_INFO("tcp server client %d disconnected", lo_client_fd);
                close(lo_client_fd);
                // lancaigang260324: 从 epoll 移除已断开的客户端 fd;
                epoll_ctl(lo_epoll_fd, EPOLL_CTL_DEL, lo_client_fd, NULL);
            }
            usleep(10000); // lancaigang260324: 降低 CPU 占用;
        }
        usleep(10000); // lancaigang260324: 主循环降低 CPU 占用;
    }

cleanup:
    // lancaigang260324: 关闭 epoll fd 释放内核资源;
    if (lo_epoll_fd != -1){
        close(lo_epoll_fd);
    }
    // lancaigang260324: 关闭监听 socket;
    if (lo_tcpserver_fd != -1){
        close(lo_tcpserver_fd);
    }
    printf("🛑 TCP Server thread exiting safely.\n");
    PRZ_LOG_INFO("tcp server thread exiting safely");
    return NULL;
}





