/*
*********************************************************************
作者: lancaigang260324
文件: Popup_pthread.c
功能: 3D打印机弹窗处理线程模块
       本文件实现了FDM打印机串口屏弹窗的显示与交互处理功能。
       主要功能包括：
       1) parse_pause_command() - 解析暂停命令字符串，提取错误码、
          旧通道号和新通道号信息
       2) Popup_pthread() - 弹窗处理线程主函数，根据不同的命令类型
          和错误码，向串口屏发送对应的页面跳转和参数设置指令，
          支持多种异常弹窗(自动调平失败、打印异常、耗材问题等)
       3) Popup_pthread_setdata() - 设置弹窗显示所需的ID、类型和
          消息内容
       依赖: Global.h(全局变量和宏定义)
       涉及模块: 串口通信、线程同步、字符串解析
*********************************************************************
*/

// lancaigang260324: 引入全局定义头文件，包含全局变量、数据结构和工具函数声明;
#include "Global.h"

// lancaigang260324: 存储从暂停命令中解析出的错误码字符;
char G_errorcode = '\0';
// lancaigang260324: 存储从暂停命令中解析出的旧通道号;
int G_oldchannel = 0;
// lancaigang260324: 存储从暂停命令中解析出的新通道号;
int G_newchannel = 0;

/*
*********************************************************************
作者: lancaigang260324
文件: Popup_pthread.c
函数: parse_pause_command
功能: 解析暂停命令字符串，提取错误码和通道信息
参数:
  - input : 输入的命令字符串，格式为"+PAUSE:X,oldch,newch"
返回值: void - 解析结果存储在全局变量G_errorcode、G_oldchannel、G_newchannel中
说明:
  主逻辑:
  1) 检查输入是否为NULL，若为NULL则重置错误码并返回
  2) 在输入中查找"+PAUSE:"模式字符串
  3) 提取模式后的单个字母数字字符作为错误码
  4) 验证错误码后是否跟随逗号分隔符
  5) 验证剩余部分只包含数字和逗号
  6) 使用sscanf解析出旧通道号和新通道号
*********************************************************************
*/
void parse_pause_command(const char *input)
{
    // lancaigang260324: 检查输入参数有效性;
    if (input == NULL)
    {
        printf("Input is NULL.\n");
        G_errorcode = '\0';
        return;
    }

    // lancaigang260324: 定义暂停命令的模式字符串;
    const char *pattern = "+PAUSE:";
    // lancaigang260324: 在输入中查找模式字符串的位置;
    const char *pos = strstr(input, pattern);

    // lancaigang260324: 模式未找到则重置错误码并返回;
    if (pos == NULL)
    {
        printf("Pattern not found.\n");
        G_errorcode = '\0';
        return;
    }

    // lancaigang260324: 移动指针到模式字符串之后;
    pos += strlen(pattern);

    // lancaigang260324: 验证紧跟的字符是否为有效的字母数字字符;
    if (*pos == '\0' || !isalnum(*pos))
    {
        printf("Expected a single alphanumeric character after +PAUSE:.\n");
        G_errorcode = '\0';
        return;
    }

    // lancaigang260324: 提取错误码字符并移动指针;
    G_errorcode = *pos++;

    // lancaigang260324: 验证错误码后是否跟随逗号分隔符;
    if (*pos != ',')
    {
        printf("Expected a comma after error code.\n");
        G_errorcode = '\0';
        return;
    }
    else
    {
        // lancaigang260324: 跳过逗号;
        pos++;
    }

    // lancaigang260324: 验证剩余部分只包含数字和逗号;
    for (const char *p = pos; *p != '\0'; p++)
    {
        if (!isdigit(*p) && *p != ',')
        {
            printf("Unexpected characters in input after comma.\n");
            G_errorcode = '\0';
            return;
        }
    }

    // lancaigang260324: 使用sscanf解析旧通道号和新通道号;
    if (sscanf(pos, "%d,%d", &G_oldchannel, &G_newchannel) != 2)
    {
        printf("Parsing failed.\n");
        G_errorcode = '\0';
        return;
    }

    // lancaigang260324: 输出解析成功的调试信息;
    printf("Parsed successfully: G_errorcode = '%c', G_oldchannel = %d, G_newchannel = %d\n", G_errorcode, G_oldchannel, G_newchannel);
}

