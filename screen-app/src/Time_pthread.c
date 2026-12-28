/*
*********************************************************************
作者: lancaigang260324
文件: Time_pthread.c
功能: 时间线程与GCode文件解析模块
       本模块实现以下核心功能:
       1) Time_pthread主线程 - 处理打印启动倒计时、AMS自动换料系统
          界面更新、USB文件拷贝到本地、Z轴坐标实时保存、打印时间
          估算触发与结果显示
       2) 打印时间估算控制 - print_time_estimated_start/end函数
          用于启动和结束打印时间估算状态管理
       3) GCode文件解析功能组:
          - parse_format1/2: 解析预估打印时间(支持秒数/d h m s格式)
          - parse_format3/parse_filament_used: 解析耗材用量
          - parse_filament_type_format1/2: 解析耗材类型
          - parse_m140/m190_temperature: 解析热床温度设定
       4) parse_print_time_from_file - 主文件解析入口，从GCode文件
          中提取打印时间、耗材用量、耗材类型、热床温度等关键信息
       依赖模块: Global.h, stdio.h, stdlib.h, string.h, ctype.h
       涉及线程通信: g_uart_screen_lock互斥锁保护串口屏通信
*********************************************************************
*/

// lancaigang260324: 全局头文件，包含全局变量和宏定义;
#include "Global.h"

// lancaigang260324: 标准输入输出库;
#include <stdio.h>
// lancaigang260324: 标准库函数，提供内存分配、字符串转数字等;
#include <stdlib.h>
// lancaigang260324: 字符串操作函数库;
#include <string.h>
// lancaigang260324: 字符分类函数库，提供isspace、isdigit等;
#include <ctype.h>

// lancaigang260324: 打印时间解析结果-总小时数;
int total_hours = 0;
// lancaigang260324: 打印时间解析结果-总分钟数;
int total_minutes = 0;
// lancaigang260324: 打印时间解析结果-总秒数;
int G_total = 0;
// lancaigang260324: 耗材总长度(毫米);
double total_filament_mm = 0.0;

// lancaigang260324: 最大支持的挤出机/喷嘴数量;
#define MAX_EXTRUDERS 16
// lancaigang260324: 每个喷嘴对应的耗材类型字符串数组;
char filament_types[16][32];
// lancaigang260324: 实际解析到的耗材类型数量;
int filament_types_count = 0;






