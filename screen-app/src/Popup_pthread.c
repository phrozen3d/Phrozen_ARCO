#include "Global.h"

// 全局变量用于存储解析出的信息
char G_errorcode = '\0';
int G_oldchannel = 0;
int G_newchannel = 0;

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述:弹窗跳转和处理
***************************************************/
// 解析函数// 解析函数

void parse_pause_command(const char *input)
{
    if (input == NULL)
    {
        printf("Input is NULL.\n");
        G_errorcode = '\0';
        return;
    }

    const char *pattern = "+PAUSE:";
    const char *pos = strstr(input, pattern);

    if (pos == NULL)
    {
        printf("Pattern not found.\n");
        G_errorcode = '\0';
        return;
    }

    pos += strlen(pattern);

    // 确认后面跟随的是单个字符
    if (*pos == '\0' || !isalnum(*pos))
    {
        printf("Expected a single alphanumeric character after +PAUSE:.\n");
        G_errorcode = '\0';
        return;
    }

    G_errorcode = *pos++;

    if (*pos != ',')
    {
        printf("Expected a comma after error code.\n");
        G_errorcode = '\0';
        return;
    }
    else
    {
        pos++; // 跳过逗号
    }

    // 验证剩余部分只包含数字和逗号
    for (const char *p = pos; *p != '\0'; p++)
    {
        if (!isdigit(*p) && *p != ',')
        {
            printf("Unexpected characters in input after comma.\n");
            G_errorcode = '\0';
            return;
        }
    }

    if (sscanf(pos, "%d,%d", &G_oldchannel, &G_newchannel) != 2)
    {
        printf("Parsing failed.\n");
        G_errorcode = '\0';
        return;
    }

    printf("Parsed successfully: G_errorcode = '%c', G_oldchannel = %d, G_newchannel = %d\n", G_errorcode, G_oldchannel, G_newchannel);
}

// void parse_pause_command(const char *input)
// {
//     // 查找 "+PAUSE:" 在输入字符串中的位置
//     const char *pattern = "+PAUSE:";
//     const char *pos = strstr(input, pattern);

//     if (pos == NULL)
//     {
//         printf("Pattern not found.\n");
//         G_errorcode = '\0';
//         return;
//     }

//     // 跳过模式字符串本身("+PAUSE:")，开始处理后面的字符和数字
//     pos += strlen(pattern);

//     // 确认紧跟在 "+PAUSE:" 后面的是单个字符
//     if (*pos == '\0' || !isalnum(*pos))
//     {
//         printf("Expected a single alphanumeric character after +PAUSE:.\n");
//         G_errorcode = '\0';
//         return;
//     }

//     // 保存单个字符到全局变量
//     G_errorcode = *pos;

//     // 移动到单个字符之后的位置
//     pos++;

//     // 检查逗号是否正确
//     if (*(pos++) != ',')
//     {
//         printf("Expected a comma after error code.\n");
//         G_errorcode = '\0';
//         return;
//     }

//     // 使用 sscanf 直接从 pos 开始解析 oldchannel 和 newchannel
//     if (sscanf(pos, "%d,%d", &G_oldchannel, &G_newchannel) != 2)
//     {
//         printf("Parsing failed.\n");
//         G_errorcode = '\0';
//         return;
//     }

