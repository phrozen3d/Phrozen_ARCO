#include "Global.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

// 全局变量用于存储解析结果
int total_hours = 0;
int total_minutes = 0;
int G_total = 0;
double total_filament_mm = 0.0; // 新增：filament 总长度（毫米）

#define MAX_EXTRUDERS 16      // 最大支持的喷嘴数量
char filament_types[16][32];  // 每个喷嘴的材料类型字符串
int filament_types_count = 0; // 实际解析到的喷嘴类型材料，



/***************************************************
函数名称：Time_pthread
输入参数：
返 回 值:
功能描述:
***************************************************/
void *Time_pthread(void *arg)
{
    int Lo_i, date_num;
    int i;
    int data;
    char Lo_send[256];
    char Lo_name[200];
    char Lo_path[256];
    char Lo_path_his[256];
    char Lo_path_new[256];

    while (1)
    {
        // lancaigang240408：升级过程中线程不允许串口屏收发数据
        if (G_UpdateInProcessFlag == 1)
        {
            usleep(10000);
            continue;
        }
        if (G_CmdData.PthreadID == TIME && G_CmdData.Data == 0x01 && G_CmdData.states == 1)
        {
            // // printf("222222222222222222222222222222222\n");

            for (; G_timedata.sec > 0; G_timedata.sec--) // 7次，每次一秒
            {
                sleep(1);
                if (G_Printplan == 1)
                {
                    G_Printplan = 0;
                    i = 0;
                    G_CmdData.states = 0;
                    G_timedata.sec = 0;
                }
                else
                {
                    i++;
                    if (G_timedata.sec == 1 && i < 3)
                    {
                        // printf("G_Printplan: %d  %d  %d\n", G_Printplan, G_timedata.sec, i);
                        // memset(Lo_send, 0, 256);
                        // sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s/%s\"}}", G_usbnameset.relativepath, G_usbnameset.usb_info[G_usbnameset.printing].name);
                        // // printf("asd:%s\n", Lo_send);
                        // Websocket_pthread_client_send(Lo_send);

                        memset(Lo_send, 0, 256);
                        sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s\"}}", G_printingdata.print_data_Absolute_Path);
                        Websocket_pthread_client_send(Lo_send);

                        // if (G_Mode == 0)
                        // {

                        //     memset(Lo_name, 0, 200);
                        //     // utils_g2u(G_usbnameset.usb_info[G_usbnameset.printing].name, strlen(G_usbnameset.usb_info[G_usbnameset.printing].name), Lo_name, sizeof(Lo_name));
                        //     strcat(Lo_name, G_usbnameset.usb_info[G_usbnameset.printing].name);
                        //     memset(Lo_send, 0, 256);
                        //     sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s/%s\"}}", G_usbnameset.relativepath, Lo_name);
                        //     // printf("asd:%s\n", Lo_send);
                        //     Websocket_pthread_client_send(Lo_send);
                        // }
                        // else if (G_Mode == 1)
                        // {
                        //     memset(Lo_name, 0, 200);
                        //     // utils_g2u(G_localnameset.local_info[G_localnameset.printing].name, strlen(G_localnameset.local_info[G_localnameset.printing].name), Lo_name, sizeof(Lo_name));
                        //     strcat(Lo_name, G_localnameset.local_info[G_localnameset.printing].name);
                        //     memset(Lo_send, 0, 256);
                        //     sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s/%s\"}}", G_localnameset.relativepath, Lo_name);
                        //     // printf("asd:%s\n", Lo_send);
                        //     Websocket_pthread_client_send(Lo_send);
                        // }
                        // else if (G_Mode == 2)
                        // {
                        //     memset(Lo_name, 0, 200);
                        //     // utils_g2u(G_localnameset.local_info[G_localnameset.printing].name, strlen(G_localnameset.local_info[G_localnameset.printing].name), Lo_name, sizeof(Lo_name));
                        //     strcat(Lo_name, G_hisnameset.his_info[G_hisnameset.printing].name);
                        //     memset(Lo_send, 0, 256);
                        //     sprintf(Lo_send, "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s\"}}", G_hisnameset.his_info[G_hisnameset.printing].printname);
                        //     // printf("asd:%s\n", Lo_send);
                        //     Websocket_pthread_client_send(Lo_send);
                        // }
                    }
                }
            }
            G_CmdData.states = 0;
        }

        if (G_CmdData.PthreadID == TIME && G_CmdData.Data == 0x02 && G_CmdData.states == 1 && G_CmdData.Addr == 0x01)
        {

            sleep(G_timedata.sec);

            if (G_AmsData.A1 == 1)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "vis A1,1", strlen("vis A1,1"), 0, TRUE);
                usleep(10);

                Utils_sendstring(G_Uartfd, "vis BA1,1", strlen("vis BA1,1"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "vis A1,0", strlen("vis A1,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis BA1,0", strlen("vis BA1,0"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                if (G_AmsData.choose == 1)
                {
                    pthread_mutex_lock(&G_UartMute);

                    Utils_sendstring(G_Uartfd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
            }
            usleep(10);
            if (G_AmsData.A2 == 1)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "vis A2,1", strlen("vis A2,1"), 0, TRUE);
                usleep(10);

                Utils_sendstring(G_Uartfd, "vis BA2,1", strlen("vis BA2,1"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "vis A2,0", strlen("vis A2,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis BA2,0", strlen("vis BA2,0"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                if (G_AmsData.choose == 2)
                {
                    pthread_mutex_lock(&G_UartMute);

                    Utils_sendstring(G_Uartfd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
            }
            usleep(10);
            if (G_AmsData.A3 == 1)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "vis A3,1", strlen("vis A3,1"), 0, TRUE);
                usleep(10);

                Utils_sendstring(G_Uartfd, "vis BA3,1", strlen("vis BA3,1"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "vis A3,0", strlen("vis A3,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis BA3,0", strlen("vis BA3,0"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                if (G_AmsData.choose == 3)
                {
                    pthread_mutex_lock(&G_UartMute);

                    Utils_sendstring(G_Uartfd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
            }
            usleep(10);
            if (G_AmsData.A4 == 1)
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "vis A4,1", strlen("vis A4,1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis BA4,1", strlen("vis BA4,1"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "vis A4,0", strlen("vis A4,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis BA4,0", strlen("vis BA4,0"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                if (G_AmsData.choose == 4)
                {
                    pthread_mutex_lock(&G_UartMute);

                    Utils_sendstring(G_Uartfd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);

                    pthread_mutex_unlock(&G_UartMute);
                }
            }

            usleep(10);
            if (G_AmsData.adc == 1)
            {
                pthread_mutex_lock(&G_UartMute);

                if (G_AmsData.ams == 1)
                {

                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis CA2,0", strlen("vis CA2,0"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis CA3,0", strlen("vis CA3,0"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis CA4,0", strlen("vis CA4,0"), 0, TRUE);
                    usleep(10);

                    Utils_sendstring(G_Uartfd, "vis CA1,1", strlen("vis CA1,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "BA.txt=\"A1\"", strlen("BA.txt=\"A1\""), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis PT,1", strlen("vis PT,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis X,1", strlen("vis X,1"), 0, TRUE);
                }
                if (G_AmsData.ams == 2)
                {
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis CA1,0", strlen("vis CA1,0"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis CA3,0", strlen("vis CA3,0"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis CA4,0", strlen("vis CA4,0"), 0, TRUE);
                    usleep(10);

                    Utils_sendstring(G_Uartfd, "vis CA2,1", strlen("vis CA2,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "BA.txt=\"A2\"", strlen("BA.txt=\"A2\""), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis PT,1", strlen("vis PT,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis X,1", strlen("vis X,1"), 0, TRUE);
                }
                if (G_AmsData.ams == 3)
                {
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis CA2,0", strlen("vis CA2,0"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis CA1,0", strlen("vis CA1,0"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis CA4,0", strlen("vis CA4,0"), 0, TRUE);
                    usleep(10);

                    Utils_sendstring(G_Uartfd, "vis CA3,1", strlen("vis CA3,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "BA.txt=\"A3\"", strlen("BA.txt=\"A3\""), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis PT,1", strlen("vis PT,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis X,1", strlen("vis X,1"), 0, TRUE);
                }
                if (G_AmsData.ams == 4)
                {
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis CA2,0", strlen("vis CA2,0"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis CA3,0", strlen("vis CA3,0"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis CA1,0", strlen("vis CA1,0"), 0, TRUE);
                    usleep(10);

                    Utils_sendstring(G_Uartfd, "vis CA4,1", strlen("vis CA4,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "BA.txt=\"A4\"", strlen("BA.txt=\"A4\""), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis PT,1", strlen("vis PT,1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "vis X,1", strlen("vis X,1"), 0, TRUE);
                }

                pthread_mutex_unlock(&G_UartMute);

                // if (G_AmsData.adcchoose == 4)
                // {
                //     Utils_sendstring(G_Uartfd, "vis BA4,1", strlen("vis BA4,1"), 0, TRUE);
                // }
                // else
                // {
                //     Utils_sendstring(G_Uartfd, "vis BA4,0", strlen("vis BA4,0"), 0, TRUE);
                // }

                // if (G_AmsData.adcchoose == 3)
                // {
                //     Utils_sendstring(G_Uartfd, "vis BA3,1", strlen("vis BA3,1"), 0, TRUE);
                // }
                // else
                // {
                //     Utils_sendstring(G_Uartfd, "vis BA3,0", strlen("vis BA3,0"), 0, TRUE);
                // }
                // if (G_AmsData.adcchoose == 2)
                // {
                //     Utils_sendstring(G_Uartfd, "vis BA2,1", strlen("vis BA2,1"), 0, TRUE);
                // }
                // else
                // {
                //     Utils_sendstring(G_Uartfd, "vis BA2,0", strlen("vis BA2,0"), 0, TRUE);
                // }
                // if (G_AmsData.adcchoose == 1)
                // {
                //     Utils_sendstring(G_Uartfd, "vis BA1,1", strlen("vis BA1,1"), 0, TRUE);
                // }
                // else
                // {
                //     Utils_sendstring(G_Uartfd, "vis BA1,0", strlen("vis BA1,0"), 0, TRUE);
                // }
            }
            else
            {
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "vis BA,0", strlen("vis BA,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis PT,0", strlen("vis PT,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis X,0", strlen("vis X,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis CA1,0", strlen("vis CA1,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis CA2,0", strlen("vis CA2,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis CA3,0", strlen("vis CA3,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis CA4,0", strlen("vis CA4,0"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "vis BA,0", strlen("vis BA,0"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }

            // if (G_AmsData.com == 0)
            // {
            //     memset(Lo_send, 0, 256);
            //     sprintf(Lo_send, "{\"id\":52219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
            //     Websocket_pthread_client_send(Lo_send);
            //     sleep(3);
            //     // memset(Lo_send, 0, 256);
            //     // sprintf(Lo_send, "{\"id\":55489,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_ADC\"}}");
            //     // Websocket_pthread_client_send(Lo_send);
            // }
        }

        if (G_CmdData.PthreadID == TIME && G_CmdData.Data == 0x03 && G_CmdData.states == 1)
        {

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":55489,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_ADC\"}}");
            Websocket_pthread_client_send(Lo_send);

            if (G_CmdData.Addr == 0x01)
            {
                pthread_mutex_lock(&G_UartMute);
                if (G_AmsData.adc == 1)
                {
                    // Utils_sendstring(G_Uartfd, "monochrome.tips.pic=290", strlen("monochrome.tips.pic=290"), 0, TRUE);
                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "monochrome.spool.pic=289", strlen("monochrome.spool.pic=289"), 0, TRUE);
                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "monochrome.PT.pic=221", strlen("monochrome.PT.pic=221"), 0, TRUE);

                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "monochrome.RE.pic=236", strlen("monochrome.RE.pic=236"), 0, TRUE);
                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "monochrome.RE.pic2=237", strlen("monochrome.RE.pic2=237"), 0, TRUE);

                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "monochrome.EX.pic=241", strlen("monochrome.EX.pic=241"), 0, TRUE);
                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "monochrome.EX.pic2=242", strlen("monochrome.EX.pic2=242"), 0, TRUE);
                    //
                    //  usleep(10);
                    // Utils_sendstring(G_Uartfd, "monochrome.EX.pic=240", strlen("monochrome.EX.pic=240"), 0, TRUE);
                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "monochrome.EX.pic2=240", strlen("monochrome.EX.pic2=240"), 0, TRUE);
                }
                else
                {
                    // Utils_sendstring(G_Uartfd, "monochrome.tips.pic=294", strlen("monochrome.tips.pic=294"), 0, TRUE);
                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "monochrome.spool.pic=287", strlen("monochrome.spool.pic=287"), 0, TRUE);

                    // usleep(10);
                    //  Utils_sendstring(G_Uartfd, "monochrome.PT.pic=220", strlen("monochrome.PT.pic=220"), 0, TRUE);
                }
                pthread_mutex_unlock(&G_UartMute);
            }
            if (G_CmdData.Addr == 0x02)
            {
                if (G_printingdata.extruder_data > 179)
                {
                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E10 F300\"}}");
                    // Websocket_pthread_client_send(Lo_send);
                    // pthread_mutex_lock(&G_UartMute);
                    // Utils_sendstring(G_Uartfd, "monochrome.tips.pic=292", strlen("monochrome.tips.pic=292"), 0, TRUE);
                    // pthread_mutex_unlock(&G_UartMute);
                    // sleep(2);
                    // pthread_mutex_lock(&G_UartMute);
                    // Utils_sendstring(G_Uartfd, "monochrome.tips.pic=293", strlen("monochrome.tips.pic=293"), 0, TRUE);
                    // pthread_mutex_unlock(&G_UartMute);
                    Uart_pthread_cmddatasend(TIME, 0X01, 0X03, 1);
                }
            }
            if (G_CmdData.Addr == 0x03)
            {
                if (G_printingdata.extruder_data > 179)
                {
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E220 F300\"}}");
                    Websocket_pthread_client_send(Lo_send);
                    // pthread_mutex_lock(&G_UartMute);
                    // Utils_sendstring(G_Uartfd, "monochrome.tips.pic=296", strlen("monochrome.tips.pic=296"), 0, TRUE);
                    // pthread_mutex_unlock(&G_UartMute);
                    // sleep(2);
                    // pthread_mutex_lock(&G_UartMute);
                    // Utils_sendstring(G_Uartfd, "monochrome.tips.pic=297", strlen("monochrome.tips.pic=297"), 0, TRUE);
                    // pthread_mutex_unlock(&G_UartMute);
                    Uart_pthread_cmddatasend(TIME, 0X01, 0X03, 1);
                }
            }

            sleep(G_timedata.sec);
        }

        if (G_usb_copy_local == 1) // 将u盘文件拷贝到本地打印
        {
            printf("G_usb_copy_local = 1\n");
            if (G_printplan_states == 1)
            {
                date_num = G_usbnameset.paga * 3;
            }
            if (G_printplan_states == 2)
            {
                date_num = G_usbnameset.paga * 3 + 1;
            }
            if (G_printplan_states == 3)
            {
                date_num = G_usbnameset.paga * 3 + 2;
            }

            memset(Lo_path, 0, 256);
            // sprintf(Lo_path, "/home/mks/printer_data/gcodes/%s/%s", G_usbnameset.relativepath, G_usbnameset.usb_info[date_num].name);
            sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_usbnameset.relativepath, G_usbnameset.usb_info[date_num].name);

            printf("Lo_path = %s\n", Lo_path);

            printf("G_usbnameset.relativepath : %s\n", G_usbnameset.relativepath);

            memset(Lo_path_new, 0, 256);
            sprintf(Lo_path_new, "/home/%s/printer_data/gcodes/.tmp%s%s",LO_PATH_S, get_slash_and_after(G_usbnameset.relativepath), G_usbnameset.usb_info[date_num].name);
            printf("Lo_path_new = %s\n", Lo_path_new);

            if (copy_file_with_verification(Lo_path, Lo_path_new) == 0)
            {
                G_usb_copy_local_data.state = 1;
                memset(G_usb_copy_local_data.printname, 0, 256);
                sprintf(G_usb_copy_local_data.printname, ".tmp%s%s", get_slash_and_after(G_usbnameset.relativepath), G_usbnameset.usb_info[date_num].name);
                printf("G_usb_copy_local_data.printname = %s\n", G_usb_copy_local_data.printname);
            }

            G_usb_copy_local = 0;
        }

        //////////////////////////////////////
        if (G_usb_copy_local == 2) // 将u盘文件拷贝到本地打印
        {
            printf("G_usb_copy_local =2\n");
            if (G_printplan_states == 7)
            {
                date_num = G_hisnameset.paga * 3;
            }
            if (G_printplan_states == 8)
            {
                date_num = G_hisnameset.paga * 3 + 1;
            }
            if (G_printplan_states == 9)
            {
                date_num = G_hisnameset.paga * 3 + 2;
            }

            memset(Lo_path, 0, 256);
            sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s",LO_PATH_S, G_hisnameset.his_info[date_num].printname);
            printf("Lo_path = %s\n", Lo_path);

            memset(Lo_path_his, 0, 256);
            sprintf(Lo_path_his, "%s", G_hisnameset.his_info[date_num].printname);
            printf("Lo_path_his = %s\n", Lo_path_his);

            memset(Lo_path_new, 0, 256);
            sprintf(Lo_path_new, "%s", Lo_path);
            printf("Lo_path_new = %s\n", Lo_path_new);

            if (strstr(Lo_path_new, "USB/") != NULL)
            {
                replaceFirstInPlace(Lo_path_new, sizeof(Lo_path_new), "USB/", ".tmp/");
                replaceFirstInPlace(Lo_path_his, sizeof(Lo_path_his), "USB/", ".tmp/");
                printf("Lo_path_his = %s\n", Lo_path_his);
                if (copy_file_with_verification(Lo_path, Lo_path_new) == 0)
                {
                    G_usb_copy_local_data.state = 1;
                    memset(G_usb_copy_local_data.printname, 0, 256);
                    sprintf(G_usb_copy_local_data.printname, "%s", Lo_path_his);
                    printf("G_usb_copy_local_data.printname = %s\n", G_usb_copy_local_data.printname);
                }
            }
            if (strstr(Lo_path_new, "USB_1/") != NULL)
            {
                replaceFirstInPlace(Lo_path_new, sizeof(Lo_path_new), "USB_1/", ".tmp/");
                replaceFirstInPlace(Lo_path_his, sizeof(Lo_path_his), "USB_1/", ".tmp/");
                printf("Lo_path_his = %s\n", Lo_path_his);
                if (copy_file_with_verification(Lo_path, Lo_path_new) == 0)
                {
                    G_usb_copy_local_data.state = 1;
                    memset(G_usb_copy_local_data.printname, 0, 256);
                    sprintf(G_usb_copy_local_data.printname, "%s", Lo_path_his);
                    printf("G_usb_copy_local_data.printname = %s\n", G_usb_copy_local_data.printname);
                }
            }
            if (strstr(Lo_path_new, "USB_2/") != NULL)
            {
                replaceFirstInPlace(Lo_path_new, sizeof(Lo_path_new), "USB_2/", ".tmp/");
                replaceFirstInPlace(Lo_path_his, sizeof(Lo_path_his), "USB_2/", ".tmp/");
                if (copy_file_with_verification(Lo_path, Lo_path_new) == 0)
                {
                    G_usb_copy_local_data.state = 1;
                    memset(G_usb_copy_local_data.printname, 0, 256);
                    sprintf(G_usb_copy_local_data.printname, "%s", Lo_path_his);
                    printf("G_usb_copy_local_data.printname = %s\n", G_usb_copy_local_data.printname);
                }
            }
            if (strstr(Lo_path_new, "USB_3/") != NULL)
            {
                replaceFirstInPlace(Lo_path_new, sizeof(Lo_path_new), "USB_3/", ".tmp/");
                replaceFirstInPlace(Lo_path_his, sizeof(Lo_path_his), "USB_3/", ".tmp/");
                if (copy_file_with_verification(Lo_path, Lo_path_new) == 0)
                {
                    G_usb_copy_local_data.state = 1;
                    memset(G_usb_copy_local_data.printname, 0, 256);
                    sprintf(G_usb_copy_local_data.printname, "%s", Lo_path_his);
                    printf("G_usb_copy_local_data.printname = %s\n", G_usb_copy_local_data.printname);
                }
            }

            // printf("G_hisnameset.his_info[date_num].printname : %s\n", G_hisnameset.his_info[date_num].printname);
            // G_hisnameset.his_info[date_num].usb_isststes = replaceFirstInPlace(G_hisnameset.his_info[date_num].printname, sizeof(G_hisnameset.his_info[date_num].printname), ".tmp", G_PrintPath);
            // printf("G_hisnameset.his_info[date_num].printname : %s\n", G_hisnameset.his_info[date_num].printname);
            // memset(Lo_name, 0, 200);
            // sprintf(Lo_name, "/home/mks/printer_data/gcodes/%s", G_hisnameset.his_info[date_num].printname);

            // memset(Lo_path, 0, 256);
            // sprintf(Lo_path, "/home/mks/printer_data/gcodes/%s/%s", G_usbnameset.relativepath, G_usbnameset.usb_info[date_num].name);
            // printf("Lo_path = %s\n", Lo_path);

            // printf("G_usbnameset.relativepath : %s\n", G_usbnameset.relativepath);

            // if (copy_file_with_verification(Lo_path, Lo_path_new) == 0)
            // {
            //     G_usb_copy_local_data.state = 1;
            //     memset(G_usb_copy_local_data.printname, 0, 256);
            //     sprintf(G_usb_copy_local_data.printname, ".tmp%s%s", get_slash_and_after(G_usbnameset.relativepath), G_usbnameset.usb_info[date_num].name);
            //     printf("G_usb_copy_local_data.printname = %s\n", G_usb_copy_local_data.printname);
            // }

            G_usb_copy_local = 0;
        }

        //////////////////////////////////////

        if (Lo_i < 200) // 实时保存z轴坐标
        {
            Lo_i++;
        }
        else
        {
            if (G_printer_position_z_data != G_printer_position_z)
            {
                if (G_printingdata.free_ram > 0.1)
                {
                    G_printer_position_z_data = G_printer_position_z;
                    printf("time out _ main_Systemsave\n");
                    main_Systemsave();
                }
            }
            Lo_i = 0;
        }

        if (G_printingdata.print_time_estimated_states_num > 0 && G_printingdata.print_time_estimated_states_num < 12)
        {
            printf("time out _ print_time_estimated_states_num\n");

            if (G_printingdata.print_time_estimated_states_num == 1)
            {
                date_num = G_usbnameset.paga * 3;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s/%s", LO_PATH_S,G_usbnameset.relativepath, G_usbnameset.usb_info[date_num].name);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 1\n");
            }
            if (G_printingdata.print_time_estimated_states_num == 2)
            {
                date_num = G_usbnameset.paga * 3 + 1;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_usbnameset.relativepath, G_usbnameset.usb_info[date_num].name);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 2\n");
            }
            if (G_printingdata.print_time_estimated_states_num == 3)
            {
                date_num = G_usbnameset.paga * 3 + 2;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_usbnameset.relativepath, G_usbnameset.usb_info[date_num].name);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 3\n");
            }

            if (G_printingdata.print_time_estimated_states_num == 4)
            {
                date_num = G_localnameset.paga * 3;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_localnameset.relativepath, G_localnameset.local_info[date_num].name);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 4\n");
            }
            if (G_printingdata.print_time_estimated_states_num == 5)
            {
                date_num = G_localnameset.paga * 3 + 1;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_localnameset.relativepath, G_localnameset.local_info[date_num].name);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 5\n");
            }
            if (G_printingdata.print_time_estimated_states_num == 6)
            {
                date_num = G_localnameset.paga * 3 + 2;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_localnameset.relativepath, G_localnameset.local_info[date_num].name);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 6\n");
            }

            if (G_printingdata.print_time_estimated_states_num == 7)
            {
                date_num = G_hisnameset.paga * 3;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s", LO_PATH_S,G_hisnameset.his_info[date_num].printname);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 7\n");
            }
            if (G_printingdata.print_time_estimated_states_num == 8)
            {
                date_num = G_hisnameset.paga * 3 + 1;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s", LO_PATH_S,G_hisnameset.his_info[date_num].printname);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 8\n");
            }
            if (G_printingdata.print_time_estimated_states_num == 9)
            {
                date_num = G_hisnameset.paga * 3 + 2;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s",LO_PATH_S, G_hisnameset.his_info[date_num].printname);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 9\n");
            }

            if (G_printingdata.print_time_estimated_states_num == 10)
            {

                // memset(Lo_path, 0, 128);
                // sprintf(Lo_path, "%s", G_printingdata.print_file_path);
                // printf("Lo_path = %s\n", Lo_path);

                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s",LO_PATH_S, G_printingdata.print_file_path);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 9\n");
            }

            if (G_printingdata.print_time_estimated_states_num == 11)
            {

                // memset(Lo_path, 0, 128);
                // sprintf(Lo_path, "%s", G_printingdata.print_file_path);
                // printf("Lo_path = %s\n", Lo_path);

                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s", LO_PATH_S,plr_data.print_file_path);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 9\n");
            }

            if (parse_print_time_from_file(Lo_path))
            {
                printf("解析成功:\n");
                printf("总数: %d\n", G_total);
                printf("总小时数: %d\n", total_hours);
                printf("总分钟数: %d\n", total_minutes);
                printf("总长度: %lf\n", total_filament_mm);
                G_printingdata.print_time_remaining_H = total_hours;
                G_printingdata.print_time_remaining_M = total_minutes;
                G_printingdata.print_time_total = G_total;
                G_printingdata.print_total_filament_mm = total_filament_mm;
                G_printingdata.print_filament_types_count = filament_types_count;
                memcpy(G_printingdata.print_filament_types, filament_types, sizeof(filament_types));
                // G_printingdata.print_time_estimated_states_num = 99;
                print_time_estimated_end(1, 99);
            }
            else
            {
                printf("未找到有效的时间信息。\n");
                // G_printingdata.print_time_estimated_states_num = 0;
                print_time_estimated_end(0, 0);
            }
        }
        if (G_printingdata.print_time_estimated_states_num == 99)
        {

            // printf("G_printingdata.print_time_estimated_states_num = 99\n");
            if (G_Picsend != 1)
            {
                if (G_printingdata.print_time_estimated_states_num != 11)
                {
                    printf("G_printingdata.print_time_estimated_states_num = 11\n");
                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printplan.t1.txt=\"%d H %d M\"", G_printingdata.print_time_remaining_H, G_printingdata.print_time_remaining_M);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printplan.t2.txt=\"%0.2f M\"", ((float)G_printingdata.print_total_filament_mm / 1000.00));
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);
                }

                G_printingdata.print_time_estimated_states_num = 0;
            }
        }

        // if (utils_get_amssater() != 1)
        // {
        //     pthread_mutex_lock(&G_UartMute);
        //     Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
        //     usleep(10000);
        //     Utils_sendstring(G_Uartfd, "pop_num.val=23", strlen("pop_num.val=23"), 0, TRUE);
        //     sleep(1);
        //     pthread_mutex_unlock(&G_UartMute);
        // }

        usleep(10000);
    }
}

void print_time_estimated_start(int num)
{
    memset(filament_types, 0, sizeof(filament_types));
    filament_types_count = 0;
    total_hours = 0;
    total_minutes = 0;
    G_total = 0;
    total_filament_mm = 0;
    G_printingdata.print_time_estimated_states = 1;       // 打印预估时间状态
    G_printingdata.print_time_estimated_states_num = num; // 用于获取文件名字
    G_printingdata.print_time_remaining_H = 0;            // 打印预估时间
    G_printingdata.print_time_remaining_M = 0;            // 打印预估时间
    G_printingdata.print_total_filament_mm = 0;
    G_printingdata.print_filament_types_count = 0;
    memset(G_printingdata.print_filament_types, 0, sizeof(G_printingdata.print_filament_types));
}

void print_time_estimated_end(int states, int num)
{
    G_printingdata.print_time_estimated_states = states;  // 打印预估时间状态
    G_printingdata.print_time_estimated_states_num = num; // 用于获取文件名字且判断是否解析
}

// 辅助函数：跳过空格并判断是否是数字
int is_number(const char *str, double *value)
{
    char *end;
    *value = strtod(str, &end);
    return (end != str);
}

// 检查并解析 "; estimated_print_time:..."
int parse_format1(const char *line)
{
    if (strncmp(line, "; estimated_print_time:", 23) == 0)
    {
        const char *num_str = line + 23;
        while (*num_str && isspace((unsigned char)*num_str))
            num_str++;

        double seconds;
        if (is_number(num_str, &seconds))
        {
            int total_seconds = (int)(seconds + 0.5); // 四舍五入
            G_total = total_seconds;
            total_minutes = total_seconds / 60;
            total_hours = total_minutes / 60;
            total_minutes %= 60;
            return 1;
        }
    }
    return 0;
}

// 检查并解析 "; estimated printing time (normal mode) = ..."
int parse_format2(const char *line)
{
    const char prefix[] = "; estimated printing time (normal mode) = ";
    if (strncmp(line, prefix, strlen(prefix)) == 0)
    {
        const char *ptr = line + strlen(prefix);
        int days = 0, hours = 0, minutes = 0, seconds = 0;
        double value = 0;

        while (*ptr)
        {
            while (*ptr && isspace((unsigned char)*ptr))
                ptr++;
            if (!*ptr)
                break;

            if (isdigit((unsigned char)*ptr))
            {
                char *end;
                value = strtod(ptr, &end);
                ptr = end;

                if (*ptr == 'd')
                {
                    days += (int)value;
                    ptr++;
                }
                else if (*ptr == 'h')
                {
                    hours += (int)value;
                    ptr++;
                }
                else if (*ptr == 'm')
                {
                    minutes += (int)value;
                    ptr++;
                }
                else if (*ptr == 's')
                {
                    seconds += (int)value;
                    ptr++;
                }
                else
                {
                    // 不识别的单位
                    ptr++;
                }
            }
            else
            {
                ptr++;
            }
        }

        // 转换为总小时和分钟
        int total_seconds = days * 86400 + hours * 3600 + minutes * 60 + seconds;
        G_total = total_seconds;
        total_minutes = total_seconds / 60;
        total_hours = total_minutes / 60;
        total_minutes %= 60;

        return 1;
    }
    return 0;
}

// 解析 "; estimated_filament_length:..." 行（单位是 m，转成 mm）
int parse_format3(const char *line)
{
    if (strncmp(line, "; estimated_filament_length:", 28) == 0)
    {
        const char *num_str = line + 28;

        while (*num_str && isspace((unsigned char)*num_str))
            num_str++;

        double meters;
        if (is_number(num_str, &meters))
        {
            total_filament_mm = meters * 1000.0; // 转换为毫米
            return 1;
        }
    }
    return 0;
}

// 解析 "; filament used [mm] = ..." 行，只计算总长度
int parse_filament_used(const char *line)
{
    const char prefix[] = "; filament used [mm] = ";
    if (strncmp(line, prefix, strlen(prefix)) == 0)
    {
        const char *ptr = line + strlen(prefix);

        total_filament_mm = 0.0;
        int count = 0;

        while (*ptr)
        {
            // 跳过空格
            while (*ptr && isspace((unsigned char)*ptr))
                ptr++;
            if (!*ptr)
                break;

            char *end;
            double value = strtod(ptr, &end);

            if (end != ptr)
            { // 成功解析了一个数字
                total_filament_mm += value;
                count++;

                ptr = end;
                // 继续到下一个逗号或结束
                while (*ptr && isspace((unsigned char)*ptr))
                    ptr++;
                if (*ptr == ',')
                    ptr++;
            }
            else
            {
                break; // 非法格式
            }
        }

        return count > 0 ? 1 : 0; // 是否成功解析至少一个数值
    }
    return 0;
}

// 解析格式：; filament_type = PLA 或 ; filament_type = PLA;PLA;PLA;PLA
int parse_filament_type_format1(const char *line)
{
    const char prefix[] = "; filament_type = ";
    int len = strlen(prefix);

    if (strncmp(line, prefix, len) != 0)
        return 0;

    const char *ptr = line + len;
    while (*ptr && isspace((unsigned char)*ptr))
        ptr++;

    if (!*ptr)
        return 0;

    // 使用临时缓冲区处理这一行的内容
    char value[1024];
    strncpy(value, ptr, sizeof(value) - 1);
    value[sizeof(value) - 1] = '\0'; // 确保字符串结尾

    // 清空旧数据
    memset(filament_types, 0, sizeof(filament_types));
    filament_types_count = 0;

    // 分割方式：支持 ';' 分隔
    char *token = strtok(value, ";");
    while (token && filament_types_count < MAX_EXTRUDERS)
    {
        // 去除首尾空格
        char *end = token + strlen(token) - 1;
        while (end > token && isspace((unsigned char)*end))
            *end-- = '\0';
        while (*token && isspace((unsigned char)*token))
            token++;

        if (*token)
        {
            strncpy(filament_types[filament_types_count], token, sizeof(filament_types[0]) - 1);
            filament_types[filament_types_count][sizeof(filament_types[0]) - 1] = '\0';
            filament_types_count++;
        }

        token = strtok(NULL, ";");
    }

    return filament_types_count > 0 ? 1 : 0;
}

// 解析格式：; Filament Support:PLA,PLA,PLA,PLA 或 ; Filament Support:PLA
int parse_filament_type_format2(const char *line)
{
    const char prefix[] = "; Filament Support:";
    int len = strlen(prefix);

    if (strncmp(line, prefix, len) != 0)
        return 0;

    const char *ptr = line + len;
    while (*ptr && isspace((unsigned char)*ptr))
        ptr++;

    if (!*ptr)
        return 0;

    // 使用临时缓冲区处理这一行的内容
    char value[1024];
    strncpy(value, ptr, sizeof(value) - 1);
    value[sizeof(value) - 1] = '\0'; // 确保字符串结尾

    // 清空旧数据
    memset(filament_types, 0, sizeof(filament_types));
    filament_types_count = 0;

    // 分割方式：支持 ',' 分隔
    char *token = strtok(value, ",");
    while (token && filament_types_count < MAX_EXTRUDERS)
    {
        // 去除首尾空格
        char *end = token + strlen(token) - 1;
        while (end > token && isspace((unsigned char)*end))
            *end-- = '\0';
        while (*token && isspace((unsigned char)*token))
            token++;

        if (*token)
        {
            strncpy(filament_types[filament_types_count], token, sizeof(filament_types[0]) - 1);
            filament_types[filament_types_count][sizeof(filament_types[0]) - 1] = '\0';
            filament_types_count++;
        }

        token = strtok(NULL, ",");
    }

    return filament_types_count > 0 ? 1 : 0;
}
int parse_m140_temperature(const char *line)
{
    // ✅ 1. 防空指针
    if (!line)
        return 0;

    // 跳过开头的空格
    while (*line && isspace((unsigned char)*line))
        line++;

    // 检查是否以 "M140" 开头
    if (strncmp(line, "M140", 4) != 0)
        return 0;

    const char *ptr = line + 4;
    int temperature = 0;
    int found_S = 0;

    while (*ptr)
    {
        if (isspace((unsigned char)*ptr))
        {
            ptr++;
            continue;
        }

        if (*ptr == 'S' || *ptr == 's')
        {
            ptr++;
            char *endptr;

            // ✅ 清除 errno 以检测溢出
            errno = 0;
            long temp_long = strtol(ptr, &endptr, 10);

            // 检查是否成功解析数字
            if (endptr == ptr)
                return 0; // S 后无数字

            // ✅ 检查是否读取了超过 3 位数字
            int digits = (int)(endptr - ptr);
            if (digits > 3)
                return 0; // 超过 3 位数，视为无效

            // ✅ 检查数值是否溢出或超出合理范围（如 0~300°C）
            if (errno == ERANGE || temp_long < 0 || temp_long > 300)
                return 0; // 数值越界

            temperature = (int)temp_long;
            found_S = 1;
            break;
        }

        ptr++;
    }

    if (!found_S)
        return 0;

    // G_printingdata.levelling_bed_temperature = temperature;
    if (G_printingdata.levelling_bed_temperature < temperature)
    {
        G_printingdata.levelling_bed_temperature = temperature;
    }
    return 1;
}

int parse_m190_temperature(const char *line)
{
    // ✅ 1. 防空指针
    if (!line)
        return 0;

    // 跳过开头的空格
    while (*line && isspace((unsigned char)*line))
        line++;

    // 检查是否以 "M190" 开头
    if (strncmp(line, "M190", 4) != 0)
        return 0;

    const char *ptr = line + 4;
    int temperature = 0;
    int found_S = 0;

    while (*ptr)
    {
        if (isspace((unsigned char)*ptr))
        {
            ptr++;
            continue;
        }

        if (*ptr == 'S' || *ptr == 's')
        {
            ptr++;
            char *endptr;

            // ✅ 清除 errno 以检测溢出
            errno = 0;
            long temp_long = strtol(ptr, &endptr, 10);

            // 检查是否成功解析数字
            if (endptr == ptr)
                return 0; // S 后无数字

            // ✅ 检查是否读取了超过 3 位数字
            int digits = (int)(endptr - ptr);
            if (digits > 3)
                return 0; // 超过 3 位数，视为无效

            // ✅ 检查数值是否溢出或超出合理范围（如 0~300°C）
            if (errno == ERANGE || temp_long < 0 || temp_long > 300)
                return 0; // 数值越界

            temperature = (int)temp_long;
            found_S = 1;
            break;
        }

        ptr++;
    }

    if (!found_S)
        return 0;

    // G_printingdata.levelling_bed_temperature = temperature;
    if (G_printingdata.levelling_bed_temperature < temperature)
    {
        G_printingdata.levelling_bed_temperature = temperature;
    }
    return 1;
}

// int parse_m190_temperature(const char *line)
// {
//     // ✅ 1. 防空指针
//     if (!line)
//         return 0;

//     // 跳过开头的空格
//     while (*line && isspace((unsigned char)*line))
//         line++;

//     // 检查是否以 "M190" 开头
//     if (strncmp(line, "M190", 4) != 0)
//         return 0;

//     const char *ptr = line + 4;
//     int temperature = 0;
//     int found_S = 0;

//     while (*ptr)
//     {
//         if (isspace((unsigned char)*ptr))
//         {
//             ptr++;
//             continue;
//         }

//         if (*ptr == 'S' || *ptr == 's')
//         {
//             ptr++;
//             char *endptr;

//             // ✅ 清除 errno 以检测溢出
//             errno = 0;
//             long temp_long = strtol(ptr, &endptr, 10);

//             // 检查是否成功解析数字
//             if (endptr == ptr)
//                 return 0; // S 后无数字

//             // ✅ 检查数值是否溢出
//             if (errno == ERANGE || temp_long < 0 || temp_long > 300)
//             {
//                 // 可根据实际热床温度范围调整（如 0~120°C）
//                 return 0; // 数值越界，视为无效
//             }

//             temperature = (int)temp_long;
//             found_S = 1;
//             break;
//         }

//         ptr++;
//     }

//     if (!found_S)
//         return 0;

//     G_printingdata.levelling_bed_temperature = temperature;
//     return 1;
// }

int parse_print_time_from_file(const char *file_path)
{
    printf("正在解析文件: %s\n", file_path);
    FILE *file = fopen(file_path, "r");
    if (!file)
    {
        perror("无法打开文件");
        return 0;
    }

    char line[1024];
    int time_parsed = 0;          // 时间是否已解析
    int filament_parsed = 0;      // 耗材长度是否已解析
    int filament_type_parsed = 0; // 耗材类型是否已解析
    int level_temp_190 = 0;       // 热床数据是否被解析
    int level_temp_140 = 0;       // 热床数据是否被解析

    int sum = 0;
    G_printingdata.levelling_bed_temperature = 0;

    while (fgets(line, sizeof(line), file))
    {
        if (sum < 1024)
        {
            sum++;
        }
        line[strcspn(line, "\n")] = '\0'; // 去除换行符

        // 解析时间
        if (!time_parsed)
        {
            if (parse_format1(line) || parse_format2(line))
                time_parsed = 1;
        }

        // 解析热床温度
        if (level_temp_190 < 2)
        {
            if (parse_m190_temperature(line))
                level_temp_190++;
        }

        if (level_temp_140 < 2)
        {
            if (parse_m140_temperature(line))
                level_temp_140++;
        }

        // 解析耗材长度
        if (!filament_parsed)
        {
            if (parse_filament_used(line) || parse_format3(line))
                filament_parsed = 1;
        }

        // 解析耗材类型（新增）
        if (!filament_type_parsed)
        {
            if (parse_filament_type_format1(line) || parse_filament_type_format2(line))
                filament_type_parsed = 1;
        }

        // 如果全部解析完成，提前退出
        if (time_parsed && filament_parsed && filament_type_parsed && (level_temp_190 >= 2 || level_temp_140 >= 2 || sum > 1000))
            break;
    }

    fclose(file);

    // 输出结果
    if (time_parsed)
    {
        printf("预估打印时间: %d小时 %d分钟\n", total_hours, total_minutes);
    }
    else
    {
        printf("未找到打印时间信息\n");
    }

    if (filament_parsed)
    {
        printf("总共使用耗材: %.2f mm\n", total_filament_mm);
    }
    else
    {
        printf("未找到耗材使用信息\n");
    }

    // if (level_temp_190 >= 2 ||level_temp_140 >= 2)
    // {
    printf("热床温度: %d\n", G_printingdata.levelling_bed_temperature);
    // }
    // else
    // {
    //     printf("未找到温度信息\n");
    // }

    // 输出材料信息
    if (filament_type_parsed)
    {
        printf("耗材类型（每个喷嘴）:\n");
        for (int i = 0; i < filament_types_count; i++)
        {
            printf("  喷嘴 %d: %s\n", i + 1, filament_types[i]);
        }
    }
    else
    {
        printf("未找到耗材类型信息\n");
    }

    return (time_parsed || filament_parsed || filament_type_parsed);
}

// // 主解析函数：从文件中读取一行匹配的时间信息
// // 主解析函数：从文件中读取一行匹配的时间信息和耗材信息
// // 主解析函数：从文件中读取一行匹配的时间信息和耗材信息
// int parse_print_time_from_file(const char *file_path)
// {
//     printf("正在解析文件: %s\n", file_path);
//     FILE *file = fopen(file_path, "r");
//     if (!file)
//     {
//         perror("无法打开文件");
//         return 0;
//     }

//     char line[1024];
//     int time_parsed = 0;     // 时间是否已解析
//     int filament_parsed = 0; // 耗材是否已解析

//     while (fgets(line, sizeof(line), file))
//     {
//         // 去除换行符
//         line[strcspn(line, "\n")] = '\0';

//         // 如果时间还没解析，尝试解析
//         if (!time_parsed)
//         {
//             if (parse_format1(line) || parse_format2(line))
//             {
//                 time_parsed = 1;
//             }
//         }

//         // 如果耗材还没解析，尝试多种格式解析
//         if (!filament_parsed)
//         {
//             if (parse_filament_used(line) || parse_format3(line))
//             {
//                 filament_parsed = 1;
//             }
//         }

//         // 如果两个都解析了，提前退出
//         if (time_parsed && filament_parsed)
//         {
//             break;
//         }
//     }

//     fclose(file);

//     // 输出解析结果
//     if (time_parsed)
//     {
//         printf("预估打印时间: %d小时 %d分钟\n", total_hours, total_minutes);
//     }
//     else
//     {
//         printf("未找到打印时间信息\n");
//     }

//     if (filament_parsed)
//     {
//         printf("总共使用耗材: %.2f mm\n", total_filament_mm);
//     }
//     else
//     {
//         printf("未找到耗材使用信息\n");
//     }

//     // 返回是否至少解析到一项内容
//     return (time_parsed || filament_parsed);
// }
