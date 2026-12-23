#include "Global.h"

extern char G_MachineName[32];
extern int G_RET;
extern int G_Uartfd;
extern int G_keyboard;
extern int G_wifistates;
extern CMDData G_CmdData;
extern int G_app_client_fd;

/***************************************************
函数名称：Uart_pthread
输入参数：
返 回 值:
功能描述: 串口通信线程
***************************************************/
void *Uart_pthread(void *arg)
{
    // printf("Uart_pthread : %d\n", G_Uartfd);

    int count, n;
    int time = 0;
    char Lo_chstr[100] = {0};
    char Lo_send[250];

    while (1)
    {
        // lancaigang240408：升级过程中线程不允许串口屏收发数据
        if (G_UpdateInProcessFlag == 1)
        {
            usleep(5000);
            continue;
        }
        if (G_Picsend != 1)
        {
            usleep(10);
            // count = read(G_Uartfd, Lo_chstr, 1);
            //  // printf("%02X ",Lo_chstr[0]);
            //  // printf("count : %d\n ",count);

            //   L_ret = utils_read_with_timeout(G_Uartfd, resp, 3, 300);
            if ((count = utils_read_with_timeout(G_Uartfd, Lo_chstr, sizeof(Lo_chstr), 300)) > 0)
            {
                if (G_WaitTime == G_SetWaitTime)
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "dim=100", strlen("dim=100"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                    G_WaitTime = 0;
                }
                else
                {
                    G_WaitTime = 0;
                    printf("count : %d\n ", count);
                    printf("Lo_chstr:");
                    for (n = 0; n < 100; n++)
                    {
                        printf("%02X ", Lo_chstr[n]);
                    }
                    printf("\n");
                    char *Lo_cmd = Lo_chstr;
                    Uart_pthread_cmd(Lo_cmd);
                    memset(Lo_chstr, 0, sizeof(Lo_chstr));
                }
            }
            else
            {
                // printf("count : %d\n ", count);
            }
        }
        else
        {
            // printf("G_Picsend : %d\n ", G_Picsend);
        }

        usleep(5000);
        if (time < 1000)
        {
            time++;
        }
    }
}