/*
*********************************************************************
作者: lancaigang260324
文件: Time_pthread.c
函数: Time_pthread
功能: 时间线程主函数，处理多种定时任务和状态监控
参数:
  - arg : 线程参数(未使用)
返回值: void* - 线程返回值(永不返回)
说明:
  主逻辑:
  1) 升级过程中跳过所有处理，等待升级完成
  2) 处理打印启动倒计时(PthreadID==TIME, Data==0x01)
     - 倒计时期间每秒检测是否取消打印
     - 倒计时结束后发送WebSocket打印启动命令
  3) 处理AMS界面更新(PthreadID==TIME, Data==0x02)
     - 根据AMS各通道状态(A1-A4)更新串口屏显示
     - 根据ADC选择状态显示当前选中通道标识
  4) 处理ADC相关命令(PthreadID==TIME, Data==0x03)
     - 发送PRZ_ADC GCode脚本
     - 处理挤出机温度达标后的进料命令
  5) 处理USB文件拷贝到本地(G_usb_copy_local==1/2)
     - 从USB/历史记录拷贝文件到.tmp目录准备打印
  6) 定时保存Z轴坐标(每200个循环周期)
  7) 处理打印时间估算(print_time_estimated_states_num)
     - 根据不同来源构建文件路径
     - 调用parse_print_time_from_file解析GCode
     - 解析成功后更新串口屏显示预估时间和耗材用量
*********************************************************************
*/
void *Time_pthread(void *arg)
{
    // lancaigang260324: 循环计数器，用于定时保存Z轴坐标;
    int Lo_i, date_num;
    // lancaigang260324: 通用循环变量;
    int i;
    // lancaigang260324: 通用数据变量(未使用);
    int data;
    // lancaigang260324: WebSocket/串口发送缓冲区;
    char Lo_send[512];
    // lancaigang260324: 文件名缓冲区;
    char Lo_name[200];
    // lancaigang260324: 源文件路径缓冲区;
    char Lo_path[256];
    // lancaigang260324: 历史记录文件路径缓冲区;
    char Lo_path_his[256];
    // lancaigang260324: 目标文件路径缓冲区;
    char Lo_path_new[256];

    while (1)
    {
        // lancaigang260324: 升级过程中线程暂停，不允许串口屏收发数据;
        if (g_updating_process_flag == 1)
        {
            usleep(10000);
            continue;
        }
        
        // lancaigang260324: 处理打印启动倒计时命令;
        if (G_CmdData.PthreadID == TIME && G_CmdData.Data == 0x01 && G_CmdData.states == 1)
        {
            // lancaigang260324: 倒计时循环，每秒递减;
            for (; G_timedata.sec > 0; G_timedata.sec--)
            {
                sleep(1);
                // lancaigang260324: 检测是否取消打印;
                if (g_print_task_ok == 1)
                {
                    // lancaigang260324: 重置打印计划标志和状态;
                    g_print_task_ok = 0;
                    i = 0;
                    G_CmdData.states = 0;
                    G_timedata.sec = 0;
                }
                else
                {
                    i++;
                    // lancaigang260324: 倒计时结束且重试次数小于3时发送打印启动命令;
                    if (G_timedata.sec == 1 && i < 3)
                    {
                        // lancaigang260324: 构建并发送WebSocket打印启动JSON命令;
                        memset(Lo_send, 0, 256);
                        snprintf(Lo_send, sizeof(Lo_send), "{\"id\":28888,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"%s\"}}", g_in_printing_data_st.print_data_Absolute_Path);
                        websocket_pthread_client_send(Lo_send);
                    }
                }
            }
            // lancaigang260324: 重置命令状态;
            G_CmdData.states = 0;
        }

        // lancaigang260324: 处理AMS界面更新命令;
        if (G_CmdData.PthreadID == TIME && G_CmdData.Data == 0x02 && G_CmdData.states == 1 && G_CmdData.Addr == 0x01)
        {
            // lancaigang260324: 等待指定延时时间;
            sleep(G_timedata.sec);

            // lancaigang260324: 根据A1通道状态更新串口屏显示;
            if (G_AmsData.A1 == 1)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "vis A1,1", strlen("vis A1,1"), 0, TRUE);
                usleep(10);

                utils_uart_send_string(g_uart_screen_fd, "vis BA1,1", strlen("vis BA1,1"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                // lancaigang260324: A1通道离线，隐藏相关UI元素;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "vis A1,0", strlen("vis A1,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis BA1,0", strlen("vis BA1,0"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                // lancaigang260324: 如果当前选中的是A1通道，清除选择状态;
                if (G_AmsData.choose == 1)
                {
                    pthread_mutex_lock(&g_uart_screen_lock);

                    utils_uart_send_string(g_uart_screen_fd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
            }
            usleep(10);
            
            // lancaigang260324: 根据A2通道状态更新串口屏显示;
            if (G_AmsData.A2 == 1)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "vis A2,1", strlen("vis A2,1"), 0, TRUE);
                usleep(10);

                utils_uart_send_string(g_uart_screen_fd, "vis BA2,1", strlen("vis BA2,1"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                // lancaigang260324: A2通道离线，隐藏相关UI元素;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "vis A2,0", strlen("vis A2,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis BA2,0", strlen("vis BA2,0"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                // lancaigang260324: 如果当前选中的是A2通道，清除选择状态;
                if (G_AmsData.choose == 2)
                {
                    pthread_mutex_lock(&g_uart_screen_lock);

                    utils_uart_send_string(g_uart_screen_fd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
            }
            usleep(10);
            
            // lancaigang260324: 根据A3通道状态更新串口屏显示;
            if (G_AmsData.A3 == 1)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "vis A3,1", strlen("vis A3,1"), 0, TRUE);
                usleep(10);

                utils_uart_send_string(g_uart_screen_fd, "vis BA3,1", strlen("vis BA3,1"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                // lancaigang260324: A3通道离线，隐藏相关UI元素;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "vis A3,0", strlen("vis A3,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis BA3,0", strlen("vis BA3,0"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                // lancaigang260324: 如果当前选中的是A3通道，清除选择状态;
                if (G_AmsData.choose == 3)
                {
                    pthread_mutex_lock(&g_uart_screen_lock);

                    utils_uart_send_string(g_uart_screen_fd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
            }
            usleep(10);
            
            // lancaigang260324: 根据A4通道状态更新串口屏显示;
            if (G_AmsData.A4 == 1)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "vis A4,1", strlen("vis A4,1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis BA4,1", strlen("vis BA4,1"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                // lancaigang260324: A4通道离线，隐藏相关UI元素;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "vis A4,0", strlen("vis A4,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis BA4,0", strlen("vis BA4,0"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                // lancaigang260324: 如果当前选中的是A4通道，清除选择状态;
                if (G_AmsData.choose == 4)
                {
                    pthread_mutex_lock(&g_uart_screen_lock);

                    utils_uart_send_string(g_uart_screen_fd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);

                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
            }

            usleep(10);
            
            // lancaigang260324: 处理ADC选择状态显示;
            if (G_AmsData.adc == 1)
            {
                pthread_mutex_lock(&g_uart_screen_lock);

                // lancaigang260324: 根据当前选中的AMS通道显示对应UI;
                if (G_AmsData.ams == 1)
                {
                    // lancaigang260324: 隐藏其他通道选中标识，显示A1选中状态;
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis CA2,0", strlen("vis CA2,0"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis CA3,0", strlen("vis CA3,0"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis CA4,0", strlen("vis CA4,0"), 0, TRUE);
                    usleep(10);

                    utils_uart_send_string(g_uart_screen_fd, "vis CA1,1", strlen("vis CA1,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "BA.txt=\"A1\"", strlen("BA.txt=\"A1\""), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis PT,1", strlen("vis PT,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis X,1", strlen("vis X,1"), 0, TRUE);
                }
                if (G_AmsData.ams == 2)
                {
                    // lancaigang260324: 隐藏其他通道选中标识，显示A2选中状态;
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis CA1,0", strlen("vis CA1,0"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis CA3,0", strlen("vis CA3,0"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis CA4,0", strlen("vis CA4,0"), 0, TRUE);
                    usleep(10);

                    utils_uart_send_string(g_uart_screen_fd, "vis CA2,1", strlen("vis CA2,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "BA.txt=\"A2\"", strlen("BA.txt=\"A2\""), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis PT,1", strlen("vis PT,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis X,1", strlen("vis X,1"), 0, TRUE);
                }
                if (G_AmsData.ams == 3)
                {
                    // lancaigang260324: 隐藏其他通道选中标识，显示A3选中状态;
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis CA2,0", strlen("vis CA2,0"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis CA1,0", strlen("vis CA1,0"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis CA4,0", strlen("vis CA4,0"), 0, TRUE);
                    usleep(10);

                    utils_uart_send_string(g_uart_screen_fd, "vis CA3,1", strlen("vis CA3,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "BA.txt=\"A3\"", strlen("BA.txt=\"A3\""), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis PT,1", strlen("vis PT,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis X,1", strlen("vis X,1"), 0, TRUE);
                }
                if (G_AmsData.ams == 4)
                {
                    // lancaigang260324: 隐藏其他通道选中标识，显示A4选中状态;
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis CA2,0", strlen("vis CA2,0"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis CA3,0", strlen("vis CA3,0"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis CA1,0", strlen("vis CA1,0"), 0, TRUE);
                    usleep(10);

                    utils_uart_send_string(g_uart_screen_fd, "vis CA4,1", strlen("vis CA4,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "BA.txt=\"A4\"", strlen("BA.txt=\"A4\""), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis BA,1", strlen("vis BA,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis PT,1", strlen("vis PT,1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "vis X,1", strlen("vis X,1"), 0, TRUE);
                }

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                // lancaigang260324: ADC未启用时隐藏所有相关UI元素;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "vis BA,0", strlen("vis BA,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis PT,0", strlen("vis PT,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis X,0", strlen("vis X,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis CA1,0", strlen("vis CA1,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis CA2,0", strlen("vis CA2,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis CA3,0", strlen("vis CA3,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis CA4,0", strlen("vis CA4,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis BA,0", strlen("vis BA,0"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
        }

        // lancaigang260324: 处理ADC相关GCode脚本命令;
        if (G_CmdData.PthreadID == TIME && G_CmdData.Data == 0x03 && G_CmdData.states == 1)
        {
            // lancaigang260324: 发送PRZ_ADC GCode脚本;
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":55489,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_ADC\"}}");
            websocket_pthread_client_send(Lo_send);

            // lancaigang260324: 地址0x01时锁定互斥锁处理UI;
            if (G_CmdData.Addr == 0x01)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                if (G_AmsData.adc == 1)
                {
                    // lancaigang260324: ADC启用状态下的UI处理(已注释);
                }
                else
                {
                    // lancaigang260324: ADC未启用状态下的UI处理(已注释);
                }
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            // lancaigang260324: 地址0x02时检查挤出机温度并触发时间命令;
            if (G_CmdData.Addr == 0x02)
            {
                if (g_in_printing_data_st.extruder_data > 179)
                {
                    uart_pthread_cmddata_send(TIME, 0X01, 0X03, 1);
                }
            }
            // lancaigang260324: 地址0x03时挤出机温度达标后发送进料GCode;
            if (G_CmdData.Addr == 0x03)
            {
                if (g_in_printing_data_st.extruder_data > 179)
                {
                    // lancaigang260324: 发送M83相对挤出模式和G1进料220mm命令;
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E220 F300\"}}");
                    websocket_pthread_client_send(Lo_send);
                    uart_pthread_cmddata_send(TIME, 0X01, 0X03, 1);
                }
            }

            // lancaigang260324: 延时等待;
            sleep(G_timedata.sec);
        }

        // lancaigang260324: 处理USB文件拷贝到本地(来自USB列表);
        if (G_usb_copy_local == 1){
            printf("G_usb_copy_local = 1\n");
            // lancaigang260324: 根据打印计划状态计算文件索引;
            if (G_printplan_states == 1){
                date_num = G_usbnameset.paga * 3;
            }
            if (G_printplan_states == 2){
                date_num = G_usbnameset.paga * 3 + 1;
            }
            if (G_printplan_states == 3){
                date_num = G_usbnameset.paga * 3 + 2;
            }
            // lancaigang260324: 构建源文件路径;
            memset(Lo_path, 0, 256);
            sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_usbnameset.relativepath, G_usbnameset.usb_info[date_num].name);
            printf("Lo_path = %s\n", Lo_path);
            printf("G_usbnameset.relativepath : %s\n", G_usbnameset.relativepath);
            // lancaigang260324: 构建目标文件路径(.tmp目录);
            memset(Lo_path_new, 0, 256);
            sprintf(Lo_path_new, "/home/%s/printer_data/gcodes/.tmp%s%s",LO_PATH_S, get_slash_and_after(G_usbnameset.relativepath), G_usbnameset.usb_info[date_num].name);
            printf("Lo_path_new = %s\n", Lo_path_new);
            // lancaigang260324: 执行带校验的文件拷贝;
            if (copy_file_with_verification(Lo_path, Lo_path_new) == 0){
                // lancaigang260324: 拷贝成功，更新状态和打印文件名;
                G_usb_copy_local_data.state = 1;
                memset(G_usb_copy_local_data.printname, 0, 256);
                sprintf(G_usb_copy_local_data.printname, ".tmp%s%s", get_slash_and_after(G_usbnameset.relativepath), G_usbnameset.usb_info[date_num].name);
                printf("G_usb_copy_local_data.printname = %s\n", G_usb_copy_local_data.printname);
            }
            // lancaigang260324: 重置拷贝标志;
            G_usb_copy_local = 0;
        }

        // lancaigang260324: 处理USB文件拷贝到本地(来自历史记录);
        if (G_usb_copy_local == 2){
            printf("G_usb_copy_local =2\n");
            // lancaigang260324: 根据打印计划状态计算历史记录文件索引;
            if (G_printplan_states == 7){
                date_num = G_hisnameset.paga * 3;
            }
            if (G_printplan_states == 8){
                date_num = G_hisnameset.paga * 3 + 1;
            }
            if (G_printplan_states == 9){
                date_num = G_hisnameset.paga * 3 + 2;
            }
            // lancaigang260324: 构建源文件路径;
            memset(Lo_path, 0, 256);
            sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s",LO_PATH_S, G_hisnameset.his_info[date_num].printname);
            printf("Lo_path = %s\n", Lo_path);
            // lancaigang260324: 构建历史记录路径;
            memset(Lo_path_his, 0, 256);
            sprintf(Lo_path_his, "%s", G_hisnameset.his_info[date_num].printname);
            printf("Lo_path_his = %s\n", Lo_path_his);
            // lancaigang260324: 初始化目标路径;
            memset(Lo_path_new, 0, 256);
            sprintf(Lo_path_new, "%s", Lo_path);
            printf("Lo_path_new = %s\n", Lo_path_new);
            // lancaigang260324: 根据USB设备名替换路径并执行拷贝;
            if (strstr(Lo_path_new, "USB/") != NULL){
                replaceFirstInPlace(Lo_path_new, sizeof(Lo_path_new), "USB/", ".tmp/");
                replaceFirstInPlace(Lo_path_his, sizeof(Lo_path_his), "USB/", ".tmp/");
                printf("Lo_path_his = %s\n", Lo_path_his);
                if (copy_file_with_verification(Lo_path, Lo_path_new) == 0){
                    G_usb_copy_local_data.state = 1;
                    memset(G_usb_copy_local_data.printname, 0, 256);
                    sprintf(G_usb_copy_local_data.printname, "%s", Lo_path_his);
                    printf("G_usb_copy_local_data.printname = %s\n", G_usb_copy_local_data.printname);
                }
            }
            if (strstr(Lo_path_new, "USB_1/") != NULL){
                replaceFirstInPlace(Lo_path_new, sizeof(Lo_path_new), "USB_1/", ".tmp/");
                replaceFirstInPlace(Lo_path_his, sizeof(Lo_path_his), "USB_1/", ".tmp/");
                printf("Lo_path_his = %s\n", Lo_path_his);
                if (copy_file_with_verification(Lo_path, Lo_path_new) == 0){
                    G_usb_copy_local_data.state = 1;
                    memset(G_usb_copy_local_data.printname, 0, 256);
                    sprintf(G_usb_copy_local_data.printname, "%s", Lo_path_his);
                    printf("G_usb_copy_local_data.printname = %s\n", G_usb_copy_local_data.printname);
                }
            }
            if (strstr(Lo_path_new, "USB_2/") != NULL){
                replaceFirstInPlace(Lo_path_new, sizeof(Lo_path_new), "USB_2/", ".tmp/");
                replaceFirstInPlace(Lo_path_his, sizeof(Lo_path_his), "USB_2/", ".tmp/");
                if (copy_file_with_verification(Lo_path, Lo_path_new) == 0){
                    G_usb_copy_local_data.state = 1;
                    memset(G_usb_copy_local_data.printname, 0, 256);
                    sprintf(G_usb_copy_local_data.printname, "%s", Lo_path_his);
                    printf("G_usb_copy_local_data.printname = %s\n", G_usb_copy_local_data.printname);
                }
            }
            if (strstr(Lo_path_new, "USB_3/") != NULL){
                replaceFirstInPlace(Lo_path_new, sizeof(Lo_path_new), "USB_3/", ".tmp/");
                replaceFirstInPlace(Lo_path_his, sizeof(Lo_path_his), "USB_3/", ".tmp/");
                if (copy_file_with_verification(Lo_path, Lo_path_new) == 0){
                    G_usb_copy_local_data.state = 1;
                    memset(G_usb_copy_local_data.printname, 0, 256);
                    sprintf(G_usb_copy_local_data.printname, "%s", Lo_path_his);
                    printf("G_usb_copy_local_data.printname = %s\n", G_usb_copy_local_data.printname);
                }
            }
            // lancaigang260324: 重置拷贝标志;
            G_usb_copy_local = 0;
        }

        // lancaigang260324: 定时保存Z轴坐标(每200个循环周期);
        if (Lo_i < 200)
        {
            Lo_i++;
        }
        else
        {
            // lancaigang260324: Z轴坐标发生变化且内存充足时保存配置;
            if (G_printer_position_z_data != G_printer_position_z)
            {
                if (g_in_printing_data_st.free_ram > 0.1)
                {
                    G_printer_position_z_data = G_printer_position_z;
                    printf("time out _ main_system_save_user_config\n");
                    main_system_save_user_config();
                }
            }
            Lo_i = 0;
        }

        // lancaigang260324: 处理打印时间估算(状态1-11对应不同文件来源);
        if (g_in_printing_data_st.print_time_estimated_states_num > 0 && g_in_printing_data_st.print_time_estimated_states_num < 12)
        {
            printf("time out _ print_time_estimated_states_num\n");

            // lancaigang260324: 状态1-3对应USB文件列表的三个位置;
            if (g_in_printing_data_st.print_time_estimated_states_num == 1)
            {
                date_num = G_usbnameset.paga * 3;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s/%s", LO_PATH_S,G_usbnameset.relativepath, G_usbnameset.usb_info[date_num].name);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 1\n");
            }
            if (g_in_printing_data_st.print_time_estimated_states_num == 2)
            {
                date_num = G_usbnameset.paga * 3 + 1;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_usbnameset.relativepath, G_usbnameset.usb_info[date_num].name);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 2\n");
            }
            if (g_in_printing_data_st.print_time_estimated_states_num == 3)
            {
                date_num = G_usbnameset.paga * 3 + 2;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_usbnameset.relativepath, G_usbnameset.usb_info[date_num].name);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 3\n");
            }

            // lancaigang260324: 状态4-6对应本地文件列表的三个位置;
            if (g_in_printing_data_st.print_time_estimated_states_num == 4)
            {
                date_num = G_localnameset.paga * 3;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_localnameset.relativepath, G_localnameset.local_info[date_num].name);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 4\n");
            }
            if (g_in_printing_data_st.print_time_estimated_states_num == 5)
            {
                date_num = G_localnameset.paga * 3 + 1;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_localnameset.relativepath, G_localnameset.local_info[date_num].name);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 5\n");
            }
            if (g_in_printing_data_st.print_time_estimated_states_num == 6)
            {
                date_num = G_localnameset.paga * 3 + 2;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s/%s",LO_PATH_S, G_localnameset.relativepath, G_localnameset.local_info[date_num].name);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 6\n");
            }

            // lancaigang260324: 状态7-9对应历史记录列表的三个位置;
            if (g_in_printing_data_st.print_time_estimated_states_num == 7)
            {
                date_num = G_hisnameset.paga * 3;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s", LO_PATH_S,G_hisnameset.his_info[date_num].printname);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 7\n");
            }
            if (g_in_printing_data_st.print_time_estimated_states_num == 8)
            {
                date_num = G_hisnameset.paga * 3 + 1;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s", LO_PATH_S,G_hisnameset.his_info[date_num].printname);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 8\n");
            }
            if (g_in_printing_data_st.print_time_estimated_states_num == 9)
            {
                date_num = G_hisnameset.paga * 3 + 2;
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s",LO_PATH_S, G_hisnameset.his_info[date_num].printname);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 9\n");
            }

            // lancaigang260324: 状态10对应当前打印文件;
            if (g_in_printing_data_st.print_time_estimated_states_num == 10)
            {
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s",LO_PATH_S, g_in_printing_data_st.print_file_path);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 9\n");
            }

            // lancaigang260324: 状态11对应断电续打文件;
            if (g_in_printing_data_st.print_time_estimated_states_num == 11)
            {
                memset(Lo_path, 0, 128);
                sprintf(Lo_path, "/home/%s/printer_data/gcodes/%s", LO_PATH_S,plr_data.print_file_path);
                printf("Lo_path = %s\n", Lo_path);

                printf("time out _ print_time_estimated_states_num = 9\n");
            }

            // lancaigang260324: 调用解析函数解析GCode文件;
            if (parse_print_time_from_file(Lo_path))
            {
                printf("解析成功:\n");
                printf("总数: %d\n", G_total);
                printf("总小时数: %d\n", total_hours);
                printf("总分钟数: %d\n", total_minutes);
                printf("总长度: %lf\n", total_filament_mm);
                // lancaigang260324: 将解析结果保存到全局打印数据结构;
                g_in_printing_data_st.print_time_remaining_H = total_hours;
                g_in_printing_data_st.print_time_remaining_M = total_minutes;
                g_in_printing_data_st.print_time_total = G_total;
                g_in_printing_data_st.print_total_filament_mm = total_filament_mm;
                g_in_printing_data_st.print_filament_types_count = filament_types_count;
                memcpy(g_in_printing_data_st.print_filament_types, filament_types, sizeof(filament_types));
                // lancaigang260324: 标记解析完成;
                print_time_estimated_end(1, 99);
            }
            else
            {
                printf("未找到有效的时间信息。\n");
                // lancaigang260324: 解析失败，重置状态;
                print_time_estimated_end(0, 0);
            }
        }
        
        // lancaigang260324: 解析完成状态99，向串口屏发送预估时间和耗材用量;
        if (g_in_printing_data_st.print_time_estimated_states_num == 99)
        {
            // lancaigang260324: 图片发送未进行中时更新串口屏显示;
            if (g_thumb_picture_send_flag != 1)
            {
                if (g_in_printing_data_st.print_time_estimated_states_num != 11)
                {
                    printf("g_in_printing_data_st.print_time_estimated_states_num = 11\n");
                    pthread_mutex_lock(&g_uart_screen_lock);
                    // lancaigang260324: 发送预估打印时间;
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printplan.t1.txt=\"%d H %d M\"", g_in_printing_data_st.print_time_remaining_H, g_in_printing_data_st.print_time_remaining_M);
                    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    // lancaigang260324: 发送预估耗材用量(转换为米);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printplan.t2.txt=\"%0.2f M\"", ((float)g_in_printing_data_st.print_total_filament_mm / 1000.00));
                    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }

                // lancaigang260324: 重置估算状态;
                g_in_printing_data_st.print_time_estimated_states_num = 0;
            }
        }

        // lancaigang260324: 主循环延时10ms;
        usleep(10000);
    }
}

/*
*********************************************************************
作者: lancaigang260324
文件: Time_pthread.c
函数: print_time_estimated_start
功能: 初始化打印时间估算，重置所有相关变量和状态
参数:
  - num : 文件来源编号(1-11对应不同文件列表位置)
返回值: void
说明:
  主逻辑:
  1) 清空耗材类型数组和计数
  2) 重置时间和耗材长度变量
  3) 设置估算状态为进行中
  4) 设置文件来源编号
  5) 重置打印数据结构中的相关字段
*********************************************************************
*/
void print_time_estimated_start(int num)
{
    // lancaigang260324: 清空耗材类型数组;
    memset(filament_types, 0, sizeof(filament_types));
    filament_types_count = 0;
    // lancaigang260324: 重置时间变量;
    total_hours = 0;
    total_minutes = 0;
    G_total = 0;
    // lancaigang260324: 重置耗材长度;
    total_filament_mm = 0;
    // lancaigang260324: 设置估算状态为进行中;
    g_in_printing_data_st.print_time_estimated_states = 1;
    // lancaigang260324: 设置文件来源编号;
    g_in_printing_data_st.print_time_estimated_states_num = num;
    // lancaigang260324: 重置打印数据结构中的时间和耗材字段;
    g_in_printing_data_st.print_time_remaining_H = 0;
    g_in_printing_data_st.print_time_remaining_M = 0;
    g_in_printing_data_st.print_total_filament_mm = 0;
    g_in_printing_data_st.print_filament_types_count = 0;
    memset(g_in_printing_data_st.print_filament_types, 0, sizeof(g_in_printing_data_st.print_filament_types));
}

/*
*********************************************************************
作者: lancaigang260324
文件: Time_pthread.c
函数: print_time_estimated_end
功能: 结束打印时间估算，更新估算状态
参数:
  - states : 估算结果状态(0=失败, 1=成功)
  - num : 状态编号(0=重置, 99=解析完成待显示)
返回值: void
说明:
  主逻辑:
  1) 更新打印时间估算状态标志
  2) 更新状态编号用于后续处理判断
*********************************************************************
*/
void print_time_estimated_end(int states, int num)
{
    // lancaigang260324: 更新估算状态标志;
    g_in_printing_data_st.print_time_estimated_states = states;
    // lancaigang260324: 更新状态编号;
    g_in_printing_data_st.print_time_estimated_states_num = num;
}

/*
*********************************************************************
作者: lancaigang260324
文件: Time_pthread.c
函数: is_number
功能: 辅助函数，判断字符串是否为有效数字并解析
参数:
  - str : 待检测的字符串
  - value : 输出参数，存储解析出的数值
返回值: int - 1=是有效数字, 0=不是数字
说明:
  主逻辑:
  1) 使用strtod将字符串转换为double
  2) 通过比较转换前后指针判断是否成功解析
*********************************************************************
*/
int is_number(const char *str, double *value)
{
    // lancaigang260324: 用于接收strtod转换后的结束位置;
    char *end;
    // lancaigang260324: 尝试将字符串转换为double;
    *value = strtod(str, &end);
    // lancaigang260324: 如果end不等于str说明成功解析了数字;
    return (end != str);
}

/*
*********************************************************************
作者: lancaigang260324
文件: Time_pthread.c
函数: parse_format1
功能: 解析GCode中"; estimated_print_time:"格式的打印时间
参数:
  - line : 待解析的GCode行
返回值: int - 1=解析成功, 0=未匹配或解析失败
说明:
  主逻辑:
  1) 检查行是否以"; estimated_print_time:"开头
  2) 跳过前缀和空格，提取秒数
  3) 将秒数转换为小时和分钟
  4) 更新全局时间变量
*********************************************************************
*/
int parse_format1(const char *line)
{
    // lancaigang260324: 检查是否匹配格式前缀;
    if (strncmp(line, "; estimated_print_time:", 23) == 0)
    {
        // lancaigang260324: 跳过前缀;
        const char *num_str = line + 23;
        // lancaigang260324: 跳过空格;
        while (*num_str && isspace((unsigned char)*num_str))
            num_str++;

        double seconds;
        // lancaigang260324: 尝试解析数字;
        if (is_number(num_str, &seconds))
        {
            // lancaigang260324: 四舍五入转换为整数秒;
            int total_seconds = (int)(seconds + 0.5);
            // lancaigang260324: 保存总秒数;
            G_total = total_seconds;
            // lancaigang260324: 计算总分钟数;
            total_minutes = total_seconds / 60;
            // lancaigang260324: 计算小时数;
            total_hours = total_minutes / 60;
            // lancaigang260324: 计算剩余分钟数;
            total_minutes %= 60;
            return 1;
        }
    }
    return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: Time_pthread.c
函数: parse_format2
功能: 解析GCode中"; estimated printing time (normal mode) = "格式的打印时间
参数:
  - line : 待解析的GCode行
返回值: int - 1=解析成功, 0=未匹配或解析失败
说明:
  主逻辑:
  1) 检查行是否以指定前缀开头
  2) 解析d(天)、h(小时)、m(分钟)、s(秒)各单位数值
  3) 将所有单位转换为总秒数
  4) 再转换为小时和分钟更新全局变量
*********************************************************************
*/
int parse_format2(const char *line)
{
    // lancaigang260324: 定义格式前缀;
    const char prefix[] = "; estimated printing time (normal mode) = ";
    // lancaigang260324: 检查是否匹配前缀;
    if (strncmp(line, prefix, strlen(prefix)) == 0)
    {
        // lancaigang260324: 跳过前缀定位到时间字符串;
        const char *ptr = line + strlen(prefix);
        // lancaigang260324: 初始化各时间单位变量;
        int days = 0, hours = 0, minutes = 0, seconds = 0;
        double value = 0;

        // lancaigang260324: 循环解析时间字符串;
        while (*ptr)
        {
            // lancaigang260324: 跳过空格;
            while (*ptr && isspace((unsigned char)*ptr))
                ptr++;
            if (!*ptr)
                break;

            // lancaigang260324: 检测到数字开始解析;
            if (isdigit((unsigned char)*ptr))
            {
                char *end;
                // lancaigang260324: 解析数值;
                value = strtod(ptr, &end);
                ptr = end;

                // lancaigang260324: 根据单位字符累加对应变量;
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
                    // lancaigang260324: 不识别的单位跳过;
                    ptr++;
                }
            }
            else
            {
                ptr++;
            }
        }

        // lancaigang260324: 将所有单位转换为总秒数;
        int total_seconds = days * 86400 + hours * 3600 + minutes * 60 + seconds;
        // lancaigang260324: 保存总秒数;
        G_total = total_seconds;
        // lancaigang260324: 计算总分钟数;
        total_minutes = total_seconds / 60;
        // lancaigang260324: 计算小时数;
        total_hours = total_minutes / 60;
        // lancaigang260324: 计算剩余分钟数;
        total_minutes %= 60;

        return 1;
    }
    return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: Time_pthread.c
函数: parse_format3
功能: 解析GCode中"; estimated_filament_length:"格式的耗材长度(单位:米)
参数:
  - line : 待解析的GCode行
返回值: int - 1=解析成功, 0=未匹配或解析失败
说明:
  主逻辑:
  1) 检查行是否以"; estimated_filament_length:"开头
  2) 跳过前缀和空格，提取米数
  3) 将米转换为毫米保存到全局变量