//     printf("Parsed successfully: G_errorcode = '%c', G_oldchannel = %d, G_newchannel = %d\n",
//            G_errorcode, G_oldchannel, G_newchannel);
// }

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述:弹窗跳转和处理
***************************************************/
void *Popup_pthread(void *arg)
{

    char Lo_send[256 * 10] = {0};
    char Lo_pop_send[256] = {0};
    int i = 0;

    while (1)
    {
        // lancaigang240408：升级过程中线程不允许串口屏收发数据
        if (G_UpdateInProcessFlag == 1)
        {
            usleep(10000);
            continue;
        }
        // 唤起弹窗
        if (G_CmdData.PthreadID == POPUP && G_CmdData.Addr == 0x01 && G_CmdData.states == 1)
        {
            if (G_CmdData.Data == 0xFF)
            {
                // 1000 1001
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "pop2_num.val=18", strlen("pop2_num.val=18"), 0, TRUE);
                // usleep(10);
                // memset(Lo_send, 0, 256 * 10);
                // sprintf(Lo_send, "pop.txt=\"ID:%d,MESSAGE: %s Or click on the restore button for 15 seconds before restoring the main page\"", G_popupdata.id, G_popupdata.message);
                // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=10", strlen("pop_num.val=10"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "restart.y=351", strlen("restart.y=351"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "but.y=326", strlen("but.y=326"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            // 自动调平失败弹窗
            if (G_CmdData.Data == 0x02)
            {
                // 1002
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=9", strlen("pop_num.val=9"), 0, TRUE);
                // usleep(10);
                // memset(Lo_send, 0, 256 * 10);
                // sprintf(Lo_send, "pop.txt=\"ID:%d,MESSAGE: %s\"", G_popupdata.id, G_popupdata.message);
                // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
            }
            // 打印遇到的异常
            if (G_CmdData.Data == 0x03)
            {
                if (strstr(G_popupdata.message, ",-1,") != NULL)
                {
                    G_newchannel = 0;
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

                    if (G_newchannel == 0)
                    {
                        G_newchannel = 1;
                    }

                    if (strstr(G_popupdata.message, "PAUSE:2") != NULL || strstr(G_popupdata.message, "PAUSE:3") != NULL || strstr(G_popupdata.message, "PAUSE:4") != NULL || strstr(G_popupdata.message, "PAUSE:5") != NULL ||
                        strstr(G_popupdata.message, "PAUSE:6") != NULL || strstr(G_popupdata.message, "PAUSE:9") != NULL || strstr(G_popupdata.message, "PAUSE:a") != NULL || strstr(G_popupdata.message, "PAUSE:1") != NULL)
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                        // usleep(10);
                        // Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"10\"", strlen("popup2.ch.txt=\"10\""), 0, TRUE);
                        memset(Lo_pop_send, 0, 256);
                        sprintf(Lo_pop_send, "popup2.ch.txt=\"%d\"", G_newchannel);
                        printf("Lo_pop_send:%s\n", Lo_pop_send);
                        Utils_sendstring(G_Uartfd, Lo_pop_send, strlen(Lo_pop_send), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                    else if (strstr(G_popupdata.message, "PAUSE:7") != NULL)
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        Utils_sendstring(G_Uartfd, "pop2_num.val=9", strlen("pop2_num.val=9"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                    // else if (strstr(G_popupdata.message, "PAUSE:1") != NULL)
                    // {
                    //     pthread_mutex_lock(&G_UartMute);
                    //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                    //     usleep(10);
                    //     Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                    //     usleep(10);
                    //     pthread_mutex_unlock(&G_UartMute);
                    // }
                    else if (strstr(G_popupdata.message, "PAUSE:8") != NULL)
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        Utils_sendstring(G_Uartfd, "pop2_num.val=8", strlen("pop2_num.val=8"), 0, TRUE);
                        usleep(10);
                        memset(Lo_pop_send, 0, 256);
                        sprintf(Lo_pop_send, "popup2.ch.txt=\"%d\"", G_newchannel);
                        printf("Lo_pop_send:%s\n", Lo_pop_send);
                        Utils_sendstring(G_Uartfd, Lo_pop_send, strlen(Lo_pop_send), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                    else if (strstr(G_popupdata.message, "PAUSE:c") != NULL)
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        Utils_sendstring(G_Uartfd, "pop2_num.val=9", strlen("pop2_num.val=9"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                    else if (strstr(G_popupdata.message, "PAUSE:d") != NULL)
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        Utils_sendstring(G_Uartfd, "pop2_num.val=20", strlen("pop2_num.val=20"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                    else if (strstr(G_popupdata.message, "PAUSE:e") != NULL)
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        Utils_sendstring(G_Uartfd, "pop2_num.val=21", strlen("pop2_num.val=21"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                    else if (strstr(G_popupdata.message, "PAUSE:f") != NULL)
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        Utils_sendstring(G_Uartfd, "pop2_num.val=22", strlen("pop2_num.val=22"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                    else if (strstr(G_popupdata.message, "PAUSE:g") != NULL)
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        Utils_sendstring(G_Uartfd, "pop2_num.val=22", strlen("pop2_num.val=22"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                    else if (strstr(G_popupdata.message, "PAUSE:b") != NULL)
                    {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                        usleep(10);
                        Utils_sendstring(G_Uartfd, "pop2_num.val=19", strlen("pop2_num.val=19"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&G_UartMute);
                    }
                }

                if (strstr(G_popupdata.message, "PAUSE:b") != NULL)
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "pop2_num.val=19", strlen("pop2_num.val=19"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);
                }

                parse_pause_command(G_popupdata.message);
                if (G_errorcode == '2' || G_errorcode == '3' || G_errorcode == '4' || G_errorcode == '5' || G_errorcode == '6' || G_errorcode == '9' || G_errorcode == 'a'|| G_errorcode == '1')
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"10\"", strlen("popup2.ch.txt=\"10\""), 0, TRUE);
                    memset(Lo_pop_send, 0, 256);
                    sprintf(Lo_pop_send, "popup2.ch.txt=\"%d,%d\"", G_newchannel, G_oldchannel);
                    printf("Lo_pop_send:%s\n", Lo_pop_send);
                    Utils_sendstring(G_Uartfd, Lo_pop_send, strlen(Lo_pop_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else if (G_errorcode == '7')
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "pop2_num.val=9", strlen("pop2_num.val=9"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);
                }
                // else if (G_errorcode == '1')
                // {
                //     pthread_mutex_lock(&G_UartMute);
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //     usleep(10);
                //     pthread_mutex_unlock(&G_UartMute);
                // }
                else if (G_errorcode == '8')
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "pop2_num.val=8", strlen("pop2_num.val=8"), 0, TRUE);
                    usleep(10);
                    memset(Lo_pop_send, 0, 256);
                    sprintf(Lo_pop_send, "popup2.ch.txt=\"%d,%d\"", G_oldchannel, G_newchannel); // sprintf(Lo_pop_send, "popup2.ch.txt=\"%d\"", G_oldchannel);
                    printf("Lo_pop_send:%s\n", Lo_pop_send);
                    Utils_sendstring(G_Uartfd, Lo_pop_send, strlen(Lo_pop_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else if (G_errorcode == 'b')
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "pop2_num.val=19", strlen("pop2_num.val=19"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else if (G_errorcode == 'c')
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "pop2_num.val=9", strlen("pop2_num.val=9"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else if (G_errorcode == 'd')
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "pop2_num.val=20", strlen("pop2_num.val=20"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else if (G_errorcode == 'e')
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "pop2_num.val=21", strlen("pop2_num.val=21"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else if (G_errorcode == 'f')
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "pop2_num.val=21", strlen("pop2_num.val=21"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);
                }
                else if (G_errorcode == 'g')
                {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "pop2_num.val=22", strlen("pop2_num.val=22"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);
                }

                // 1003
                // pthread_mutex_lock(&G_UartMute);

                // if (strstr(G_popupdata.message, "PAUSE:2,1") != NULL || strstr(G_popupdata.message, "PAUSE:3,1") != NULL || strstr(G_popupdata.message, "PAUSE:4,1") != NULL || strstr(G_popupdata.message, "PAUSE:5,1") != NULL || strstr(G_popupdata.message, "PAUSE:6,1") != NULL || strstr(G_popupdata.message, "PAUSE:9,1") != NULL || strstr(G_popupdata.message, "PAUSE:a,1") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     if (strstr(G_popupdata.message, "PAUSE:2,10") != NULL || strstr(G_popupdata.message, "PAUSE:3,10") != NULL || strstr(G_popupdata.message, "PAUSE:4,10") != NULL || strstr(G_popupdata.message, "PAUSE:5,10") != NULL || strstr(G_popupdata.message, "PAUSE:6,10") != NULL || strstr(G_popupdata.message, "PAUSE:9,10") != NULL || strstr(G_popupdata.message, "PAUSE:a,10") != NULL)
                //     {

                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"10\"", strlen("popup2.ch.txt=\"10\""), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                //     }
                //     else if (strstr(G_popupdata.message, "PAUSE:2,11") != NULL || strstr(G_popupdata.message, "PAUSE:3,11") != NULL || strstr(G_popupdata.message, "PAUSE:4,11") != NULL || strstr(G_popupdata.message, "PAUSE:5,11") != NULL || strstr(G_popupdata.message, "PAUSE:6,11") != NULL || strstr(G_popupdata.message, "PAUSE:9,11") != NULL || strstr(G_popupdata.message, "PAUSE:a,11") != NULL)
                //     {

                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"11\"", strlen("popup2.ch.txt=\"11\""), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                //     }
                //     else if (strstr(G_popupdata.message, "PAUSE:2,12") != NULL || strstr(G_popupdata.message, "PAUSE:3,12") != NULL || strstr(G_popupdata.message, "PAUSE:4,12") != NULL || strstr(G_popupdata.message, "PAUSE:5,12") != NULL || strstr(G_popupdata.message, "PAUSE:6,12") != NULL || strstr(G_popupdata.message, "PAUSE:9,12") != NULL || strstr(G_popupdata.message, "PAUSE:a,12") != NULL)
                //     {

                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"12\"", strlen("popup2.ch.txt=\"12\""), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                //     }
                //     else if (strstr(G_popupdata.message, "PAUSE:2,13") != NULL || strstr(G_popupdata.message, "PAUSE:3,13") != NULL || strstr(G_popupdata.message, "PAUSE:4,13") != NULL || strstr(G_popupdata.message, "PAUSE:5,13") != NULL || strstr(G_popupdata.message, "PAUSE:6,13") != NULL || strstr(G_popupdata.message, "PAUSE:9,13") != NULL || strstr(G_popupdata.message, "PAUSE:a,13") != NULL)
                //     {

                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"13\"", strlen("popup2.ch.txt=\"13\""), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                //     }
                //     else if (strstr(G_popupdata.message, "PAUSE:2,14") != NULL || strstr(G_popupdata.message, "PAUSE:3,14") != NULL || strstr(G_popupdata.message, "PAUSE:4,14") != NULL || strstr(G_popupdata.message, "PAUSE:5,14") != NULL || strstr(G_popupdata.message, "PAUSE:6,14") != NULL || strstr(G_popupdata.message, "PAUSE:9,14") != NULL || strstr(G_popupdata.message, "PAUSE:a,14") != NULL)
                //     {

                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"14\"", strlen("popup2.ch.txt=\"14\""), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                //     }
                //     else if (strstr(G_popupdata.message, "PAUSE:2,15") != NULL || strstr(G_popupdata.message, "PAUSE:3,15") != NULL || strstr(G_popupdata.message, "PAUSE:4,15") != NULL || strstr(G_popupdata.message, "PAUSE:5,15") != NULL || strstr(G_popupdata.message, "PAUSE:6,15") != NULL || strstr(G_popupdata.message, "PAUSE:9,15") != NULL || strstr(G_popupdata.message, "PAUSE:a,15") != NULL)
                //     {

                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"15\"", strlen("popup2.ch.txt=\"15\""), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                //     }
                //     else if (strstr(G_popupdata.message, "PAUSE:2,16") != NULL || strstr(G_popupdata.message, "PAUSE:3,16") != NULL || strstr(G_popupdata.message, "PAUSE:4,16") != NULL || strstr(G_popupdata.message, "PAUSE:5,16") != NULL || strstr(G_popupdata.message, "PAUSE:6,16") != NULL || strstr(G_popupdata.message, "PAUSE:9,16") != NULL || strstr(G_popupdata.message, "PAUSE:a,16") != NULL)
                //     {

                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"16\"", strlen("popup2.ch.txt=\"16\""), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                //     }
                //     else
                //     {

                //         // G_Passage = 1;
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"1\"", strlen("popup2.ch.txt=\"1\""), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                //     }
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:2,2") != NULL || strstr(G_popupdata.message, "PAUSE:3,2") != NULL || strstr(G_popupdata.message, "PAUSE:4,2") != NULL || strstr(G_popupdata.message, "PAUSE:5,2") != NULL || strstr(G_popupdata.message, "PAUSE:6,2") != NULL || strstr(G_popupdata.message, "PAUSE:9,2") != NULL || strstr(G_popupdata.message, "PAUSE:a,2") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"2\"", strlen("popup2.ch.txt=\"2\""), 0, TRUE);
                //     usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:2,3") != NULL || strstr(G_popupdata.message, "PAUSE:3,3") != NULL || strstr(G_popupdata.message, "PAUSE:4,3") != NULL || strstr(G_popupdata.message, "PAUSE:5,3") != NULL || strstr(G_popupdata.message, "PAUSE:6,3") != NULL || strstr(G_popupdata.message, "PAUSE:9,3") != NULL || strstr(G_popupdata.message, "PAUSE:a,3") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"3\"", strlen("popup2.ch.txt=\"3\""), 0, TRUE);
                //     usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:2,4") != NULL || strstr(G_popupdata.message, "PAUSE:3,4") != NULL || strstr(G_popupdata.message, "PAUSE:4,4") != NULL || strstr(G_popupdata.message, "PAUSE:5,4") != NULL || strstr(G_popupdata.message, "PAUSE:6,4") != NULL || strstr(G_popupdata.message, "PAUSE:9,4") != NULL || strstr(G_popupdata.message, "PAUSE:a,4") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"4\"", strlen("popup2.ch.txt=\"4\""), 0, TRUE);
                //     usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:2,5") != NULL || strstr(G_popupdata.message, "PAUSE:3,5") != NULL || strstr(G_popupdata.message, "PAUSE:4,5") != NULL || strstr(G_popupdata.message, "PAUSE:5,5") != NULL || strstr(G_popupdata.message, "PAUSE:6,5") != NULL || strstr(G_popupdata.message, "PAUSE:9,5") != NULL || strstr(G_popupdata.message, "PAUSE:a,5") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"5\"", strlen("popup2.ch.txt=\"5\""), 0, TRUE);
                //     usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:2,6") != NULL || strstr(G_popupdata.message, "PAUSE:3,6") != NULL || strstr(G_popupdata.message, "PAUSE:4,6") != NULL || strstr(G_popupdata.message, "PAUSE:5,6") != NULL || strstr(G_popupdata.message, "PAUSE:6,6") != NULL || strstr(G_popupdata.message, "PAUSE:9,6") != NULL || strstr(G_popupdata.message, "PAUSE:a,6") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"6\"", strlen("popup2.ch.txt=\"6\""), 0, TRUE);
                //     usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:2,7") != NULL || strstr(G_popupdata.message, "PAUSE:3,7") != NULL || strstr(G_popupdata.message, "PAUSE:4,7") != NULL || strstr(G_popupdata.message, "PAUSE:5,7") != NULL || strstr(G_popupdata.message, "PAUSE:6,7") != NULL || strstr(G_popupdata.message, "PAUSE:9,7") != NULL || strstr(G_popupdata.message, "PAUSE:a,7") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"7\"", strlen("popup2.ch.txt=\"7\""), 0, TRUE);
                //     usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:2,8") != NULL || strstr(G_popupdata.message, "PAUSE:3,8") != NULL || strstr(G_popupdata.message, "PAUSE:4,8") != NULL || strstr(G_popupdata.message, "PAUSE:5,8") != NULL || strstr(G_popupdata.message, "PAUSE:6,8") != NULL || strstr(G_popupdata.message, "PAUSE:9,8") != NULL || strstr(G_popupdata.message, "PAUSE:a,8") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"8\"", strlen("popup2.ch.txt=\"8\""), 0, TRUE);
                //     usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:2,9") != NULL || strstr(G_popupdata.message, "PAUSE:3,9") != NULL || strstr(G_popupdata.message, "PAUSE:4,9") != NULL || strstr(G_popupdata.message, "PAUSE:5,9") != NULL || strstr(G_popupdata.message, "PAUSE:6,9") != NULL || strstr(G_popupdata.message, "PAUSE:9,9") != NULL || strstr(G_popupdata.message, "PAUSE:a,9") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=10", strlen("pop2_num.val=10"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"9\"", strlen("popup2.ch.txt=\"9\""), 0, TRUE);
                //     usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:7") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     // G_Passage = 1;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=9", strlen("pop2_num.val=9"), 0, TRUE);
                //     usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"1\"", strlen("popup2.ch.txt=\"1\""), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:1,1") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     if (strstr(G_popupdata.message, "PAUSE:1,10") != NULL)
                //     {
                //         G_Passage = 10;
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                //     }
                //     else if (strstr(G_popupdata.message, "PAUSE:1,11") != NULL)
                //     {
                //         G_Passage = 11;
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                //     }
                //     else if (strstr(G_popupdata.message, "PAUSE:1,12") != NULL)
                //     {
                //         G_Passage = 12;
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //         usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                //     }
                //     else if (strstr(G_popupdata.message, "PAUSE:1,13") != NULL)
                //     {
                //         G_Passage = 13;
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                //     }
                //     else if (strstr(G_popupdata.message, "PAUSE:1,14") != NULL)
                //     {
                //         G_Passage = 14;
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                //     }
                //     else if (strstr(G_popupdata.message, "PAUSE:1,15") != NULL)
                //     {
                //         G_Passage = 15;
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                //     }
                //     else if (strstr(G_popupdata.message, "PAUSE:1,16") != NULL)
                //     {
                //         G_Passage = 16;
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                //     }
                //     else
                //     {
                //         G_Passage = 1;
                //         usleep(10);
                //         Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //         // usleep(10);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //         // usleep(10);
                //         // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                //     }
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:1,2") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     G_Passage = 2;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //     // usleep(10);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:1,3") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     G_Passage = 3;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //     // usleep(10);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:1,4") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     G_Passage = 4;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:1,5") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     G_Passage = 5;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:1,6") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     G_Passage = 6;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:1,7") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     G_Passage = 7;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:1,8") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     G_Passage = 8;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:1,9") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     G_Passage = 9;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=7", strlen("pop2_num.val=7"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:8") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     // G_Passage = 1;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=8", strlen("pop2_num.val=8"), 0, TRUE);
                //     usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.ch.txt=\"1\"", strlen("popup2.ch.txt=\"1\""), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.resume.y=346", strlen("popup2.resume.y=346"), 0, TRUE);

                //     // if (G_Nozzle > 5)
                //     // {

                //     //     Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                //     //     usleep(10);
                //     //     Utils_sendstring(G_Uartfd, "popup1.pop_num.val=11", strlen("popup1.pop_num.val=11"), 0, TRUE);
                //     //     // usleep(10);
                //     //     // Utils_sendstring(G_Uartfd, "popup1.con.y=348", strlen("popup1.con.y=348"), 0, TRUE);
                //     //     // usleep(10);
                //     //     // Utils_sendstring(G_Uartfd, "popup1.but.y=326", strlen("popup1.but.y=326"), 0, TRUE);
                //     // }

                //     G_Nozzle++;
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:b") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=19", strlen("pop2_num.val=19"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_1.y=323", strlen("popup2.but_1.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.stop.y=346", strlen("popup2.stop.y=346"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.but_2.y=323", strlen("popup2.but_2.y=323"), 0, TRUE);
                //     // usleep(10);
                //     // Utils_sendstring(G_Uartfd, "popup2.repl.y=346", strlen("popup2.repl.y=346"), 0, TRUE);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:c") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     // G_Passage = 1;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=9", strlen("pop2_num.val=9"), 0, TRUE);
                //     usleep(10);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:d") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     // G_Passage = 1;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=20", strlen("pop2_num.val=20"), 0, TRUE);
                //     usleep(10);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:e") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     // G_Passage = 1;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=21", strlen("pop2_num.val=21"), 0, TRUE);
                //     usleep(10);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:f") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     // G_Passage = 1;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=22", strlen("pop2_num.val=22"), 0, TRUE);
                //     usleep(10);
                // }
                // else if (strstr(G_popupdata.message, "PAUSE:g") != NULL)
                // {
                //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
                //     // G_Passage = 1;
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "pop2_num.val=23", strlen("pop2_num.val=23"), 0, TRUE);
                //     usleep(10);
                // }
                // pthread_mutex_unlock(&G_UartMute);
            }
            // kipple错误
            if (G_CmdData.Data == 0x04)
            {
                // 1004
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "pop2_num.val=17", strlen("pop2_num.val=17"), 0, TRUE);
                // usleep(10);
                // memset(Lo_send, 0, 256 * 10);
                // sprintf(Lo_send, "pop.txt=\"ID:%d,MESSAGE: %s\"", G_popupdata.id, G_popupdata.message);
                // // printf("Lo_send : %s\n", Lo_send);
                // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=10", strlen("pop_num.val=10"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "restart.y=351", strlen("restart.y=351"), 0, TRUE);
                // usleep(10);
                // Utils_sendstring(G_Uartfd, "but.y=326", strlen("but.y=326"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }
            if (G_CmdData.Data == 0x05)
            {
                // 1004
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=9", strlen("pop_num.val=9"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
            }

            G_CmdData.states = 0;
        }

        // 弹窗确认操作
        if (G_CmdData.PthreadID == POPUP && G_CmdData.Addr == 0x02 && G_CmdData.states == 1)
        {

            G_CmdData.states = 0;
        }

        usleep(10000);
    }
}

/***************************************************
函数名称：Popup_pthread_setdata
输入参数：
返 回 值:
功能描述: 弹窗信息赋值
***************************************************/
void Popup_pthread_setdata(int id, int type, char message[])
{
    G_popupdata.id = id;
    G_popupdata.type = type;
    memset(G_popupdata.message, 0, 1024);
    strcat(G_popupdata.message, message);
}