/***************************************************
函数名称：Uart_pthread_cmd
输入参数：
返 回 值:
功能描述: 解析收到的串口数据
***************************************************/
void Uart_pthread_cmd(char *cmd)
{

    char Lo_send[256];
    char data[16];
    int Lo_i;
    int Lo_num;
    unsigned short Lo_idaddres;
    unsigned short Lo_idaddres_data;
    cmd = &cmd[1];
    // 开机00 00 00 FF FF FF 88 FF FF FF
    if (*cmd == 0X00)
    {
        cmd++;
        if (*cmd == 0X00)
        {

            cmd++;
            cmd++;
            cmd++;
            cmd++;
            if (*cmd == 0X88)
            {

                if (G_version_update.states == 1)
                {
                    pthread_mutex_lock(&G_UartMute);

                    Utils_sendstring(G_Uartfd, "page update", strlen("page update"), 0, TRUE);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num, G_version_update.count);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    Utils_sendstring(G_Uartfd, "update.j0.val=98", strlen("update.j0.val=98"), 0, TRUE);

                    pthread_mutex_unlock(&G_UartMute);
                }
                else
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "dim=100", strlen("dim=100"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);

                    if (G_RET == 0)
                    {
                        if (G_tempunit == 0)
                        {
                            pthread_mutex_lock(&G_UartMute);
                            Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                            usleep(10);
                            memset(Lo_send, 0, 256);
                            sprintf(Lo_send, "home.t1.txt=\"%d\"", G_printingdata.heater_data);
                            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                            usleep(10);
                            memset(Lo_send, 0, 256);
                            sprintf(Lo_send, "home.t0.txt=\"%d\"", G_printingdata.extruder_data);
                            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                            pthread_mutex_unlock(&G_UartMute);
                        }
                        else
                        {
                            pthread_mutex_lock(&G_UartMute);
                            Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                            usleep(10);
                            memset(Lo_send, 0, 256);
                            sprintf(Lo_send, "home.t1.txt=\"%d\"", (int)(G_printingdata.heater_data * 1.8 + 32));
                            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                            usleep(10);
                            memset(Lo_send, 0, 256);
                            sprintf(Lo_send, "home.t0.txt=\"%d\"", (int)(G_printingdata.extruder_data * 1.8 + 32));
                            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                            pthread_mutex_unlock(&G_UartMute);
                        }
                    }
                    else
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page first", strlen("page first"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                    // home页面的数据
                    // char send2[1024] = "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}";
                    // Websocket_pthread_client_send(send2);

                    Websocket_pthread_client_send(G_info);

                    G_printingdata.extruder_data = 0;
                    G_printingdata.heater_data = 0;
                    G_webreadfd = 1;
                    main_init();
                }
            }
            if (*cmd == 0X99)
            {
                // 接收ui版本后解析 存到程序且发送到uds
                int UI_version = 0;
                cmd++;
                UI_version = (UI_version | *cmd) << 8;
                cmd++;
                UI_version = UI_version | *cmd;
                printf("UI_version:%d\n", UI_version);
                printf("UI_version:%d\n", UI_version);
                printf("UI_version:%d\n", UI_version);
                printf("UI_version:%d\n", UI_version);
                printf("UI_version:%d\n", UI_version);
                printf("UI_version:%d\n", UI_version);
                printf("UI_version:%d\n", UI_version);

                G_version_info.v_ui.imageId = 11;
                G_version_info.v_ui.fwVersion = UI_version;
                G_version_info.v_ui.hwVersion = 11;

                UDSClient_HMIScreenVersionInfo(G_UDSClientFd11, 11, 11, G_version_info.v_ui.fwVersion);
            }
        }
    }
    //
    if (*cmd == 0X01)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0101:
            G_temp_real_time = 1;
            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "EXT_TXT.txt=\"%d\"", G_printingdata.extruder_data);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "BED_TXT.txt=\"%d\"", G_printingdata.heater_data);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;

        case 0x0102:
            G_temp_real_time = 0;
            break;

        default:
            break;
        }
    }
    if (*cmd == 0X02)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0301:
            // printf("0x0301\n");
            G_keyboard = 0x01;
            break;

        case 0x0201:
            // printf("0x0201\n");
            Uart_pthread_cmddatasend(WIFIPHREAD, 0X00, 0X01, 1);

            main_Systemsave();

            break;

        default:
            break;
        }
    }
    // 键盘65 03 04 00 FF FF FF 01 ....
    if (*cmd == 0X03)
    {
        memset(Lo_send, 0, 256);
        int i;
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0400:
            // printf("0x0400\n");
            cmd++;
            cmd++;
            cmd++;                  // aa
            if (G_keyboard == 0x01) // 键盘输入机台名字
            {
                // printf("0x01\n");
                cmd++;
                for (i = 0; i < 32; i++)
                {
                    G_MachineName[i] = *cmd;
                    cmd++;
                }
                // // printf("G_MachineName :");
                // for(i=0;i<32;i++)
                // {
                //     // printf("%lX",G_MachineName[i]);
                // }
                // // printf("\n");

                // firstname.NAME.txt="asd"
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page firstname", strlen("page firstname"), 0, TRUE);

                strcat(Lo_send, "firstname.NAME.txt=\"");
                strcat(Lo_send, G_MachineName);
                strcat(Lo_send, "\"");

                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "firstname.t0.txt=\"");
                strcat(Lo_send, G_MachineName);
                strcat(Lo_send, "\"");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);

                main_Systemsave();

                utils_Global_Control(G_MachineName, strlen(G_MachineName), 2, 2); // 更新所有页面的机台名字

                G_keyboard = 0x00;
            }
            if (G_keyboard == 0x02) // 键盘wifi密码
            {
                // printf("0x02\n");
                cmd++;

                G_wifinameset.wifi_info[G_wifinameset.paga * 3].passlength = 0;
                for (i = 0; i < 32; i++)
                {
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3].password[i] = *cmd;
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3].passlength++;
                    cmd++;
                }

                /////////////////////
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page firstwificon", strlen("page firstwificon"), 0, TRUE);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "firstwificon.t1.txt=\"");
                strcat(Lo_send, G_wifinameset.wifi_info[G_wifinameset.paga * 3].name);
                strcat(Lo_send, "\"");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);

                if (WifiManage_pthread_add_wifi(G_wifinameset.paga * 3) != 0)
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    Utils_sendstring(G_Uartfd, "popup1.pop_num.val=4", strlen("popup1.pop_num.val=4"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else
                {
                    sleep(1);
                    Lo_num = 0;
                    while (utils_get_local_ip() == NULL)
                    {
                        sleep(2); // 获取ip
                        Lo_num++;
                        if (Lo_num == 15)
                        {
                            break;
                        }
                    }

                    if (Lo_num < 15)
                    {
                        WifiManage_pthread_movewifi(G_wifinameset.paga * 3);

                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page firstwifi", strlen("page firstwifi"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "firstwifi.pwifi.pic=11", strlen("firstwifi.pwifi.pic=11"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);

                        utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                        G_wifinameset.paga = 0;

                        WifiManage_pthread_wifiSend("firstwifi");
                    }
                    else
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "popup1.pop_num.val=4", strlen("popup1.pop_num.val=4"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                }

                G_keyboard = 0x00;
            }
            if (G_keyboard == 0x03) // 键盘wifi密码
            {
                // printf("0x03\n");
                cmd++;

                G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].passlength = 0;
                for (i = 0; i < 32; i++)
                {
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].password[i] = *cmd;
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].passlength++;
                    cmd++;
                }

                /////////////////////
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page firstwificon", strlen("page firstwificon"), 0, TRUE);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "firstwificon.t1.txt=\"");
                strcat(Lo_send, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].name);
                strcat(Lo_send, "\"");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);

                if (WifiManage_pthread_add_wifi(G_wifinameset.paga * 3 + 1) != 0)
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    Utils_sendstring(G_Uartfd, "popup1.pop_num.val=4", strlen("popup1.pop_num.val=4"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else
                {

                    Lo_num = 0;
                    while (utils_get_local_ip() == NULL)
                    {
                        sleep(2); // 获取ip
                        Lo_num++;
                        if (Lo_num == 15)
                        {
                            break;
                        }
                    }

                    if (Lo_num < 15)
                    {

                        WifiManage_pthread_movewifi(G_wifinameset.paga * 3 + 1);

                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page firstwifi", strlen("page firstwifi"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "firstwifi.pwifi.pic=11", strlen("firstwifi.pwifi.pic=11"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);

                        utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                        G_wifinameset.paga = 0;

                        WifiManage_pthread_wifiSend("firstwifi");
                    }
                    else
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "popup1.pop_num.val=4", strlen("popup1.pop_num.val=4"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                }

                G_keyboard = 0x00;
            }
            if (G_keyboard == 0x04) // 键盘wifi密码
            {
                // printf("0x04\n");
                cmd++;

                G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].passlength = 0;
                for (i = 0; i < 32; i++)
                {
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].password[i] = *cmd;
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].passlength++;
                    cmd++;
                }

                /////////////////////
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page firstwificon", strlen("page firstwificon"), 0, TRUE);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "firstwificon.t1.txt=\"");
                strcat(Lo_send, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].name);
                strcat(Lo_send, "\"");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);

                if (WifiManage_pthread_add_wifi(G_wifinameset.paga * 3 + 2) != 0)
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    Utils_sendstring(G_Uartfd, "popup1.pop_num.val=4", strlen("popup1.pop_num.val=4"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else
                {

                    Lo_num = 0;
                    while (utils_get_local_ip() == NULL)
                    {
                        sleep(2); // 获取ip
                        Lo_num++;
                        if (Lo_num == 15)
                        {
                            break;
                        }
                    }

                    if (Lo_num < 15)
                    {

                        WifiManage_pthread_movewifi(G_wifinameset.paga * 3 + 2);

                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page firstwifi", strlen("page firstwifi"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "firstwifi.pwifi.pic=11", strlen("firstwifi.pwifi.pic=11"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);

                        utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                        G_wifinameset.paga = 0;

                        WifiManage_pthread_wifiSend("firstwifi");
                    }
                    else
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "popup1.pop_num.val=4", strlen("popup1.pop_num.val=4"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                }

                G_keyboard = 0x00;
            }

            break;
        case 0x4300:
            if (G_keyboard == 0x01)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page firstname", strlen("page firstname"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page firstwifi", strlen("page firstwifi"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                WifiManage_pthread_wifiSend("firstwifi");
            }

        default:
            break;
        }
    }
    //
    if (*cmd == 0X04)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0301:
            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "check.pic=40", strlen("check.pic=40"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);
            break;

        case 0x0501:
            // printf("0x0501\n");
            G_keyboard = 0x02;

            break;
        case 0x0601:
            // printf("0x0601\n");
            G_keyboard = 0x03;

            break;
        case 0x0701:
            // printf("0x0701\n");
            G_keyboard = 0x04;

            break;
        case 0x0E01:
            // printf("0x0E01\n");
            if (G_wifinameset.paga > 0)
            {
                G_wifinameset.paga--;
                WifiManage_pthread_wifiSend("firstwifi");
            }

            break;
        case 0x0F01:
            // printf("0x0F01\n");
            if (G_wifinameset.paga < (G_wifinameset.sum - 1) / 3)
            {
                G_wifinameset.paga++;
                WifiManage_pthread_wifiSend("firstwifi");
            }

            break;
        default:
            break;
        }
    }

    if (*cmd == 0X06)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0xAA00:
            // printf("0xAA00\n");
            break;
        case 0xAA01:
            // printf("0xAA01\n");
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page firstwifi", strlen("page firstwifi"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            WifiManage_pthread_wifiSend("firstwifi");
            break;
        case 0xAA02:
            // printf("0xAA02\n");
            G_Wifi_Refresh = 1;
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page setwifi", strlen("page setwifi"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            WifiManage_pthread_wifiSend("setwifi");
            break;
        default:
            break;
        }
    }

    if (*cmd == 0X07)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0xAA00:
            // printf("0xAA00\n");
            if (G_RET == 0)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page first", strlen("page first"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            break;

        case 0xAA01:

            printf("G_version_update.count:%d\n", G_version_update.count);
            printf("G_version_update.update[0]:%d\n", G_version_update.update[0]);
            printf("G_version_update.update[1]:%d\n", G_version_update.update[1]);
            printf("G_version_update.update[2]:%d\n", G_version_update.update[2]);
            printf("G_version_update.update[3]:%d\n", G_version_update.update[3]);

            printf("G_UsbPath\n");

            memset(G_ALLUpdatePath, 0, 128);
            strcat(G_ALLUpdatePath, G_UsbPath);
            strcat(G_ALLUpdatePath, "/phrozen_dev/");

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

            break;
        default:
            break;
        }
    }

    if (*cmd == 0X08)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0401:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "popup2.pop2_num.val=5", strlen("popup2.pop2_num.val=5"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0601:

            break;

        case 0x0801:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=220\"}}");
            Websocket_pthread_client_send(Lo_send);
            usleep(500000);
            run_a_gcode("G28 Y");
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);
            run_a_gcode("G90");
            sleep(1);
            run_a_gcode("G1 X149 Y290 F4000");
            sleep(1);
            run_a_gcode("G1 X149 Y321 F4000");
            sleep(1);
            run_a_gcode("G1 X124 Y321 F4000");
            sleep(1);
            // G90
            // G1 X149 Y290 F4000
            // G90
            // G1 X149 Y321 F4000
            // G90
            // G1 X134 Y321 F4000
            // G4 P200
            // G90

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "tm0.en=1", strlen("tm0.en=1"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            G_Firstextruder = 1;

            break;

        case 0x0B01:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":26098,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E50 F300\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x0901:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "popup2.pop2_num.val=4", strlen("popup2.pop2_num.val=4"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;
        case 0x0A01:

            if (G_AMSstate == 1)
            {
                Utils_sendstring(G_Uartfd, "tm1.en=1", strlen("tm1.en=1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "check_num.val=4", strlen("check_num.val=4"), 0, TRUE);

                // Utils_sendstring(G_Uartfd, "check.pic=43", strlen("check.pic=43"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b5,0", strlen("vis b5,0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b6,0", strlen("vis b6,0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b0,1", strlen("vis b0,1"), 0, TRUE);

                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b1,1", strlen("vis b1,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b2,1", strlen("vis b2,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b3,0", strlen("vis b3,0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b4,0", strlen("vis b4,0"), 0, TRUE);
                // usleep(10);

                pthread_mutex_unlock(&G_UartMute);
            }
            if (G_AMSstate == 0)
            {
                if (G_first_teach == 0)
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "tm1.en=1", strlen("tm1.en=1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "check_num.val=12", strlen("check_num.val=12"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "tm1.en=1", strlen("tm1.en=1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "check_num.val=14", strlen("check_num.val=14"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
            }
            if (G_AMSstate == -1 || G_AMSstate == -2)
            {
                // 错误
            }

            break;

        case 0x0C01:
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=220\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0C02:

            G_check_print = 1;
            G_Discharge_box_position = 124;
            if (G_printer_position_z < 50)
            {
                run_a_gcode("G91");
                run_a_gcode("G1 Z10");
                run_a_gcode("G90");
                usleep(500);
            }

            run_a_gcode("G28 Y");
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "c_cail.c_cail_num.val=1", strlen("c_cail.c_cail_num.val=1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page c_cail", strlen("page c_cail"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);
            run_a_gcode("G90");
            sleep(1);
            run_a_gcode("G1 X149 Y290 F4000");
            sleep(1);
            run_a_gcode("G1 X149 Y321 F4000");
            sleep(1);
            run_a_gcode("G1 X124 Y321 F4000");
            sleep(1);

            /*
            // 第一次打印
            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E20 F300\"}}");
            // Websocket_pthread_client_send(Lo_send);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
            usleep(10);
            G_First_calibrationNum = 1;
            Utils_sendstring(G_Uartfd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":59211,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
            // Websocket_pthread_client_send(Lo_send);

            // sleep(1);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E-10 F300\"}}");
            Websocket_pthread_client_send(Lo_send);
            sleep(1);
            run_a_gcode("M106 S255");
            sleep(3);
            run_a_gcode("G1 X149 Y321 F8000");
            sleep(1);
            run_a_gcode("M106 S0");
            sleep(1);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            Websocket_pthread_client_send(Lo_send);

            sleep(1);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
            Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
            Websocket_pthread_client_send(Lo_send);

            G_printingdata.extruder_data_sta = 1;
            G_printingdata.print_test = 1;
            G_webreadfd = 7;
            */

            break;

        case 0x0C03:

            G_check_print = 2;
            G_Discharge_box_position = 124;
            if (G_printer_position_z < 50)
            {
                run_a_gcode("G91");
                run_a_gcode("G1 Z10");
                run_a_gcode("G90");
                usleep(500);
            }
            run_a_gcode("G28 Y");
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "c_cail.c_cail_num.val=1", strlen("c_cail.c_cail_num.val=1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page c_cail", strlen("page c_cail"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);
            run_a_gcode("G90");
            sleep(1);
            run_a_gcode("G1 X149 Y290 F4000");
            sleep(1);
            run_a_gcode("G1 X149 Y321 F4000");
            sleep(1);
            run_a_gcode("G1 X124 Y321 F4000");
            sleep(1);
            /*
            // 第一次打印
            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E20 F300\"}}");
            // Websocket_pthread_client_send(Lo_send);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
            usleep(10);
            G_First_calibrationNum = 1;
            Utils_sendstring(G_Uartfd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":59118,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
            // Websocket_pthread_client_send(Lo_send);

            // sleep(1);

            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E-10 F300\"}}");
            // Websocket_pthread_client_send(Lo_send);
            // sleep(1);
            // run_a_gcode("M106 S255");
            // sleep(5);
            // run_a_gcode("G1 X149 Y321 F8000");
            // sleep(1);
            // run_a_gcode("M106 S0");
            // sleep(1);

            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E-10 F300\"}}");
            // Websocket_pthread_client_send(Lo_send);

            // sleep(1);
            // run_a_gcode("G1 X149 Y321 F8000");
            // sleep(1);

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            Websocket_pthread_client_send(Lo_send);

            sleep(1);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
            Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
            Websocket_pthread_client_send(Lo_send);

            G_printingdata.extruder_data_sta = 1;
            G_printingdata.print_test = 2;
            G_webreadfd = 7;
            */

            break;

        case 0x0E01:
            G_Firstextruder = 0;
            pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "check.pic=209", strlen("check.pic=209"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis b5,1", strlen("vis b5,1"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis b6,1", strlen("vis b6,1"), 0, TRUE);
            // usleep(10);

            Utils_sendstring(G_Uartfd, "tm1.en=1", strlen("tm1.en=1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "check_num.val=7", strlen("check_num.val=7"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x2801:
            // 抬升
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 z10 F600\\n      G90\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x2901:
            // 挤出
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":61214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E8 F300\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        default:
            break;
        }
    }

    if (*cmd == 0X09)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0401:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "popup2.pop2_num.val=6", strlen("popup2.pop2_num.val=6"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x9901:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":62127,\"method\":\"printer.restart\",\"jsonrpc\":\"2.0\"}");
            Websocket_pthread_client_send(Lo_send);
            sleep(8);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":62337,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
            Websocket_pthread_client_send(Lo_send);
            sleep(15); //
            G_state = -2;

            break;

        case 0x9902:

            // memset(Lo_send, 0, 256);
            // strcat(Lo_send, "{\"id\":62127,\"method\":\"printer.restart\",\"jsonrpc\":\"2.0\"}");
            // Websocket_pthread_client_send(Lo_send);
            // sleep(8);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":62127,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
            Websocket_pthread_client_send(Lo_send);
            sleep(10);
            // memset(Lo_send, 0, 256);
            // strcat(Lo_send, "{\"id\":57854,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SHAPER_END\"}}");
            // Websocket_pthread_client_send(Lo_send);
            sleep(3);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":81413,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            Websocket_pthread_client_send(Lo_send);
            usleep(10);
            sleep(10);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":82213,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S0\"}}");
            Websocket_pthread_client_send(Lo_send);
            sleep(1);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":54564,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_WIPEMOUTH\"}}");
            Websocket_pthread_client_send(Lo_send);
            usleep(1);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":15434,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR\"}}");
            Websocket_pthread_client_send(Lo_send);
            usleep(1);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":76675,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CALIBRATE PROFILE=phrozen\"}}");
            Websocket_pthread_client_send(Lo_send);
            sleep(10);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":50862,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_PROBE_END\"}}");
            Websocket_pthread_client_send(Lo_send);

            G_First_calibrationNum = 5;
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "NO_num.val=4", strlen("NO_num.val=4"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x9903:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":62127,\"method\":\"printer.restart\",\"jsonrpc\":\"2.0\"}");
            Websocket_pthread_client_send(Lo_send);
            sleep(8);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":61227,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
            Websocket_pthread_client_send(Lo_send);
            sleep(15);
            // memset(Lo_send, 0, 256);
            // strcat(Lo_send, "{\"id\":65667,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
            // Websocket_pthread_client_send(Lo_send);

            G_state = -2;

            break;

        default:
            break;
        }
    }

    if (*cmd == 0X0A)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0102:
            G_choosedata_multi_local.sum = 0;
            memset(G_choosedata_multi_local.G_choosedata, 0, 200);
            G_choosedata_multi_usb.sum = 0;
            memset(G_choosedata_multi_usb.G_choosedata, 0, 200);
            break;
        case 0x0400:
            utils_local_fddir(G_LocalPath);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page local", strlen("page local"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            G_localnameset.paga = 0;
            Usb_pthread_localSend("local");
            break;
        case 0x0500:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page history", strlen("page history"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            G_hisnameset.paga = 0;
            Usb_pthread_hisSend("history");
            break;
        case 0x0600:

            utils_usb_fddir(G_UsbPath);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page print", strlen("page print"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;
        case 0x0700:

            utils_usb_fddir(G_UsbPath);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page usb", strlen("page usb"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            Usb_pthread_usbSend("usb");
            break;
        case 0x0900:
            if (G_Choose == 1)
            {

                utils_usb_fddir(G_UsbPath);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page usb", strlen("page usb"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                Usb_pthread_usbSend("usb");
            }
            if (G_Choose == 2)
            {
                utils_local_fddir(G_LocalPath);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page local", strlen("page local"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                Usb_pthread_localSend("local");
            }
            G_choosedata_multi_local.sum = 0;
            memset(G_choosedata_multi_local.G_choosedata, 0, 200);
            G_choosedata_multi_usb.sum = 0;
            memset(G_choosedata_multi_usb.G_choosedata, 0, 200);
            break;
        case 0x0A00:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "pop2_num.val=11", strlen("pop2_num.val=11"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0B00:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            if (G_Choose == 1)
            {
                Utils_sendstring(G_Uartfd, "pop2_num.val=12", strlen("pop2_num.val=12"), 0, TRUE);
            }
            if (G_Choose == 2)
            {
                Utils_sendstring(G_Uartfd, "pop2_num.val=13", strlen("pop2_num.val=13"), 0, TRUE);
            }
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x1B01:

            if (G_Choose == 1)
            {
                if (G_usbnameset.paga > 0)
                {
                    G_usbnameset.paga--;
                    Usb_pthread_usbchooseSend("choose");
                }
            }
            if (G_Choose == 2)
            {
                if (G_localnameset.paga > 0)
                {
                    G_localnameset.paga--;
                    Usb_pthread_localchooseSend("choose");
                }
            }

            break;
        case 0x1C01:

            if (G_Choose == 1)
            {
                if (G_usbnameset.paga < (G_usbnameset.sum - 1) / 3)
                {
                    G_usbnameset.paga++;
                    Usb_pthread_usbchooseSend("choose");
                }
            }
            if (G_Choose == 2)
            {
                if (G_localnameset.paga < (G_localnameset.sum - 1) / 3)
                {
                    G_localnameset.paga++;
                    Usb_pthread_localchooseSend("choose");
                }
            }
            break;

        case 0x2301:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "pop2_num.val=14", strlen("pop2_num.val=14"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0xFF01:
            // printf("0xFF01\n");
            utils_usb_fddir(G_UsbPath);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page usb", strlen("page usb"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            G_usbnameset.paga = 0;
            Usb_pthread_usbSend("usb");
            break;

        case 0xFE01:
            // printf("0x0e01\n");
            utils_local_fddir(G_LocalPath);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page local", strlen("page local"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            G_localnameset.paga = 0;
            Usb_pthread_localSend("local");
            break;

        case 0xFC01:
            // printf("0xFC01\n");
            // char send4[200] = "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}";
            // Websocket_pthread_client_send(send4);

            // usleep(1000);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page history", strlen("page history"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            G_hisnameset.paga = 0;
            Usb_pthread_hisSend("history");
            break;

        case 0x1D00:
            // G_choosedata.num = 0;
            if (G_Choose == 1)
            {
                if (G_choosedata_multi_usb.G_choosedata[G_usbnameset.paga * 3 + 0] == 1)
                {
                    G_choosedata_multi_usb.sum--;
                    G_choosedata_multi_usb.G_choosedata[G_usbnameset.paga * 3 + 0] = 0;
                }
                else
                {
                    G_choosedata_multi_usb.sum++;
                    G_choosedata_multi_usb.G_choosedata[G_usbnameset.paga * 3 + 0] = 1;
                }
                Usb_pthread_usbchooseSend("choose");
            }
            if (G_Choose == 2)
            {
                if (G_choosedata_multi_local.G_choosedata[G_localnameset.paga * 3 + 0] == 1)
                {
                    G_choosedata_multi_local.sum--;
                    G_choosedata_multi_local.G_choosedata[G_localnameset.paga * 3 + 0] = 0;
                }
                else
                {
                    G_choosedata_multi_local.sum++;
                    G_choosedata_multi_local.G_choosedata[G_localnameset.paga * 3 + 0] = 1;
                }
                Usb_pthread_localchooseSend("choose");
            }

            break;
        case 0x1E00:
            // G_choosedata.num = 1;
            if (G_Choose == 1)
            {
                if (G_choosedata_multi_usb.G_choosedata[G_usbnameset.paga * 3 + 1] == 1)
                {
                    G_choosedata_multi_usb.sum--;
                    G_choosedata_multi_usb.G_choosedata[G_usbnameset.paga * 3 + 1] = 0;
                }
                else
                {
                    G_choosedata_multi_usb.sum++;
                    G_choosedata_multi_usb.G_choosedata[G_usbnameset.paga * 3 + 1] = 1;
                }
                Usb_pthread_usbchooseSend("choose");
            }
            if (G_Choose == 2)
            {
                if (G_choosedata_multi_local.G_choosedata[G_localnameset.paga * 3 + 1] == 1)
                {
                    G_choosedata_multi_local.sum--;
                    G_choosedata_multi_local.G_choosedata[G_localnameset.paga * 3 + 1] = 0;
                }
                else
                {
                    G_choosedata_multi_local.sum++;
                    G_choosedata_multi_local.G_choosedata[G_localnameset.paga * 3 + 1] = 1;
                }
                Usb_pthread_localchooseSend("choose");
            }

            break;
        case 0x1F00:
            // G_choosedata.num = 2;
            if (G_Choose == 1)
            {
                if (G_choosedata_multi_usb.G_choosedata[G_usbnameset.paga * 3 + 2] == 1)
                {
                    G_choosedata_multi_usb.sum--;
                    G_choosedata_multi_usb.G_choosedata[G_usbnameset.paga * 3 + 2] = 0;
                }
                else
                {
                    G_choosedata_multi_usb.sum++;
                    G_choosedata_multi_usb.G_choosedata[G_usbnameset.paga * 3 + 2] = 1;
                }
                Usb_pthread_usbchooseSend("choose");
            }
            if (G_Choose == 2)
            {
                if (G_choosedata_multi_local.G_choosedata[G_localnameset.paga * 3 + 2] == 1)
                {
                    G_choosedata_multi_local.sum--;
                    G_choosedata_multi_local.G_choosedata[G_localnameset.paga * 3 + 2] = 0;
                }
                else
                {
                    G_choosedata_multi_local.sum++;
                    G_choosedata_multi_local.G_choosedata[G_localnameset.paga * 3 + 2] = 1;
                }
                Usb_pthread_localchooseSend("choose");
            }

            break;

        // case 0x1D00:

        //     // if (G_Choose == 1)
        //     // {
        //     //     memset(G_choosedata.name, 0, 128);
        //     //     strcat(G_choosedata.name, G_usbnameset.usb_info[G_usbnameset.paga * 3].name);
        //     //     // printf("G_choosedata.name :%s\n", G_choosedata.name);
        //     //     memset(G_choosedata.Pname, 0, 128);
        //     //     sprintf(G_choosedata.Pname, "/%s/%s", G_usbnameset.relativepath, G_usbnameset.usb_info[G_usbnameset.paga * 3].name);
        //     //     // printf("G_choosedata.pname :%s\n", G_choosedata.Pname);
        //     // }
        //     // if (G_Choose == 2)
        //     // {
        //     //     memset(G_choosedata.name, 0, 128);
        //     //     strcat(G_choosedata.name, G_localnameset.local_info[G_localnameset.paga * 3].name);
        //     //     // printf("G_choosedata.name :%s\n", G_choosedata.name);
        //     //     memset(G_choosedata.Pname, 0, 128);
        //     //     sprintf(G_choosedata.Pname, "%s/%s", G_localnameset.relativepath, G_localnameset.local_info[G_localnameset.paga * 3].name);
        //     //     // printf("G_choosedata.pname :%s\n", G_choosedata.Pname);
        //     // }
        //     G_choosedata.num = 0;

        //     break;
        // case 0x1E00:

        //     // if (G_Choose == 1)
        //     // {
        //     //     memset(G_choosedata.name, 0, 128);
        //     //     strcat(G_choosedata.name, G_usbnameset.usb_info[G_usbnameset.paga * 3 + 1].name);
        //     //     // printf("G_choosedata.name :%s\n", G_choosedata.name);
        //     //     memset(G_choosedata.Pname, 0, 128);
        //     //     sprintf(G_choosedata.Pname, "/%s/%s", G_usbnameset.relativepath, G_usbnameset.usb_info[G_usbnameset.paga * 3 + 1].name);
        //     //     // printf("G_choosedata.pname :%s\n", G_choosedata.Pname);
        //     // }
        //     // if (G_Choose == 2)
        //     // {
        //     //     memset(G_choosedata.name, 0, 128);
        //     //     strcat(G_choosedata.name, G_localnameset.local_info[G_localnameset.paga * 3 + 1].name);
        //     //     // printf("G_choosedata.name :%s\n", G_choosedata.name);
        //     //     memset(G_choosedata.Pname, 0, 128);
        //     //     sprintf(G_choosedata.Pname, "%s/%s", G_localnameset.relativepath, G_localnameset.local_info[G_localnameset.paga * 3 + 1].name);
        //     //     // printf("G_choosedata.pname :%s\n", G_choosedata.Pname);
        //     // }
        //     G_choosedata.num = 1;
        //     break;
        // case 0x1F00:
        //     // if (G_Choose == 1)
        //     // {
        //     //     memset(G_choosedata.name, 0, 128);
        //     //     strcat(G_choosedata.name, G_usbnameset.usb_info[G_usbnameset.paga * 3 + 2].name);
        //     //     // printf("G_choosedata.name :%s\n", G_choosedata.name);
        //     //     memset(G_choosedata.Pname, 0, 128);
        //     //     sprintf(G_choosedata.Pname, "/%s/%s", G_usbnameset.relativepath, G_usbnameset.usb_info[G_usbnameset.paga * 3 + 2].name);
        //     //     // printf("G_choosedata.pname :%s\n", G_choosedata.Pname);
        //     // }
        //     // if (G_Choose == 2)
        //     // {
        //     //     memset(G_choosedata.name, 0, 128);
        //     //     strcat(G_choosedata.name, G_localnameset.local_info[G_localnameset.paga * 3 + 2].name);
        //     //     // printf("G_choosedata.name :%s\n", G_choosedata.name);
        //     //     memset(G_choosedata.Pname, 0, 128);
        //     //     sprintf(G_choosedata.Pname, "%s/%s", G_localnameset.relativepath, G_localnameset.local_info[G_localnameset.paga * 3 + 2].name);
        //     //     // printf("G_choosedata.pname :%s\n", G_choosedata.Pname);
        //     // }
        //     G_choosedata.num = 2;
        //     break;
        case 0x2000:
            // printf("0xFF01\n");
            utils_usb_fddir(G_UsbPath);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page usb", strlen("page usb"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            G_usbnameset.paga = 0;
            Usb_pthread_usbSend("usb");
            break;

        default:
            break;
        }
    }

    if (*cmd == 0X0B)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0500:
            if (G_usbstates == 0)
            {

                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page usb", strlen("page usb"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis usbno,1", strlen("vis usbno,1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "usb.usbno.pic=151", strlen("usb.usbno.pic=151"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "usb.path.txt=\"\"", strlen("usb.path.txt=\"\""), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {

                utils_usb_fddir(G_UsbPath);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page usb", strlen("page usb"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                G_usbnameset.paga = 0;
                Usb_pthread_usbSend("usb");
            }

            break;
        case 0x0600:
            // printf("0x0e01\n");
            utils_local_fddir(G_LocalPath);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page local", strlen("page local"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            G_localnameset.paga = 0;
            Usb_pthread_localSend("local");

            break;
        case 0x0700:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page print", strlen("page print"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;
        case 0x1F01:
            if (G_hisnameset.paga > 0)
            {
                G_hisnameset.paga--;
                Usb_pthread_hisSend("history");
            }

            break;
        case 0x2001:
            if (G_hisnameset.paga < (G_hisnameset.sum - 1) / 3)
            {
                G_hisnameset.paga++;
                Usb_pthread_hisSend("history");
            }
            break;
        case 0x2100:
            print_time_estimated_start(7);
            G_Picsend = 1;
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
            Websocket_pthread_client_send(Lo_send);
            usleep(100);
            Uart_pthread_cmddatasend(USBPHREAD, 0X00, 0X07, 1);
            break;
        case 0x2200:
            print_time_estimated_start(8);
            G_Picsend = 1;
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
            Websocket_pthread_client_send(Lo_send);
            usleep(100);
            Uart_pthread_cmddatasend(USBPHREAD, 0X00, 0X08, 1);
            break;
        case 0x2300:
            print_time_estimated_start(9);
            G_Picsend = 1;
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
            Websocket_pthread_client_send(Lo_send);
            usleep(100);
            Uart_pthread_cmddatasend(USBPHREAD, 0X00, 0X09, 1);
            break;
        case 0x2400:
            // G_choosedata.num = 0;
            if (G_choosedata_multi_his.G_choosedata[G_hisnameset.paga * 3 + 0] == 1)
            {
                G_choosedata_multi_his.sum--;
                G_choosedata_multi_his.G_choosedata[G_hisnameset.paga * 3 + 0] = 0;
            }
            else
            {
                G_choosedata_multi_his.sum++;
                G_choosedata_multi_his.G_choosedata[G_hisnameset.paga * 3 + 0] = 1;
            }
            Usb_pthread_hischooseSend("history");
            break;
        case 0x2500:
            // G_choosedata.num = 1;
            if (G_choosedata_multi_his.G_choosedata[G_hisnameset.paga * 3 + 1] == 1)
            {
                G_choosedata_multi_his.sum--;
                G_choosedata_multi_his.G_choosedata[G_hisnameset.paga * 3 + 1] = 0;
            }
            else
            {
                G_choosedata_multi_his.sum++;
                G_choosedata_multi_his.G_choosedata[G_hisnameset.paga * 3 + 1] = 1;
            }
            Usb_pthread_hischooseSend("history");
            break;
        case 0x2600:
            // G_choosedata.num = 2;
            if (G_choosedata_multi_his.G_choosedata[G_hisnameset.paga * 3 + 2] == 1)
            {
                G_choosedata_multi_his.sum--;
                G_choosedata_multi_his.G_choosedata[G_hisnameset.paga * 3 + 2] = 0;
            }
            else
            {
                G_choosedata_multi_his.sum++;
                G_choosedata_multi_his.G_choosedata[G_hisnameset.paga * 3 + 2] = 1;
            }
            Usb_pthread_hischooseSend("history");
            break;
        case 0x2700:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "pop2_num.val=17", strlen("pop2_num.val=17"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;
        case 0x2800:
            G_choosedata_multi_his.sum = 0;
            memset(G_choosedata_multi_his.G_choosedata, 0, 200);
            Usb_pthread_hisSend("history");
            break;
        case 0x2900:
            G_choosedata_multi_his.sum = 0;
            memset(G_choosedata_multi_his.G_choosedata, 0, 200);
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "h1.pic=250", strlen("h1.pic=250"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "h2.pic=250", strlen("h2.pic=250"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "h3.pic=250", strlen("h3.pic=250"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            Usb_pthread_hischooseSend("history");
            break;

        case 0x3101:
            if (G_hisnameset.paga > 0)
            {
                G_hisnameset.paga--;
                Usb_pthread_hischooseSend("history");
            }

            break;
        case 0x3201:
            if (G_hisnameset.paga < (G_hisnameset.sum - 1) / 3)
            {
                G_hisnameset.paga++;
                Usb_pthread_hischooseSend("history");
            }
            break;

        default:
            break;
        }
    }

    if (*cmd == 0x0C)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {

        case 0x0C01:
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":35356,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0101:
            G_webreadfd = 1;
            break;
        case 0x0201:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, " {\"id\":81164,\"method\":\"server.files.get_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"root\":\"gcodes\",\"path\":\"gcodes\",\"extended\":true}}");
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x0301:
            G_set_temp = 1;
            pthread_mutex_lock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "settem.t0.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder : (int)(G_printingdata.extruder * 1.8 + 32));
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);

            Utils_sendstring(G_Uartfd, "page settem", strlen("page settem"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "settem.pic=142", strlen("settem.pic=142"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0401:
            G_set_temp = 1;
            pthread_mutex_lock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "settem.t0.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater : (int)(G_printingdata.heater * 1.8 + 32));
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);

            Utils_sendstring(G_Uartfd, "page settem", strlen("page settem"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "settem.pic=141", strlen("settem.pic=141"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0801:
            // // test
            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "page polychrome", strlen("page polychrome"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);

            // memset(Lo_send, 0, 256);
            // strcat(Lo_send, "{\"id\":85322,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=LED VALUE=0\"}}");
            // Websocket_pthread_client_send(Lo_send);
            Utils_off_led();

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "led.pic=70", strlen("led.pic=70"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "led.pic2=70", strlen("led.pic2=70"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "printing.b1.pic=52", strlen("printing.b1.pic=52"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "printing.b1.pic2=52", strlen("printing.b1.pic2=52"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "standby.b1.pic=52", strlen("standby.b1.pic=52"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "standby.b1.pic2=52", strlen("standby.b1.pic2=52"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0901:

            // memset(Lo_send, 0, 256);
            // strcat(Lo_send, "{\"id\":85322,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=LED VALUE=1\"}}");
            // Websocket_pthread_client_send(Lo_send);
            Utils_on_led();

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "led.pic=69", strlen("led.pic=69"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "led.pic2=69", strlen("led.pic2=69"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "printing.b1.pic=53", strlen("printing.b1.pic=53"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "printing.b1.pic2=53", strlen("printing.b1.pic2=53"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "standby.b1.pic=53", strlen("standby.b1.pic=53"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "standby.b1.pic2=53", strlen("standby.b1.pic2=53"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;
        case 0x0E01:
            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":72116,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"FDM_TEST_ams.gcode\"}}");
            // Websocket_pthread_client_send(Lo_send);
            break;

        case 0x1B01:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "pop_num.val=38", strlen("pop_num.val=38"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x1B02:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x0D)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0101:
            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // Websocket_pthread_client_send(Lo_send);

            Websocket_pthread_client_send(G_info);

            G_webreadfd = 1;
            break;

        case 0x0201:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, " {\"id\":81164,\"method\":\"server.files.get_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"root\":\"gcodes\",\"path\":\"gcodes\",\"extended\":true}}");
            Websocket_pthread_client_send(Lo_send);
            break;
        default:
            break;
        }
    }

    if (*cmd == 0x0E)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0101:
            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // Websocket_pthread_client_send(Lo_send);

            Websocket_pthread_client_send(G_info);
            G_webreadfd = 1;
            break;

        case 0x0201:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":81164,\"method\":\"server.files.get_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"root\":\"gcodes\",\"path\":\"gcodes\",\"extended\":true}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0901:
            G_headmovedata = 1;

            // printf("xyz:%d,%d,%d\n", G_stepper.x, G_stepper.y, G_stepper.z);

            // if (G_stepper.x == 1 && G_stepper.y == 1)
            // {
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "manual.xy.pic=100", strlen("manual.xy.pic=100"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            // }
            // else
            // {
            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "manual.xy.pic=101", strlen("manual.xy.pic=101"), 0, TRUE);
            //     pthread_mutex_unlock(&G_UartMute);
            // }

            // if (G_stepper.z == 1)
            // {
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "manual.z.pic=98", strlen("manual.z.pic=98"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            // }
            // else
            // {
            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "manual.z.pic=99", strlen("manual.z.pic=99"), 0, TRUE);
            //     pthread_mutex_unlock(&G_UartMute);
            // }

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page manual", strlen("page manual"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0A00:
            if (G_AMSstate == 1)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page filament", strlen("page filament"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page monochrome", strlen("page monochrome"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":44286,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p28\"}}");
            // Websocket_pthread_client_send(Lo_send);
            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "pop_num.val=19", strlen("pop_num.val=19"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);

            // if (G_AMSstate == 1)
            // {
            //     G_AMSstate_states = 1;

            //     // memset(Lo_send, 0, 256);
            //     // sprintf(Lo_send, "{\"id\":44886,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 S1\"}}");
            //     // Websocket_pthread_client_send(Lo_send);
            //     usleep(500);
            //     // vis A4, 0 vis BA1, 0
            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "page filament", strlen("page filament"), 0, TRUE);
            //     pthread_mutex_unlock(&G_UartMute);
            //     if (G_AmsData.A1 == 1)
            //     {
            //         pthread_mutex_lock(&G_UartMute);
            //         Utils_sendstring(G_Uartfd, "vis A1,1", strlen("vis A1,1"), 0, TRUE);
            //         usleep(10);
            //         Utils_sendstring(G_Uartfd, "vis BA1,1", strlen("vis BA1,1"), 0, TRUE);
            //         pthread_mutex_unlock(&G_UartMute);
            //     }
            //     usleep(10);
            //     if (G_AmsData.A2 == 1)
            //     {
            //         pthread_mutex_lock(&G_UartMute);
            //         Utils_sendstring(G_Uartfd, "vis A2,1", strlen("vis A2,1"), 0, TRUE);
            //         usleep(10);
            //         Utils_sendstring(G_Uartfd, "vis BA2,1", strlen("vis BA2,1"), 0, TRUE);
            //         pthread_mutex_unlock(&G_UartMute);
            //     }
            //     usleep(10);
            //     if (G_AmsData.A3 == 1)
            //     {
            //         pthread_mutex_lock(&G_UartMute);
            //         Utils_sendstring(G_Uartfd, "vis A3,1", strlen("vis A3,1"), 0, TRUE);
            //         usleep(10);
            //         Utils_sendstring(G_Uartfd, "vis BA3,1", strlen("vis BA3,1"), 0, TRUE);
            //         pthread_mutex_unlock(&G_UartMute);
            //     }
            //     usleep(10);
            //     if (G_AmsData.A4 == 1)
            //     {
            //         pthread_mutex_lock(&G_UartMute);
            //         Utils_sendstring(G_Uartfd, "vis A4,1", strlen("vis A4,1"), 0, TRUE);
            //         usleep(10);
            //         Utils_sendstring(G_Uartfd, "vis BA4,1", strlen("vis BA4,1"), 0, TRUE);
            //         pthread_mutex_unlock(&G_UartMute);
            //     }
            //     if (G_AmsData.A4 == 1 || G_AmsData.A4 == 2 || G_AmsData.A4 == 3 || G_AmsData.A4 == 4)
            //     {
            //         pthread_mutex_lock(&G_UartMute);
            //         Utils_sendstring(G_Uartfd, "tip_stats.val=2", strlen("tip_stats.val=2"), 0, TRUE);
            //         pthread_mutex_unlock(&G_UartMute);
            //     }
            //     usleep(500);
            //     G_timedata.sec = 1;
            //     Uart_pthread_cmddatasend(TIME, 0X01, 0X02, 1);
            // }
            // if (G_AMSstate == 0)
            // {
            //     G_timedata.sec = 3;
            //     Uart_pthread_cmddatasend(TIME, 0X01, 0X03, 1);

            //     pthread_mutex_lock(&G_UartMute);

            //     Utils_sendstring(G_Uartfd, "page monochrome", strlen("page monochrome"), 0, TRUE);

            //     if (G_AmsData.adc == 1)
            //     {
            //         usleep(10);
            //         Utils_sendstring(G_Uartfd, "vis PT,1", strlen("vis PT,1"), 0, TRUE);
            //         usleep(10);
            //         Utils_sendstring(G_Uartfd, "vis X,1", strlen("vis X,1"), 0, TRUE);
            //         usleep(10);
            //         Utils_sendstring(G_Uartfd, "tip_stats.val=2", strlen("tip_stats.val=2"), 0, TRUE);
            //     }
            //     else
            //     {
            //         usleep(10);
            //         Utils_sendstring(G_Uartfd, "vis PT,0", strlen("vis PT,0"), 0, TRUE);
            //         usleep(10);
            //         Utils_sendstring(G_Uartfd, "vis X,1", strlen("vis X,1"), 0, TRUE);
            //         usleep(10);
            //         Utils_sendstring(G_Uartfd, "tip_stats.val=1", strlen("tip_stats.val=1"), 0, TRUE);
            //     }

            //     pthread_mutex_unlock(&G_UartMute);
            // }

            break;

        case 0x1000:

            pthread_mutex_lock(&G_UartMute);

            printf("fan %d \n", G_printingdata.speed);
            printf("fan assist_speed %d \n", G_printingdata.assist_speed);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "setsp.sp.val=%d", G_printingdata.speed);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "setsp.spdata.txt=\"%d%%\"", G_printingdata.speed);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "setsp.sp1.val=%d", G_printingdata.assist_speed);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "setsp.spdata1.txt=\"%d%%\"", G_printingdata.assist_speed);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page setsp", strlen("page setsp"), 0, TRUE);
            usleep(10);

            pthread_mutex_unlock(&G_UartMute);

            if (G_chamber_fan_data.temp_actual > -20)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "vis c_fan,1", strlen("vis c_fan,1"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

        default:
            break;
        }
    }

    if (*cmd == 0X0F)
    {
        // printf("parse_cmd printf0x0f);:");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0101:
            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // Websocket_pthread_client_send(Lo_send);
            Websocket_pthread_client_send(G_info);
            G_webreadfd = 1;
            break;

        case 0x0201:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, " {\"id\":81164,\"method\":\"server.files.get_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"root\":\"gcodes\",\"path\":\"gcodes\",\"extended\":true}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0901:
            // printf("0x0901\n");
            select_wifi_networks();
            usleep(100000);
            Uart_pthread_cmddatasend(WIFIPHREAD, 0X00, 0X02, 1);

            break;

        case 0x1200:
            // printf("0x0901\n");

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page language", strlen("page language"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0C00:

            pthread_mutex_lock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "system.time.txt=\"%d min\"", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "system.sys_data.val=0", strlen("system.sys_data.val=0"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page system", strlen("page system"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            break;
        case 0x1D00:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "connapp.sn.txt=\"%s\"", G_app_data.sn);
            pthread_mutex_lock(&G_UartMute);
            printf("Lo_send:%s\n", Lo_send);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "connapp.sucode.txt=\"%s\"", G_app_data.supplierCode);
            pthread_mutex_lock(&G_UartMute);
            printf("Lo_send:%s\n", Lo_send);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            if (utils_get_local_ip() == NULL)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=34", strlen("pop_num.val=34"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else if (G_app_data.state == 0)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=33", strlen("pop_num.val=33"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page connapp", strlen("page connapp"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                G_app_data.ui_state = 1;
            }

            break;
        case 0x1D01:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page connapp", strlen("page connapp"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            G_app_data.ui_state = 1;

            break;
        case 0x1D02:

            send_json_response(G_app_client_fd, "unbind", NULL, NULL);

            G_app_data.state = 0;

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "G_appconnect=0", strlen("G_appconnect=0"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            usleep(10);
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page connapp", strlen("page connapp"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;
            // case 0x0E00:

            //     // pthread_mutex_lock(&G_UartMute);
            //     // if (G_herdware_data.Auto == 1)
            //     // {
            //     //     Utils_sendstring(G_Uartfd, "vis auto_pic,1", strlen("vis auto_pic,1"), 0, TRUE);
            //     // }
            //     // if (G_herdware_data.Reson == 1)
            //     // {
            //     //     Utils_sendstring(G_Uartfd, "vis res_pic,1", strlen("vis res_pic,1"), 0, TRUE);
            //     // }
            //     // if (G_herdware_data.Temp == 1)
            //     // {
            //     //     Utils_sendstring(G_Uartfd, "vis tem_pic,1", strlen("vis tem_pic,1"), 0, TRUE);
            //     // }
            //     // pthread_mutex_unlock(&G_UartMute);

            //     break;

        case 0x0500:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            usleep(10);
            pthread_mutex_unlock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "%s/phrozen_dev", G_UsbPath);
            printf("\n%s\n", Lo_send);
            //   // 更新配置文件
            //     utils_UsbUpdateCFG(Lo_send);

            if (utils_FindVersionUpdate(Lo_send) == 1)
            {
                if (G_printingdata.free_ram < 0.2)
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "popup1.pop_num.val=25", strlen("popup1.pop_num.val=25"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else
                {

                    // 更新配置文件
                    utils_UsbUpdateCFG(Lo_send);

                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                    // Utils_sendstring(G_Uartfd, "p0.pic=63", strlen("p0.pic=63"), 0, TRUE);
                    Utils_sendstring(G_Uartfd, "pop2_num.val=1", strlen("pop2_num.val=1"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
            }
            else
            {

                // // 更新配置文件
                // utils_UsbUpdateCFG(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=2", strlen("pop_num.val=2"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            break;

        default:
            break;
        }
    }

    if (*cmd == 0x10)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0101:
            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // Websocket_pthread_client_send(Lo_send);
            Websocket_pthread_client_send(G_info);
            G_webreadfd = 1;
            break;

        case 0x0201:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, " {\"id\":81164,\"method\":\"server.files.get_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"root\":\"gcodes\",\"path\":\"gcodes\",\"extended\":true}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0E01:
            G_printingdata.out++;
            if (G_printingdata.out > 3)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page printing", strlen("page printing"), 0, TRUE);
                G_webreadfd = 3;

                if (G_Picsates == 1)
                {
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "vis exp0,1");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                }

                pthread_mutex_unlock(&G_UartMute);
                G_printingdata.out = 0;
            }

            break;

        case 0x0B01:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":25419,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"prz_version\"}}");
            Websocket_pthread_client_send(Lo_send);

#if MAIN_VERSION == MKS_VERSION
            extract_version_from_file("/home/mks/printer_data/config/printer_gcode_macro.cfg");
            extract_version_from_file("/home/mks/printer_data/config/printer.cfg");
#else
            extract_version_from_file("/home/prz/printer_data/config/printer_gcode_macro.cfg");
            extract_version_from_file("/home/prz/printer_data/config/printer.cfg");
#endif

            printf("printer_gcode_macro_version: %s\n", printer_gcode_macro_version);
            printf("printer_version: %s\n", printer_version);
            main_version();
            break;

            // case 0x0E01:

            //     break;
        case 0x0F00:
            if (G_usbstates == 0)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "popup1.pop_num.val=15", strlen("popup1.pop_num.val=15"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&G_UartMute);

                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, " cp /home/mks/printer_data/logs/klippy.log %s", G_UsbPath);
                // system(Lo_send);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "%s/klippy.log", G_UsbPath);

#if MAIN_VERSION == MKS_VERSION
                copyFile("/home/mks/printer_data/logs/klippy.log", Lo_send);
#else
                copyFile("/home/prz/printer_data/logs/klippy.log", Lo_send);
#endif

                /* Full diagnostics bundle for support: <usb>/phrozen_diag_<time>/ */
                diag_export_to_usb(G_UsbPath);

                sleep(2);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "popup1.pop_num.val=16", strlen("popup1.pop_num.val=16"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&G_UartMute);
            }
            break;

        default:
            break;
        }
    }

    if (*cmd == 0X11)
    {
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {

        case 0x0A01:
            // clean_plr_data();

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            Websocket_pthread_client_send(G_info);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
            Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
            Websocket_pthread_client_send(Lo_send);

            G_webreadfd = 1;
            sleep(1);
            clean_plr_data();
            break;

        default:
            break;
        }
    }

    if (*cmd == 0X12)
    {

        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
            // 65 12 01 01 FF FF FF 00 00 00

        case 0x0101:
            if ((G_wifinameset.paga * 3) < G_wifinameset.sum)
            {

                if (G_wifinameset.wifi_info[G_wifinameset.paga * 3].is_open == 1)
                {

                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);

                    if (WifiManage_connect_open_wifi(G_wifinameset.paga * 3) != 0)
                    {

                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                        sleep(1);
                        Lo_num = 0;
                        while (utils_get_local_ip() == NULL)
                        {
                            sleep(2); // 获取ip
                            Lo_num++;
                            if (Lo_num == 15)
                            {
                                break;
                            }
                        }

                        if (Lo_num < 15)
                        {

                            WifiManage_pthread_movewifi(G_wifinameset.paga * 3);

                            G_Wifi_Refresh = 1;

                            pthread_mutex_lock(&G_UartMute);
                            Utils_sendstring(G_Uartfd, "page setwifi", strlen("page setwifi"), 0, TRUE);
                            Utils_sendstring(G_Uartfd, "setwifi.pwifi.pic=11", strlen("setwifi.pwifi.pic=11"), 0, TRUE);
                            pthread_mutex_unlock(&G_UartMute);

                            utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                            G_wifinameset.paga = 0;

                            WifiManage_pthread_wifiSend("setwifi");
                        }
                        else
                        {
                            pthread_mutex_lock(&G_UartMute);
                            Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                            Utils_sendstring(G_Uartfd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                            pthread_mutex_unlock(&G_UartMute);
                        }
                    }
                }
                else
                {
                    G_keyboard = 0x05;
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page homekey", strlen("page homekey"), 0, TRUE);
                    Utils_sendstring(G_Uartfd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                    Utils_sendstring(G_Uartfd, "vis p1,1", strlen("vis p1,1"), 0, TRUE);

                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "t1.txt=\"");
                    strcat(Lo_send, G_wifinameset.wifi_info[G_wifinameset.paga * 3].name);
                    strcat(Lo_send, "\"");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    pthread_mutex_unlock(&G_UartMute);
                }
            }

            break;
        case 0x0201:
            if ((G_wifinameset.paga * 3 + 1) < G_wifinameset.sum)
            {

                if (G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].is_open == 1)
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);

                    if (WifiManage_connect_open_wifi(G_wifinameset.paga * 3 + 1) != 0)
                    {

                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                        sleep(1);
                        Lo_num = 0;
                        while (utils_get_local_ip() == NULL)
                        {
                            sleep(2); // 获取ip
                            Lo_num++;
                            if (Lo_num == 15)
                            {
                                break;
                            }
                        }

                        if (Lo_num < 15)
                        {

                            WifiManage_pthread_movewifi(G_wifinameset.paga * 3 + 1);

                            G_Wifi_Refresh = 1;

                            pthread_mutex_lock(&G_UartMute);
                            Utils_sendstring(G_Uartfd, "page setwifi", strlen("page setwifi"), 0, TRUE);
                            Utils_sendstring(G_Uartfd, "setwifi.pwifi.pic=11", strlen("setwifi.pwifi.pic=11"), 0, TRUE);
                            pthread_mutex_unlock(&G_UartMute);

                            utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                            G_wifinameset.paga = 0;

                            WifiManage_pthread_wifiSend("setwifi");
                        }
                        else
                        {
                            pthread_mutex_lock(&G_UartMute);
                            Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                            Utils_sendstring(G_Uartfd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                            pthread_mutex_unlock(&G_UartMute);
                        }
                    }
                }
                else
                {

                    G_keyboard = 0x06;
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page homekey", strlen("page homekey"), 0, TRUE);
                    Utils_sendstring(G_Uartfd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                    Utils_sendstring(G_Uartfd, "vis p1,1", strlen("vis p1,1"), 0, TRUE);

                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "t1.txt=\"");
                    strcat(Lo_send, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].name);
                    strcat(Lo_send, "\"");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    pthread_mutex_unlock(&G_UartMute);
                }
            }

            break;
        case 0x0301:
            if ((G_wifinameset.paga * 3 + 2) < G_wifinameset.sum)
            {

                if (G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].is_open == 1)
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);

                    if (WifiManage_connect_open_wifi(G_wifinameset.paga * 3 + 2) != 0)
                    {

                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                        sleep(1);
                        Lo_num = 0;
                        while (utils_get_local_ip() == NULL)
                        {
                            sleep(2); // 获取ip
                            Lo_num++;
                            if (Lo_num == 15)
                            {
                                break;
                            }
                        }

                        if (Lo_num < 15)
                        {

                            WifiManage_pthread_movewifi(G_wifinameset.paga * 3 + 2);

                            G_Wifi_Refresh = 1;

                            pthread_mutex_lock(&G_UartMute);
                            Utils_sendstring(G_Uartfd, "page setwifi", strlen("page setwifi"), 0, TRUE);
                            Utils_sendstring(G_Uartfd, "setwifi.pwifi.pic=11", strlen("setwifi.pwifi.pic=11"), 0, TRUE);
                            pthread_mutex_unlock(&G_UartMute);

                            utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                            G_wifinameset.paga = 0;

                            WifiManage_pthread_wifiSend("setwifi");
                        }
                        else
                        {
                            pthread_mutex_lock(&G_UartMute);
                            Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                            Utils_sendstring(G_Uartfd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                            pthread_mutex_unlock(&G_UartMute);
                        }
                    }
                }
                else
                {
                    G_keyboard = 0x07;
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page homekey", strlen("page homekey"), 0, TRUE);
                    Utils_sendstring(G_Uartfd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                    Utils_sendstring(G_Uartfd, "vis p1,1", strlen("vis p1,1"), 0, TRUE);

                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "t1.txt=\"");
                    strcat(Lo_send, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].name);
                    strcat(Lo_send, "\"");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    pthread_mutex_unlock(&G_UartMute);
                }
            }

            break;

        case 0x0A01:
            if (G_wifinameset.paga > 0)
            {
                G_wifinameset.paga--;
                WifiManage_pthread_wifiSend("setwifi");
            }

            break;
        case 0x0B01:
            if (G_wifinameset.paga < (G_wifinameset.sum - 1) / 3)
            {
                G_wifinameset.paga++;
                WifiManage_pthread_wifiSend("setwifi");
            }
            break;
        case 0x0C01:
            select_wifi_networks();
            usleep(100000);
            G_Wifi_Refresh = 1;
            WifiManage_pthread_wifi();
            G_wifinameset.paga = 0;
            WifiManage_pthread_wifiSend("setwifi");

            break;

        case 0x1201:

            WifiManage_pthread_close_wifi();
            G_wifinameset.paga = 0;

            WifiManage_pthread_wifiSend("setwifi");
            usleep(100);
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "setwifi.ip.txt=\"IP:127.0.0.1\"", strlen("setwifi.ip.txt=\"IP:127.0.0.1\""), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "setwifi.wifi1pic.pic=84", strlen("setwifi.wifi1pic.pic=84"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "setwifi.wifi1.pic=76", strlen("setwifi.wifi1.pic=76"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "setwifi.wifi1st.pic=81", strlen("setwifi.wifi1st.pic=81"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            break;

        default:
            break;
        }
    }

    // 键盘65 14 04 00 FF FF FF 01 ....
    // 65 14 04 00 FF FF FF 01 70 00

    if (*cmd == 0X14)
    {

        memset(Lo_send, 0, 256);
        int i;
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0400:
            // printf("0x0400\n");
            cmd++;
            cmd++;
            cmd++; // aa

            if (G_keyboard == 0x05) // 键盘wifi密码
            {
                // printf("0x05\n");
                cmd++;

                G_wifinameset.wifi_info[G_wifinameset.paga * 3].passlength = 0;
                for (i = 0; i < 32; i++)
                {
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3].password[i] = *cmd;
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3].passlength++;
                    cmd++;
                }

                /////////////////////
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page wificon", strlen("page wificon"), 0, TRUE);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "wificon.t1.txt=\"");
                strcat(Lo_send, G_wifinameset.wifi_info[G_wifinameset.paga * 3].name);
                strcat(Lo_send, "\"");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                // Utils_sendstring(G_Uartfd, "page setwifi", strlen("page setwifi"), 0, TRUE);

                // memset(Lo_send, 0, 256);
                // strcat(Lo_send, "setwifi.t1.txt=\"");
                // strcat(Lo_send, G_wifinameset.wifi_info[G_wifinameset.paga * 3].name);
                // strcat(Lo_send, "\"");
                // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                // Utils_sendstring(G_Uartfd, "setwifi.p2.y=0", strlen("setwifi.p2.y=0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "setwifi.t1.y=25", strlen("setwifi.t1.y=25"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "setwifi.p1.y=75", strlen("setwifi.p1.y=75"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "setwifi.p0.y=132", strlen("setwifi.p0.y=132"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "setwifi.gm0.y=230", strlen("setwifi.gm0.y=230"), 0, TRUE);

                // printf("11111111111111111\n");
                // printf("%s\n", Lo_send);

                pthread_mutex_unlock(&G_UartMute);

                if (WifiManage_pthread_add_wifi(G_wifinameset.paga * 3) != 0) // WifiManage_connect_open_wifi  //WifiManage_pthread_add_wifi
                {
                    // if (utils_get_local_ip() == NULL)
                    // {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    Utils_sendstring(G_Uartfd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                    // }
                }
                else
                {
                    sleep(1);
                    Lo_num = 0;
                    while (utils_get_local_ip() == NULL)
                    {
                        sleep(2); // 获取ip
                        Lo_num++;
                        if (Lo_num == 15)
                        {
                            break;
                        }
                    }

                    if (Lo_num < 15)
                    {

                        WifiManage_pthread_movewifi(G_wifinameset.paga * 3);

                        G_Wifi_Refresh = 1;

                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page setwifi", strlen("page setwifi"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "setwifi.pwifi.pic=11", strlen("setwifi.pwifi.pic=11"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);

                        utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                        G_wifinameset.paga = 0;

                        WifiManage_pthread_wifiSend("setwifi");
                    }
                    else
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                }

                G_keyboard = 0x00;
            }
            if (G_keyboard == 0x06) // 键盘wifi密码
            {
                // printf("0x06\n");
                cmd++;

                G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].passlength = 0;
                for (i = 0; i < 32; i++)
                {
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].password[i] = *cmd;
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].passlength++;
                    cmd++;
                }

                /////////////////////
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page wificon", strlen("page wificon"), 0, TRUE);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "wificon.t1.txt=\"");
                strcat(Lo_send, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].name);
                strcat(Lo_send, "\"");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                // printf("11111111111111111\n");
                // printf("%s\n", Lo_send);

                pthread_mutex_unlock(&G_UartMute);

                if (WifiManage_pthread_add_wifi(G_wifinameset.paga * 3 + 1) != 0)
                {
                    // if (utils_get_local_ip() == NULL)
                    // {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    Utils_sendstring(G_Uartfd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                    // }
                }
                else
                {
                    sleep(1);
                    Lo_num = 0;
                    while (utils_get_local_ip() == NULL)
                    {
                        sleep(2); // 获取ip
                        Lo_num++;
                        if (Lo_num == 15)
                        {
                            break;
                        }
                    }

                    if (Lo_num < 15)
                    {

                        WifiManage_pthread_movewifi(G_wifinameset.paga * 3 + 1);

                        G_Wifi_Refresh = 1;

                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page setwifi", strlen("page setwifi"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "setwifi.pwifi.pic=11", strlen("setwifi.pwifi.pic=11"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);

                        utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                        G_wifinameset.paga = 0;

                        WifiManage_pthread_wifiSend("setwifi");
                    }
                    else
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                }

                G_keyboard = 0x00;
            }
            if (G_keyboard == 0x07) // 键盘wifi密码
            {
                // printf("0x07\n");
                cmd++;

                G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].passlength = 0;
                for (i = 0; i < 32; i++)
                {

                    G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].password[i] = *cmd;
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].passlength++;
                    cmd++;
                }
                // printf("\n");
                /////////////////////
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page wificon", strlen("page wificon"), 0, TRUE);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "wificon.t1.txt=\"");
                strcat(Lo_send, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].name);
                strcat(Lo_send, "\"");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                // printf("11111111111111111\n");
                // printf("%s\n", Lo_send);

                pthread_mutex_unlock(&G_UartMute);

                if (WifiManage_pthread_add_wifi(G_wifinameset.paga * 3 + 2) != 0)
                {
                    // if (utils_get_local_ip() == NULL)
                    //{
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    Utils_sendstring(G_Uartfd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                    //}
                }
                else
                {
                    sleep(1);
                    Lo_num = 0;
                    while (utils_get_local_ip() == NULL)
                    {
                        sleep(2); // 获取ip
                        Lo_num++;
                        if (Lo_num == 15)
                        {
                            break;
                        }
                    }

                    if (Lo_num < 15)
                    {

                        WifiManage_pthread_movewifi(G_wifinameset.paga * 3 + 2);

                        G_Wifi_Refresh = 1;

                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page setwifi", strlen("page setwifi"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "setwifi.pwifi.pic=11", strlen("setwifi.pwifi.pic=11"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);

                        utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                        G_wifinameset.paga = 0;

                        WifiManage_pthread_wifiSend("setwifi");
                    }
                    else
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                        Utils_sendstring(G_Uartfd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                }

                G_keyboard = 0x00;
            }

            if (G_keyboard == 0x08) //
            {
                // printf("0x07\n");
                cmd++;

                for (i = 0; i < 32; i++)
                {
                    G_MachineName[i] = *cmd;
                    cmd++;
                }
                // printf("\n");

                main_Systemsave();

                utils_Global_Control(G_MachineName, strlen(G_MachineName), 2, 2); // 更新所有页面的机台名字

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "system.sys_data.val=0", strlen("system.sys_data.val=0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "page system", strlen("page system"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                G_keyboard = 0x00;
            }

            break;

        case 0x2401:

            if (G_keyboard == 0x05 || G_keyboard == 0x06 || G_keyboard == 0x07)
            {
                G_Wifi_Refresh = 1;

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page setwifi", strlen("page setwifi"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                Uart_pthread_cmddatasend(WIFIPHREAD, 0X00, 0X02, 1);
            }
            if (G_keyboard == 0x08)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "system.sys_data.val=0", strlen("system.sys_data.val=0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "page system", strlen("page system"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x16)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0401:
            if (G_usbnameset.paga > 0)
            {
                G_usbnameset.paga--;
                Usb_pthread_usbSend("usb");
            }

            break;
        case 0x0501:
            if (G_usbnameset.paga < (G_usbnameset.sum - 1) / 3)
            {
                G_usbnameset.paga++;
                Usb_pthread_usbSend("usb");
            }
            break;
        case 0x0600:
            print_time_estimated_start(1);
            G_Picsend = 1;
            Uart_pthread_cmddatasend(USBPHREAD, 0X00, 0X01, 1);
            break;
        case 0x0700:
            print_time_estimated_start(2);
            G_Picsend = 1;
            Uart_pthread_cmddatasend(USBPHREAD, 0X00, 0X02, 1);
            break;
        case 0x0800:
            print_time_estimated_start(3);
            G_Picsend = 1;
            Uart_pthread_cmddatasend(USBPHREAD, 0X00, 0X03, 1);
            break;

        case 0x1700:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page history", strlen("page history"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            G_hisnameset.paga = 0;
            Usb_pthread_hisSend("history");

            break;
        case 0x1800:
            G_Choose = 1;

            G_choosedata_multi_usb.sum = 0;
            memset(G_choosedata_multi_usb.G_choosedata, 0, 200);

            pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "choose.chpic.pic=245", strlen("choose.chpic.pic=245"), 0, TRUE);
            // usleep(10);
            Utils_sendstring(G_Uartfd, "G_usb_local=0", strlen("G_usb_local=0"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page choose", strlen("page choose"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            Usb_pthread_usbchooseSend("choose");

            break;

        case 0xA301:
            utils_local_fddir(G_LocalPath);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page local", strlen("page local"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            G_localnameset.paga = 0;
            Usb_pthread_localSend("local");
            break;

        default:
            break;
        }
    }

    if (*cmd == 0x17)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0A01:

            if (G_Mode == 0)
            {

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page usb", strlen("page usb"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                Usb_pthread_usbSend("usb");
            }
            else if (G_Mode == 1)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page local", strlen("page local"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                Usb_pthread_localSend("local");
            }
            else if (G_Mode == 2)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page history", strlen("page history"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                Usb_pthread_hisSend("history");
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x0B01:

            // if (G_active_dev_id == 1 && G_AMSstate == 1)
            // {
            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "popup1.pop_num.val=22", strlen("popup1.pop_num.val=22"), 0, TRUE);
            //     usleep(10);
            //     pthread_mutex_unlock(&G_UartMute);
            // }
            // else
            // {

            // if (G_printplan_states == 1 || G_printplan_states == 2 || G_printplan_states == 3)
            // {
            //     G_usb_copy_local = 1;
            // }

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"TP_OUT\"}}");
            Websocket_pthread_client_send(Lo_send);
            sleep(1);
            // memset(Lo_send, 0, 256);
            // strcat(Lo_send, "{\"id\":38848,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            // Websocket_pthread_client_send(Lo_send);

            G_printingdata.G_waittime_state = 0;

            Uart_pthread_cmddatasend(WEBSOCKET, 0X00, 0X03, 1);
            // }

            break;
        case 0x0C01:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "printplan.xz.pic=169", strlen("printplan.xz.pic=169"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_BM0\"}}");
            Websocket_pthread_client_send(Lo_send);

            // memset(Lo_send, 0, 256);
            // strcat(Lo_send, "{\"id\":49787,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR \\n    BED_MESH_PROFILE LOAD=phrozen\"}}");
            // Websocket_pthread_client_send(Lo_send);

            G_Bedmesh = 0;

            break;
        case 0x0C02:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "printplan.xz.pic=168", strlen("printplan.xz.pic=168"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_BM1\"}}");
            Websocket_pthread_client_send(Lo_send);

            G_Bedmesh = 1;

            break;

        case 0x1A01:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "printplan.au.pic=169", strlen("printplan.au.pic=169"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            colorSet.Auto_Replace_state = 0;
            writeToJsonFile();
            usleep(10);

            break;
        case 0x1A02:
            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "printplan.au.pic=168", strlen("printplan.au.pic=168"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);

            // colorSet.Auto_Replace_state = 1;
            // writeToJsonFile();
            // usleep(10);
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "pop2_num.val=24", strlen("pop2_num.val=24"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x18)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {

        case 0x0F01:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "pop2_num.val=3", strlen("pop2_num.val=3"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;
        case 0x1002:

            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "printing.t1.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_data : G_printingdata.extruder_FahData);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "printing.t2.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater_data : G_printingdata.heater_FahData);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "printing.t3.txt=\"%d\"", G_printingdata.max_velocity);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "printing.t4.txt=\"%d\"", G_printingdata.speed);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "printing.t0.txt=\"%d\"", G_printingdata.schedule);
            // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            // usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "printing.num1.pic=%d", G_printingdata.schedule / 10 + 300);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "printing.num2.pic=%d", (G_printingdata.schedule % 10 + 300));
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "printing.j0.val=%d", G_printingdata.schedule);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page printing", strlen("page printing"), 0, TRUE);

            if (G_Picsates == 1)
            {
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "vis exp0,1");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);
            }

            pthread_mutex_unlock(&G_UartMute);

            break;
        case 0x1003:
            clean_plr_data();

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":64577,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_CANCEL\"}}");
            Websocket_pthread_client_send(Lo_send);

            if (G_AMSstate == 1)
            {
                G_print_cancel_states = 1;
                G_print_cancel = 0; // 取消时间
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                G_webreadfd = 1;
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                sleep(3);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                G_webreadfd = 1;
                sleep(1);
                clean_plr_data();
            }

            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\": null,\"fan\": null,\"toolhead\": null}}}");
            // Websocket_pthread_client_send(Lo_send);
            Websocket_pthread_client_send(G_info);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
            Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
            Websocket_pthread_client_send(Lo_send);

            break;
        case 0x1006:
            if (G_popupdata.id == 1002)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                G_webreadfd = 1;
                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                // Websocket_pthread_client_send(Lo_send);
                Websocket_pthread_client_send(G_info);
            }

            break;

        case 0x1201:
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":62577,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_PAUSE\"}}");
            Websocket_pthread_client_send(Lo_send);
            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "b2.pic=102", strlen("b2.pic=102"), 0, TRUE);
            // // G_Suspend = 1;
            // pthread_mutex_unlock(&G_UartMute);
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            G_print_pause_states = 1;
            G_print_pause = 10;

            if (G_AMSstate == 1)
            {
                G_print_pause = 0; // 暂停时间
            }

            break;

        case 0x1202:
            // G_Suspend = 0;
            // G_Resume = 1;
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":62580,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x1501:
            // memset(Lo_send, 0, 256);
            // strcat(Lo_send, "{\"id\":85322,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=LED VALUE=1\"}}");
            // Websocket_pthread_client_send(Lo_send);

            Utils_on_led();

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "led.pic=69", strlen("led.pic=69"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "led.pic2=69", strlen("led.pic2=69"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "printing.b1.pic=53", strlen("printing.b1.pic=53"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "printing.b1.pic2=53", strlen("printing.b1.pic2=53"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "standby.b1.pic=53", strlen("standby.b1.pic=53"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "standby.b1.pic2=53", strlen("standby.b1.pic2=53"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x1502:
            // memset(Lo_send, 0, 256);
            // strcat(Lo_send, "{\"id\":85392,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=LED VALUE=0\"}}");
            // Websocket_pthread_client_send(Lo_send);

            Utils_off_led();

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "led.pic=70", strlen("led.pic=70"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "led.pic2=70", strlen("led.pic2=70"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "printing.b1.pic=52", strlen("printing.b1.pic=52"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "printing.b1.pic2=52", strlen("printing.b1.pic2=52"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "standby.b1.pic=52", strlen("standby.b1.pic=52"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "standby.b1.pic2=52", strlen("standby.b1.pic2=52"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x1503:

            pthread_mutex_lock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "standby.n0.pic=%d", (G_printingdata.schedule / 10) + 172);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "standby.n1.pic=%d", (G_printingdata.schedule % 10) + 172);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page standby", strlen("page standby"), 0, TRUE);
            usleep(10);

            if (G_Picsates == 1)
            {
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "vis exp0,1");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);
            }

            pthread_mutex_unlock(&G_UartMute);

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x19)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0601:

            if (G_First_print == 1)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "F.x=0", strlen("F.x=0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "f_p.x=84", strlen("f_p.x=84"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "f_t.x=305", strlen("f_t.x=305"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "f_b.x=270", strlen("f_b.x=270"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // Websocket_pthread_client_send(Lo_send);
            Websocket_pthread_client_send(G_info);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
            Websocket_pthread_client_send(Lo_send);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
            Websocket_pthread_client_send(Lo_send);

            G_webreadfd = 1;

            break;
        default:
            break;
        }
    }

    if (*cmd == 0x1A)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0101:
            G_headmovedata = 0; // 0表示0.1
            // printf("G_headmovedata:%d\n", G_headmovedata);
            break;
        case 0x0201:
            G_headmovedata = 1;
            // printf("G_headmovedata:%d\n", G_headmovedata);

            break;
        case 0x0301:
            G_headmovedata = 10;
            // printf("G_headmovedata:%d\n", G_headmovedata);

            break;
        case 0x1601:
            G_headmovedata = 50;
            // printf("G_headmovedata:%d\n", G_headmovedata);

            break;

        case 0x0901:
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":87295,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_GCODE_VARIABLE MACRO=PRZ_PRINTING_START VARIABLE=printing_start VALUE=0\"}}");
            Websocket_pthread_client_send(Lo_send);

            memset(Lo_send, 0, 256);
            // strcat(Lo_send, "{\"id\":26221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G90\\n    G28 Y0\\n    G1 Y10 F1200\\n    G4 P2000\\n    G28 X0\\n    G1 X10 F1200\"}}");
            strcat(Lo_send, "{\"id\":26221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x0A01:

            memset(Lo_send, 0, 256);
            if (G_headmovedata == 0)
            {
                sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 y0.1 F6000\\n      G90\"}}");
            }
            else
            {
                sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 y%d F6000\\n      G90\"}}", G_headmovedata);
            }

            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x0B01:

            memset(Lo_send, 0, 256);
            if (G_headmovedata == 0)
            {
                sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 x-0.1 F6000\\n      G90\"}}");
            }
            else
            {
                sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 x-%d F6000\\n      G90\"}}", G_headmovedata);
            }
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x0C01:
            memset(Lo_send, 0, 256);
            if (G_headmovedata == 0)
            {
                sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 x0.1 F6000\\n      G90\"}}");
            }
            else
            {
                sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 x%d F6000\\n      G90\"}}", G_headmovedata);
            }
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x1201:

            memset(Lo_send, 0, 256);
            if (G_headmovedata == 0)
            {
                sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 y-0.1 F6000\\n      G90\"}}");
            }
            else
            {
                sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 y-%d F6000\\n      G90\"}}", G_headmovedata);
            }
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x0E01:

            memset(Lo_send, 0, 256);
            if (G_headmovedata == 0)
            {
                sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 z0.1 F600\\n      G90\"}}");
            }
            else
            {
                sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 z%d F600\\n      G90\"}}", G_headmovedata);
            }
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x0F01:
            if (G_stepper.x == 0 || G_stepper.y == 0)
            {
                memset(Lo_send, 0, 256);
                // strcat(Lo_send, "{\"id\":26221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G90\\n    G28 Y0\\n    G1 Y10 F1200\\n    G4 P2000\\n    G28 X0\\n    G1 X10 F1200\"}}");
                strcat(Lo_send, "{\"id\":26221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
                Websocket_pthread_client_send(Lo_send);
                // usleep(10);
                // memset(Lo_send, 0, 256);
                // strcat(Lo_send, "{\"id\":54119,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28 Z\"}}");
                // Websocket_pthread_client_send(Lo_send);
            }
            else
            {
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "{\"id\":26221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PGZ\"}}");
                Websocket_pthread_client_send(Lo_send);
            }

            break;

        case 0x1001:

            memset(Lo_send, 0, 256);
            if (G_headmovedata == 0)
            {
                sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 z-0.1 F600\\n      G90\"}}");
            }
            else
            {
                sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 z-%d F600\\n      G90\"}}", G_headmovedata);
            }
            Websocket_pthread_client_send(Lo_send);

            break;

        // case 0xA301:

        //     G_printingdata.out++;
        //     if (G_printingdata.out > 3)
        //     {
        //         memset(Lo_send, 0, 256);
        //         sprintf(Lo_send, "{\"id\":82875,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
        //         Websocket_pthread_client_send(Lo_send);
        //         G_printingdata.out = 0;
        //     }

        //     break;
        case 0x1F01:

            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);

            // G_webreadfd = 2;
            // sleep(1);

            // memset(Lo_send, 0, 256);
            // strcat(Lo_send, "{\"id\":25221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M112\"}}");
            // Websocket_pthread_client_send(Lo_send);

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":25221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            Websocket_pthread_client_send(Lo_send);

            // printf("M112\n");
            // G_state = -2;

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x1B)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0101:
            break;

        case 0x0501:
            printf("G_printingdata.total_ram :%lf   %lf\n", G_printingdata.total_ram, G_printingdata.used_ram);
            if ((G_printingdata.total_ram - G_printingdata.used_ram) > 0.1)
            {
                // system("rm /home/mks/printer_data/config/printer-20*_*.cfg");
                // usleep(5000);

                G_calibration = 4;

                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "auto_num.val=1", strlen("auto_num.val=1"), 0, TRUE);
                // Utils_sendstring(G_Uartfd, "auto.p0.pic=21", strlen("auto.p0.pic=21"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis t0,1", strlen("vis t0,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "tm0.en=1", strlen("tm0.en=1"), 0, TRUE);
                usleep(10);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "auto.t0.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_data : (int)(G_printingdata.extruder_data * 1.8 + 32));
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "auto.t1.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater_data : (int)(G_printingdata.heater_data * 1.8 + 32));
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                memset(Lo_send, 0, 256);
                strcat(Lo_send, "{\"id\":34129,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
                Websocket_pthread_client_send(Lo_send);
                sleep(3);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "{\"id\":54229,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G29\"}}");
                Websocket_pthread_client_send(Lo_send);

                G_webreadfd = 9;

                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=17", strlen("pop_num.val=17"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;
        case 0x0601:
            printf("G_printingdata.total_ram :%lf   %lf\n", G_printingdata.total_ram, G_printingdata.used_ram);
            if ((G_printingdata.total_ram - G_printingdata.used_ram) > 0.1)
            {

#if MAIN_VERSION == MKS_VERSION
                cfg_archive_snapshot("pre-clean");
                system("rm /home/mks/printer_data/config/printer-20*_*.cfg");
#else
                cfg_archive_snapshot("pre-clean");
                system("rm /home/prz/printer_data/config/printer-20*_*.cfg");
#endif

                usleep(5000);

                G_calibration = 2;

                pthread_mutex_lock(&G_UartMute);

                // Utils_sendstring(G_Uartfd, "auto.work.pic=19", strlen("auto.work.pic=19"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "auto.p0.pic=182", strlen("auto.p0.pic=182"), 0, TRUE);
                // usleep(10);
                Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "auto_num.val=5", strlen("auto_num.val=5"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pro_all.val=0", strlen("pro_all.val=0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "work.x=235", strlen("work.x=235"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis work,1", strlen("vis work,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis gm0,1", strlen("vis gm0,1"), 0, TRUE);

                memset(Lo_send, 0, 256);
                strcat(Lo_send, "{\"id\":54229,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G40\"}}");
                Websocket_pthread_client_send(Lo_send);

                G_webreadfd = 9;

                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=17", strlen("pop_num.val=17"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;
        case 0x0701:
            printf("G_printingdata.total_ram :%lf   %lf\n", G_printingdata.total_ram, G_printingdata.used_ram);
            if ((G_printingdata.total_ram - G_printingdata.used_ram) > 0.1)
            {

#if MAIN_VERSION == MKS_VERSION
                cfg_archive_snapshot("pre-clean");
                system("rm /home/mks/printer_data/config/printer-20*_*.cfg");
#else
                cfg_archive_snapshot("pre-clean");
                system("rm /home/prz/printer_data/config/printer-20*_*.cfg");
#endif

                usleep(5000);

                G_calibration = 3;

                pthread_mutex_lock(&G_UartMute);
                // Utils_sendstring(G_Uartfd, "auto.work.pic=18", strlen("auto.work.pic=18"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "auto.p0.pic=182", strlen("auto.p0.pic=182"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "work.x=248", strlen("work.x=248"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis work,1", strlen("vis work,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis gm0,1", strlen("vis gm0,1"), 0, TRUE);
                Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "auto_num.val=3", strlen("auto_num.val=3"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pro_all.val=0", strlen("pro_all.val=0"), 0, TRUE);

                memset(Lo_send, 0, 256);
                strcat(Lo_send, "{\"id\":54229,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M303\"}}");
                Websocket_pthread_client_send(Lo_send);

                G_webreadfd = 9;

                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=17", strlen("pop_num.val=17"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;
        case 0x0801:
            // system("rm /home/mks/printer_data/config/printer-20*_*.cfg");
            // usleep(5000);

            G_calibration = 1;

            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "work.x=301", strlen("work.x=301"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "auto.work.pic=20", strlen("auto.work.pic=20"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "auto.p0.pic=182", strlen("auto.p0.pic=182"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis work,1", strlen("vis work,1"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis gm0,1", strlen("vis gm0,1"), 0, TRUE);

            G_webreadfd = 9;

            // pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0901:
            printf("G_printingdata.total_ram :%lf   %lf\n", G_printingdata.total_ram, G_printingdata.used_ram);
            if ((G_printingdata.total_ram - G_printingdata.used_ram) > 0.1)
            {

#if MAIN_VERSION == MKS_VERSION
                cfg_archive_snapshot("pre-clean");
                system("rm /home/mks/printer_data/config/printer-20*_*.cfg");
#else
                cfg_archive_snapshot("pre-clean");
                system("rm /home/prz/printer_data/config/printer-20*_*.cfg");
#endif

                usleep(5000);

                G_calibration = 5;

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "auto_num.val=4", strlen("auto_num.val=4"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pro_all.val=0", strlen("pro_all.val=0"), 0, TRUE);
                // Utils_sendstring(G_Uartfd, "auto.work.pic=384", strlen("auto.work.pic=384"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "auto.p0.pic=182", strlen("auto.p0.pic=182"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "work.x=190", strlen("work.x=190"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis work,1", strlen("vis work,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis gm0,1", strlen("vis gm0,1"), 0, TRUE);

                memset(Lo_send, 0, 256);
                strcat(Lo_send, "{\"id\":54259,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M304\"}}");
                Websocket_pthread_client_send(Lo_send);

                G_webreadfd = 9;

                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=17", strlen("pop_num.val=17"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            break;

        case 0x1F03:
            // G_check_print = 5;
            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "c_cail.c_cail_num.val=1", strlen("c_cail.c_cail_num.val=1"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "c_cail.setorfirst.val=1", strlen("c_cail.setorfirst.val=1"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "page c_cail", strlen("page c_cail"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);

            G_check_print = 5;
            G_Discharge_box_position = 124;
            if (G_printer_position_z < 50)
            {
                run_a_gcode("G91");
                run_a_gcode("G1 Z10");
                run_a_gcode("G90");
                usleep(500);
            }
            run_a_gcode("G28 Y");
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "c_cail.c_cail_num.val=1", strlen("c_cail.c_cail_num.val=1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "c_cail.setorfirst.val=1", strlen("c_cail.setorfirst.val=1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page c_cail", strlen("page c_cail"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);
            run_a_gcode("G90");
            sleep(1);
            run_a_gcode("G1 X149 Y290 F4000");
            sleep(1);
            run_a_gcode("G1 X149 Y321 F4000");
            sleep(1);
            run_a_gcode("G1 X124 Y321 F4000");
            sleep(1);

            break;

        case 0x1F01:
            if (utils_get_amssater() != 1)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "cutt_cail.ams_num_cail.val=0", strlen("cutt_cail.ams_num_cail.val=0"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "cutt_cail.ams_num_cail.val=1", strlen("cutt_cail.ams_num_cail.val=1"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            usleep(10);
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "cutt_cail.cutt_cail_num.val=1", strlen("cutt_cail.cutt_cail_num.val=1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page cutt_cail", strlen("page cutt_cail"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;

        case 0x1F02:

            if (utils_get_amssater() != 1)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "cutt_arco.cutt_arco_num.val=1", strlen("cutt_arco.cutt_arco_num.val=1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "page cutt_arco", strlen("page cutt_arco"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
                Websocket_pthread_client_send(Lo_send);

                G_calibration = 6;

                if (G_printer_position_z < 50)
                {
                    run_a_gcode("G91");
                    run_a_gcode("G1 Z10");
                    run_a_gcode("G90");
                    usleep(500);
                }

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page cutt_checking", strlen("page cutt_checking"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "cutt_pro.val=1", strlen("cutt_pro.val=1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "check_num.val=1", strlen("check_num.val=1"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                sleep(2);

                if (G_AmsData.A1 == 1)
                {
                    run_a_gcode("p11 t1");
                }
                else if (G_AmsData.A2 == 1)
                {
                    run_a_gcode("p11 t2");
                }
                else if (G_AmsData.A3 == 1)
                {
                    run_a_gcode("p11 t3");
                }
                else if (G_AmsData.A4 == 1)
                {
                    run_a_gcode("p11 t4");
                }
                else
                {
                    sleep(2);
                    G_calibration = 0;
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "popup1.pop_num.val=24", strlen("popup1.pop_num.val=24"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);
                }
            }

            break;

        case 0x1F04:

            G_HE_sensor = 1;
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "vis www,1", strlen("vis www,1"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            sleep(1);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":43245,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_ADC\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        default:
            break;
        }
    }

    if (*cmd == 0x1C)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        uint8_t frameData_payload_dataJSON[512] = {0};
        switch (Lo_idaddres)
        {
        case 0x0201:

            // // 检查网络 无网络直接退出
            // if (utils_get_local_ip() != NULL)
            // {
            //     // 有更新啧提示更新信息
            //     // 跳转更新
            //     printf("在线升级发送检查更新！\n");

            //     sprintf(frameData_payload_dataJSON, "{\"Cluster_ID\":0,\"Command\":6003,\"Data\": {\"ImageId\": \"0\"}}");
            //     // 模拟升级AMS主板固件；json数据
            //     UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON), frameData_payload_dataJSON);

            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            //     pthread_mutex_unlock(&G_UartMute);
            // }
            // else
            // {
            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "pop_num.val=3", strlen("pop_num.val=3"), 0, TRUE);
            //     pthread_mutex_unlock(&G_UartMute);
            // }

            break;
        case 0x1701:

            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);

            // // 检查网络 无网络直接退出
            // if (utils_get_local_ip() != NULL)
            // {
            //     // // 有更新啧提示更新信息
            //     // // 跳转更新
            //     printf("在线升级发送检查更新！\n");
            //     printf("在线升级发送检查更新！%d\n", G_ota_client_fd);

            //     // // FW_VERSION
            //     //  构造 data 对象
            //     if (G_ota_client_fd != -1)
            //     {
            //         printf("在线升级发送检查更新！%d\n", G_ota_client_fd);
            //         cJSON *data = cJSON_CreateObject();
            //         cJSON_AddNumberToObject(data, "old_version", FW_VERSION);
            //         send_json_response(G_ota_client_fd, "ota_update_check", NULL, data);
            //         cJSON_Delete(data); // 发送后释放 data
            //     }
            //     else
            //     {
            //         printf("连接中 %d\n", G_ota_client_fd);
            //         launch_single_instance(OTA_PROCESS);
            //         sleep(10);
            //         printf("连接后 %d\n", G_ota_client_fd);
            //         if (G_ota_client_fd != -1)
            //         {
            //             printf("在线升级发送检查更新！%d\n", G_ota_client_fd);
            //             cJSON *data = cJSON_CreateObject();
            //             cJSON_AddNumberToObject(data, "old_version", FW_VERSION);
            //             send_json_response(G_ota_client_fd, "ota_update_check", NULL, data);
            //             cJSON_Delete(data); // 发送后释放 data
            //         }
            //         else
            //         {
            //             pthread_mutex_lock(&G_UartMute);
            //             Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
            //             usleep(10);
            //             Utils_sendstring(G_Uartfd, "pop_num.val=27", strlen("pop_num.val=27"), 0, TRUE);
            //             usleep(10);
            //             //Utils_sendstring(G_Uartfd, "pop_txt.txt=\"未连接成功！\"", strlen("pop_txt.txt=\"未连接成功！\""), 0, TRUE);
            //             pthread_mutex_unlock(&G_UartMute);
            //         }
            //     }
            // }
            // else
            // {
            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "pop_num.val=3", strlen("pop_num.val=3"), 0, TRUE);
            //     pthread_mutex_unlock(&G_UartMute);
            // }

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x1E)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0801:
            G_set_temp = 0;
            pthread_mutex_lock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "settem.t0.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder : (int)(G_printingdata.extruder * 1.8 + 32));
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);

            Utils_sendstring(G_Uartfd, "page settem", strlen("page settem"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "settem.pic=142", strlen("settem.pic=142"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0901:
            G_set_temp = 0;
            pthread_mutex_lock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "settem.t0.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater : (int)(G_printingdata.heater * 1.8 + 32));
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);

            Utils_sendstring(G_Uartfd, "page settem", strlen("page settem"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "settem.pic=141", strlen("settem.pic=141"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0B01:
            if (G_webreadfd == 3)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page print_tool", strlen("page print_tool"), 0, TRUE);

                // if (G_Picsates == 1)
                // {
                //     memset(Lo_send, 0, 256);
                //     strcat(Lo_send, "vis exp0,1");
                //     Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                //     usleep(10);
                // }

                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page tool", strlen("page tool"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x1F)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {

        case 0x0400:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page printing", strlen("page printing"), 0, TRUE);
            if (G_Picsates == 1)
            {
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "vis exp0,1");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);
            }
            usleep(10);
            // Utils_sendstring(G_Uartfd, "printing.b2.pic=102", strlen("printing.b2.pic=102"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;

        case 0x0701:

            // if (G_printingdata.speed == 0)
            // {
            //     pthread_mutex_lock(&G_UartMute);

            //     Utils_sendstring(G_Uartfd, "setsp.p0.pic=145", strlen("setsp.p0.pic=145"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "setsp.b0.pic=70", strlen("setsp.b0.pic=70"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "setsp.b0.pic2=70", strlen("setsp.b0.pic2=70"), 0, TRUE);

            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "page setsp", strlen("page setsp"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis b1,0", strlen("vis b1,0"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis b2,0", strlen("vis b2,0"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis sp,0", strlen("vis sp,0"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis spdata,0", strlen("vis spdata,0"), 0, TRUE);

            //     pthread_mutex_unlock(&G_UartMute);
            // }
            // else
            // {
            //     pthread_mutex_lock(&G_UartMute);

            //     Utils_sendstring(G_Uartfd, "setsp.p0.pic=146", strlen("setsp.p0.pic=146"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "setsp.b0.pic=69", strlen("setsp.b0.pic=69"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "setsp.b0.pic2=69", strlen("setsp.b0.pic2=69"), 0, TRUE);
            //     usleep(10);
            //     memset(Lo_send, 0, 256);
            //     sprintf(Lo_send, "setsp.sp.val=%d", G_printingdata.speed);
            //     Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            //     usleep(10);
            //     memset(Lo_send, 0, 256);
            //     sprintf(Lo_send, "setsp.spdata.txt=\"%d%%\"", G_printingdata.speed);
            //     Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            //     // usleep(10);
            //     // memset(Lo_send, 0, 256);
            //     // sprintf(Lo_send, "setsp.spdata.x=%d", (G_printingdata.speed * 4) + 170);
            //     // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

            //     usleep(10);

            //     Utils_sendstring(G_Uartfd, "page setsp", strlen("page setsp"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis b1,1", strlen("vis b1,1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis b2,1", strlen("vis b2,1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis sp,1", strlen("vis sp,1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis spdata,1", strlen("vis spdata,1"), 0, TRUE);

            //     pthread_mutex_unlock(&G_UartMute);
            // }

            // pthread_mutex_lock(&G_UartMute);

            // Utils_sendstring(G_Uartfd, "page setsp", strlen("page setsp"), 0, TRUE);
            // usleep(10);

            // pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0801:
            if (G_webreadfd == 3)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page printing", strlen("page printing"), 0, TRUE);

                if (G_Picsates == 1)
                {
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "vis exp0,1");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                }

                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page tool", strlen("page tool"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x0A00:

            // b0.pic=185
            // b1.pic=184
            // b2.pic=184

            if (G_printingdata.max_velocity <= 50 && G_printingdata.max_velocity > 0)
            {
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page setsd", strlen("page setsd"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "sp_pic.x=184", strlen("sp_pic.x=184"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            if ((G_printingdata.max_velocity > 50 && G_printingdata.max_velocity <= 80))
            {
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page setsd", strlen("page setsd"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "sp_pic.x=302", strlen("sp_pic.x=302"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            if ((G_printingdata.max_velocity > 80 && G_printingdata.max_velocity <= 100) || G_printingdata.max_velocity == 0)
            {
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page setsd", strlen("page setsd"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "sp_pic.x=418", strlen("sp_pic.x=418"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            if ((G_printingdata.max_velocity > 100 && G_printingdata.max_velocity <= 120))
            {
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page setsd", strlen("page setsd"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "sp_pic.x=537", strlen("sp_pic.x=537"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            if (G_printingdata.max_velocity > 120)
            {
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page setsd", strlen("page setsd"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "sp_pic.x=654", strlen("sp_pic.x=654"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x20)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0xAA01:
            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            for (Lo_i = 0; Lo_i < 16; Lo_i++)
            {
                data[Lo_i] = *cmd;
                cmd++;
            }

            // printf("data : %d\n", atoi(data));

            // if (atoi(data) > 110)
            if ((atoi(data) > 110 && G_tempunit == 0) || (atoi(data) > 230 && G_tempunit == 1))
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "popup1.pop_num.val=6", strlen("popup1.pop_num.val=6"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {

                G_printingdata.heater = atoi(data);

                if (G_tempunit == 0)
                {
                    memset(Lo_send, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(Lo_send, "{\"id\":92881,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=%d\"}}", G_printingdata.heater);
                    Websocket_pthread_client_send(Lo_send);
                }
                else
                {
                    memset(Lo_send, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(Lo_send, "{\"id\":92881,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=%d\"}}", (G_printingdata.heater - 32) * 5 / 9);
                    Websocket_pthread_client_send(Lo_send);

                    G_printingdata.heater = (G_printingdata.heater - 32) * 5 / 9;
                }

                if (G_set_temp == 0)
                {
                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "temperature.he.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater : (int)(G_printingdata.heater * 1.8 + 32));
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "page temperature", strlen("page temperature"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
            }
            break;

        case 0xAA02:
            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            for (Lo_i = 0; Lo_i < 16; Lo_i++)
            {
                data[Lo_i] = *cmd;
                cmd++;
            }

            // printf("data : %d\n", atoi(data));

            // if (atoi(data) > 300)
            if ((atoi(data) > 300 && G_tempunit == 0) || (atoi(data) > 572 && G_tempunit == 1))
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "popup1.pop_num.val=7", strlen("popup1.pop_num.val=7"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {

                G_printingdata.extruder = atoi(data);

                if (G_tempunit == 0)
                {
                    memset(Lo_send, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(Lo_send, "{\"id\":53209,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\"}}", G_printingdata.extruder);
                    Websocket_pthread_client_send(Lo_send);
                }
                else
                {
                    memset(Lo_send, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(Lo_send, "{\"id\":53209,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\"}}", (G_printingdata.extruder - 32) * 5 / 9);
                    Websocket_pthread_client_send(Lo_send);

                    G_printingdata.extruder = (G_printingdata.extruder - 32) * 5 / 9;
                }

                if (G_set_temp == 0)
                {
                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "temperature.no.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder : (int)(G_printingdata.extruder * 1.8 + 32));
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "page temperature", strlen("page temperature"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
            }
            break;

        case 0x1200:
            if (G_set_temp == 0)
            {
                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "temperature.he.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater : (int)(G_printingdata.heater * 1.8 + 32));
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "page temperature", strlen("page temperature"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            break;

        default:
            break;
        }
    }

    if (*cmd == 0x21)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0101:

            if (G_webreadfd == 3)
            {
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page print_tool", strlen("page print_tool"), 0, TRUE);
                usleep(10);

                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                // if (G_webreadfd == 1)
                // {
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page tool", strlen("page tool"), 0, TRUE);
                usleep(10);

                pthread_mutex_unlock(&G_UartMute);
                // }
            }
            break;
            // case 0x0201:
            //     // printf("0201\n");
            //     pthread_mutex_lock(&G_UartMute);

            //     Utils_sendstring(G_Uartfd, "setsp.p0.pic=145", strlen("setsp.p0.pic=145"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "setsp.b0.pic=70", strlen("setsp.b0.pic=70"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "setsp.b0.pic2=70", strlen("setsp.b0.pic2=70"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis b1,0", strlen("vis b1,0"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis b2,0", strlen("vis b2,0"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis sp,0", strlen("vis sp,0"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis spdata,0", strlen("vis spdata,0"), 0, TRUE);

            //     G_printingdata.speed = 0;

            //     usleep(10);
            //     memset(Lo_send, 0, 256);
            //     sprintf(Lo_send, "speed.fan.txt=\"%d\"", 0);
            //     Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

            //     //{\"id\":61410,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S255\"}}
            //     memset(Lo_send, 0, 256);
            //     sprintf(Lo_send, "{\"id\":31840,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S%.0f\"}}", (int)G_printingdata.speed * 2.55);
            //     // printf("Lo_send :%s\n", Lo_send);
            //     Websocket_pthread_client_send(Lo_send);

            //     pthread_mutex_unlock(&G_UartMute);

            //     break;

            // case 0x0202:
            //     // printf("0202\n");
            //     Utils_sendstring(G_Uartfd, "setsp.p0.pic=146", strlen("setsp.p0.pic=146"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "setsp.b0.pic=69", strlen("setsp.b0.pic=69"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "setsp.b0.pic2=69", strlen("setsp.b0.pic2=69"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis b1,1", strlen("vis b1,1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis b2,1", strlen("vis b2,1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis sp,1", strlen("vis sp,1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis spdata,1", strlen("vis spdata,1"), 0, TRUE);

            //     usleep(10);
            //     memset(Lo_send, 0, 256);
            //     sprintf(Lo_send, "setsp.sp.val=%d", 50);
            //     Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            //     usleep(10);
            //     memset(Lo_send, 0, 256);
            //     sprintf(Lo_send, "setsp.spdata.txt=\"%d%%\"", 50);
            //     Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            //     usleep(10);
            //     memset(Lo_send, 0, 256);
            //     sprintf(Lo_send, "speed.fan.txt=\"%d\"", 50);
            //     Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

            //     // // sp.val*4+170
            //     // usleep(10);
            //     // memset(Lo_send, 0, 256);
            //     // sprintf(Lo_send, "setsp.spdata.x=%d", (50 * 4) + 170);
            //     // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

            //     G_printingdata.speed = 50;

            //     memset(Lo_send, 0, 256);
            //     sprintf(Lo_send, "{\"id\":31840,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S%.0f\"}}", (int)G_printingdata.speed * 2.55);
            //     // printf("Lo_send :%s", Lo_send);
            //     Websocket_pthread_client_send(Lo_send);

            //     pthread_mutex_unlock(&G_UartMute);
            //     break;

        case 0x0500:

            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            G_printingdata.assist_speed = *cmd;

            printf("G_printingdata.assist_speed : %d\n", G_printingdata.assist_speed);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":31831,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=fan_assist VALUE=%.0f\"}}", (int)((G_printingdata.assist_speed * 2.55) + 0.5));
            // printf("Lo_send :%s", Lo_send);
            Websocket_pthread_client_send(Lo_send);

            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "setsp.sp1.val=%d", G_printingdata.assist_speed);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0400:

            if (G_printingdata.assist_speed > 0)
            {
                if (G_printingdata.assist_speed > 0 && G_printingdata.assist_speed <= 10)
                {
                    G_printingdata.assist_speed = 0;
                }

                if (G_printingdata.assist_speed > 10)
                {
                    G_printingdata.assist_speed = G_printingdata.assist_speed - 10;
                }

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":31842,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=fan_assist VALUE=%.0f\"}}", (int)((G_printingdata.assist_speed * 2.55) + 0.5));
                // printf("Lo_send :%s", Lo_send);
                Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "setsp.sp1.val=%d", G_printingdata.assist_speed);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                usleep(10);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "setsp.spdata1.txt=\"%d%%\"", G_printingdata.assist_speed);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x0600:

            if (G_printingdata.assist_speed < 100)
            {
                if (G_printingdata.assist_speed >= 90 && G_printingdata.assist_speed < 100)
                {
                    G_printingdata.assist_speed = 100;
                }

                if (G_printingdata.assist_speed < 90)
                {
                    G_printingdata.assist_speed = G_printingdata.assist_speed + 10;
                }

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":31844,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=fan_assist VALUE=%.0f\"}}", (int)((G_printingdata.assist_speed * 2.55) + 0.5));
                // printf("Lo_send :%s", Lo_send);
                Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "setsp.sp1.val=%d", G_printingdata.assist_speed);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                usleep(10);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "setsp.spdata1.txt=\"%d%%\"", G_printingdata.assist_speed);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x0800:

            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            G_printingdata.speed = *cmd;

            printf("G_printingdata.speed : %d\n", G_printingdata.speed);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":31840,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S%.0f\"}}", (int)((G_printingdata.speed * 2.55) + 0.5));
            // printf("Lo_send :%s", Lo_send);
            Websocket_pthread_client_send(Lo_send);

            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "setsp.sp.val=%d", G_printingdata.speed);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            // usleep(10);
            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "speed.fan.txt=\"%d\"", G_printingdata.speed);
            // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0900:

            if (G_printingdata.speed > 0)
            {
                if (G_printingdata.speed > 0 && G_printingdata.speed <= 10)
                {
                    G_printingdata.speed = 0;
                }

                if (G_printingdata.speed > 10)
                {
                    G_printingdata.speed = G_printingdata.speed - 10;
                }

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":31840,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S%.0f\"}}", (int)((G_printingdata.speed * 2.55) + 0.5));
                // printf("Lo_send :%s", Lo_send);
                Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "setsp.sp.val=%d", G_printingdata.speed);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                usleep(10);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "setsp.spdata.txt=\"%d%%\"", G_printingdata.speed);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                // usleep(10);
                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "speed.fan.txt=\"%d\"", G_printingdata.speed);
                // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                // usleep(10);
                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "setsp.spdata.x=%d", ( G_printingdata.speed * 4) + 170);
                // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x0A00:

            if (G_printingdata.speed < 100)
            {
                if (G_printingdata.speed >= 90 && G_printingdata.speed < 100)
                {
                    G_printingdata.speed = 100;
                }

                if (G_printingdata.speed < 90)
                {
                    G_printingdata.speed = G_printingdata.speed + 10;
                }

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":31840,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S%.0f\"}}", (int)((G_printingdata.speed * 2.55) + 0.5));
                // printf("Lo_send :%s", Lo_send);
                Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "setsp.sp.val=%d", G_printingdata.speed);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                usleep(10);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "setsp.spdata.txt=\"%d%%\"", G_printingdata.speed);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                // usleep(10);
                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "speed.fan.txt=\"%d\"", G_printingdata.speed);
                // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                // usleep(10);
                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "setsp.spdata.x=%d", ( G_printingdata.speed * 4) + 170);
                // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x1901:

            pthread_mutex_lock(&G_UartMute);

            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "Chamber_fan.CFAN_NUM.val=%d", G_chamber_fan_data.type);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

            usleep(10);
            Utils_sendstring(G_Uartfd, "page Chamber_fan", strlen("page Chamber_fan"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);
            break;

        default:
            break;
        }
    }

    if (*cmd == 0x22)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x1201:
            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            for (Lo_i = 0; Lo_i < 16; Lo_i++)
            {
                data[Lo_i] = *cmd;
                cmd++;
            }

            // printf("data : %d\n", atoi(data));

            if ((atoi(data) > 300 && G_tempunit == 0) || (atoi(data) > 572 && G_tempunit == 1))
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "popup1.pop_num.val=8", strlen("popup1.pop_num.val=8"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {

                G_printingdata.extruder = atoi(data);

                if (G_tempunit == 0)
                {
                    memset(Lo_send, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(Lo_send, "{\"id\":53209,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\"}}", G_printingdata.extruder);
                    Websocket_pthread_client_send(Lo_send);
                }
                else
                {
                    memset(Lo_send, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(Lo_send, "{\"id\":53209,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\"}}", (G_printingdata.extruder - 32) * 5 / 9);
                    Websocket_pthread_client_send(Lo_send);

                    G_printingdata.extruder = (G_printingdata.extruder - 32) * 5 / 9;
                }

                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page extruder", strlen("page extruder"), 0, TRUE);
                usleep(10);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "extruder.bex.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder : (int)(G_printingdata.extruder * 1.8 + 32));
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            break;

        case 0x1202:
            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            for (Lo_i = 0; Lo_i < 16; Lo_i++)
            {
                data[Lo_i] = *cmd;
                cmd++;
            }

            // printf("data : %d\n", atoi(data));

            if ((atoi(data) > 300 && G_tempunit == 0) || (atoi(data) > 572 && G_tempunit == 1))
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "popup1.pop_num.val=8", strlen("popup1.pop_num.val=8"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {

                G_printingdata.extruder = atoi(data);

                if (G_tempunit == 0)
                {
                    memset(Lo_send, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(Lo_send, "{\"id\":53209,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\"}}", G_printingdata.extruder);
                    Websocket_pthread_client_send(Lo_send);
                }
                else
                {
                    memset(Lo_send, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(Lo_send, "{\"id\":53209,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\"}}", (G_printingdata.extruder - 32) * 5 / 9);
                    Websocket_pthread_client_send(Lo_send);

                    G_printingdata.extruder = (G_printingdata.extruder - 32) * 5 / 9;
                }

                if (G_extern_return == 2)
                {

                    pthread_mutex_lock(&G_UartMute);

                    // Utils_sendstring(G_Uartfd, "page filament", strlen("page filament"), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "filament.bex.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder : (int)(G_printingdata.extruder * 1.8 + 32));
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    pthread_mutex_unlock(&G_UartMute);
                }
                else
                {
                    pthread_mutex_lock(&G_UartMute);

                    Utils_sendstring(G_Uartfd, "page monochrome", strlen("page monochrome"), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "monochrome.bex.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder : (int)(G_printingdata.extruder * 1.8 + 32));
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    pthread_mutex_unlock(&G_UartMute);
                }
            }
            break;

        case 0x0401:

            // memset(Lo_send, 0, 256);

            // sprintf(Lo_send, "{\"id\":51164,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E-10 F300\"}}");
            // Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);

            sprintf(Lo_send, "{\"id\":49805,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p1 i-30\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;
        case 0x0501:

            // memset(Lo_send, 0, 256);

            // sprintf(Lo_send, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E10 F300\"}}");
            // Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);

            sprintf(Lo_send, "{\"id\":49805,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p1 i30\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;
        case 0x0101:

            // memset(Lo_send, 0, 256);

            // sprintf(Lo_send, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E10 F300\"}}");
            // Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);

            sprintf(Lo_send, "{\"id\":49805,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p1 i0\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;
        case 0x0201:

            // memset(Lo_send, 0, 256);

            // sprintf(Lo_send, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E10 F300\"}}");
            // Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);

            sprintf(Lo_send, "{\"id\":49805,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p1 i0\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x23)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0301:
            if (G_localnameset.paga > 0)
            {
                G_localnameset.paga--;
                Usb_pthread_localSend("local");
            }

            break;
        case 0x0401:
            if (G_localnameset.paga < (G_localnameset.sum - 1) / 3)
            {
                G_localnameset.paga++;
                Usb_pthread_localSend("local");
            }
            break;
        case 0x0500:
            print_time_estimated_start(4);
            G_Picsend = 1;
            Uart_pthread_cmddatasend(USBPHREAD, 0X00, 0X04, 1);
            break;
        case 0x0600:
            print_time_estimated_start(5);
            G_Picsend = 1;
            Uart_pthread_cmddatasend(USBPHREAD, 0X00, 0X05, 1);
            break;
        case 0x0700:
            print_time_estimated_start(6);
            G_Picsend = 1;
            Uart_pthread_cmddatasend(USBPHREAD, 0X00, 0X06, 1);
            break;
        case 0x0707:
            // print_time_estimated_start(6);
            G_Picsend = 1;
            Uart_pthread_cmddatasend(USBPHREAD, 0X00, 0X10, 1);
            break;
        case 0x1700:
            G_Choose = 2;

            G_choosedata_multi_local.sum = 0;
            memset(G_choosedata_multi_local.G_choosedata, 0, 200);

            pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "choose.chpic.pic=244", strlen("choose.chpic.pic=244"), 0, TRUE);
            // usleep(10);
            Utils_sendstring(G_Uartfd, "G_usb_local=1", strlen("G_usb_local=1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page choose", strlen("page choose"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            Usb_pthread_localchooseSend("choose");

            break;

        case 0x0F01:

            if (G_usbstates == 0)
            {

                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page usb", strlen("page usb"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis usbno,1", strlen("vis usbno,1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "usb.usbno.pic=151", strlen("usb.usbno.pic=151"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "usb.path.txt=\"\"", strlen("usb.path.txt=\"\""), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {

                utils_usb_fddir(G_UsbPath);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page usb", strlen("page usb"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                G_usbnameset.paga = 0;
                Usb_pthread_usbSend("usb");
            }

            break;

        case 0xF300:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page history", strlen("page history"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            G_hisnameset.paga = 0;
            Usb_pthread_hisSend("history");

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x24)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0800:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page printing", strlen("page printing"), 0, TRUE);

            if (G_Picsates == 1)
            {
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "vis exp0,1");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);
            }

            pthread_mutex_unlock(&G_UartMute);

            break;
        case 0x0901:
            G_printingdata.out++;
            if (G_printingdata.out > 3)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                G_webreadfd = 1;
                G_printingdata.out = 0;
            }

            break;
        default:
            break;
        }
    }

    if (*cmd == 0x25)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0201:
            break;
        default:
            break;
        }
    }

    if (*cmd == 0x26)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0101:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":99884,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M220 S50\"}}");
            Websocket_pthread_client_send(Lo_send);

            G_printingdata.max_velocity = 50;

            break;
        case 0x0201:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":65385,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M220 S100\"}}");
            Websocket_pthread_client_send(Lo_send);

            G_printingdata.max_velocity = 100;

            break;
        case 0x0301:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":58969,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M220 S150\"}}");
            Websocket_pthread_client_send(Lo_send);

            G_printingdata.max_velocity = 150;

            break;
        case 0x0400:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page print_tool", strlen("page print_tool"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0501:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":61185,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M220 S80\"}}");
            Websocket_pthread_client_send(Lo_send);

            G_printingdata.max_velocity = 80;

            break;
        case 0x0601:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":52963,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M220 S120\"}}");
            Websocket_pthread_client_send(Lo_send);

            G_printingdata.max_velocity = 120;

            break;
        default:
            break;
        }
    }

    if (*cmd == 0x27)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0101:
            G_AmsData.choose = 1;

            break;

        case 0x0102:
            G_AmsData.choose = 2;

            break;

        case 0x0103:
            G_AmsData.choose = 3;

            break;

        case 0x0104:
            G_AmsData.choose = 4;

            break;

        case 0x0105:

            if (G_AmsData.adc_val == G_AmsData.choose)
            {
                G_AmsData.adc_val = 0;
                G_AmsData.adc = 0;
            }

            usleep(100);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B%d\"}}", G_AmsData.choose);
            Websocket_pthread_client_send(Lo_send);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":43245,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x0106:

            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":41285,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P2 A6\"}}");
            // Websocket_pthread_client_send(Lo_send);
            // if(G_AmsData.adc==1)
            // {
            // run_a_gcode("P2 A1");
            // //}
            // sleep(3);

            if (G_AmsData.adc_val == G_AmsData.choose)
            {
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 J%d\"}}", G_AmsData.choose);
                Websocket_pthread_client_send(Lo_send);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n   G1 E40 F300\"}}");
                Websocket_pthread_client_send(Lo_send);
            }
            else
            {
                if (G_filamen_ams_first == 1 && G_AmsData.adc == 0)
                {
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":71271,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
                    Websocket_pthread_client_send(Lo_send);
                    G_filamen_ams_first = 0;
                }

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 T%d\"}}", G_AmsData.choose);
                Websocket_pthread_client_send(Lo_send);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 J%d\"}}", G_AmsData.choose);
                Websocket_pthread_client_send(Lo_send);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":71221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_MANUAL_WAITING\"}}");
                Websocket_pthread_client_send(Lo_send);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n   G1 E40 F300\"}}");
                Websocket_pthread_client_send(Lo_send);
            }
            G_AmsData.adc_val = G_AmsData.choose;
            G_AmsData.adc = 1;

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":43245,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x0107:

            // run_a_gcode("G28 Y");
            // usleep(500000);
            // run_a_gcode("G28 X");
            // usleep(500000);

            G_AmsData.adc = 0;
            G_AmsData.adc_val = 0;

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":41285,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P2 A2\"}}");
            Websocket_pthread_client_send(Lo_send);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":43245,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x0801:
            G_AmsData.choose = 1;
            // if (G_AmsData.adc == 1)
            //{
            //  pthread_mutex_lock(&G_UartMute);
            //  Utils_sendstring(G_Uartfd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
            //  usleep(10);
            //  Utils_sendstring(G_Uartfd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);
            //  pthread_mutex_unlock(&G_UartMute);
            //}
            // else
            // {
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "EX.pic=241", strlen("EX.pic=241"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "EX.pic2=242", strlen("EX.pic2=242"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            // }

            break;
        case 0x0901:
            G_AmsData.choose = 2;
            // if (G_AmsData.adc == 1)
            // {
            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);
            // }
            // else
            // {
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "EX.pic=241", strlen("EX.pic=241"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "EX.pic2=242", strlen("EX.pic2=242"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            // }
            break;
        case 0x0A01:
            G_AmsData.choose = 3;
            // if (G_AmsData.adc == 1)
            // {
            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);
            // }
            // else
            // {
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "EX.pic=241", strlen("EX.pic=241"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "EX.pic2=242", strlen("EX.pic2=242"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            // }
            break;
        case 0x0B01:
            G_AmsData.choose = 4;
            // if (G_AmsData.adc == 1)
            // {
            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);
            // }
            // else
            // {
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "EX.pic=241", strlen("EX.pic=241"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "EX.pic2=242", strlen("EX.pic2=242"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            // }
            break;
        case 0xFD01:
            Uart_pthread_cmddatasend(TIME, 0X00, 0X02, 0);
            break;
        case 0x1001:
            // Uart_pthread_cmddatasend(TIME, 0X00, 0X02, 0);
            break;
        case 0x0E00:
            // if (G_AMSstate == 1)
            // {
            //     memset(Lo_send, 0, 256);
            //     sprintf(Lo_send, "{\"id\":44886,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 S0\"}}");
            //     Websocket_pthread_client_send(Lo_send);
            // }
            G_AMSstate_states = 0;

            Uart_pthread_cmddatasend(TIME, 0X00, 0X02, 0);
            break;
            // case 0x0F00:
            //     Uart_pthread_cmddatasend(TIME, 0X00, 0X02, 0);

            //     break;

        case 0x1200:
            // G_timedata.sec = 10;

            G_AmsData.com = 2;
            G_CmdData.Addr = 0xFF;
            usleep(100);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B%d\"}}", G_AmsData.choose);
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x1400:

            if (G_AmsData.adc == 1)
            {
                G_AmsData.com = 1;
            }
            else
            {
                G_AmsData.com = 4;
            }
            usleep(100);

            G_CmdData.Addr = 0xFF;
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":41285,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P2 A6\"}}");
            Websocket_pthread_client_send(Lo_send);

            G_AmsData.adcchoose = G_AmsData.choose;

            pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "PT.pic=221", strlen("PT.pic=221"), 0, TRUE);
            // usleep(10);
            Utils_sendstring(G_Uartfd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            sleep(5);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 T%d\"}}", G_AmsData.choose);
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0xF300:

            pthread_mutex_lock(&G_UartMute);
            G_AmsData.com = 3;
            G_CmdData.Addr = 0xFF;
            // usleep(100);
            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B%d\"}}", G_AmsData.choose);
            // Websocket_pthread_client_send(Lo_send);
            usleep(100);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":44185,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P2 A6\"}}");
            Websocket_pthread_client_send(Lo_send);
            pthread_mutex_unlock(&G_UartMute);

            if (G_AmsData.choose == 1)
            {
                // G_AmsData.A1 = 0;
                pthread_mutex_lock(&G_UartMute);
                // Utils_sendstring(G_Uartfd, "vis A1,0", strlen("vis A1,0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis BA1,0", strlen("vis BA1,0"), 0, TRUE);
                // usleep(10);

                Utils_sendstring(G_Uartfd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            if (G_AmsData.choose == 2)
            {
                // G_AmsData.A2 = 0;
                pthread_mutex_lock(&G_UartMute);
                // Utils_sendstring(G_Uartfd, "vis A2,0", strlen("vis A2,0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis BA2,0", strlen("vis BA2,0"), 0, TRUE);
                // usleep(10);

                Utils_sendstring(G_Uartfd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            if (G_AmsData.choose == 3)
            {
                // G_AmsData.A3 = 0;
                pthread_mutex_lock(&G_UartMute);
                // Utils_sendstring(G_Uartfd, "vis A3,0", strlen("vis A3,0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis BA3,0", strlen("vis BA3,0"), 0, TRUE);
                // usleep(10);

                Utils_sendstring(G_Uartfd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            if (G_AmsData.choose == 4)
            {
                // G_AmsData.A4 = 0;
                pthread_mutex_lock(&G_UartMute);
                // Utils_sendstring(G_Uartfd, "vis A4,0", strlen("vis A4,0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis BA4,0", strlen("vis BA4,0"), 0, TRUE);
                // usleep(10);

                Utils_sendstring(G_Uartfd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            sleep(5);
            usleep(100);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B%d\"}}", G_AmsData.choose);
            Websocket_pthread_client_send(Lo_send);

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x28)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {

        case 0x0100:
            // Uart_pthread_cmddatasend(TIME, 0X01, 0X02, 1);
            // // vis A4, 0 vis BA1, 0
            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "page filament", strlen("page filament"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);
            // if (G_AmsData.A1 == 1)
            // {
            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "vis A1,1", strlen("vis A1,1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis BA1,1", strlen("vis BA1,1"), 0, TRUE);
            //     pthread_mutex_unlock(&G_UartMute);
            // }
            // usleep(10);
            // if (G_AmsData.A2 == 1)
            // {
            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "vis A2,1", strlen("vis A2,1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis BA2,1", strlen("vis BA2,1"), 0, TRUE);
            //     pthread_mutex_unlock(&G_UartMute);
            // }
            // usleep(10);
            // if (G_AmsData.A3 == 1)
            // {
            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "vis A3,1", strlen("vis A3,1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis BA3,1", strlen("vis BA3,1"), 0, TRUE);
            //     pthread_mutex_unlock(&G_UartMute);
            // }
            // usleep(10);
            // if (G_AmsData.A4 == 1)
            // {
            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "vis A4,1", strlen("vis A4,1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis BA4,1", strlen("vis BA4,1"), 0, TRUE);
            //     pthread_mutex_unlock(&G_UartMute);
            // }

            break;
        case 0x0200:
            // Uart_pthread_cmddatasend(TIME, 0X01, 0X02, 1);
            // // vis A4, 0 vis BA1, 0
            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "page filament", strlen("page filament"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);
            // if (G_AmsData.A1 == 1)
            // {
            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "vis A1,1", strlen("vis A1,1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis BA1,1", strlen("vis BA1,1"), 0, TRUE);
            //     pthread_mutex_unlock(&G_UartMute);
            // }
            // usleep(10);
            // if (G_AmsData.A2 == 1)
            // {
            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "vis A2,1", strlen("vis A2,1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis BA2,1", strlen("vis BA2,1"), 0, TRUE);
            //     pthread_mutex_unlock(&G_UartMute);
            // }
            // usleep(10);
            // if (G_AmsData.A3 == 1)
            // {
            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "vis A3,1", strlen("vis A3,1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis BA3,1", strlen("vis BA3,1"), 0, TRUE);
            //     pthread_mutex_unlock(&G_UartMute);
            // }
            // usleep(10);
            // if (G_AmsData.A4 == 1)
            // {
            //     pthread_mutex_lock(&G_UartMute);
            //     Utils_sendstring(G_Uartfd, "vis A4,1", strlen("vis A4,1"), 0, TRUE);
            //     usleep(10);
            //     Utils_sendstring(G_Uartfd, "vis BA4,1", strlen("vis BA4,1"), 0, TRUE);
            //     pthread_mutex_unlock(&G_UartMute);
            // }

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x29)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {

        case 0x0C00:
            Uart_pthread_cmddatasend(TIME, 0X00, 0X03, 0);
            break;

        case 0x0600:

            if (G_AmsData.adc == 1)
            {
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":35006,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=220\"}}");
                Websocket_pthread_client_send(Lo_send);
            }

            Uart_pthread_cmddatasend(TIME, 0X02, 0X03, 1);

            break;

        case 0x0700:

            if (G_AmsData.adc == 1)
            {
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":35007,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=220\"}}");
                Websocket_pthread_client_send(Lo_send);
            }

            Uart_pthread_cmddatasend(TIME, 0X03, 0X03, 1);

            break;

        case 0x1E01:
            G_extern_return = 1;
            break;

        case 0x1E02:
            G_extern_return = 2;
            G_filamen_ams_first = 1;
            G_AmsData.adc_val = 0;
            run_a_gcode("p0 M0");
            break;

        default:
            break;
        }
    }

    if (*cmd == 0x2A)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {

        case 0x0400:
            G_keyboard = 0x08;
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page homekey", strlen("page homekey"), 0, TRUE);

            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "homekey.t0.txt=\"%s\"", G_MachineName);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);
            break;
        case 0x0500:
            pthread_mutex_lock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "settime.min.txt=\"%d min\"", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "settime.min_num.val=%d", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "settime.setime.val=%d", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);

            Utils_sendstring(G_Uartfd, "page settime", strlen("page settime"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;

        case 0x0B00:

            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);

            // memset(G_MachineName, 0, 32);
            // strcat(G_MachineName, "ARCO");
            // G_SetWaitTime = 12;

            // main_Systemsave();
            // utils_Global_Control(G_MachineName, strlen(G_MachineName), 2, 2); // 更新所有页面的机台名字

            // sleep(1);

            // pthread_mutex_lock(&G_UartMute);

            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "system.time.txt=\"%d min\"", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
            // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "page system", strlen("page system"), 0, TRUE);

            // pthread_mutex_unlock(&G_UartMute);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page first", strlen("page first"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            G_first_teach = 1;

            break;
        case 0x0C00:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
            Utils_sendstring(G_Uartfd, "popup2.pop2_num.val=18", strlen("popup2.pop2_num.val=18"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0E00:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
            Utils_sendstring(G_Uartfd, "popup2.pop2_num.val=16", strlen("popup2.pop2_num.val=16"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x1601:
            G_tempunit = 0;
            G_printingdata.extruder_data = 0;
            G_printingdata.heater_data = 0;
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "G_tempunit=0", strlen("G_tempunit=0"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            main_Systemsave();
            G_printingdata.extruder_data = 0;
            G_printingdata.heater_data = 0;

            break;
        case 0x1701:
            G_tempunit = 1;
            G_printingdata.extruder_data = 0;
            G_printingdata.heater_data = 0;
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "G_tempunit=1", strlen("G_tempunit=1"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            main_Systemsave();

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x2B)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0300:

            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            Lo_i = *cmd;

            G_SetWaitTime = Lo_i * 12;

            main_Systemsave();

            pthread_mutex_lock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "system.time.txt=\"%d min\"", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);

            pthread_mutex_unlock(&G_UartMute);

            // printf("G_SetWaitTime : %d\n", G_SetWaitTime);

            break;

        case 0x0201:

            if (G_SetWaitTime >= 132) // 11分钟
            {

                G_SetWaitTime = G_SetWaitTime - 12;

                main_Systemsave();

                pthread_mutex_lock(&G_UartMute);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "system.time.txt=\"%d min\"", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "settime.min.txt=\"%d min\"", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "settime.setime.val=%d", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);

                pthread_mutex_unlock(&G_UartMute);
            }

            // printf("G_SetWaitTime : %d\n", G_SetWaitTime);

            break;

        case 0x0401:

            if (G_SetWaitTime <= 348) // 29 分钟
            {

                G_SetWaitTime = G_SetWaitTime + 12;

                main_Systemsave();

                pthread_mutex_lock(&G_UartMute);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "system.time.txt=\"%d min\"", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "settime.min.txt=\"%d min\"", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "settime.setime.val=%d", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);

                pthread_mutex_unlock(&G_UartMute);
            }

            // printf("G_SetWaitTime : %d\n", G_SetWaitTime);

            break;

        case 0x0F00:

            G_SetWaitTime = 5 * 12;
            main_Systemsave();
            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "system.time.txt=\"%d min\"", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;
        case 0x1000:
            G_SetWaitTime = 30 * 12;
            main_Systemsave();
            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "system.time.txt=\"%d min\"", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;
        case 0x1200:
            G_SetWaitTime = 120 * 12;
            main_Systemsave();
            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "system.time.txt=\"%d min\"", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;

        default:
            break;
        }
    }

    if (*cmd == 0x2C)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {

        case 0x0101:
            G_z_offset = 0.01;
            break;
        case 0x0201:
            G_z_offset = 0.05;
            break;
        case 0x0301:
            G_z_offset = 0.1;
            break;
        case 0x0401:
            G_z_offset = 0.2;
            break;

        case 0x0901:

            G_printingdata.z_offset = G_printingdata.z_offset + G_z_offset;

            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "offdet.z_offset.txt=\"%0.3f\"", G_printingdata.z_offset);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":80613,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_GCODE_OFFSET Z_ADJUST=+%0.3f MOVE=1\"}}", G_z_offset);
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x0801:

            G_printingdata.z_offset = G_printingdata.z_offset - G_z_offset;

            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "offdet.z_offset.txt=\"%0.3f\"", G_printingdata.z_offset);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":80625,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_GCODE_OFFSET Z_ADJUST=-%0.3f MOVE=1\"}}", G_z_offset);
            Websocket_pthread_client_send(Lo_send);

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x2D)
    {

        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0600:

            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            G_printingdata.extrude_factor = *cmd;

            // printf("G_printingdata.extrude_factor : %d\n", G_printingdata.extrude_factor);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":80821,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", G_printingdata.extrude_factor);
            // printf("Lo_send :%s", Lo_send);
            Websocket_pthread_client_send(Lo_send);

            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "flow.flowdata.txt=\"%d%%\"", G_printingdata.extrude_factor);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "flow.sp.val=%d", G_printingdata.extrude_factor);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x0401:

            if (G_printingdata.extrude_factor > 10)
            {
                if (G_printingdata.extrude_factor > 10 && G_printingdata.extrude_factor <= 20)
                {
                    G_printingdata.extrude_factor = 10;
                }

                if (G_printingdata.extrude_factor > 20)
                {
                    G_printingdata.extrude_factor = G_printingdata.extrude_factor - 10;
                }

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":80821,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", G_printingdata.extrude_factor);
                // printf("Lo_send :%s", Lo_send);
                Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "flow.flowdata.txt=\"%d%%\"", G_printingdata.extrude_factor);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "flow.sp.val=%d", G_printingdata.extrude_factor);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x0701:

            if (G_printingdata.extrude_factor < 150)
            {
                if (G_printingdata.extrude_factor >= 140 && G_printingdata.extrude_factor < 150)
                {
                    G_printingdata.extrude_factor = 150;
                }

                if (G_printingdata.extrude_factor < 140)
                {
                    G_printingdata.extrude_factor = G_printingdata.extrude_factor + 10;
                }

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":80821,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", G_printingdata.extrude_factor);
                // printf("Lo_send :%s", Lo_send);
                Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "flow.flowdata.txt=\"%d%%\"", G_printingdata.extrude_factor);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "flow.sp.val=%d", G_printingdata.extrude_factor);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x1601:

            if (G_printingdata.extrude_factor < 150)
            {

                G_printingdata.extrude_factor = G_printingdata.extrude_factor + 1;

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":81221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", G_printingdata.extrude_factor);
                // printf("Lo_send :%s", Lo_send);
                Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "flow.sp.val=%d", G_printingdata.extrude_factor);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x1602:

            if (G_printingdata.extrude_factor < 145)
            {

                G_printingdata.extrude_factor = G_printingdata.extrude_factor + 5;

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":80831,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", G_printingdata.extrude_factor);
                // printf("Lo_send :%s", Lo_send);
                Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "flow.sp.val=%d", G_printingdata.extrude_factor);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x1603:

            if (G_printingdata.extrude_factor < 140)
            {

                G_printingdata.extrude_factor = G_printingdata.extrude_factor + 10;

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":82821,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", G_printingdata.extrude_factor);
                // printf("Lo_send :%s", Lo_send);
                Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "flow.sp.val=%d", G_printingdata.extrude_factor);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x1501:

            if (G_printingdata.extrude_factor > 0)
            {

                G_printingdata.extrude_factor = G_printingdata.extrude_factor - 1;

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":80821,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", G_printingdata.extrude_factor);
                // printf("Lo_send :%s", Lo_send);
                Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "flow.sp.val=%d", G_printingdata.extrude_factor);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x1502:

            if (G_printingdata.extrude_factor > 5)
            {

                G_printingdata.extrude_factor = G_printingdata.extrude_factor - 5;

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":80821,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", G_printingdata.extrude_factor);
                // printf("Lo_send :%s", Lo_send);
                Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "flow.sp.val=%d", G_printingdata.extrude_factor);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x1503:

            if (G_printingdata.extrude_factor > 10)
            {

                G_printingdata.extrude_factor = G_printingdata.extrude_factor - 10;

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":80821,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", G_printingdata.extrude_factor);
                // printf("Lo_send :%s", Lo_send);
                Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "flow.sp.val=%d", G_printingdata.extrude_factor);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x2E)
    {
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0101:
            clean_plr_data();
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;

        case 0x0201:
            plr_data.states = 1;
            start_plr_print();
            break;
        }
    }

    if (*cmd == 0x30)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        // 英文
        case 0x0101:
            G_Language = 0;
            main_Systemsave();
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "G_language=0", strlen("G_language=0"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;
        // 简体中文
        case 0x0201:
            G_Language = 1;
            main_Systemsave();
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "G_language=1", strlen("G_language=1"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;
        // 繁体中文
        case 0x0301:
            G_Language = 2;
            main_Systemsave();
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "G_language=2", strlen("G_language=2"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;
        // 日语
        case 0x0401:
            G_Language = 3;
            main_Systemsave();
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "G_language=3", strlen("G_language=3"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;
        default:
            break;
        }
    }

    if (*cmd == 0x31)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0201:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":53209,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\"}}", 200);
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0301:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E1 F300\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0302:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E10 F300\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0303:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E20 F300\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0304:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E50 F300\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0401:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E-1 F300\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0402:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E-10 F300\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0403:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E-20 F300\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0404:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E-50 F300\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0E01:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X-25 F7800\\n      G90\"}}");
            Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":51173,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 Y-25 F7800\\n      G90\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0F01:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28 X\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x1001:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X25 F7800\\n      G90\"}}");
            Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":51975,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 Y25 F7800\\n      G90\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x1201:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x1401:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 T1\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x1402:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 T2\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x1403:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 T3\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x1404:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 T4\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x1405:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B1\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x1406:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B2\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x1407:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B3\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x1408:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B4\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x2301:
            if (utils_get_videosater() == 1)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "sw0.val=1", strlen("sw0.val=1"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x2201:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":52524,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G90\\nM140 S60 \\nM104 S140 \\nG28\\nG90\\nM106 S255\\nBED_MESH_CLEAR     \\nBED_MESH_CALIBRATE PROFILE=phrozen  \\nSAVE_CONFIG\\n\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        default:
            break;
        }
    }

    if (*cmd == 0x32)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {

        case 0x0400:

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":52573,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_KINEMATIC_POSITION Z=100\"}}");
            Websocket_pthread_client_send(Lo_send);
            usleep(100);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 z180 F600\\n      G90\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x33)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {

        case 0x0501:

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":13573,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            Websocket_pthread_client_send(Lo_send);
            sleep(2);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":53777,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G90\\n    G1 X310 Y290 F8000\"}}");
            Websocket_pthread_client_send(Lo_send);
            G_Cutting_blade_position = 310;

            break;

        case 0x0701:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X-1 F600\\n      G90\"}}");
            Websocket_pthread_client_send(Lo_send);
            G_Cutting_blade_position--;
            break;

        case 0x0801:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":51763,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X1 F600\\n      G90\"}}");
            Websocket_pthread_client_send(Lo_send);
            G_Cutting_blade_position++;
            break;

        case 0x0A01:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X-50 F600\\n      G90\"}}");
            Websocket_pthread_client_send(Lo_send);