*********************************************************************
*/
int parse_format3(const char *line)
{
    // lancaigang260324: 检查是否匹配格式前缀;
    if (strncmp(line, "; estimated_filament_length:", 28) == 0)
    {
        // lancaigang260324: 跳过前缀;
        const char *num_str = line + 28;

        // lancaigang260324: 跳过空格;
        while (*num_str && isspace((unsigned char)*num_str))
            num_str++;

        double meters;
        // lancaigang260324: 尝试解析数字;
        if (is_number(num_str, &meters))
        {
            // lancaigang260324: 米转换为毫米;
            total_filament_mm = meters * 1000.0;
            return 1;
        }
    }
    return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: Time_pthread.c
函数: parse_filament_used
功能: 解析GCode中"; filament used [mm] = "格式的耗材用量(支持多挤出机)
参数:
  - line : 待解析的GCode行
返回值: int - 1=解析成功, 0=未匹配或解析失败
说明:
  主逻辑:
  1) 检查行是否以"; filament used [mm] = "开头
  2) 解析逗号分隔的多个数值(对应多挤出机)
  3) 累加所有数值得到总耗材长度
*********************************************************************
*/
int parse_filament_used(const char *line)
{
    // lancaigang260324: 定义格式前缀;
    const char prefix[] = "; filament used [mm] = ";
    // lancaigang260324: 检查是否匹配前缀;
    if (strncmp(line, prefix, strlen(prefix)) == 0)
    {
        // lancaigang260324: 跳过前缀;
        const char *ptr = line + strlen(prefix);

        // lancaigang260324: 重置耗材长度变量;
        total_filament_mm = 0.0;
        int count = 0;

        // lancaigang260324: 循环解析逗号分隔的数值;
        while (*ptr)
        {
            // lancaigang260324: 跳过空格;
            while (*ptr && isspace((unsigned char)*ptr))
                ptr++;
            if (!*ptr)
                break;

            char *end;
            // lancaigang260324: 解析数值;
            double value = strtod(ptr, &end);

            // lancaigang260324: 成功解析则累加;
            if (end != ptr)
            {
                total_filament_mm += value;
                count++;

                ptr = end;
                // lancaigang260324: 跳过空格和逗号;
                while (*ptr && isspace((unsigned char)*ptr))
                    ptr++;
                if (*ptr == ',')
                    ptr++;
            }
            else
            {
                // lancaigang260324: 解析失败退出;
                break;
            }
        }

        // lancaigang260324: 返回是否成功解析至少一个数值;
        return count > 0 ? 1 : 0;
    }
    return 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: Time_pthread.c
函数: parse_filament_type_format1
功能: 解析GCode中"; filament_type = "格式的耗材类型(分号分隔)
参数:
  - line : 待解析的GCode行
返回值: int - 1=解析成功, 0=未匹配或解析失败
说明:
  主逻辑:
  1) 检查行是否以"; filament_type = "开头
  2) 使用分号分割字符串提取各挤出机耗材类型
  3) 去除首尾空格后保存到全局数组