/*
*********************************************************************
作者: lancaigang260324
文件: Popup_pthread.c
函数: Popup_pthread
功能: 弹窗处理线程主函数，处理各种弹窗页面跳转和参数设置
参数:
  - arg : 线程参数(未使用)
返回值: void* - 线程返回值(不返回，无限循环)
说明:
  主逻辑:
  1) 进入无限循环，持续监听弹窗命令
  2) 升级过程中暂停处理，避免干扰串口通信
  3) 根据G_CmdData的PthreadID、Addr、Data判断弹窗类型:
     - 0xFF: 系统错误弹窗(popup1，pop_num=10)
     - 0x02: 自动调平失败弹窗(popup1，pop_num=9)
     - 0x03: 打印异常弹窗，根据PAUSE错误码显示不同弹窗:
       * 错误码2/3/4/5/6/9/a/1: 通道切换异常(popup2，pop2_num=10)
       * 错误码7/c: 通用异常(popup2，pop2_num=9)
       * 错误码8: 耗材相关异常(popup2，pop2_num=8)
       * 错误码b: 特定异常(popup2，pop2_num=19)
       * 错误码d/e/f/g: 其他异常(popup2，pop2_num=20/21/22)
     - 0x04: Klipper错误弹窗(popup1，pop_num=10)
     - 0x05: 特定错误弹窗(popup1，pop_num=9)
  4) 处理弹窗确认操作(Addr=0x02)
  5) 每次循环休眠10ms
*********************************************************************
*/
void *Popup_pthread(void *arg)
{

    // lancaigang260324: 串口发送缓冲区;
    char Lo_send[256 * 10] = {0};
    // lancaigang260324: 弹窗发送命令缓冲区;
    char Lo_pop_send[256] = {0};
    // lancaigang260324: 循环计数器;
    int i = 0;

    // lancaigang260324: 线程主循环;
    while (1)
    {
        // lancaigang260324: 升级过程中不允许串口屏收发数据;
        if (g_updating_process_flag == 1)
        {
            usleep(10000);
            continue;
        }
        // lancaigang260324: 唤起弹窗处理，检查命令类型;
        if (G_CmdData.PthreadID == POPUP && G_CmdData.Addr == 0x01 && G_CmdData.states == 1)
        {
            // lancaigang260324: 处理系统错误弹窗(0xFF);
            if (G_CmdData.Data == 0xFF)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                // lancaigang260324: 跳转到popup1页面;
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                // lancaigang260324: 设置弹窗编号为10;
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=10", strlen("pop_num.val=10"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            // lancaigang260324: 处理自动调平失败弹窗(0x02);
            if (G_CmdData.Data == 0x02)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                // lancaigang260324: 跳转到popup1页面;
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                // lancaigang260324: 设置弹窗编号为9;
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=9", strlen("pop_num.val=9"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            // lancaigang260324: 处理打印异常弹窗(0x03);
            if (G_CmdData.Data == 0x03)
            {
                // lancaigang260324: 检查是否包含旧格式的通道切换异常标记;
                if (strstr(G_popupdata.message, ",-1,") != NULL)
                {
                    // lancaigang260324: 初始化新通道号;
                    G_newchannel = 0;
                    // lancaigang260324: 遍历0-16查找匹配的通道号;
                    for (i = 0; i <= 16; i++)
                    {
                        memset(Lo_pop_send, 0, 256);
                        sprintf(Lo_pop_send, ",-1,%d", i);
                        if (strstr(G_popupdata.message, Lo_pop_send) != NULL)
                        {
                            G_newchannel = i;
                            break;
                        }
                    }

                    // lancaigang260324: 未找到匹配则默认设为1;
                    if (G_newchannel == 0)
                    {
                        G_newchannel = 1;
                    }

                    // lancaigang260324: 处理通道切换类异常(错误码2-6,9,a,1);
                    if (strstr(G_popupdata.message, "PAUSE:2") != NULL || strstr(G_popupdata.message, "PAUSE:3") != NULL || strstr(G_popupdata.message, "PAUSE:4") != NULL || strstr(G_popupdata.message, "PAUSE:5") != NULL ||
                        strstr(G_popupdata.message, "PAUSE:6") != NULL || strstr(G_popupdata.message, "PAUSE:9") != NULL || strstr(G_popupdata.message, "PAUSE:a") != NULL || strstr(G_popupdata.message, "PAUSE:1") != NULL)
                    {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        // lancaigang260324: 跳转到popup2页面;
                        utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        // lancaigang260324: 设置弹窗编号为10;
                        utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                        // lancaigang260324: 构建并发送通道号信息;
                        memset(Lo_pop_send, 0, 256);
                        sprintf(Lo_pop_send, "popup2.ch.txt=\"%d\"", G_newchannel);
                        printf("Lo_pop_send:%s\n", Lo_pop_send);
                        utils_uart_send_string(g_uart_screen_fd, Lo_pop_send, strlen(Lo_pop_send), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    // lancaigang260324: 处理错误码7的异常;
                    else if (strstr(G_popupdata.message, "PAUSE:7") != NULL)
                    {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=9", strlen("pop2_num.val=9"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    // lancaigang260324: 处理错误码8的耗材相关异常;
                    else if (strstr(G_popupdata.message, "PAUSE:8") != NULL)
                    {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=8", strlen("pop2_num.val=8"), 0, TRUE);
                        usleep(10);
                        // lancaigang260324: 发送通道信息;
                        memset(Lo_pop_send, 0, 256);
                        sprintf(Lo_pop_send, "popup2.ch.txt=\"%d\"", G_newchannel);
                        printf("Lo_pop_send:%s\n", Lo_pop_send);
                        utils_uart_send_string(g_uart_screen_fd, Lo_pop_send, strlen(Lo_pop_send), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    // lancaigang260324: 处理错误码c的异常;
                    else if (strstr(G_popupdata.message, "PAUSE:c") != NULL)
                    {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=9", strlen("pop2_num.val=9"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    // lancaigang260324: 处理错误码d的异常;
                    else if (strstr(G_popupdata.message, "PAUSE:d") != NULL)
                    {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=20", strlen("pop2_num.val=20"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    // lancaigang260324: 处理错误码e的异常;
                    else if (strstr(G_popupdata.message, "PAUSE:e") != NULL)
                    {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=21", strlen("pop2_num.val=21"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    // lancaigang260324: 处理错误码f的异常;
                    else if (strstr(G_popupdata.message, "PAUSE:f") != NULL)
                    {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=22", strlen("pop2_num.val=22"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    // lancaigang260324: 处理错误码g的异常;
                    else if (strstr(G_popupdata.message, "PAUSE:g") != NULL)
                    {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=22", strlen("pop2_num.val=22"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    // lancaigang260324: 处理错误码b的异常;
                    else if (strstr(G_popupdata.message, "PAUSE:b") != NULL)
                    {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=19", strlen("pop2_num.val=19"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                }

                // lancaigang260324: 额外检查错误码b(可能不带,-1,前缀);
                if (strstr(G_popupdata.message, "PAUSE:b") != NULL)
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=19", strlen("pop2_num.val=19"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }

                // lancaigang260324: 使用新格式解析暂停命令;
                parse_pause_command(G_popupdata.message);
                // lancaigang260324: 处理新格式的通道切换类异常;
                if (G_errorcode == '2' || G_errorcode == '3' || G_errorcode == '4' || G_errorcode == '5' || G_errorcode == '6' || G_errorcode == '9' || G_errorcode == 'a'|| G_errorcode == '1')
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                    // lancaigang260324: 发送新旧通道号信息;
                    memset(Lo_pop_send, 0, 256);
                    sprintf(Lo_pop_send, "popup2.ch.txt=\"%d,%d\"", G_newchannel, G_oldchannel);
                    printf("Lo_pop_send:%s\n", Lo_pop_send);
                    utils_uart_send_string(g_uart_screen_fd, Lo_pop_send, strlen(Lo_pop_send), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                // lancaigang260324: 处理错误码7;
                else if (G_errorcode == '7')
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=9", strlen("pop2_num.val=9"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                // lancaigang260324: 处理错误码8;
                else if (G_errorcode == '8')
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=8", strlen("pop2_num.val=8"), 0, TRUE);
                    usleep(10);
                    // lancaigang260324: 发送旧通道和新通道号;
                    memset(Lo_pop_send, 0, 256);
                    sprintf(Lo_pop_send, "popup2.ch.txt=\"%d,%d\"", G_oldchannel, G_newchannel);
                    printf("Lo_pop_send:%s\n", Lo_pop_send);
                    utils_uart_send_string(g_uart_screen_fd, Lo_pop_send, strlen(Lo_pop_send), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                // lancaigang260324: 处理错误码b;
                else if (G_errorcode == 'b')
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=19", strlen("pop2_num.val=19"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                // lancaigang260324: 处理错误码c;
                else if (G_errorcode == 'c')
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=9", strlen("pop2_num.val=9"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                // lancaigang260324: 处理错误码d;
                else if (G_errorcode == 'd')
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=20", strlen("pop2_num.val=20"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                // lancaigang260324: 处理错误码e;
                else if (G_errorcode == 'e')
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=21", strlen("pop2_num.val=21"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                // lancaigang260324: 处理错误码f;
                else if (G_errorcode == 'f')
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=21", strlen("pop2_num.val=21"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                // lancaigang260324: 处理错误码g;
                else if (G_errorcode == 'g')
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=22", strlen("pop2_num.val=22"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
            }
            // lancaigang260324: 处理Klipper错误弹窗(0x04);
            if (G_CmdData.Data == 0x04)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                // lancaigang260324: 跳转到popup1页面;
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);

                usleep(10);
                // lancaigang260324: 设置弹窗编号为10;
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=10", strlen("pop_num.val=10"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            // lancaigang260324: 处理特定错误弹窗(0x05);
            if (G_CmdData.Data == 0x05)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                // lancaigang260324: 跳转到popup1页面;
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                // lancaigang260324: 设置弹窗编号为9;
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=9", strlen("pop_num.val=9"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            // lancaigang260324: 重置命令状态标志;
            G_CmdData.states = 0;
        }

        // lancaigang260324: 弹窗确认操作处理;
        if (G_CmdData.PthreadID == POPUP && G_CmdData.Addr == 0x02 && G_CmdData.states == 1)
        {

            // lancaigang260324: 重置命令状态标志;
            G_CmdData.states = 0;
        }

        // lancaigang260324: 线程休眠10ms;
        usleep(10000);
    }
}

/*
*********************************************************************
作者: lancaigang260324
文件: Popup_pthread.c
函数: Popup_pthread_setdata
功能: 设置弹窗显示所需的数据
参数:
  - id : 弹窗ID编号
  - type : 弹窗类型
  - message : 弹窗消息内容字符串
返回值: void - 无返回值，数据存储在全局结构体G_popupdata中
说明:
  主逻辑:
  1) 设置弹窗ID
  2) 设置弹窗类型
  3) 清空消息缓冲区并拷贝新消息内容
*********************************************************************
*/
void Popup_pthread_setdata(int id, int type, char message[])
{
    // lancaigang260324: 设置弹窗ID;
    G_popupdata.id = id;
    // lancaigang260324: 设置弹窗类型;
    G_popupdata.type = type;
    // lancaigang260324: 清空消息缓冲区;
    memset(G_popupdata.message, 0, 1024);
    // lancaigang260324: 拷贝消息内容;
    strcat(G_popupdata.message, message);
}







