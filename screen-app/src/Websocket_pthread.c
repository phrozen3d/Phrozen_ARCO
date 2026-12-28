/*
*********************************************************************
作者: lancaigang260324
文件: Websocket_pthread.c
功能: ARCO300 主板 Websocket 通信模块
       本文件实现了主机与 Klipper/Moonraker 之间的 WebSocket 长连接通信逻辑,
       是打印机主机端与底层固件通信的核心模块.

       主要功能:
         1. 打印指令发送线程: 监听内部命令队列 (G_CmdData),
            将串口屏的操作转化为 JSON-RPC 请求发送给 Moonraker;
         2. 打印启动处理: 支持 USB 文件/本地文件/历史记录 三种模式启动打印,
            启动前验证文件是否存在, 文件不存在时弹出 popup1 错误提示;
         3. 预加热安床流程: 承接 0x03 命令 (预加热流程),
            先执行 BED_MESH_PROFILE LOAD 加载调平网格,
            再加热热床并等待到达指定温度, 最后发送 PRZ_PRINTING_START;
         4. WebSocket 连接建立: 向 Moonraker 的 HTTP 7125 端口务请升级协议,
            完成 WebSocket 据据手, 绘制 WDT_TXTDATA 文本帧发送接口;
         5. JSON-RPC 发送封装: 封装 ws_com_send 为简单接口,
            任何模块可直接调用 websocket_pthread_client_send 发送 JSON.

       命令数据字段 (G_CmdData.Data) 语义:
         0x01 - 直接启动打印 (USB/本地/历史 模式);
         0x02 - 跳转到预加热等待页面 (getready);
         0x03 - 预加热调平流程 + 启动打印.

       依赖模块:
         - Global.h     : 全局变量与宏定义;
         - ws_com.c     : WebSocket 底层收发封装 (ws_com_send);
         - utils.c      : 路径标准化、文件检测、USB 挂载;
         - Uart模块   : uart_pthread_cmddata_send 命令传递;
         - TcpServer    : TCP 客户端 通过 websocket_pthread_client_send 发送指令.

       包含函数:
         - websocket_pthread_main_init            : WebSocket 指令分发线程;
         - websocket_pthread_client_send: JSON 指令发送封装函数;
         - websocket_pthread_client_init     : WebSocket 连接建立函数.
*********************************************************************
*/
#include "Global.h"

//lancaigang260324: Moonraker HTTP/WebSocket 服务器 IP 地址;
#define SERVER_ADDR "127.0.0.1"
//lancaigang260324: Moonraker 服务器端口号;
#define SERVER_PORT 7125

extern int g_websocket_clientfd;  //lancaigang260324: WebSocket 套接字文件描述符;
extern int g_printer_status_readfd;    //lancaigang260324: WebSocket 读取状态标志;





/*
*********************************************************************
作者: lancaigang260324
文件: Websocket_pthread.c
函数: websocket_pthread_client_send
功能: 封装 ws_com_send, 向 Klipper/Moonraker 发送一条 JSON-RPC 指令
参数:
  - qwe : 要发送的 JSON 字符串
返回値: 无
说明:
  调用底层 ws_com_send 发送 WDT_TXTDATA 文本帧;
  发送后 sleep 250ms, 防止 Moonraker 消息处理频率过高;
  发送失败 (rets<0) 时静默呀弃, 由上层重试.
*********************************************************************
*/
void websocket_pthread_client_send(char qwe[])
{
    printf("websocket_pthread_client_send : %s\n", qwe);
    PRZ_LOG_WARN("websocket_pthread_client_send : %s\n", qwe);
    //lcg260408: 只记录关键非周期性命令(subscribe/gcode.script/firmware_restart等);
    if (strstr(qwe, "subscribe") != NULL || strstr(qwe, "firmware_restart") != NULL
        || strstr(qwe, "server.info") != NULL || strstr(qwe, "Command\":") != NULL) {
        char lo_log_buf[200] = {0};
        snprintf(lo_log_buf, sizeof(lo_log_buf), "%.190s", qwe);
        utils_common_log("[WS-TX] %s", lo_log_buf); //lcg260408: 记录关键WS发送;
    }
    int rets;
    rets = ws_com_send(g_websocket_clientfd, qwe, strlen(qwe), 1, WDT_TXTDATA);  //lancaigang260324: 发送 WebSocket 文本帧;
    if (rets < 0){
        // printf("make http error:%d,%s\n", errno, strerror(errno));
    }
    usleep(250000);  //lancaigang260324: 发送后延时 250ms, 给 Moonraker 留处理时间;
}