*********************************************************************
*/
int parse_filament_type_format1(const char *line)
{
    // lancaigang260324: 定义格式前缀;
    const char prefix[] = "; filament_type = ";
    int len = strlen(prefix);

    // lancaigang260324: 检查是否匹配前缀;
    if (strncmp(line, prefix, len) != 0)
        return 0;

    // lancaigang260324: 跳过前缀;
    const char *ptr = line + len;
    // lancaigang260324: 跳过空格;
    while (*ptr && isspace((unsigned char)*ptr))
        ptr++;

    if (!*ptr)
        return 0;

    // lancaigang260324: 拷贝到临时缓冲区进行处理;
    char value[1024];
    strncpy(value, ptr, sizeof(value) - 1);
    value[sizeof(value) - 1] = '\0';

    // lancaigang260324: 清空旧数据;
    memset(filament_types, 0, sizeof(filament_types));
    filament_types_count = 0;

    // lancaigang260324: 使用分号分割;
    char *token = strtok(value, ";");
    while (token && filament_types_count < MAX_EXTRUDERS)
    {
        // lancaigang260324: 去除尾部空格;
        char *end = token + strlen(token) - 1;
        while (end > token && isspace((unsigned char)*end))
            *end-- = '\0';
        // lancaigang260324: 去除首部空格;
        while (*token && isspace((unsigned char)*token))
            token++;

        // lancaigang260324: 非空则保存;
        if (*token)
        {
            strncpy(filament_types[filament_types_count], token, sizeof(filament_types[0]) - 1);
            filament_types[filament_types_count][sizeof(filament_types[0]) - 1] = '\0';
            filament_types_count++;
        }

        // lancaigang260324: 继续下一个token;
        token = strtok(NULL, ";");
    }

    // lancaigang260324: 返回是否成功解析;
    return filament_types_count > 0 ? 1 : 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: Time_pthread.c
函数: parse_filament_type_format2
功能: 解析GCode中"; Filament Support:"格式的耗材类型(逗号分隔)
参数:
  - line : 待解析的GCode行
返回值: int - 1=解析成功, 0=未匹配或解析失败
说明:
  主逻辑:
  1) 检查行是否以"; Filament Support:"开头
  2) 使用逗号分割字符串提取各挤出机耗材类型
  3) 去除首尾空格后保存到全局数组
