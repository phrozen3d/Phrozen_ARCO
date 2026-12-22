#include "Global.h"

#define SERVER_ADDR "127.0.0.1"
#define SERVER_PORT 7125

extern int G_Websocketfd;
extern int G_webreadfd;

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述:
***************************************************/
void *Websocket_pthread(void *arg)
{

    char Lo_send[256] = {0};
    char Lo_name[200] = {0};
    int Lo_i = 0;
    char check_file[256] = {0};

    while (1)
    {
        // lancaigang240408：升级过程中线程不允许串口屏收发数据
        if (G_UpdateInProcessFlag == 1)
        {
            usleep(10000);
            continue;
        }

        if (G_CmdData.PthreadID == WEBSOCKET && G_CmdData.Data == 0x01 && G_CmdData.states == 1)
        {
            G_Nozzle = 0;    // 重置切刀次数  。每次打印不超过五次
            if (G_Mode == 0) // usb
            {

                memset(Lo_name, 0, 200);
                // utils_g2u(G_usbnameset.usb_info[G_usbnameset.printing].name, strlen(G_usbnameset.usb_info[G_usbnameset.printing].name), Lo_name, sizeof(Lo_name));
                strcat(Lo_name, G_usbnameset.usb_info[G_usbnameset.printing].name);

                memset(G_printingdata.print_data_Absolute_Path, 0, 256);
                sprintf(G_printingdata.print_data_Absolute_Path, "%s/%s", G_usbnameset.relativepath, Lo_name);

                normalize_path(G_printingdata.print_data_Absolute_Path);
                printf("check_file_normalize_path:%s\n", G_printingdata.print_data_Absolute_Path);

                memset(check_file, 0, 256);
                sprintf(check_file, "/home/%s/printer_data/gcodes/%s",LO_PATH_S, G_printingdata.print_data_Absolute_Path);
                printf("check_file:%s\n", check_file);

                // memset(check_file, 0, 256);
                // sprintf(check_file, "/home/mks/printer_data/gcodes/%s/%s", G_usbnameset.relativepath, Lo_name);
                // printf("check_file:%s\n", check_file);

                // normalize_path(check_file);
                // printf("check_file_normalize_path:%s\n", check_file);

                if (G_usb_copy_local_data.state == 1)
                {
                    memset(G_printingdata.print_data_Absolute_Path, 0, 256);
                    strcat(G_printingdata.print_data_Absolute_Path, G_usb_copy_local_data.printname);
                    printf("G_printingdata.print_data_Absolute_Path:%s\n", G_printingdata.print_data_Absolute_Path);

                    memset(check_file, 0, 256);
                    sprintf(check_file, "/home/%s/printer_data/gcodes/%s", LO_PATH_S,G_printingdata.print_data_Absolute_Path);
                    printf("check_file:%s\n", check_file);
                }
                sleep(1);

                if (checkFile(check_file) == 0)
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "popup1.pop_num.val=18", strlen("popup1.pop_num.val=18"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);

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
                    }
                    else
                    {
                        G_usbstates = 0;
                    }

                    Websocket_pthread_client_send(G_info);
                    sleep(1);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    Websocket_pthread_client_send(Lo_send);
                    sleep(1);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    Websocket_pthread_client_send(Lo_send);

                    G_webreadfd = 1;
                }
                else
                {
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s\"}}", G_printingdata.print_data_Absolute_Path); // G_usbnameset.relativepath, Lo_name
                    // sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_PRINT_FILE FILENAME=\\\"%s/%s\\\"\"}}", G_usbnameset.relativepath, Lo_name);
                    printf("asd:%s\n", Lo_send);
                    Websocket_pthread_client_send(Lo_send);
                    // // printf("qwwwwwwwwwwwwwwwwwwwwwwwwwwwwww\n");

                    if (G_printingdata.win_usb != 0)
                    {
                        memset(G_printingdata.print_file_path, 0, 200);
                        sprintf(G_printingdata.print_file_path, "%s/%s", G_usbnameset.relativepath, Lo_name);
                        printf("G_printingdata.print_file_path:%s\n", G_printingdata.print_file_path);
                    }

                    G_timedata.sec = 7;
                    Uart_pthread_cmddatasend(TIME, 0X00, 0X01, 1);
                }
            }
            else if (G_Mode == 1) // local
            {
                memset(Lo_name, 0, 200);
                // utils_g2u(G_localnameset.local_info[G_localnameset.printing].name, strlen(G_localnameset.local_info[G_localnameset.printing].name), Lo_name, sizeof(Lo_name));
                strcat(Lo_name, G_localnameset.local_info[G_localnameset.printing].name);
                printf("G_localnameset.relativepath:%s\n", G_localnameset.relativepath);
                printf("Lo_name:%s\n", Lo_name);

                memset(G_printingdata.print_data_Absolute_Path, 0, 256);
                sprintf(G_printingdata.print_data_Absolute_Path, "%s/%s", G_localnameset.relativepath, Lo_name);

                normalize_path(G_printingdata.print_data_Absolute_Path);
                printf("check_file_normalize_path:%s\n", G_printingdata.print_data_Absolute_Path);

                memset(check_file, 0, 256);
                sprintf(check_file, "/home/%s/printer_data/gcodes/%s", LO_PATH_S,G_printingdata.print_data_Absolute_Path);
                printf("check_file:%s\n", check_file);

                if (checkFile(check_file) == 0)
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "popup1.pop_num.val=18", strlen("popup1.pop_num.val=18"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);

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
                    }
                    else
                    {
                        G_usbstates = 0;
                    }

                    Websocket_pthread_client_send(G_info);
                    sleep(1);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    Websocket_pthread_client_send(Lo_send);
                    sleep(1);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    Websocket_pthread_client_send(Lo_send);

                    G_webreadfd = 1;
                }
                else
                {

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s\"}}", G_printingdata.print_data_Absolute_Path); // G_localnameset.relativepath, Lo_name
                    // sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_PRINT_FILE FILENAME=\\\"%s/%s\\\"\"}}", G_localnameset.relativepath, Lo_name);
                    printf("asd:%s\n", Lo_send);
                    Websocket_pthread_client_send(Lo_send);
                    if (G_printingdata.win_usb != 0)
                    {
                        memset(G_printingdata.print_file_path, 0, 200);
                        sprintf(G_printingdata.print_file_path, "%s/%s", G_localnameset.relativepath, Lo_name);
                        printf("G_printingdata.print_file_path:%s\n", G_printingdata.print_file_path);
                    }

                    G_timedata.sec = 7;
                    Uart_pthread_cmddatasend(TIME, 0X00, 0X01, 1);
                }
            }
            else if (G_Mode == 2)
            {
                memset(Lo_name, 0, 200);
                // utils_g2u(G_localnameset.local_info[G_localnameset.printing].name, strlen(G_localnameset.local_info[G_localnameset.printing].name), Lo_name, sizeof(Lo_name));
                strcat(Lo_name, G_hisnameset.his_info[G_hisnameset.printing].name);

                normalize_path(G_hisnameset.his_info[G_hisnameset.printing].printname);
                printf("G_hisnameset.his_info[G_hisnameset.printing].printname:%s\n", G_hisnameset.his_info[G_hisnameset.printing].printname);

                memset(G_printingdata.print_data_Absolute_Path, 0, 256);
                sprintf(G_printingdata.print_data_Absolute_Path, "%s", G_hisnameset.his_info[G_hisnameset.printing].printname);

                memset(check_file, 0, 256);
                sprintf(check_file, "/home/%s/printer_data/gcodes/%s",LO_PATH_S, G_hisnameset.his_info[G_hisnameset.printing].printname);
                printf("check_file:%s\n", check_file);

                if (G_usb_copy_local_data.state == 1)
                {
                    memset(G_printingdata.print_data_Absolute_Path, 0, 256);
                    strcat(G_printingdata.print_data_Absolute_Path, G_usb_copy_local_data.printname);
                    printf("G_printingdata.print_data_Absolute_Path:%s\n", G_printingdata.print_data_Absolute_Path);

                    memset(check_file, 0, 256);
                    sprintf(check_file, "/home/%s/printer_data/gcodes/%s",LO_PATH_S, G_printingdata.print_data_Absolute_Path);
                    printf("check_file:%s\n", check_file);
                }
                normalize_path(check_file);
                sleep(1);

                if (checkFile(check_file) == 0)
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "popup1.pop_num.val=18", strlen("popup1.pop_num.val=18"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);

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
                    }
                    else
                    {
                        G_usbstates = 0;
                    }

                    Websocket_pthread_client_send(G_info);
                    sleep(1);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    Websocket_pthread_client_send(Lo_send);
                    sleep(1);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    Websocket_pthread_client_send(Lo_send);

                    G_webreadfd = 1;
                }
                else
                {
                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s\"}}", G_hisnameset.his_info[G_hisnameset.printing].printname);
                    // // sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_PRINT_FILE FILENAME=\\\"%s/%s\\\"\"}}", G_localnameset.relativepath, Lo_name);
                    // printf("asd:%s\n", Lo_send);
                    // Websocket_pthread_client_send(Lo_send);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s\"}}", G_printingdata.print_data_Absolute_Path);
                    Websocket_pthread_client_send(Lo_send);
                    printf("asd:%s\n", Lo_send);

                    if (G_printingdata.win_usb != 0)
                    {
                        memset(G_printingdata.print_file_path, 0, 200);
                        sprintf(G_printingdata.print_file_path, "%s", G_hisnameset.his_info[G_hisnameset.printing].printname);
                        printf("G_printingdata.print_file_path:%s\n", G_printingdata.print_file_path);
                    }

                    G_timedata.sec = 7;
                    Uart_pthread_cmddatasend(TIME, 0X00, 0X01, 1);
                }
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "page home");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                G_webreadfd = 1;
            }

            G_CmdData.states = 0;
        }

        if (G_CmdData.PthreadID == WEBSOCKET && G_CmdData.Data == 0x02 && G_CmdData.states == 1)
        {

            pthread_mutex_lock(&G_UartMute);

            Utils_sendstring(G_Uartfd, "getready.get_num.val=1", strlen("getready.get_num.val=1"), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "page getready");
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "t0.txt=\"%d%%\"", 0);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis t0,1", strlen("vis t0,1"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            G_webreadfd = 4; // 准备打印

            // G_stepper.x = 1;
            // G_stepper.y = 1;
            // G_stepper.z = 1;

            G_CmdData.states = 0;
        }

        if (G_CmdData.PthreadID == WEBSOCKET && G_CmdData.Data == 0x03 && G_CmdData.states == 1)
        {

            if (G_Mode == 0)
            {
                memset(Lo_name, 0, 200);
                strcat(Lo_name, G_usbnameset.usb_info[G_usbnameset.printing].name);

                memset(check_file, 0, 256);
                sprintf(check_file, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_usbnameset.relativepath, Lo_name);
                printf("check_file:%s\n", check_file);

                G_usb_copy_local = 1;
            }
            if (G_Mode == 1)
            {
                memset(Lo_name, 0, 200);
                strcat(Lo_name, G_localnameset.local_info[G_localnameset.printing].name);

                memset(check_file, 0, 256);
                sprintf(check_file, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_localnameset.relativepath, Lo_name);
                printf("check_file:%s\n", check_file);
            }
            if (G_Mode == 2)
            {
                strcat(Lo_name, G_hisnameset.his_info[G_hisnameset.printing].name);

                memset(check_file, 0, 256);
                sprintf(check_file, "/home/%s/printer_data/gcodes/%s", LO_PATH_S,G_hisnameset.his_info[G_hisnameset.printing].printname);
                printf("check_file:%s\n", check_file);

                G_usb_copy_local = 2;
            }

            printf("G_AMSstate:%d \n", G_AMSstate);

            if (checkFile(check_file) != 0)
            {
                if (G_AMSstate == 1 && colorSet.Auto_Replace_state == 0)
                {
                    utils_goto_polychrome(check_file);
                }
                else
                {

                    pthread_mutex_lock(&G_UartMute);
                    if (G_Bedmesh == 0)
                    {
                        Utils_sendstring(G_Uartfd, "getready.get_num.val=5", strlen("getready.get_num.val=5"), 0, TRUE);
                    }
                    else
                    {
                        Utils_sendstring(G_Uartfd, "getready.get_num.val=1", strlen("getready.get_num.val=1"), 0, TRUE);
                    }

                    usleep(30);
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "page getready");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "t0.txt=\"%d%%\"", 0);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "vis t0,1", strlen("vis t0,1"), 0, TRUE);

                    pthread_mutex_unlock(&G_UartMute);

                    // if (plr_data.if_need_reprint == false)
                    // {
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":58946,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR \\n    BED_MESH_PROFILE LOAD=phrozen\"}}");
                    Websocket_pthread_client_send(Lo_send);
                    sleep(2);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":30046,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\" M140 S60 \\n    M104 S140 \\n    M190 S60 \\n    M109 S140 \"}}");
                    if (G_printingdata.levelling_bed_temperature != 0)
                    {
                        memset(Lo_send, 0, 256);
                        sprintf(Lo_send, "{\"id\":30046,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\" M140 S%d \\n    M104 S140 \\n    M190 S%d \\n    M109 S140 \"}}", G_printingdata.levelling_bed_temperature, G_printingdata.levelling_bed_temperature);
                    }
                    printf("Lo_send:%s\n", Lo_send);
                    Websocket_pthread_client_send(Lo_send);
                    // }

                    sleep(2);

                    G_webreadfd = 4; // 准备打印

                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_PRINTING_START\"}}");
                    Websocket_pthread_client_send(Lo_send);

                    // G_stepper.x = 1;
                    // G_stepper.y = 1;
                    // G_stepper.z = 1;
                }
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "popup1.pop_num.val=18", strlen("popup1.pop_num.val=18"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&G_UartMute);
                G_webreadfd = 1;
            }

            G_CmdData.states = 0;
        }

        usleep(10000);
    }
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述: 发送
***************************************************/
void Websocket_pthread_client_send(char qwe[])
{
    printf("Websocket_pthread_client_send : %s\n", qwe);

    // Ws_DataType type;
    // char recv_buff[2056] = {0};

    // char qwe[512]="{\"id\":3422,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}";

    int rets;
    rets = ws_send(G_Websocketfd, qwe, strlen(qwe), 1, WDT_TXTDATA);

    if (rets < 0)
    {
        // printf("make http error:%d,%s\n", errno, strerror(errno));
    }
    usleep(250000);
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述: websocket连接
***************************************************/
void Websocket_pthread_client()
{

    char buf[4096] = {0};

    char path[256];
    char token[33];

    struct timeval tv;
    struct timeval tv11;
    gettimeofday(&tv11, NULL);

    // 创建套接字
    if ((G_Websocketfd = socket(AF_INET, SOCK_STREAM, 0)) < 0)
    {
        // printf("socket failed!!!\n");
        // exit(0);
    }

    char request[512] = {0};
    memset(request, 0, 512);
    strcat(request, "GET ");

    strcat(request, "/access/oneshot_token");
    strcat(request, " HTTP/1.1\n");
    strcat(request, "Host: ");
    strcat(request, SERVER_ADDR);
    strcat(request, "\nContent-Type: text/html\n");
    strcat(request, "Content-Length: 0\n");
    strcat(request, "\r\n");

    struct sockaddr_in servaddr;
    int writeRet;

    bzero(&servaddr, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_port = htons(SERVER_PORT);

    if (inet_pton(AF_INET, SERVER_ADDR, &servaddr.sin_addr) <= 0)
    {
        // printf("inet_pton error!\n");
        // exit(0);
    }

    if (connect(G_Websocketfd, (struct sockaddr *)&servaddr, sizeof(servaddr)) < 0)
    {
        // printf("connect error!\n");
        // exit(0);
    }

    int selectRet = 0;
    fd_set t_set1;

    memset(request, 0, 512);
    strcat(request, "GET ");

    strcat(request, "/websocket");
    strcat(request, " HTTP/1.1\n");
    strcat(request, "Host: ");
    strcat(request, SERVER_ADDR);
    strcat(request, "\nConnection: Upgrade\n");
    strcat(request, "Upgrade: websocket\n");
    strcat(request, "Sec-WebSocket-Version: 13\n");
    strcat(request, "Sec-WebSocket-Key: qQIXdp+1Ob2l9fdx1A/5PA==\n"); // WlatKHTx1qikmi6k6YPhIQ==
    strcat(request, "Sec-WebSocket-Extensions: permessage-deflate; client_max_window_bits\n");

    strcat(request, "\r\n");

    writeRet = write(G_Websocketfd, request, strlen(request));
    if (writeRet < 0)
    {
        // printf("make http error:%d,%s\n", errno, strerror(errno));
        // exit(0);
    }

    selectRet = 0;

    sleep(2);

    tv.tv_sec = 0;
    tv.tv_usec = 0;

    FD_ZERO(&t_set1);
    FD_SET(G_Websocketfd, &t_set1);

    selectRet = select(G_Websocketfd + 1, &t_set1, NULL, NULL, &tv);

    if (selectRet < 0)
    {
        close(G_Websocketfd);
        // printf("select failed!\n");
    }

    if (selectRet > 0)
    {
        //   char buf[4096] = {0};
        memset(buf, 0, 4096);
        int readLen = 0;

        memset(buf, 0, 4096);
        readLen = read(G_Websocketfd, buf, 4095); // read once only!
        // printf("readLen:%d\n", readLen);
        // printf("\n\n%s\n\n", buf);
    }
}