#if MAIN_VERSION == MKS_VERSION
            modify_config_file("/home/mks/printer_data/config/printer.cfg", "fila_cut_x_pos", G_Cutting_blade_position);
#else
            modify_config_file("/home/prz/printer_data/config/printer.cfg", "fila_cut_x_pos", G_Cutting_blade_position);
#endif

            main_Systemsave();
            break;

        default:
            break;
        }
    }

    if (*cmd == 0x34)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0301:

#if MAIN_VERSION == MKS_VERSION
            read_bed_mesh_points("/home/mks/printer_data/config/printer.cfg", points);
#else
            read_bed_mesh_points("/home/prz/printer_data/config/printer.cfg", points);
#endif

            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "phrozen.txt=\"%.6f\"", G_max_points_value - G_min_points_value);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            for (Lo_i = 1; Lo_i <= 36; Lo_i++)
            {
                if (points[Lo_i] > 0.2)
                {
                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "data%d.txt=\"%.2f\"", Lo_i, points[Lo_i]);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "data%d.bco=63488", Lo_i);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else if (points[Lo_i] < -0.2)
                {
                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "data%d.txt=\"%.2f\"", Lo_i, points[Lo_i]);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "data%d.bco=1055", Lo_i);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else
                {
                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "data%d.txt=\"%.2f\"", Lo_i, points[Lo_i]);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "data%d.bco=31793", Lo_i);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
                usleep(10);
            }

            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "data.txt=\"%.3f %.3f %.3f %.3f %.3f %.3f \\r%.3f %.3f %.3f %.3f %.3f %.3f \\r%.3f %.3f %.3f %.3f %.3f %.3f \\r%.3f %.3f %.3f %.3f %.3f %.3f \\r%.3f %.3f %.3f %.3f %.3f %.3f \\r%.3f %.3f %.3f %.3f %.3f %.3f \"",
            //     points[1], points[2], points[3], points[4], points[5],points[6],
            //     points[7], points[8], points[9], points[10], points[11],points[12],
            //     points[13],points[14], points[15], points[16], points[17],points[18],
            //     points[19], points[20],points[21], points[22], points[23],points[24],
            //     points[25], points[26], points[27], points[28], points[29],points[30],
            //     points[31], points[32], points[33], points[34], points[35], points[36]);
            // printf("Lo_send:%s\n",Lo_send);
            // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x35)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {

            // case 0x0601:
            //     extractColorsFromFile("qwem.gcode");

            //     printf("Found %d colors:\n", colorSet.count);
            //     for (int i = 0; i < colorSet.count; ++i)
            //     {
            //         printf("%s\n", colorSet.colors[i]);
            //         color_convert(colorSet.colors[i], &colorSet.ui_colors[i], HEX_TO_RGB_INT);
            //         printf("%d\n", colorSet.ui_colors[i]);

            //         pthread_mutex_lock(&G_UartMute);
            //         memset(Lo_send, 0, 256);
            //         sprintf(Lo_send, "polychrome.color_r%d.bco=%d", i, colorSet.ui_colors[i]);
            //         Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            //         usleep(10);
            //         memset(Lo_send, 0, 256);
            //         sprintf(Lo_send, "polychrome.color_r%d.pco=%d", i, colorSet.ui_colors[i]);
            //         Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            //         pthread_mutex_unlock(&G_UartMute);
            //     }

            //     break;

        case 0x1001:
            colorSet.Channel_selected = 0;

            break;

        case 0x1002:
            colorSet.Channel_selected = 1;

            break;
        case 0x1003:
            colorSet.Channel_selected = 2;

            break;
        case 0x1004:
            colorSet.Channel_selected = 3;

            break;

        case 0x1401:
            colorSet.Channel_selected_num = 1;

            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "colortxt_%d.txt=\"A%d\"", colorSet.Channel_selected, colorSet.Channel_selected_num);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            colorSet.Chroma_Kit_access[colorSet.Channel_selected] = colorSet.Channel_selected_num;

            writeToJsonFile();
            sleep(1);

            break;
        case 0x1501:
            colorSet.Channel_selected_num = 2;

            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "colortxt_%d.txt=\"A%d\"", colorSet.Channel_selected, colorSet.Channel_selected_num);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            colorSet.Chroma_Kit_access[colorSet.Channel_selected] = colorSet.Channel_selected_num;
            writeToJsonFile();
            sleep(1);

            break;
        case 0x1601:
            colorSet.Channel_selected_num = 3;

            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "colortxt_%d.txt=\"A%d\"", colorSet.Channel_selected, colorSet.Channel_selected_num);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            colorSet.Chroma_Kit_access[colorSet.Channel_selected] = colorSet.Channel_selected_num;
            writeToJsonFile();
            sleep(1);

            break;
        case 0x1701:
            colorSet.Channel_selected_num = 4;

            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "colortxt_%d.txt=\"A%d\"", colorSet.Channel_selected, colorSet.Channel_selected_num);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            colorSet.Chroma_Kit_access[colorSet.Channel_selected] = colorSet.Channel_selected_num;
            writeToJsonFile();
            sleep(1);

            break;

        case 0x1801:
            G_ams_ui_state = 0;
            if (G_active_dev_id == 1 && G_AMSstate == 1)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "popup1.pop_num.val=22", strlen("popup1.pop_num.val=22"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                // ams打印
                pthread_mutex_lock(&G_UartMute);
                if (G_Bedmesh == 0)
                {
                    Utils_sendstring(G_Uartfd, "getready.get_num.val=5", strlen("getready.get_num.val=5"), 0, TRUE);
                }
                else
                {
                    Utils_sendstring(G_Uartfd, "getready.get_num.val=1", strlen("getready.get_num.val=1"), 0, TRUE);
                }

                usleep(10);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "page getready");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "t0.txt=\"%d%%\"", 0);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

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
            }

            break;

        case 0x0601:
            G_ams_ui_state = 0;
            if (G_printplan_states == 1)
            {

                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 2)
            {

                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3 + 1;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 1);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 3)
            {
                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3 + 2;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 2);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 4)
            {
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3;
                Usb_pthread_localSkip(G_localnameset.paga * 3);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 5)
            {

                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3 + 1;
                Usb_pthread_localSkip(G_localnameset.paga * 3 + 1);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 6)
            {
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3 + 2;
                Usb_pthread_localSkip(G_localnameset.paga * 3 + 2);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }

            if (G_printplan_states == 7)
            {
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 8)
            {
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3 + 1;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 1);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 9)
            {
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3 + 2;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 2);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            break;

        default:
            break;
        }
    }

    if (*cmd == 0x37)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x1501:
            G_chamber_fan_data.state = 1;
            G_chamber_fan_data.type = 1;
            G_chamber_fan_data.temp_plan = 20;
            cJSON *data4 = cJSON_CreateObject();
            cJSON_AddStringToObject(data4, "setting", "PLA");
            cJSON_AddBoolToObject(data4, "connected", true);
            send_json_response(G_app_client_fd, "shield_status", NULL, data4);
            usleep(10);
            cJSON_Delete(data4); // 发送后释放 data

            break;
        case 0x1502:
            G_chamber_fan_data.state = 0;
            G_chamber_fan_data.type = 0;
            printf("Turning fan OFF\n");
            run_a_gcode("M106 P3 S0");
            cJSON *data5 = cJSON_CreateObject();
            cJSON_AddStringToObject(data5, "setting", " ");
            cJSON_AddBoolToObject(data5, "connected", false);
            send_json_response(G_app_client_fd, "shield_status", NULL, data5);
            usleep(10);
            cJSON_Delete(data5); // 发送后释放 data

            break;

        case 0x0c01:
            G_chamber_fan_data.state = 1; // PLA
            G_chamber_fan_data.type = 1;
            G_chamber_fan_data.temp_plan = 20;
            cJSON *data = cJSON_CreateObject();
            cJSON_AddStringToObject(data, "setting", "PLA");
            cJSON_AddBoolToObject(data, "connected", true);
            send_json_response(G_app_client_fd, "shield_status", NULL, data);
            usleep(10);
            cJSON_Delete(data); // 发送后释放 data
            break;
        case 0x0c02:
            G_chamber_fan_data.state = 1; // PETG
            G_chamber_fan_data.type = 2;
            G_chamber_fan_data.temp_plan = 25;
            cJSON *data1 = cJSON_CreateObject();
            cJSON_AddStringToObject(data1, "setting", "PETG");
            cJSON_AddBoolToObject(data1, "connected", true);
            send_json_response(G_app_client_fd, "shield_status", NULL, data1);
            usleep(10);
            cJSON_Delete(data1); // 发送后释放 data
            break;

        case 0x0c03:
            G_chamber_fan_data.state = 1;
            G_chamber_fan_data.type = 3;
            G_chamber_fan_data.temp_plan = 80;
            break;

        case 0x0c04:
            G_chamber_fan_data.state = 1; // TPU
            G_chamber_fan_data.type = 4;
            G_chamber_fan_data.temp_plan = 20;
            cJSON *data2 = cJSON_CreateObject();
            cJSON_AddStringToObject(data2, "setting", "TPU");
            cJSON_AddBoolToObject(data2, "connected", true);
            send_json_response(G_app_client_fd, "shield_status", NULL, data2);
            usleep(10);
            cJSON_Delete(data2); // 发送后释放 data
            break;

        case 0x0c05:
            G_chamber_fan_data.state = 1; // TPE
            G_chamber_fan_data.type = 5;
            G_chamber_fan_data.temp_plan = 20;
            cJSON *data3 = cJSON_CreateObject();
            cJSON_AddStringToObject(data3, "setting", "TPE");
            cJSON_AddBoolToObject(data3, "connected", true);
            send_json_response(G_app_client_fd, "shield_status", NULL, data3);
            usleep(10);
            cJSON_Delete(data3); // 发送后释放 data

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x38)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x1801:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 x-0.5 F6000\\n      G90\"}}");
            Websocket_pthread_client_send(Lo_send);
            G_Discharge_box_position = G_Discharge_box_position - 0.5;
            break;
        case 0x1901:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":51243,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 x0.5 F6000\\n      G90\"}}");
            Websocket_pthread_client_send(Lo_send);
            G_Discharge_box_position = G_Discharge_box_position + 0.5;
            break;

        case 0x1201:
            G_Discharge_box_position = G_Discharge_box_position + 0.5;