*********************************************************************
*/
int parse_filament_type_format2(const char *line)
{
    // lancaigang260324: 定义格式前缀;
    const char prefix[] = "; Filament Support:";
    int len = strlen(prefix);

    // lancaigang260324: 检查是否匹配前缀;
    if (strncmp(line, prefix, len) != 0)
        return 0;

    // lancaigang260324: 跳过前缀;
    const char *ptr = line + len;
    // lancaigang260324: 跳过空格;
    while (*ptr && isspace((unsigned char)*ptr))
        ptr++;

    if (!*ptr)
        return 0;

    // lancaigang260324: 拷贝到临时缓冲区进行处理;
    char value[1024];
    strncpy(value, ptr, sizeof(value) - 1);
    value[sizeof(value) - 1] = '\0';

    // lancaigang260324: 清空旧数据;
    memset(filament_types, 0, sizeof(filament_types));
    filament_types_count = 0;

    // lancaigang260324: 使用逗号分割;
    char *token = strtok(value, ",");
    while (token && filament_types_count < MAX_EXTRUDERS)
    {
        // lancaigang260324: 去除尾部空格;
        char *end = token + strlen(token) - 1;
        while (end > token && isspace((unsigned char)*end))
            *end-- = '\0';
        // lancaigang260324: 去除首部空格;
        while (*token && isspace((unsigned char)*token))
            token++;

        // lancaigang260324: 非空则保存;
        if (*token)
        {
            strncpy(filament_types[filament_types_count], token, sizeof(filament_types[0]) - 1);
            filament_types[filament_types_count][sizeof(filament_types[0]) - 1] = '\0';
            filament_types_count++;
        }

        // lancaigang260324: 继续下一个token;
        token = strtok(NULL, ",");
    }

    // lancaigang260324: 返回是否成功解析;
    return filament_types_count > 0 ? 1 : 0;
}