/*
*********************************************************************
作者: lancaigang260324
文件: Websocket_pthread.c
函数: websocket_pthread_client_init
功能: 建立主机与 Moonraker 的 WebSocket 长连接
参数: 无
返回値: 无
说明:
  创建 TCP 套接字并连接到 127.0.0.1:7125;
  发送 HTTP Upgrade 请求升级为 WebSocket 协议;
  Sec-WebSocket-Key 固定写入, 仅用于本地连接, 不需要随机性;
  连接建立后 sleep 2s 等待服务器应答;
  使用 select 检测据据手响应并读取回应内容.
*********************************************************************
*/
void websocket_pthread_client_init()
{
    char buf[4096] = {0};  //lancaigang260324: 读取响应数据缓冲区;
    char path[256];   //lancaigang260324: HTTP 请求路径 (备用);
    char token[33];   //lancaigang260324: 认证 token 缓冲 (备用);
    struct timeval tv;    //lancaigang260324: select 超时结构;
    struct timeval tv11;  //lancaigang260324: 连接时刻记录;
    gettimeofday(&tv11, NULL);
    // lancaigang260324: 创建 TCP 套接字;
    if ((g_websocket_clientfd = socket(AF_INET, SOCK_STREAM, 0)) < 0){
        // printf("socket failed!!!\n");
        // exit(0);
    }
    char request[512] = {0};  //lancaigang260324: HTTP 请求拼接缓冲区;
    memset(request, 0, 512);
    strcat(request, "GET ");
    strcat(request, "/access/oneshot_token");
    strcat(request, " HTTP/1.1\n");
    strcat(request, "Host: ");
    strcat(request, SERVER_ADDR);
    strcat(request, "\nContent-Type: text/html\n");
    strcat(request, "Content-Length: 0\n");
    strcat(request, "\r\n");
    struct sockaddr_in servaddr;  //lancaigang260324: 服务器地址结构;
    int writeRet;                 //lancaigang260324: 写入返回値;
    bzero(&servaddr, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_port = htons(SERVER_PORT);
    if (inet_pton(AF_INET, SERVER_ADDR, &servaddr.sin_addr) <= 0){
        // printf("inet_pton error!\n");
        // exit(0);
    }
    // lancaigang260324: 连接到 Moonraker 服务器;
    if (connect(g_websocket_clientfd, (struct sockaddr *)&servaddr, sizeof(servaddr)) < 0){
        // printf("connect error!\n");
        // exit(0);
    }
    int selectRet = 0;  //lancaigang260324: select 返回値;
    fd_set t_set1;      //lancaigang260324: select 监听 fd 集合;
    // lancaigang260324: 拼接 WebSocket Upgrade 请求;
    memset(request, 0, 512);
    strcat(request, "GET ");
    strcat(request, "/websocket");
    strcat(request, " HTTP/1.1\n");
    strcat(request, "Host: ");
    strcat(request, SERVER_ADDR);
    strcat(request, "\nConnection: Upgrade\n");
    strcat(request, "Upgrade: websocket\n");
    strcat(request, "Sec-WebSocket-Version: 13\n");
    strcat(request, "Sec-WebSocket-Key: qQIXdp+1Ob2l9fdx1A/5PA==\n"); //lancaigang260324: 固定 Key, 仅本地连接;
    strcat(request, "Sec-WebSocket-Extensions: permessage-deflate; client_max_window_bits\n");
    strcat(request, "\r\n");
    // lancaigang260324: 发送 Upgrade 请求;
    writeRet = write(g_websocket_clientfd, request, strlen(request));
    if (writeRet < 0){
        // printf("make http error:%d,%s\n", errno, strerror(errno));
        // exit(0);
    }
    selectRet = 0;
    sleep(2);  //lancaigang260324: 等待 Moonraker 据据手响应;
    tv.tv_sec = 0;
    tv.tv_usec = 0;
    FD_ZERO(&t_set1);
    FD_SET(g_websocket_clientfd, &t_set1);
    // lancaigang260324: 使用 select 检测据据手是否有响应;
    selectRet = select(g_websocket_clientfd + 1, &t_set1, NULL, NULL, &tv);
    if (selectRet < 0){
        close(g_websocket_clientfd);  //lancaigang260324: select 失败关闭连接;
        // printf("select failed!\n");
    }
    if (selectRet > 0){
        //   char buf[4096] = {0};
        memset(buf, 0, 4096);
        int readLen = 0;
        memset(buf, 0, 4096);
        readLen = read(g_websocket_clientfd, buf, 4095); //lancaigang260324: 读取据据手响应内容;
        // printf("readLen:%d\n", readLen);
        // printf("\n\n%s\n\n", buf);
    }
}


/*
*********************************************************************
作者: lancaigang260324
文件: Websocket_pthread.c
函数: websocket_pthread_main_init
功能: WebSocket 指令分发线程主体, 监听 G_CmdData 内部命令并分发到对应处理逻辑
参数:
  - arg : pthread 传入参数 (未使用)
返回値: void*
  - NULL : 线程退出 (实际不退出, 内部永久循环)
说明:
  升级过程中暂停处理, 避免干扰升级流程;
  根据 G_CmdData.Data 字段分发:
    0x01: USB/本地/历史 三种模式直接启动打印, 启动前验证文件存在;
    0x02: 跳转到 getready 预加热等待页面;
    0x03: 预加热流程, 先加载调平网格再加热热床, 最后启动打印;
  每轮末尾 sleep 10ms, 避免 CPU 占用过高.
*********************************************************************
*/
void *websocket_pthread_main_init(void *arg)
{
    // char Lo_send[256] = {0};
    char Lo_send[512] = {0};  //lancaigang260324: 发送缓冲区, 扫大为512防止长路径溢出;
    char Lo_name[200] = {0};  //lancaigang260324: 文件名称临时缓冲区;
    int Lo_i = 0;             //lancaigang260324: 循环索引 (备用);
    // char check_file[256] = {0};
    char check_file[512] = {0}; //lancaigang260324: 文件存在性验证路径缓冲区, 扫大为512;

    while (1)
    {
        // lancaigang260324: 升级过程中暂停处理, 避免干扰升级流程;
        if (g_updating_process_flag == 1)
        {
            usleep(10000);
            continue;
        }

        // lancaigang260324: 命令 0x01 - 直接启动打印 (USB/本地/历史三种模式);
        if (G_CmdData.PthreadID == WEBSOCKET && G_CmdData.Data == 0x01 && G_CmdData.states == 1)
        {
            G_Nozzle = 0;    //lancaigang260324: 重置切刀次数, 每次打印不超过五次;
            if (G_Mode == 0) //lancaigang260324: USB 文件模式;
            {

                memset(Lo_name, 0, 200);
                // utils_g2u(G_usbnameset.usb_info[G_usbnameset.printing].name, strlen(G_usbnameset.usb_info[G_usbnameset.printing].name), Lo_name, sizeof(Lo_name));
                strcat(Lo_name, G_usbnameset.usb_info[G_usbnameset.printing].name);

                // lancaigang260324: 拼接打印文件绝对路径;
                memset(g_in_printing_data_st.print_data_Absolute_Path, 0, 256);
                sprintf(g_in_printing_data_st.print_data_Absolute_Path, "%s/%s", G_usbnameset.relativepath, Lo_name);

                // lancaigang260324: 标准化路径分隔符 (/ 与 \\);
                normalize_path(g_in_printing_data_st.print_data_Absolute_Path);
                printf("check_file_normalize_path:%s\n", g_in_printing_data_st.print_data_Absolute_Path);

                memset(check_file, 0, 256);
                // sprintf(check_file, "/home/%s/printer_data/gcodes/%s",LO_PATH_S, g_in_printing_data_st.print_data_Absolute_Path);
                snprintf(check_file, sizeof(check_file), "/home/%s/printer_data/gcodes/%s", LO_PATH_S, g_in_printing_data_st.print_data_Absolute_Path); //lancaigang260324: 使用 snprintf 防止缓冲区溢出;
                printf("check_file:%s\n", check_file);

                // memset(check_file, 0, 256);
                // sprintf(check_file, "/home/mks/printer_data/gcodes/%s/%s", G_usbnameset.relativepath, Lo_name);
                // printf("check_file:%s\n", check_file);

                // normalize_path(check_file);
                // printf("check_file_normalize_path:%s\n", check_file);

                // lancaigang260324: 若 USB 内容正在复制到本地, 使用复制目标路径打印;
                if (G_usb_copy_local_data.state == 1)
                {
                    memset(g_in_printing_data_st.print_data_Absolute_Path, 0, 256);
                    strcat(g_in_printing_data_st.print_data_Absolute_Path, G_usb_copy_local_data.printname);
                    printf("g_in_printing_data_st.print_data_Absolute_Path:%s\n", g_in_printing_data_st.print_data_Absolute_Path);

                    memset(check_file, 0, 256);
                    // sprintf(check_file, "/home/%s/printer_data/gcodes/%s", LO_PATH_S,g_in_printing_data_st.print_data_Absolute_Path);
                    snprintf(check_file, sizeof(check_file), "/home/%s/printer_data/gcodes/%s", LO_PATH_S, g_in_printing_data_st.print_data_Absolute_Path); //lancaigang260324: 使用 snprintf 防止缓冲区溢出;
                    printf("check_file:%s\n", check_file);
                }
                sleep(1);

                // lancaigang260324: 文件不存在 - 尝试重新挂载 USB 并刷新文件列表;
                if (checkFile(check_file) == 0)
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=18", strlen("popup1.pop_num.val=18"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);

                    // lancaigang260324: USB 状态检查并重新挂载;
                    if (utils_get_usbsater() == 1)
                    {

#if MAIN_VERSION == MKS_VERSION
                        utils_get_usbmount("/home/mks/printer_data/gcodes/USB_2");
                        utils_get_usbmount("/home/mks/printer_data/gcodes/USB_1");
                        utils_get_usbmount("/home/mks/printer_data/gcodes/USB");
#else
                        utils_get_usbmount("/home/prz/printer_data/gcodes/USB_2");
                        utils_get_usbmount("/home/prz/printer_data/gcodes/USB_1");
                        utils_get_usbmount("/home/prz/printer_data/gcodes/USB");
#endif

                        G_usbstates = 1;
                        //lcg260409: USB状态变更时主动刷新当前页面状态栏图标;
                        utis_pusbams_state();
                    }
                    else
                    {
                        G_usbstates = 0;
                        //lcg260409: USB状态变更时主动刷新当前页面状态栏图标;
                        utis_pusbams_state();
                    }

                    websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
                    sleep(1);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    websocket_pthread_client_send(Lo_send);
                    sleep(1);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    websocket_pthread_client_send(Lo_send);

                    g_printer_status_readfd = 1;
                }
                else
                {
                    // lancaigang260324: 文件存在 - 发送打印启动指令;
                    memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s\"}}", g_in_printing_data_st.print_data_Absolute_Path); // G_usbnameset.relativepath, Lo_name
                    snprintf(Lo_send, sizeof(Lo_send), "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s\"}}", g_in_printing_data_st.print_data_Absolute_Path); //lancaigang260324: 使用 snprintf 防止溢出;
                    // sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_PRINT_FILE FILENAME=\\\"%s/%s\\\"\"}}", G_usbnameset.relativepath, Lo_name);
                    printf("asd:%s\n", Lo_send);
                    websocket_pthread_client_send(Lo_send);
                    // // printf("qwwwwwwwwwwwwwwwwwwwwwwwwwwwwww\n");

                    if (g_in_printing_data_st.win_usb != 0)
                    {
                        memset(g_in_printing_data_st.print_file_path, 0, 200);
                        sprintf(g_in_printing_data_st.print_file_path, "%s/%s", G_usbnameset.relativepath, Lo_name);
                        printf("g_in_printing_data_st.print_file_path:%s\n", g_in_printing_data_st.print_file_path);
                    }

                    G_timedata.sec = 7;
                    uart_pthread_cmddata_send(TIME, 0X00, 0X01, 1);
                }
            }
            else if (G_Mode == 1) //lancaigang260324: 本地文件模式;
            {
                memset(Lo_name, 0, 200);
                // utils_g2u(G_localnameset.local_info[G_localnameset.printing].name, strlen(G_localnameset.local_info[G_localnameset.printing].name), Lo_name, sizeof(Lo_name));
                strcat(Lo_name, G_localnameset.local_info[G_localnameset.printing].name);
                printf("G_localnameset.relativepath:%s\n", G_localnameset.relativepath);
                printf("Lo_name:%s\n", Lo_name);

                // lancaigang260324: 拼接本地文件绝对路径;
                memset(g_in_printing_data_st.print_data_Absolute_Path, 0, 256);
                sprintf(g_in_printing_data_st.print_data_Absolute_Path, "%s/%s", G_localnameset.relativepath, Lo_name);

                normalize_path(g_in_printing_data_st.print_data_Absolute_Path);
                printf("check_file_normalize_path:%s\n", g_in_printing_data_st.print_data_Absolute_Path);

                memset(check_file, 0, 256);
                sprintf(check_file, "/home/%s/printer_data/gcodes/%s", LO_PATH_S,g_in_printing_data_st.print_data_Absolute_Path);
                printf("check_file:%s\n", check_file);

                // lancaigang260324: 文件不存在 - 尝试重新挂载 USB 并刷新文件列表;
                if (checkFile(check_file) == 0)
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=18", strlen("popup1.pop_num.val=18"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);

                    // lancaigang260324: USB 状态检查并重新挂载;
                    if (utils_get_usbsater() == 1)
                    {
#if MAIN_VERSION == MKS_VERSION
                        utils_get_usbmount("/home/mks/printer_data/gcodes/USB_2");
                        utils_get_usbmount("/home/mks/printer_data/gcodes/USB_1");
                        utils_get_usbmount("/home/mks/printer_data/gcodes/USB");
#else
                        utils_get_usbmount("/home/prz/printer_data/gcodes/USB_2");
                        utils_get_usbmount("/home/prz/printer_data/gcodes/USB_1");
                        utils_get_usbmount("/home/prz/printer_data/gcodes/USB");
#endif

                        G_usbstates = 1;
                        //lcg260409: USB状态变更时主动刷新当前页面状态栏图标;
                        utis_pusbams_state();
                    }
                    else
                    {
                        G_usbstates = 0;
                        //lcg260409: USB状态变更时主动刷新当前页面状态栏图标;
                        utis_pusbams_state();
                    }

                    websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
                    sleep(1);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    websocket_pthread_client_send(Lo_send);
                    sleep(1);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    websocket_pthread_client_send(Lo_send);

                    g_printer_status_readfd = 1;
                }
                else
                {
                    // lancaigang260324: 文件存在 - 发送打印启动指令;
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s\"}}", g_in_printing_data_st.print_data_Absolute_Path); //lancaigang260324: 本地文件路径;
                    // sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_PRINT_FILE FILENAME=\\\"%s/%s\\\"\"}}", G_localnameset.relativepath, Lo_name);
                    printf("asd:%s\n", Lo_send);
                    websocket_pthread_client_send(Lo_send);
                    if (g_in_printing_data_st.win_usb != 0)
                    {
                        memset(g_in_printing_data_st.print_file_path, 0, 200);
                        sprintf(g_in_printing_data_st.print_file_path, "%s/%s", G_localnameset.relativepath, Lo_name);
                        printf("g_in_printing_data_st.print_file_path:%s\n", g_in_printing_data_st.print_file_path);
                    }

                    G_timedata.sec = 7;
                    uart_pthread_cmddata_send(TIME, 0X00, 0X01, 1);
                }
            }
            else if (G_Mode == 2) //lancaigang260324: 历史记录模式;
            {
                memset(Lo_name, 0, 200);
                // utils_g2u(G_localnameset.local_info[G_localnameset.printing].name, strlen(G_localnameset.local_info[G_localnameset.printing].name), Lo_name, sizeof(Lo_name));
                strcat(Lo_name, G_hisnameset.his_info[G_hisnameset.printing].name);

                normalize_path(G_hisnameset.his_info[G_hisnameset.printing].printname);
                printf("G_hisnameset.his_info[G_hisnameset.printing].printname:%s\n", G_hisnameset.his_info[G_hisnameset.printing].printname);

                // lancaigang260324: 历史记录直接使用 printname 作为绝对路径;
                memset(g_in_printing_data_st.print_data_Absolute_Path, 0, 256);
                sprintf(g_in_printing_data_st.print_data_Absolute_Path, "%s", G_hisnameset.his_info[G_hisnameset.printing].printname);

                memset(check_file, 0, 256);
                sprintf(check_file, "/home/%s/printer_data/gcodes/%s",LO_PATH_S, G_hisnameset.his_info[G_hisnameset.printing].printname);
                printf("check_file:%s\n", check_file);

                // lancaigang260324: 若 USB 内容正在复制到本地, 使用复制目标路径;
                if (G_usb_copy_local_data.state == 1)
                {
                    memset(g_in_printing_data_st.print_data_Absolute_Path, 0, 256);
                    strcat(g_in_printing_data_st.print_data_Absolute_Path, G_usb_copy_local_data.printname);
                    printf("g_in_printing_data_st.print_data_Absolute_Path:%s\n", g_in_printing_data_st.print_data_Absolute_Path);

                    memset(check_file, 0, 256);
                    sprintf(check_file, "/home/%s/printer_data/gcodes/%s",LO_PATH_S, g_in_printing_data_st.print_data_Absolute_Path);
                    printf("check_file:%s\n", check_file);
                }
                normalize_path(check_file);
                sleep(1);

                // lancaigang260324: 文件不存在 - 尝试重新挂载 USB 并刷新文件列表;
                if (checkFile(check_file) == 0)
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=18", strlen("popup1.pop_num.val=18"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);

                    // lancaigang260324: USB 状态检查并重新挂载;
                    if (utils_get_usbsater() == 1)
                    {

#if MAIN_VERSION == MKS_VERSION
                        utils_get_usbmount("/home/mks/printer_data/gcodes/USB_2");
                        utils_get_usbmount("/home/mks/printer_data/gcodes/USB_1");
                        utils_get_usbmount("/home/mks/printer_data/gcodes/USB");
#else
                        utils_get_usbmount("/home/prz/printer_data/gcodes/USB_2");
                        utils_get_usbmount("/home/prz/printer_data/gcodes/USB_1");
                        utils_get_usbmount("/home/prz/printer_data/gcodes/USB");
#endif

                        G_usbstates = 1;
                        //lcg260409: USB状态变更时主动刷新当前页面状态栏图标;
                        utis_pusbams_state();
                    }
                    else
                    {
                        G_usbstates = 0;
                        //lcg260409: USB状态变更时主动刷新当前页面状态栏图标;
                        utis_pusbams_state();
                    }

                    websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
                    sleep(1);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    websocket_pthread_client_send(Lo_send);
                    sleep(1);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    websocket_pthread_client_send(Lo_send);

                    g_printer_status_readfd = 1;
                }
                else
                {
                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s\"}}", G_hisnameset.his_info[G_hisnameset.printing].printname);
                    // // sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_PRINT_FILE FILENAME=\\\"%s/%s\\\"\"}}", G_localnameset.relativepath, Lo_name);
                    // printf("asd:%s\n", Lo_send);
                    // websocket_pthread_client_send(Lo_send);

                    // lancaigang260324: 文件存在 - 发送打印启动指令;
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s\"}}", g_in_printing_data_st.print_data_Absolute_Path);
                    websocket_pthread_client_send(Lo_send);
                    printf("asd:%s\n", Lo_send);

                    if (g_in_printing_data_st.win_usb != 0)
                    {
                        memset(g_in_printing_data_st.print_file_path, 0, 200);
                        sprintf(g_in_printing_data_st.print_file_path, "%s", G_hisnameset.his_info[G_hisnameset.printing].printname);
                        printf("g_in_printing_data_st.print_file_path:%s\n", g_in_printing_data_st.print_file_path);
                    }

                    G_timedata.sec = 7;
                    uart_pthread_cmddata_send(TIME, 0X00, 0X01, 1);
                }
            }
            else
            {
                // lancaigang260324: 未知模式 - 跳回 home 页面;
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "page home");
                utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);

                g_printer_status_readfd = 1;
            }

            G_CmdData.states = 0;  //lancaigang260324: 清除命令处理标志;
        }

        // lancaigang260324: 命令 0x02 - 跳转到 getready 预加热等待页面;
        if (G_CmdData.PthreadID == WEBSOCKET && G_CmdData.Data == 0x02 && G_CmdData.states == 1)
        {

            pthread_mutex_lock(&g_uart_screen_lock);

            utils_uart_send_string(g_uart_screen_fd, "getready.get_num.val=1", strlen("getready.get_num.val=1"), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "page getready");
            utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "t0.txt=\"%d%%\"", 0);
            utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis t0,1", strlen("vis t0,1"), 0, TRUE);

            pthread_mutex_unlock(&g_uart_screen_lock);

            g_printer_status_readfd = 4; //lancaigang260324: 设置状态为"准备打印";

            // g_stepper_enable_st.x = 1;
            // g_stepper_enable_st.y = 1;
            // g_stepper_enable_st.z = 1;

            G_CmdData.states = 0;  //lancaigang260324: 清除命令处理标志;
        }

        // lancaigang260324: 命令 0x03 - 预加热调平流程 + 启动打印;
        if (G_CmdData.PthreadID == WEBSOCKET && G_CmdData.Data == 0x03 && G_CmdData.states == 1){
            // lancaigang260324: 根据 G_Mode 取得文件名和验证路径;
            if (G_Mode == 0){
                memset(Lo_name, 0, 200);
                strcat(Lo_name, G_usbnameset.usb_info[G_usbnameset.printing].name);
                memset(check_file, 0, 256);
                // sprintf(check_file, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_usbnameset.relativepath, Lo_name);
                snprintf(check_file, sizeof(check_file), "/home/%s/printer_data/gcodes/%s/%s", LO_PATH_S, G_usbnameset.relativepath, Lo_name); //lancaigang260324: USB 文件 snprintf 防貈;
                printf("check_file:%s\n", check_file);
                G_usb_copy_local = 1;
            }
            if (G_Mode == 1){
                memset(Lo_name, 0, 200);
                strcat(Lo_name, G_localnameset.local_info[G_localnameset.printing].name);
                memset(check_file, 0, 256);
                // sprintf(check_file, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_localnameset.relativepath, Lo_name);
                snprintf(check_file, sizeof(check_file), "/home/%s/printer_data/gcodes/%s/%s", LO_PATH_S, G_localnameset.relativepath, Lo_name); //lancaigang260324: 本地文件 snprintf 防貈;
                printf("check_file:%s\n", check_file);
            }
            if (G_Mode == 2){
                strcat(Lo_name, G_hisnameset.his_info[G_hisnameset.printing].name);
                memset(check_file, 0, 256);
                sprintf(check_file, "/home/%s/printer_data/gcodes/%s", LO_PATH_S,G_hisnameset.his_info[G_hisnameset.printing].printname);
                printf("check_file:%s\n", check_file);
                G_usb_copy_local = 2;
            }
            printf("G_AMSstate:%d \n", G_AMSstate);
            // lancaigang260324: 文件存在时执行预加热流程;
            if (checkFile(check_file) != 0){
                // lancaigang260324: AMS 多色模式且未设置自动替换时进入多色流程;
                if (G_AMSstate == 1 && colorSet.Auto_Replace_state == 0){
                    utils_goto_polychrome(check_file);
                }
                else{
                    pthread_mutex_lock(&g_uart_screen_lock);
                    // lancaigang260324: 根据是否开启调平网格选择负责人;
                    if (G_Bedmesh == 0){
                        utils_uart_send_string(g_uart_screen_fd, "getready.get_num.val=5", strlen("getready.get_num.val=5"), 0, TRUE);
                    }
                    else{
                        utils_uart_send_string(g_uart_screen_fd, "getready.get_num.val=1", strlen("getready.get_num.val=1"), 0, TRUE);
                    }
                    usleep(30);
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "page getready");
                    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "t0.txt=\"%d%%\"", 0);
                    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                    // usleep(10);
                    // utils_uart_send_string(g_uart_screen_fd, "vis t0,1", strlen("vis t0,1"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    // if (plr_data.if_need_reprint == false)
                    // {
                    // lancaigang260324: 加载调平网格并加热热床到指定温度;
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":58946,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR \\n    BED_MESH_PROFILE LOAD=phrozen\"}}");
                    websocket_pthread_client_send(Lo_send);
                    sleep(2);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":30046,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\" M140 S60 \\n    M104 S140 \\n    M190 S60 \\n    M109 S140 \"}}");
                    if (g_in_printing_data_st.levelling_bed_temperature != 0){
                        memset(Lo_send, 0, 256);
                        sprintf(Lo_send, "{\"id\":30046,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\" M140 S%d \\n    M104 S140 \\n    M190 S%d \\n    M109 S140 \"}}", g_in_printing_data_st.levelling_bed_temperature, g_in_printing_data_st.levelling_bed_temperature);
                    }
                    printf("Lo_send:%s\n", Lo_send);
                    websocket_pthread_client_send(Lo_send);
                    // }
                    sleep(2);
                    g_printer_status_readfd = 4; //lancaigang260324: 设置状态为"准备打印";
                    // lancaigang260324: 发送打印开始指令;
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_PRINTING_START\"}}");
                    websocket_pthread_client_send(Lo_send);
                    // g_stepper_enable_st.x = 1;
                    // g_stepper_enable_st.y = 1;
                    // g_stepper_enable_st.z = 1;
                }
            }
            else{
                // lancaigang260324: 文件不存在 - 弹出错误提示;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=18", strlen("popup1.pop_num.val=18"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
                g_printer_status_readfd = 1;
            }
            G_CmdData.states = 0;  //lancaigang260324: 清除命令处理标志;
        }
        usleep(10000);  //lancaigang260324: 线程休眠 10ms, 限制 CPU 占用;
    }
}