#if MAIN_VERSION == MKS_VERSION
            modify_config_file_new("/home/mks/printer_data/config/printer_gcode_macro.cfg", "variable_g_spitting_start_x", TYPE_DOUBLE, G_Discharge_box_position);
#else
            modify_config_file_new("/home/prz/printer_data/config/printer_gcode_macro.cfg", "variable_g_spitting_start_x", TYPE_DOUBLE, G_Discharge_box_position);
#endif

            system("sync");
            if (G_check_print == 1)
            {
                // 第一次打印
                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E20 F300\"}}");
                // Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
                usleep(10);
                G_First_calibrationNum = 1;
                Utils_sendstring(G_Uartfd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "{\"id\":59211,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
                // Websocket_pthread_client_send(Lo_send);

                // sleep(1);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E-10 F300\"}}");
                Websocket_pthread_client_send(Lo_send);
                sleep(1);
                run_a_gcode("M106 S255");
                sleep(3);
                run_a_gcode("G1 X149 Y321 F8000");
                sleep(1);
                run_a_gcode("M106 S0");
                sleep(1);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
                Websocket_pthread_client_send(Lo_send);

                sleep(1);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
                Websocket_pthread_client_send(Lo_send);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
                Websocket_pthread_client_send(Lo_send);

                G_printingdata.extruder_data_sta = 1;
                G_printingdata.print_test = 1;
                G_webreadfd = 7;
            }
            if (G_check_print == 2)
            {
                // 第一次打印
                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E20 F300\"}}");
                // Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
                usleep(10);
                G_First_calibrationNum = 1;
                Utils_sendstring(G_Uartfd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "{\"id\":59118,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
                // Websocket_pthread_client_send(Lo_send);

                // sleep(1);

                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E-10 F300\"}}");
                // Websocket_pthread_client_send(Lo_send);
                // sleep(1);
                // run_a_gcode("M106 S255");
                // sleep(5);
                // run_a_gcode("G1 X149 Y321 F8000");
                // sleep(1);
                // run_a_gcode("M106 S0");
                // sleep(1);

                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E-10 F300\"}}");
                // Websocket_pthread_client_send(Lo_send);

                // sleep(1);
                // run_a_gcode("G1 X149 Y321 F8000");
                // sleep(1);

                memset(Lo_send, 0, 256);
                strcat(Lo_send, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
                Websocket_pthread_client_send(Lo_send);

                sleep(1);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
                Websocket_pthread_client_send(Lo_send);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
                Websocket_pthread_client_send(Lo_send);

                G_printingdata.extruder_data_sta = 1;
                G_printingdata.print_test = 2;
                G_webreadfd = 7;
            }
            if (G_check_print == 3)
            {
                // 跳过列印测试
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
                usleep(10);
                G_First_calibrationNum = 1;
                Utils_sendstring(G_Uartfd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                memset(Lo_send, 0, 256);
                strcat(Lo_send, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
                Websocket_pthread_client_send(Lo_send);

                sleep(1);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
                Websocket_pthread_client_send(Lo_send);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
                Websocket_pthread_client_send(Lo_send);

                G_printingdata.extruder_data_sta = 1;

                G_webreadfd = 7;
            }
            if (G_check_print == 4)
            {
                // 跳过列印测试
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
                usleep(10);
                G_First_calibrationNum = 1;
                Utils_sendstring(G_Uartfd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                memset(Lo_send, 0, 256);
                strcat(Lo_send, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
                Websocket_pthread_client_send(Lo_send);

                sleep(1);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
                Websocket_pthread_client_send(Lo_send);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
                Websocket_pthread_client_send(Lo_send);

                G_printingdata.extruder_data_sta = 1;

                G_webreadfd = 7;
            }
            if (G_check_print == 5)
            {

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":53777,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SAVE_CONFIG\"}}");
                Websocket_pthread_client_send(Lo_send);
                G_webreadfd = 7;

                sleep(15);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "her_data.val=3", strlen("her_data.val=3"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "page herdware", strlen("page herdware"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis ex_pic,1", strlen("vis ex_pic,1"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                G_webreadfd = 1;
                Websocket_pthread_client_send(G_info);
                usleep(50);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
                Websocket_pthread_client_send(Lo_send);
            }
            G_check_print = 0;
            break;

        default:
            break;
        }
    }

    if (*cmd == 0x39)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0F04:
            // memset(Lo_send, 0, 256);
            // strcat(Lo_send, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=200\"}}");
            // Websocket_pthread_client_send(Lo_send);
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page cutt_checking", strlen("page cutt_checking"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "check_num.val=1", strlen("check_num.val=1"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            run_a_gcode("G28 Y");
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);
            run_a_gcode("P2 A3");
            sleep(20);
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "pop2_num.val=25", strlen("pop2_num.val=25"), 0, TRUE);
            usleep(10);
            pthread_mutex_unlock(&G_UartMute);
            break;

        case 0x0F03:
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=220\"}}");
            Websocket_pthread_client_send(Lo_send);
            break;

        case 0x0F01:
            if (G_printer_position_z < 50)
            {
                run_a_gcode("G91");
                run_a_gcode("G1 Z10");
                run_a_gcode("G90");
                usleep(500);
            }
            run_a_gcode("G28 Y");
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":53777,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G90\\n    G1 X310 Y260 F6000\"}}");
            Websocket_pthread_client_send(Lo_send);
            G_Cutting_blade_position = 310;
            break;

        case 0x0F02:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X-50 F600\\n      G90\"}}");
            Websocket_pthread_client_send(Lo_send);