/*
*********************************************************************
作者: lancaigang260324
文件: Time_pthread.c
函数: parse_m140_temperature
功能: 解析GCode中M140命令的热床设定温度
参数:
  - line : 待解析的GCode行
返回值: int - 1=解析成功, 0=未匹配或解析失败
说明:
  主逻辑:
  1) 空指针检查，跳过行首空格
  2) 检查是否以"M140"开头
  3) 查找'S'参数并解析温度值
  4) 验证温度值合法性(0-300度，最多3位数字)
  5) 若新温度大于当前值则更新全局热床温度
*********************************************************************
*/
int parse_m140_temperature(const char *line)
{
    // lancaigang260324: 空指针检查;
    if (!line)
        return 0;

    // lancaigang260324: 跳过行首空格;
    while (*line && isspace((unsigned char)*line))
        line++;

    // lancaigang260324: 检查是否以M140开头;
    if (strncmp(line, "M140", 4) != 0)
        return 0;

    // lancaigang260324: 跳过M140定位到参数区;
    const char *ptr = line + 4;
    int temperature = 0;
    int found_S = 0;

    // lancaigang260324: 遍历查找S参数;
    while (*ptr)
    {
        // lancaigang260324: 跳过空格;
        if (isspace((unsigned char)*ptr))
        {
            ptr++;
            continue;
        }

        // lancaigang260324: 找到S参数;
        if (*ptr == 'S' || *ptr == 's')
        {
            ptr++;
            char *endptr;

            // lancaigang260324: 清除errno以检测溢出;
            errno = 0;
            long temp_long = strtol(ptr, &endptr, 10);

            // lancaigang260324: 检查是否成功解析数字;
            if (endptr == ptr)
                return 0;

            // lancaigang260324: 检查是否超过3位数字;
            int digits = (int)(endptr - ptr);
            if (digits > 3)
                return 0;

            // lancaigang260324: 检查数值是否溢出或超出合理范围;
            if (errno == ERANGE || temp_long < 0 || temp_long > 300)
                return 0;

            temperature = (int)temp_long;
            found_S = 1;
            break;
        }

        ptr++;
    }

    // lancaigang260324: 未找到S参数;
    if (!found_S)
        return 0;

    // lancaigang260324: 若新温度大于当前记录值则更新;
    if (g_in_printing_data_st.levelling_bed_temperature < temperature)
    {
        g_in_printing_data_st.levelling_bed_temperature = temperature;
    }
    return 1;
}

/*
*********************************************************************
作者: lancaigang260324
文件: Time_pthread.c
函数: parse_m190_temperature
功能: 解析GCode中M190命令的热床等待温度
参数:
  - line : 待解析的GCode行
返回值: int - 1=解析成功, 0=未匹配或解析失败
说明:
  主逻辑:
  1) 空指针检查，跳过行首空格
  2) 检查是否以"M190"开头
  3) 查找'S'参数并解析温度值
  4) 验证温度值合法性(0-300度，最多3位数字)
  5) 若新温度大于当前值则更新全局热床温度
*********************************************************************
*/
int parse_m190_temperature(const char *line)
{
    // lancaigang260324: 空指针检查;
    if (!line)
        return 0;

    // lancaigang260324: 跳过行首空格;
    while (*line && isspace((unsigned char)*line))
        line++;

    // lancaigang260324: 检查是否以M190开头;
    if (strncmp(line, "M190", 4) != 0)
        return 0;

    // lancaigang260324: 跳过M190定位到参数区;
    const char *ptr = line + 4;
    int temperature = 0;
    int found_S = 0;

    // lancaigang260324: 遍历查找S参数;
    while (*ptr)
    {
        // lancaigang260324: 跳过空格;
        if (isspace((unsigned char)*ptr))
        {
            ptr++;
            continue;
        }

        // lancaigang260324: 找到S参数;
        if (*ptr == 'S' || *ptr == 's')
        {
            ptr++;
            char *endptr;

            // lancaigang260324: 清除errno以检测溢出;
            errno = 0;
            long temp_long = strtol(ptr, &endptr, 10);

            // lancaigang260324: 检查是否成功解析数字;
            if (endptr == ptr)
                return 0;

            // lancaigang260324: 检查是否超过3位数字;
            int digits = (int)(endptr - ptr);
            if (digits > 3)
                return 0;

            // lancaigang260324: 检查数值是否溢出或超出合理范围;
            if (errno == ERANGE || temp_long < 0 || temp_long > 300)
                return 0;

            temperature = (int)temp_long;
            found_S = 1;
            break;
        }

        ptr++;
    }

    // lancaigang260324: 未找到S参数;
    if (!found_S)
        return 0;

    // lancaigang260324: 若新温度大于当前记录值则更新;
    if (g_in_printing_data_st.levelling_bed_temperature < temperature)
    {
        g_in_printing_data_st.levelling_bed_temperature = temperature;
    }
    return 1;
}