#if MAIN_VERSION == MKS_VERSION
            modify_config_file("/home/mks/printer_data/config/printer.cfg", "fila_cut_x_pos", G_Cutting_blade_position);
#else
            modify_config_file("/home/prz/printer_data/config/printer.cfg", "fila_cut_x_pos", G_Cutting_blade_position);
#endif

            main_Systemsave();
            system("sync");

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":53777,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SAVE_CONFIG\"}}");
            Websocket_pthread_client_send(Lo_send);
            G_webreadfd = 7;

            sleep(15);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "her_data.val=2", strlen("her_data.val=2"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page herdware", strlen("page herdware"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "vis cut1_pic,1", strlen("vis cut1_pic,1"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            G_webreadfd = 1;

            Websocket_pthread_client_send(G_info);
            usleep(50);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=0\"}}");
            Websocket_pthread_client_send(Lo_send);
            usleep(50);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x1701:
            memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X-1 F600\\n      G90\"}}");
            sprintf(Lo_send, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E30 F300\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x1702:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X-1 F600\\n      G90\"}}");
            Websocket_pthread_client_send(Lo_send);
            G_Cutting_blade_position--;
            break;

        case 0x1703:
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":51763,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X1 F600\\n      G90\"}}");
            Websocket_pthread_client_send(Lo_send);
            G_Cutting_blade_position++;
            break;

        default:
            break;
        }
    }

    if (*cmd == 0x3D)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        uint8_t frameData_payload_dataJSON[512] = {0};
        switch (Lo_idaddres)
        {

        case 0x0F00:
            G_ota_data.cancel_state = 0;

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            if (G_printingdata.free_ram < 0.2)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "popup1.pop_num.val=25", strlen("popup1.pop_num.val=25"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                // 检查网络 无网络直接退出
                if (utils_get_local_ip() != NULL)
                {
                    // // 有更新啧提示更新信息
                    // // 跳转更新
                    printf("在线升级发送检查更新！\n");
                    printf("在线升级发送检查更新！%d\n", G_ota_client_fd);

                    // // FW_VERSION
                    //  构造 data 对象
                    if (G_ota_client_fd != -1)
                    {
                        printf("在线升级发送检查更新！%d\n", G_ota_client_fd);
                        cJSON *data = cJSON_CreateObject();

                        cJSON_AddNumberToObject(data, "old_version", FW_VERSION);

                        if (G_AMSstate == 1)
                        {
                            cJSON_AddNumberToObject(data, "ams_version", G_version_info.v_AMS_SN1.fwVersion); //
                        }
                        else
                        {
                            cJSON_AddNumberToObject(data, "ams_version", 0);
                        }

                        send_json_response(G_ota_client_fd, "ota_update_check", NULL, data);
                        cJSON_Delete(data); // 发送后释放 data
                    }
                    else
                    {
                        printf("连接中 %d\n", G_ota_client_fd);
                        launch_single_instance(OTA_PROCESS);
                        sleep(15);
                        printf("连接后 %d\n", G_ota_client_fd);
                        if (G_ota_client_fd != -1)
                        {
                            printf("在线升级发送检查更新！%d\n", G_ota_client_fd);
                            cJSON *data = cJSON_CreateObject();
                            cJSON_AddNumberToObject(data, "old_version", FW_VERSION);
                            send_json_response(G_ota_client_fd, "ota_update_check", NULL, data);
                            cJSON_Delete(data); // 发送后释放 data
                        }
                        else
                        {
                            pthread_mutex_lock(&G_UartMute);
                            Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                            usleep(10);
                            Utils_sendstring(G_Uartfd, "pop_num.val=27", strlen("pop_num.val=27"), 0, TRUE);
                            usleep(10);
                            // Utils_sendstring(G_Uartfd, "pop_txt.txt=\"未连接成功！\"", strlen("pop_txt.txt=\"未连接成功！\""), 0, TRUE);
                            pthread_mutex_unlock(&G_UartMute);
                        }
                    }
                }
                else
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "pop_num.val=3", strlen("pop_num.val=3"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
            }
            break;

        case 0x1500:
            G_ota_data.cancel_state = 1;
            G_ota_data.download_time = 0;

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            sleep(2);

            if (G_ota_client_fd != -1)
            {
                printf("Lo_i : %d\n", Lo_i);
                printf("ota_update_nodowm_check Lo_i : %d\n", Lo_i);
                cJSON *data = cJSON_CreateObject();
                cJSON_AddNumberToObject(data, "old_version", FW_VERSION);
                if (G_AMSstate == 1)
                {
                    cJSON_AddNumberToObject(data, "ams_version", G_version_info.v_AMS_SN1.fwVersion); //
                }
                else
                {
                    cJSON_AddNumberToObject(data, "ams_version", 0);
                }
                send_json_response(G_ota_client_fd, "ota_update_cancel_dowming", NULL, data);
                cJSON_Delete(data); // 发送后释放 data
            }

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            sleep(2);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page update_check", strlen("page update_check"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        default:
            break;
        }
    }

    if (*cmd == 0x3C)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x0900:
            G_app_data.ui_state = 0;
            break;

        case 0x0901:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "pop2_num.val=26", strlen("pop2_num.val=26"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;

        default:
            break;
        }
    }

    if (*cmd == 0xAA)
    {
        // printf("parse_cmd :");
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        switch (Lo_idaddres)
        {
        case 0x1503:

            G_state = -3;

            break;
        case 0x1504:
            // printf("aa 1504 \n");
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":64577,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_CANCEL\"}}");
            Websocket_pthread_client_send(Lo_send);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // Websocket_pthread_client_send(Lo_send);
            Websocket_pthread_client_send(G_info);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
            Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
            Websocket_pthread_client_send(Lo_send);

            G_webreadfd = 1;

            break;
        case 0x1505:
            // printf("aa 1505 \n");
            // G_Suspend = 0;
            // G_Resume = 1;

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;
        case 0x1506:
            // printf("aa 1506 \n");
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page check", strlen("page check"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "check.pic=40", strlen("check.pic=40"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x1507:

            G_check_print = 3;
            G_Discharge_box_position = 124;
            if (G_printer_position_z < 50)
            {
                run_a_gcode("G91");
                run_a_gcode("G1 Z10");
                run_a_gcode("G90");
                usleep(500);
            }
            run_a_gcode("G28 Y");
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "c_cail.c_cail_num.val=1", strlen("c_cail.c_cail_num.val=1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page c_cail", strlen("page c_cail"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);
            run_a_gcode("G90");
            sleep(1);
            run_a_gcode("G1 X149 Y290 F4000");
            sleep(1);
            run_a_gcode("G1 X149 Y321 F4000");
            sleep(1);
            run_a_gcode("G1 X124 Y321 F4000");
            sleep(1);
            /*

            // 跳过列印测试
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
            usleep(10);
            G_First_calibrationNum = 1;
            Utils_sendstring(G_Uartfd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            Websocket_pthread_client_send(Lo_send);

            sleep(1);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
            Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
            Websocket_pthread_client_send(Lo_send);

            G_printingdata.extruder_data_sta = 1;

            G_webreadfd = 7;

            */

            break;

        case 0x1508:
            if (G_AMSstate == 1)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page check", strlen("page check"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "check.pic=43", strlen("check.pic=43"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b5,0", strlen("vis b5,0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b6,0", strlen("vis b6,0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b0,1", strlen("vis b0,1"), 0, TRUE);

                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b1,1", strlen("vis b1,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b2,1", strlen("vis b2,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b3,0", strlen("vis b3,0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b4,0", strlen("vis b4,0"), 0, TRUE);
                // usleep(10);
                pthread_mutex_unlock(&G_UartMute);
            }
            if (G_AMSstate == 0)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page check", strlen("page check"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b5,0", strlen("vis b5,0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b6,0", strlen("vis b6,0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b0,1", strlen("vis b0,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "check.pic=46", strlen("check.pic=46"), 0, TRUE);

                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b3,1", strlen("vis b3,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b4,1", strlen("vis b4,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b1,0", strlen("vis b1,0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis b2,0", strlen("vis b2,0"), 0, TRUE);
                // usleep(10);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x1509:
            G_check_print = 4;
            G_Discharge_box_position = 124;
            if (G_printer_position_z < 50)
            {
                run_a_gcode("G91");
                run_a_gcode("G1 Z10");
                run_a_gcode("G90");
                usleep(500);
            }
            run_a_gcode("G28 Y");
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "c_cail.c_cail_num.val=1", strlen("c_cail.c_cail_num.val=1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page c_cail", strlen("page c_cail"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);
            run_a_gcode("G90");
            sleep(1);
            run_a_gcode("G1 X149 Y290 F4000");
            sleep(1);
            run_a_gcode("G1 X149 Y321 F4000");
            sleep(1);
            run_a_gcode("G1 X124 Y321 F4000");
            sleep(1);
            /*
            // 跳过列印测试
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
            usleep(10);
            G_First_calibrationNum = 1;
            Utils_sendstring(G_Uartfd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            Websocket_pthread_client_send(Lo_send);

            sleep(1);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
            Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
            Websocket_pthread_client_send(Lo_send);

            G_printingdata.extruder_data_sta = 1;

            G_webreadfd = 7;
            */
            break;

        case 0x150A:

            pthread_mutex_lock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "settem.t0.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater : (int)(G_printingdata.heater * 1.8 + 32));
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);

            Utils_sendstring(G_Uartfd, "page settem", strlen("page settem"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "settem.pic=141", strlen("settem.pic=141"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            break;
        case 0x150B:
            pthread_mutex_lock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "settem.t0.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder : (int)(G_printingdata.extruder * 1.8 + 32));
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);

            Utils_sendstring(G_Uartfd, "page settem", strlen("page settem"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "settem.pic=142", strlen("settem.pic=142"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            break;
        case 0x150C:
            // pthread_mutex_lock(&G_UartMute);

            // Utils_sendstring(G_Uartfd, "page extruder", strlen("page extruder"), 0, TRUE);
            // usleep(10);
            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "extruder.bex.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder : (int)(G_printingdata.extruder * 1.8 + 32));
            // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

            // pthread_mutex_unlock(&G_UartMute);
            if (G_extern_return == 2)
            {
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page filament", strlen("page filament"), 0, TRUE);
                usleep(10);
                usleep(10);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "filament.bex.txt=\"%d\"", 0);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);

                Utils_sendstring(G_Uartfd, "page monochrome", strlen("page monochrome"), 0, TRUE);
                usleep(10);
                usleep(10);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "monochrome.bex.txt=\"%d\"", 0);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x150F:
            pthread_mutex_lock(&G_UartMute);

            Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);

            G_webreadfd = 1;

            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x1520:
            if (G_calibration == 6)
            {

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page cutt_checking", strlen("page cutt_checking"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "check_num.val=1", strlen("check_num.val=1"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            if (G_calibration == 5)
            {

                pthread_mutex_lock(&G_UartMute);
                // Utils_sendstring(G_Uartfd, "auto.work.pic=385", strlen("auto.work.pic=385"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "auto.p0.pic=182", strlen("auto.p0.pic=182"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "work.x=190", strlen("work.x=190"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis work,0", strlen("vis work,0"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis gm0,1", strlen("vis gm0,1"), 0, TRUE);
                Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "auto_num.val=4", strlen("auto_num.val=4"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            if (G_calibration == 4)
            {

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "auto_num.val=1", strlen("auto_num.val=1"), 0, TRUE);
                // Utils_sendstring(G_Uartfd, "auto.p0.pic=21", strlen("auto.p0.pic=21"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis t0,1", strlen("vis t0,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "tm0.en=1", strlen("tm0.en=1"), 0, TRUE);
                usleep(10);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "auto.t0.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_data : (int)(G_printingdata.extruder_data * 1.8 + 32));
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "auto.t1.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater_data : (int)(G_printingdata.heater_data * 1.8 + 32));
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }

            if (G_calibration == 1)
            {

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "auto_num.val=2", strlen("auto_num.val=2"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            if (G_calibration == 2)
            {

                pthread_mutex_lock(&G_UartMute);

                // Utils_sendstring(G_Uartfd, "auto.work.pic=19", strlen("auto.work.pic=19"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "auto.p0.pic=182", strlen("auto.p0.pic=182"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "work.x=235", strlen("work.x=235"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis work,1", strlen("vis work,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis gm0,1", strlen("vis gm0,1"), 0, TRUE);
                Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "auto_num.val=5", strlen("auto_num.val=5"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }

            if (G_calibration == 3)
            {
                pthread_mutex_lock(&G_UartMute);

                // Utils_sendstring(G_Uartfd, "auto.work.pic=18", strlen("auto.work.pic=18"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "auto.p0.pic=182", strlen("auto.p0.pic=182"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "work.x=248", strlen("work.x=248"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis work,1", strlen("vis work,1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "vis gm0,1", strlen("vis gm0,1"), 0, TRUE);
                Utils_sendstring(G_Uartfd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "auto_num.val=3", strlen("auto_num.val=3"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x1521:

            // memset(Lo_send, 0, 256);
            // strcat(Lo_send, "{\"id\":16785,\"method\":\"printer.emergency_stop\",\"jsonrpc\":\"2.0\"}");
            // Websocket_pthread_client_send(Lo_send);

            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);
            // G_herdware_data.state = 1;

            // G_state = -5;

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":16785,\"method\":\"printer.emergency_stop\",\"jsonrpc\":\"2.0\"}");
            Websocket_pthread_client_send(Lo_send);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            G_herdware_data.state = 1;

            G_state = -6;

            break;

        case 0x1522:

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":83902,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p1 e%d\"}}", G_Passage);
            Websocket_pthread_client_send(Lo_send);

            // pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "pop2_num.val=16", strlen("pop2_num.val=16"), 0, TRUE);
            // pthread_mutex_unlock(&G_UartMute);

            G_Passage = 0;

            break;

        case 0x1523:

            // pthread_mutex_lock(&G_UartMute);

            // Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);

            // usleep(10);
            // Utils_sendstring(G_Uartfd, "p0.pic=276", strlen("p0.pic=276"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "resume.y=350", strlen("resume.y=350"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "but.y=326", strlen("but.y=326"), 0, TRUE);

            // pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x1524:

            G_choosedata_multi_local.sum = 0;
            memset(G_choosedata_multi_local.G_choosedata, 0, 200);
            G_choosedata_multi_usb.sum = 0;
            memset(G_choosedata_multi_usb.G_choosedata, 0, 200);

            if (G_Choose == 1)
            {
                // printf("0xFF01\n");
                utils_usb_fddir(G_UsbPath);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                Usb_pthread_usbchooseSend("choose");
            }
            if (G_Choose == 2)
            {
                utils_local_fddir(G_LocalPath);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                Usb_pthread_localchooseSend("choose");
            }
            break;

        case 0x1525:
            if (G_Choose == 1)
            {
                for (Lo_i = 0; Lo_i < G_usbnameset.sum; Lo_i++)
                {
                    if (G_choosedata_multi_usb.G_choosedata[Lo_i] == 1)
                    {
                        utils_delete_usb_localdata(Lo_i, G_Choose);
                    }
                }
            }
            if (G_Choose == 2)
            {
                for (Lo_i = 0; Lo_i < G_localnameset.sum; Lo_i++)
                {
                    if (G_choosedata_multi_local.G_choosedata[Lo_i] == 1)
                    {
                        utils_delete_usb_localdata(Lo_i, G_Choose);
                    }
                }
            }

            G_choosedata_multi_local.sum = 0;
            memset(G_choosedata_multi_local.G_choosedata, 0, 200);
            G_choosedata_multi_usb.sum = 0;
            memset(G_choosedata_multi_usb.G_choosedata, 0, 200);

            if (G_Choose == 1)
            {
                utils_usb_fddir(G_UsbPath);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                usleep(10);

                Usb_pthread_usbchooseSend("choose");
            }
            if (G_Choose == 2)
            {
                utils_local_fddir(G_LocalPath);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                usleep(10);

                Usb_pthread_localchooseSend("choose");
            }

            break;

        case 0x1526:
            G_choosedata.stats = 1;
            for (Lo_i = 0; Lo_i < G_usbnameset.sum; Lo_i++)
            {
                if (G_choosedata_multi_usb.G_choosedata[Lo_i] == 1)
                {
                    if (utils_cope_datastates(Lo_i, G_Choose) == 1)
                    {
                        Lo_i = 9999;
                        break;
                    }
                }
            }

            if (Lo_i == 9999)
            {
                G_choosedata.stats = 0;
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop2_num.val=15", strlen("pop2_num.val=15"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                // memset(Lo_send, 0, 256);

                // sprintf(Lo_send, "{\"id\":89052,\"method\":\"server.files.copy\",\"jsonrpc\":\"2.0\",\"params\":{\"source\":\"gcodes%s\",\"dest\":\"gcodes/%s\"}}", G_choosedata.Pname, G_choosedata.name);
                // Websocket_pthread_client_send(Lo_send);

                // // printf("Lo_send :%s\n", Lo_send);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis banx,1", strlen("vis banx,1"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&G_UartMute);

                G_choosedata_multi_usb.dele_now = 0;
                for (Lo_i = 0; Lo_i < G_usbnameset.sum; Lo_i++)
                {
                    if (G_choosedata_multi_usb.G_choosedata[Lo_i] == 1)
                    {

                        printf("(89052-G_usbnameset.sum + G_choosedata_multi_usb.dele_now) :%d\n", (89052 - G_choosedata_multi_usb.sum + G_choosedata_multi_usb.dele_now + 1));
                        utils_cope_data(Lo_i, G_Choose, (89052 - G_choosedata_multi_usb.sum + G_choosedata_multi_usb.dele_now + 1), 0);
                        G_choosedata_multi_usb.dele_now++;
                    }
                }
                G_choosedata_multi_usb.dele_now = 0;
            }

            break;
        case 0x1527:
            G_choosedata.stats = 1;

            memset(G_choosedata.name, 0, 128);
            strcat(G_choosedata.name, G_localnameset.local_info[G_localnameset.paga * 3 + G_choosedata.num].name);
            // printf("G_choosedata.name :%s\n", G_choosedata.name);
            memset(G_choosedata.Pname, 0, 128);
            sprintf(G_choosedata.Pname, "/%s/%s", G_localnameset.relativepath, G_localnameset.local_info[G_localnameset.paga * 3 + G_choosedata.num].name);

            for (Lo_i = 0; Lo_i < G_localnameset.sum; Lo_i++)
            {
                if (G_choosedata_multi_local.G_choosedata[Lo_i] == 1)
                {
                    if (utils_cope_datastates(Lo_i, G_Choose) == 1)
                    {
                        Lo_i = 9999;
                        break;
                    }
                }
            }

            if (Lo_i == 9999)
            {
                G_choosedata.stats = 0;
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop2_num.val=15", strlen("pop2_num.val=15"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis banx,1", strlen("vis banx,1"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&G_UartMute);

                G_choosedata_multi_local.dele_now = 0;
                for (Lo_i = 0; Lo_i < G_localnameset.sum; Lo_i++)
                {
                    if (G_choosedata_multi_local.G_choosedata[Lo_i] == 1)
                    {

                        printf("(89052-G_localnameset.sum + G_choosedata_multi_local.dele_now) :%d\n", (89052 - G_choosedata_multi_local.sum + G_choosedata_multi_local.dele_now + 1));
                        utils_cope_data(Lo_i, G_Choose, (89052 - G_choosedata_multi_local.sum + G_choosedata_multi_local.dele_now + 1), 0);
                        G_choosedata_multi_local.dele_now++;
                    }
                }
                G_choosedata_multi_local.dele_now = 0;
            }
            break;

        case 0x1528:

            G_choosedata_multi_local.sum = 0;
            memset(G_choosedata_multi_local.G_choosedata, 0, 200);
            G_choosedata_multi_usb.sum = 0;
            memset(G_choosedata_multi_usb.G_choosedata, 0, 200);

            if (G_Choose == 1)
            {
                utils_usb_fddir(G_UsbPath);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                Usb_pthread_usbchooseSend("choose");
            }
            if (G_Choose == 2)
            {
                utils_local_fddir(G_LocalPath);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                Usb_pthread_localchooseSend("choose");
            }

            break;

        case 0x1529:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "vis banx,1", strlen("vis banx,1"), 0, TRUE);
            usleep(10);
            pthread_mutex_unlock(&G_UartMute);

            break;
        case 0x1530:

            G_choosedata_multi_local.sum = 0;
            memset(G_choosedata_multi_local.G_choosedata, 0, 200);
            G_choosedata_multi_usb.sum = 0;
            memset(G_choosedata_multi_usb.G_choosedata, 0, 200);

            if (G_Choose == 1)
            {
                utils_usb_fddir(G_UsbPath);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                Usb_pthread_usbchooseSend("choose");
            }
            if (G_Choose == 2)
            {
                utils_local_fddir(G_LocalPath);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                Usb_pthread_localchooseSend("choose");
            }

            break;
        case 0x1531:

            if (G_Choose == 1)
            {
                G_choosedata.stats = 1;

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis banx,1", strlen("vis banx,1"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&G_UartMute);

                G_choosedata_multi_usb.dele_now = 0;
                for (Lo_i = 0; Lo_i < G_usbnameset.sum; Lo_i++)
                {
                    if (G_choosedata_multi_usb.G_choosedata[Lo_i] == 1)
                    {

                        printf("(89052-G_usbnameset.sum + G_choosedata_multi_usb.dele_now) :%d\n", (89052 - G_choosedata_multi_usb.sum + G_choosedata_multi_usb.dele_now + 1));
                        utils_cope_data(Lo_i, G_Choose, (89052 - G_choosedata_multi_usb.sum + G_choosedata_multi_usb.dele_now + 1), 1);
                        G_choosedata_multi_usb.dele_now++;
                    }
                }
                G_choosedata_multi_usb.dele_now = 0;
            }
            if (G_Choose == 2)
            {
                G_choosedata.stats = 1;

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis banx,1", strlen("vis banx,1"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&G_UartMute);

                G_choosedata_multi_local.dele_now = 0;
                for (Lo_i = 0; Lo_i < G_localnameset.sum; Lo_i++)
                {
                    if (G_choosedata_multi_local.G_choosedata[Lo_i] == 1)
                    {

                        printf("(89052-G_localnameset.sum + G_choosedata_multi_local.dele_now) :%d\n", (89052 - G_choosedata_multi_local.sum + G_choosedata_multi_local.dele_now + 1));
                        utils_cope_data(Lo_i, G_Choose, (89052 - G_choosedata_multi_local.sum + G_choosedata_multi_local.dele_now + 1), 0);
                        G_choosedata_multi_local.dele_now++;
                    }
                }
                G_choosedata_multi_local.dele_now = 0;
            }

            break;

        case 0x1532:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page history", strlen("page history"), 0, TRUE);
            usleep(10);
            pthread_mutex_unlock(&G_UartMute);
            Usb_pthread_hisSend("history");
            break;
        case 0x1533:

            G_choosedata_multi_his.dele_now = 0;
            for (Lo_i = 0; Lo_i < G_hisnameset.sum; Lo_i++)
            {
                // printf("Lo_i :%d\n", Lo_i);

                // printf("G_hisnameset.sum :%d\n", G_hisnameset.sum);

                if (G_choosedata_multi_his.G_choosedata[Lo_i] == 1)
                {
                    utils_delete_hisdata(Lo_i - G_choosedata_multi_his.dele_now);
                    G_choosedata_multi_his.dele_now++;
                }
            }
            G_choosedata_multi_his.dele_now = 0;

            usleep(100);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page history", strlen("page history"), 0, TRUE);
            usleep(10);
            pthread_mutex_unlock(&G_UartMute);

            Usb_pthread_hisSend("history");

            break;

        case 0x1534:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "system.sys_data.val=1", strlen("system.sys_data.val=1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page system", strlen("page system"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "b0.pic=28", strlen("b0.pic=28"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "b3.pic=26", strlen("b3.pic=26"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "system.pic=299", strlen("system.pic=299"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis temname,0", strlen("vis temname,0"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis time,0", strlen("vis time,0"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis b5,0", strlen("vis b5,0"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis b6,1", strlen("vis b6,1"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis b7,1", strlen("vis b7,1"), 0, TRUE);
            // usleep(10);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x1535: // 恢复出厂

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            // memset(Lo_send, 0, 256);
            // strcat(Lo_send, "{\"id\":52139,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            // Websocket_pthread_client_send(Lo_send);

            // memset(G_MachineName, 0, 32);
            // strcat(G_MachineName, "ARCO");
            // G_SetWaitTime = 120; // 10分钟

            main_SystemReset();                                               // 重置
            utils_Global_Control(G_MachineName, strlen(G_MachineName), 2, 2); // 更新所有页面的机台名字

            utils_local_fddir(G_LocalPath);
            sleep(1);

            for (Lo_i = 0; Lo_i < G_localnameset.sum; Lo_i++)
            {
                if (strcmp(G_localnameset.local_info[Lo_i].type, "folder") == 0)
                {
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":78131,\"method\":\"server.files.delete_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s\",\"force\":true}}", G_localnameset.local_info[Lo_i].name);
                    Websocket_pthread_client_send(Lo_send);
                }
                else
                {
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":47171,\"method\":\"server.files.delete_file\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s\"}}", G_localnameset.local_info[Lo_i].name);
                    Websocket_pthread_client_send(Lo_send);
                }
            }

            sleep(1);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":99272,\"method\":\"server.history.reset_totals\",\"jsonrpc\":\"2.0\"}");
            Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":12394,\"method\":\"server.history.delete_job\",\"jsonrpc\":\"2.0\",\"params\":{\"all\":true}}");
            Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
            Websocket_pthread_client_send(Lo_send);

            sleep(3);

#if MAIN_VERSION == MKS_VERSION
            // 定义要执行的shell命令//////////////////
            char L_path_rm[256] = {0};
            sprintf(L_path_rm, "rm %s", "/home/mks/printer_data/gcodes/FDM_TEST.gcode");
            const char *command_rm = L_path_rm;
            printf("command:%s\n", command_rm);

            // 执行shell命令
            system(command_rm);
            sleep(1);
            system("rm /home/mks/printer_data/gcodes/Chroma_Kit_TEST.gcode");

            sleep(1);

            char L_path[256] = {0};
            sprintf(L_path, "cp -f %s %s", "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.gcode", "/home/mks/printer_data/gcodes/");
            const char *command = L_path;
            printf("command:%s\n", command);

            // 执行shell命令
            system(command);
            sleep(1);
            system("cp -f /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/Chroma_Kit_TEST.gcode /home/mks/printer_data/gcodes/");
            sleep(1);
            //////////////////////////////////////
#else
            // 定义要执行的shell命令//////////////////
            char L_path_rm[256] = {0};
            sprintf(L_path_rm, "rm %s", "/home/prz/printer_data/gcodes/FDM_TEST.gcode");
            const char *command_rm = L_path_rm;
            printf("command:%s\n", command_rm);

            // 执行shell命令
            system(command_rm);
            sleep(1);
            system("rm /home/prz/printer_data/gcodes/Chroma_Kit_TEST.gcode");

            sleep(1);

            char L_path[256] = {0};
            sprintf(L_path, "cp -f %s %s", "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.gcode", "/home/prz/printer_data/gcodes/");
            const char *command = L_path;
            printf("command:%s\n", command);

            // 执行shell命令
            system(command);
            sleep(1);
            system("cp -f /home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/Chroma_Kit_TEST.gcode /home/prz/printer_data/gcodes/");
            sleep(1);
            //////////////////////////////////////
#endif

            system("sync");

            sleep(1);

            clear_wifi_networks();

            sleep(5);

            pthread_mutex_lock(&G_UartMute);
            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "system.time.txt=\"%d min\"", (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 10);
            // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "system.sys_data.val=0", strlen("system.sys_data.val=0"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "page system", strlen("page system"), 0, TRUE);
            Utils_sendstring(G_Uartfd, "page first", strlen("page first"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x1536: // 删除本地文件记录

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            utils_local_fddir(G_LocalPath);

            sleep(1);

            for (Lo_i = 0; Lo_i < G_localnameset.sum; Lo_i++)
            {
                if (strcmp(G_localnameset.local_info[Lo_i].type, "folder") == 0)
                {
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":78131,\"method\":\"server.files.delete_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s\",\"force\":true}}", G_localnameset.local_info[Lo_i].name);
                    Websocket_pthread_client_send(Lo_send);
                }
                else
                {
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":47171,\"method\":\"server.files.delete_file\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s\"}}", G_localnameset.local_info[Lo_i].name);
                    Websocket_pthread_client_send(Lo_send);
                }
            }

            sleep(1);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":99272,\"method\":\"server.history.reset_totals\",\"jsonrpc\":\"2.0\"}");
            Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":12394,\"method\":\"server.history.delete_job\",\"jsonrpc\":\"2.0\",\"params\":{\"all\":true}}");
            Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
            Websocket_pthread_client_send(Lo_send);

            sleep(3);

#if MAIN_VERSION == MKS_VERSION
            // 定义要执行的shell命令///////////////////////////////////
            char L_path_rm_2[256] = {0};
            sprintf(L_path_rm_2, "rm %s", "/home/mks/printer_data/gcodes/FDM_TEST.gcode");
            const char *command_rm_2 = L_path_rm_2;
            printf("command:%s\n", command_rm_2);

            // 执行shell命令
            system(command_rm_2);
            sleep(1);
            system("rm /home/mks/printer_data/gcodes/Chroma_Kit_TEST.gcode");

            sleep(1);

            char L_path_2[256] = {0};
            sprintf(L_path_2, "cp -f %s %s", "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.gcode", "/home/mks/printer_data/gcodes/");
            const char *command_2 = L_path_2;
            printf("command:%s\n", command_2);

            // 执行shell命令
            system(command_2);

            sleep(1);
            system("cp -f /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/Chroma_Kit_TEST.gcode /home/mks/printer_data/gcodes/");
            sleep(1);

            if (checkFile("/home/mks/hdlDat/DriveCodeFile.dat") != 1 && checkFile("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat") != 0)
            {
                system("cp /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat /home/mks/hdlDat/DriveCodeFile.dat");
            }
            sleep(1);
            ////////////////////////////////////////////////////////////////
#else
            // 定义要执行的shell命令///////////////////////////////////
            char L_path_rm_2[256] = {0};
            sprintf(L_path_rm_2, "rm %s", "/home/prz/printer_data/gcodes/FDM_TEST.gcode");
            const char *command_rm_2 = L_path_rm_2;
            printf("command:%s\n", command_rm_2);

            // 执行shell命令
            system(command_rm_2);
            sleep(1);
            system("rm /home/prz/printer_data/gcodes/Chroma_Kit_TEST.gcode");

            sleep(1);

            char L_path_2[256] = {0};
            sprintf(L_path_2, "cp -f %s %s", "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.gcode", "/home/prz/printer_data/gcodes/");
            const char *command_2 = L_path_2;
            printf("command:%s\n", command_2);

            // 执行shell命令
            system(command_2);

            sleep(1);
            system("cp -f /home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/Chroma_Kit_TEST.gcode /home/prz/printer_data/gcodes/");
            sleep(1);

            if (checkFile("/home/prz/hdlDat/DriveCodeFile.dat") != 1 && checkFile("/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat") != 0)
            {
                system("cp /home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat /home/prz/hdlDat/DriveCodeFile.dat");
            }
            sleep(1);
            ////////////////////////////////////////////////////////////////
#endif

            system("sync");

            sleep(5);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "system.sys_data.val=1", strlen("system.sys_data.val=1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page system", strlen("page system"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "b0.pic=28", strlen("b0.pic=28"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "b3.pic=26", strlen("b3.pic=26"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "system.pic=299", strlen("system.pic=299"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis temname,0", strlen("vis temname,0"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis time,0", strlen("vis time,0"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis b5,0", strlen("vis b5,0"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis b6,1", strlen("vis b6,1"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis b7,1", strlen("vis b7,1"), 0, TRUE);
            // usleep(10);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x1537:

            pthread_mutex_lock(&G_UartMute);

            Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);

            usleep(10);
            Utils_sendstring(G_Uartfd, "pop_num.val=13", strlen("pop_num.val=13"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "resume.y=350", strlen("resume.y=350"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "but.y=326", strlen("but.y=326"), 0, TRUE);

            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x1538:

            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "page home");
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x1539:

            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "page info");
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;

        case 0x153A:

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":16785,\"method\":\"printer.emergency_stop\",\"jsonrpc\":\"2.0\"}");
            Websocket_pthread_client_send(Lo_send);

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            G_state = -6;

            break;

        case 0x153B:
            clean_plr_data();

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            sleep(5);

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":12567,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x153C:

            if (G_AMSstate == 1)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=21", strlen("pop_num.val=21"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=20", strlen("pop_num.val=20"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            break;

        case 0x153D:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page tool", strlen("page tool"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;

        case 0x153E:
            G_ams_ui_state = 0;
            if (G_printplan_states == 1)
            {

                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 2)
            {

                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3 + 1;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 1);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 3)
            {
                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3 + 2;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 2);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 4)
            {
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3;
                Usb_pthread_localSkip(G_localnameset.paga * 3);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 5)
            {

                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3 + 1;
                Usb_pthread_localSkip(G_localnameset.paga * 3 + 1);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 6)
            {
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3 + 2;
                Usb_pthread_localSkip(G_localnameset.paga * 3 + 2);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }

            if (G_printplan_states == 7)
            {
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 8)
            {
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3 + 1;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 1);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 9)
            {
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3 + 2;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 2);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            break;

        case 0x1541:
            if (G_printplan_states == 1)
            {

                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 2)
            {

                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3 + 1;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 1);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 3)
            {
                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3 + 2;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 2);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 4)
            {
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3;
                Usb_pthread_localSkip(G_localnameset.paga * 3);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 5)
            {

                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3 + 1;
                Usb_pthread_localSkip(G_localnameset.paga * 3 + 1);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 6)
            {
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3 + 2;
                Usb_pthread_localSkip(G_localnameset.paga * 3 + 2);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }

            if (G_printplan_states == 7)
            {
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 8)
            {
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3 + 1;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 1);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 9)
            {
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3 + 2;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 2);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "printplan.au.pic=169", strlen("printplan.au.pic=169"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            colorSet.Auto_Replace_state = 0;
            writeToJsonFile();
            usleep(10);
            break;
        case 0x1542:
            if (G_printplan_states == 1)
            {

                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 2)
            {

                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3 + 1;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 1);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 3)
            {
                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3 + 2;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 2);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 4)
            {
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3;
                Usb_pthread_localSkip(G_localnameset.paga * 3);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 5)
            {

                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3 + 1;
                Usb_pthread_localSkip(G_localnameset.paga * 3 + 1);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 6)
            {
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3 + 2;
                Usb_pthread_localSkip(G_localnameset.paga * 3 + 2);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }

            if (G_printplan_states == 7)
            {
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 8)
            {
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3 + 1;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 1);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            if (G_printplan_states == 9)
            {
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3 + 2;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 2);
                G_Picsend = 0;

                G_CmdData.states = 0;
            }
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "printplan.au.pic=168", strlen("printplan.au.pic=168"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            colorSet.Auto_Replace_state = 1;
            writeToJsonFile();
            usleep(10);
            break;

        case 0x1543:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "her_data.val=2", strlen("her_data.val=2"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page herdware", strlen("page herdware"), 0, TRUE);
            usleep(10);
            pthread_mutex_unlock(&G_UartMute);
            Websocket_pthread_client_send(G_info);

            break;

        case 0x1544:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "popup1.pop_num.val=24", strlen("popup1.pop_num.val=24"), 0, TRUE);
            usleep(10);
            pthread_mutex_unlock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":35007,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            Websocket_pthread_client_send(Lo_send);
            sleep(1);
            // Websocket_pthread_client_send(G_info);
            usleep(50);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=0\"}}");
            Websocket_pthread_client_send(Lo_send);
            usleep(50);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;

        case 0x1545:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "her_data.val=2", strlen("her_data.val=2"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "page herdware", strlen("page herdware"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "vis cut2_pic,1", strlen("vis cut2_pic,1"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":35007,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            Websocket_pthread_client_send(Lo_send);
            sleep(1);
            // Websocket_pthread_client_send(G_info);
            usleep(50);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=0\"}}");
            Websocket_pthread_client_send(Lo_send);
            usleep(50);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            Websocket_pthread_client_send(Lo_send);

            break;

        default:
            break;
        }
    }

    if (*cmd == 0xAB)
    {
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        // uint8_t frameData_payload_dataJSON[512] = {0};
        switch (Lo_idaddres)
        {

        case 0x0000:

            // sprintf(frameData_payload_dataJSON, "{\"Cluster_ID\":0,\"Command\":6003,\"Data\": {\"ImageId\": \"0\"}}");
            //  模拟升级AMS主板固件；json数据
            // UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON), frameData_payload_dataJSON);

            break;

        case 0x0001:
            G_version_update.states = 0;
            main_Systemsave();

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;

        case 0x0002:

            G_version_update.states = 0;
            main_Systemsave();

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;
        case 0x0003:

            G_version_update.states = 0;
            main_Systemsave();

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page printerinfo", strlen("page printerinfo"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            break;
        default:
            break;
        }
    }

    if (*cmd == 0xAC)
    {
        cmd++;
        Lo_idaddres = ((*cmd++ << 8));
        Lo_idaddres |= *cmd++;
        // uint8_t frameData_payload_dataJSON[512] = {0};
        switch (Lo_idaddres)
        {

        case 0x0001:

            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page printerinfo", strlen("page printerinfo"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;

        case 0x0002:

            UDSClient_filedown();
            break;

        case 0x0201:
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page update_check", strlen("page update_check"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            break;

        default:
            break;
        }
    }
}

/***************************************************
函数名称：Uart_pthread_cmddatasend
输入参数：
返 回 值:
功能描述: 数据存入结构体给其他线程判断
typedef struct
{
int PthreadID;  //要处理数据的线程
int Addr;       //接收的地址
int Data;       //接收的数据
int states;     //处理状态  1：需要 0：不需要
}CMDData; G_CmdData
***************************************************/
void Uart_pthread_cmddatasend(int pthread, int addr, int data, int states)
{

    G_CmdData.PthreadID = pthread;
    G_CmdData.Addr = addr;
    G_CmdData.Data = data;
    G_CmdData.states = states;
}