/*
*********************************************************************
作者: lancaigang260324
文件: Time_pthread.c
函数: parse_print_time_from_file
功能: 主解析函数，从GCode文件中提取打印时间、耗材用量、耗材类型、热床温度
参数:
  - file_path : GCode文件的完整路径
返回值: int - 1=至少解析到一项信息, 0=解析失败
说明:
  主逻辑:
  1) 打开GCode文件
  2) 逐行读取并尝试解析各类信息:
     - 打印时间(parse_format1/2)
     - 热床温度(parse_m140/m190_temperature)
     - 耗材长度(parse_filament_used/parse_format3)
     - 耗材类型(parse_filament_type_format1/2)
  3) 所有信息解析完成或读取超过1000行后退出
  4) 关闭文件并输出解析结果
  5) 返回是否成功解析到任意一项信息
*********************************************************************
*/
int parse_print_time_from_file(const char *file_path)
{
    printf("正在解析文件: %s\n", file_path);
    // lancaigang260324: 打开GCode文件;
    FILE *file = fopen(file_path, "r");
    if (!file)
    {
        perror("无法打开文件");
        return 0;
    }

    // lancaigang260324: 行缓冲区;
    char line[1024];
    // lancaigang260324: 各类信息解析状态标志;
    int time_parsed = 0;
    int filament_parsed = 0;
    int filament_type_parsed = 0;
    int level_temp_190 = 0;
    int level_temp_140 = 0;

    // lancaigang260324: 行计数器;
    int sum = 0;
    // lancaigang260324: 重置热床温度;
    g_in_printing_data_st.levelling_bed_temperature = 0;

    // lancaigang260324: 逐行读取文件;
    while (fgets(line, sizeof(line), file))
    {
        // lancaigang260324: 行计数限制;
        if (sum < 1024)
        {
            sum++;
        }
        // lancaigang260324: 去除换行符;
        line[strcspn(line, "\n")] = '\0';

        // lancaigang260324: 尝试解析打印时间;
        if (!time_parsed)
        {
            if (parse_format1(line) || parse_format2(line))
                time_parsed = 1;
        }

        // lancaigang260324: 尝试解析M190热床等待温度(最多解析2次);
        if (level_temp_190 < 2)
        {
            if (parse_m190_temperature(line))
                level_temp_190++;
        }

        // lancaigang260324: 尝试解析M140热床设定温度(最多解析2次);
        if (level_temp_140 < 2)
        {
            if (parse_m140_temperature(line))
                level_temp_140++;
        }

        // lancaigang260324: 尝试解析耗材长度;
        if (!filament_parsed)
        {
            if (parse_filament_used(line) || parse_format3(line))
                filament_parsed = 1;
        }

        // lancaigang260324: 尝试解析耗材类型;
        if (!filament_type_parsed)
        {
            if (parse_filament_type_format1(line) || parse_filament_type_format2(line))
                filament_type_parsed = 1;
        }

        // lancaigang260324: 所有信息解析完成或超过1000行则提前退出;
        if (time_parsed && filament_parsed && filament_type_parsed && (level_temp_190 >= 2 || level_temp_140 >= 2 || sum > 1000))
            break;
    }

    // lancaigang260324: 关闭文件;
    fclose(file);

    // lancaigang260324: 输出打印时间解析结果;
    if (time_parsed)
    {
        printf("预估打印时间: %d小时 %d分钟\n", total_hours, total_minutes);
    }
    else
    {
        printf("未找到打印时间信息\n");
    }

    // lancaigang260324: 输出耗材长度解析结果;
    if (filament_parsed)
    {
        printf("总共使用耗材: %.2f mm\n", total_filament_mm);
    }
    else
    {
        printf("未找到耗材使用信息\n");
    }

    // lancaigang260324: 输出热床温度;
    printf("热床温度: %d\n", g_in_printing_data_st.levelling_bed_temperature);

    // lancaigang260324: 输出耗材类型解析结果;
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

    // lancaigang260324: 返回是否至少解析到一项信息;
    return (time_parsed || filament_parsed || filament_type_parsed);
}












