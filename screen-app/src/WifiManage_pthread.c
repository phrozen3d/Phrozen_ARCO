/*
*****************************************************************
作者: lancaigang260320
文件: WifiManage_pthread.c
功能: WiFi管理线程模块
      本文件实现了FDM 3D打印机ARCO300的WiFi网络管理功能，主要包括：
        - WiFi网络扫描与列表获取
        - WiFi热点名称解析与GBK编码转换
        - WiFi连接/断开/重连管理
        - WiFi信息发送到串口屏显示
        - wpa_supplicant控制接口交互
      核心功能函数：
        wifi_manage_pthread_main         - WiFi管理主线程入口
        wifi_manage_pthread_get_scan_wifi_result    - 获取WiFi扫描结果
        wifi_manage_pthread_scan_results_to_wifilist - 解析扫描结果并存储
        wifi_manage_pthread_wifilist_page_send - 发送WiFi列表到串口屏
        wifi_manage_pthread_connect_encrypted_wifi - 连接加密WiFi
        wifi_manage_pthread_connect_open_wifi - 连接开放WiFi
        wifi_manage_pthread_close_current_wifi - 断开WiFi连接
        wifi_manage_pthread_start_get_current_connected_wifi - 开机获取当前WiFi状态
        wifi_manage_pthread_reconnect_saved_wifi - WiFi重连
      数据流程：
        1) 主线程轮询命令数据，响应WiFi刷新/设置请求
        2) 通过wpa_supplicant接口扫描可用WiFi网络
        3) 解析扫描结果，过滤重复，存入全局WiFi列表
        4) 将WiFi列表分页发送到串口屏显示
        5) 处理用户选择的WiFi连接/断开请求
日期: 2026-03-23
*****************************************************************
*/

#include "Global.h"


#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "wpa_ctrl.h"                  //lcg: wpa_supplicant头文件;

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>




extern CMDData G_CmdData;           //lcg: 全局命令数据结构，存储线程ID和命令状态;
extern Wifi_Name_Set G_wifinameset; //lcg: 全局WiFi名称集合，存储扫描到的WiFi信息;

extern int g_uart_screen_fd;                //lcg: 串口文件描述符，用于与串口屏通信;









/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_get_scan_wifi_result                                  */
/* 功能: 通过wpa_supplicant获取WiFi扫描结果                        */
/* 参数: 无                                                       */
/* 返回值: int - 0成功, 负数失败                                   */
/* 说明: 打开wpa_ctrl接口，发送SCAN_RESULTS命令获取已扫描WiFi列表   */
/*       解析结果后调用wifi_manage_pthread_scan_results_to_wifilist存储WiFi信息      */
/*****************************************************************/
int wifi_manage_pthread_get_scan_wifi_result(void)
{
  char path[64] = {"\0"};              //lcg: wpa_supplicant控制接口路径;
  sprintf(path, WIFIPATH);             //lcg: 使用宏定义的WiFi路径;

  static struct wpa_ctrl *Lo_conn;     //lcg: wpa控制接口连接句柄;
  Lo_conn = wpa_ctrl_open(path);       //lcg: 打开wpa_supplicant控制接口;

  if (!Lo_conn)
  {
    return -1;                         //lcg: 打开失败返回-1;
  }

  char secvBuff[4096] = {"\0"};        //lcg: 接收缓冲区;
  size_t reply_len;
  reply_len = 2048;                    //lcg: 设置接收长度;
  memset(secvBuff, 0, 4096);           //lcg: 清空接收缓冲区;

  int ret;
  //lcg: 发送SCAN_RESULTS命令获取扫描结果;
  ret = wpa_ctrl_request(Lo_conn, "SCAN_RESULTS", strlen("SCAN_RESULTS"), secvBuff, &reply_len, NULL);
  if (-2 == ret)
  {
    return ret;                        //lcg: 超时返回;
  }
  else if (ret < 0)
  {
    return ret;                        //lcg: 其他错误返回;
  }
  else if (0 == ret)
  {
    printf("SCAN_RESULTS: \n");        //lcg: 打印调试信息;
    printf("%s -- %zu \n", secvBuff, reply_len);

    wifi_manage_pthread_scan_results_to_wifilist(secvBuff); //lcg: 解析扫描结果;
  }

  wpa_ctrl_close(Lo_conn);             //lcg: 关闭wpa控制接口;

  return 0;
}

/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_scan_results_to_wifilist                               */
/* 功能: 解析WiFi扫描结果并存入全局WiFi列表结构体                   */
/* 参数: scan_results - WiFi扫描结果字符串指针                     */
/* 返回值: int - 0成功, -1失败                                     */
/* 说明: 逐行解析SCAN_RESULTS输出，提取SSID/信号强度/加密类型      */
/*       过滤重复SSID，最多存储50个WiFi信息                        */
/*       支持检测开放WiFi(无加密)和加密WiFi                        */
/*****************************************************************/
int wifi_manage_pthread_scan_results_to_wifilist(char *scan_results)
{
  if (scan_results == NULL)
  {
    return -1;                         //lcg: 参数无效返回-1;
  }

  char L_wifiname[64];                 //lcg: 临时存储WiFi名称;
  int L_wifirepeat = 0;                //lcg: 重复WiFi标志;
  int num;

  //lcg: 如果当前已连接WiFi(G_wifistates==1)，将当前WiFi放在列表首位;
  if (G_wifistates == 1)
  {
    wifi_manage_pthread_start_get_current_connected_wifi();   //lcg: 获取当前连接的WiFi名称;

    memset(G_wifinameset.wifi_info[0].name, 0, 64);
    G_wifinameset.wifi_info[0].namelength = strlen(G_wifinameset.nameing);
    strcat(G_wifinameset.wifi_info[0].name, G_wifinameset.nameing);

    printf("name %s -- %zu\n", G_wifinameset.wifi_info[0].name, strlen(G_wifinameset.wifi_info[0].name));

    G_wifinameset.sum = 1;             //lcg: 已有1个WiFi(当前连接的);
  }
  else
  {
    G_wifinameset.sum = 0;             //lcg: 未连接WiFi，从0开始计数;
  }

  G_wifinameset.paga = 0;              //lcg: 重置分页索引;
  char buffer[4096];                   //lcg: 扫描结果缓冲区;
  strcpy(buffer, scan_results);        //lcg: 复制扫描结果;
  char *lines[128] = {0};              //lcg: 行指针数组;
  int num_lines = 0;                   //lcg: 行数计数;

  //lcg: 按换行符分割扫描结果;
  char *line = strtok(buffer, "\n");
  while (line != NULL)
  {
    lines[num_lines++] = line;
    line = strtok(NULL, "\n");
  }

  //lcg: 遍历每行扫描结果(跳过第一行表头);
  for (int i = 1; i < num_lines; ++i)
  {
    char *fields[5] = {0};             //lcg: 字段指针数组;
    int num_fields = 0;                //lcg: 字段计数;
    char ssid_line[256] = {0};         //lcg: SSID行缓冲区;
    memset(ssid_line, 0x00, sizeof(ssid_line));
    strcpy(ssid_line, lines[i]);
    int ssid_line_index = 0;           //lcg: SSID起始位置索引;

    //lcg: 按空格/制表符分割字段;
    char *field = strtok(lines[i], " \t");

    while (field != NULL)
    {
      if (4 == num_fields)
      {
        ssid_line_index = field - lines[i]; //lcg: 记录SSID字段位置;
      }

      fields[num_fields++] = field;
      field = strtok(NULL, " \t");
      if (5 == num_fields)
      {
        break;                         //lcg: 只需前5个字段;
      }
    }

    //lcg: 字段不足跳过该行;
    if (num_fields < 5)
    {
      continue;
    }
    else
    {
      unsigned char ssid_name[192];      //lcg: 解码后的SSID名称;
      unsigned char ssidgbk_name[192];   //lcg: GBK编码的SSID名称(预留);
      memset(ssidgbk_name, 0, 192);
      memset(ssid_name, 0, 192);
      utils_printf_decode(ssid_name, 192, ssid_line + ssid_line_index); //lcg: 解码SSID;

      //lcg: SSID为空跳过;
      if (ssid_name[0] == '\x00')
      {
      }
      else
      {
        memset(L_wifiname, 0, 64);
        //lcg: 复制SSID名称到临时变量;
        for (num = 0; num < 64; num++)
        {
          if (num < strlen(ssid_name))
          {
            L_wifiname[num] = ssid_name[num];
          }
          else
          {
            L_wifiname[num] = '\0';
            break;
          }
        }

        //lcg: 检查是否与已存储的WiFi重复;
        for (num = 0; num < G_wifinameset.sum; num++)
        {
          if (strcmp(L_wifiname, G_wifinameset.wifi_info[num].name) == 0)
          {
            L_wifirepeat = 1;          //lcg: 标记为重复;
            break;
          }
        }

        //lcg: 非重复WiFi则存储;
        if (L_wifirepeat != 1)
        {
          int is_open = 0;             //lcg: 开放WiFi标志;
          char *security_field = fields[3]; //lcg: 加密类型字段;

          //lcg: 检测是否为开放WiFi(无加密);
          if (strstr(security_field, "[ESS]") != NULL)
          {
            //lcg: 不包含任何加密标志则为开放WiFi;
            if (strstr(security_field, "WPA") == NULL &&
                strstr(security_field, "WEP") == NULL &&
                strstr(security_field, "PSK") == NULL &&
                strstr(security_field, "IEEE8021X") == NULL &&
                strstr(security_field, "EAP") == NULL)
            {
              is_open = 1;
            }
          }

          G_wifinameset.wifi_info[G_wifinameset.sum].is_open = is_open;
          G_wifinameset.wifi_info[G_wifinameset.sum].namelength = strlen(ssidgbk_name);
          G_wifinameset.wifi_info[G_wifinameset.sum].fields = atoi(fields[2]); //lcg: 信号强度;

          //lcg: 复制SSID名称到WiFi列表;
          for (num = 0; num < 64; num++)
          {
            if (num < strlen(ssid_name))
            {
              G_wifinameset.wifi_info[G_wifinameset.sum].name[num] = ssid_name[num];
            }
            else
            {
              G_wifinameset.wifi_info[G_wifinameset.sum].name[num] = '\0';
              break;
            }
          }

          //lcg: WiFi数量限制最50个;
          if (G_wifinameset.sum < 50)
          {
            G_wifinameset.sum++;
          }
        }
        else
        {
          L_wifirepeat = 0;            //lcg: 重置重复标志;
        }
      }
    }

    //lcg: 检测隐藏SSID(ESS+privacy+hidden-ssid)，当前未处理;
    if (strstr(fields[3], "ESS") && strstr(fields[3], "privacy") && strstr(fields[3], "hidden-ssid"))
    {
    }
    else
    {
    }
  }

  return 0;
}

/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_wifilist_page_send                              */
/* 功能: 将WiFi列表分页发送到串口屏显示                             */
/* 参数: pagetable - 目标页面名称("firstwifi"/"setwifi")          */
/* 返回值: 无                                                     */
/* 说明: 每页显示3个WiFi，包含WiFi名称/信号强度图标/加密图标         */
/*       同时更新待机页和打印页的IP地址显示                       */
/*       处理上下翻页按钮状态                                     */
/*****************************************************************/
void wifi_manage_pthread_wifilist_page_send(char pagetable[])
{
  char Lo_send[256];                   //lcg: 串口发送缓冲区;
  char Lo_mac[18];                     //lcg: MAC地址缓冲区;
  memset(Lo_send, 0, 256);
  int num, i;
  pthread_mutex_lock(&g_uart_screen_lock);     //lcg: 加锁串口互斥量;
  //lcg: 未获取到IP地址时显示默认127.0.0.1;
  if (utils_get_local_ip() == NULL){
    memset(Lo_send, 0, 256);
    num = G_wifinameset.paga * 3;
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ip.txt=\"IP:");
    strcat(Lo_send, "127.0.0.1");      //lcg: 默认IP地址;
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    //lcg: 更新待机页IP显示;
    utils_uart_send_string(g_uart_screen_fd, "standby.PRINT_IP.txt=\"IP:127.0.0.1\"", strlen("standby.PRINT_IP.txt=\"IP:127.0.0.1\""), 0, TRUE);
    usleep(10);
    //lcg: 更新打印页IP显示;
    utils_uart_send_string(g_uart_screen_fd, "printing.PRINT_IP.txt=\"IP:127.0.0.1\"", strlen("printing.PRINT_IP.txt=\"IP:127.0.0.1\""), 0, TRUE);
  }
  else{
    //lcg: 更新待机页实际IP地址;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "standby.PRINT_IP.txt=\"IP:%s\"", utils_get_local_ip());
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    //lcg: 更新打印页实际IP地址;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printing.PRINT_IP.txt=\"IP:%s\"", utils_get_local_ip());
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_get_local_mac("wlan0", Lo_mac); //lcg: 获取本机MAC地址;
    //lcg: 发送IP和MAC到WiFi页面;
    memset(Lo_send, 0, 256);
    num = G_wifinameset.paga * 3;
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ip.txt=\"IP:");
    strcat(Lo_send, utils_get_local_ip());
    strcat(Lo_send, " mac:");
    strcat(Lo_send, Lo_mac);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    //lcg: setwifi页面的WiFi1图标设置;
    if (strcmp(pagetable, "setwifi") == 0){
      //lcg: 第一页显示当前连接状态图标;
      if (G_wifinameset.paga == 0)     {
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1pic.pic=80", pagetable);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1.pic=75", pagetable);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1st.pic=77", pagetable);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      }
      else                             //lcg: 非第一页显示普通图标;
      {
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1pic.pic=84", pagetable);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1.pic=76", pagetable);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1st.pic=81", pagetable);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      }
    }
    //lcg: firstwifi页面的WiFi1图标设置;
    if (strcmp(pagetable, "firstwifi") == 0)
    {
      if (G_wifinameset.paga == 0)     //lcg: 第一页显示当前连接状态图标;
      {
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1pic.pic=17", pagetable);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1.pic=14", pagetable);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1st.pic=22", pagetable);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      }
      else                             //lcg: 非第一页显示普通图标;
      {
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1pic.pic=16", pagetable);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1.pic=15", pagetable);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1st.pic=23", pagetable);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      }

      //lcg: 更新NoButLoad页面IP显示;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "NoButLoad.No_ip.txt=\"IP:");
      strcat(Lo_send, utils_get_local_ip());
      strcat(Lo_send, "\"");
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    }
  }
  char asd[256];                       //lcg: 临时缓冲区;

  //lcg: 显示当前页第1个WiFi(wifi1);
  num = G_wifinameset.paga * 3;
  if (num < G_wifinameset.sum)
  {
    //lcg: 开放WiFi隐藏加密图标;
    if (G_wifinameset.wifi_info[num].is_open == 1)
    {
      utils_uart_send_string(g_uart_screen_fd, "vis wifi1st,0", strlen("vis wifi1st,0"), 0, TRUE);
      usleep(10);
    }
    else
    {
      utils_uart_send_string(g_uart_screen_fd, "vis wifi1st,1", strlen("vis wifi1st,1"), 0, TRUE);
      usleep(10);
    }

    //lcg: 显示wifi1控件;
    utils_uart_send_string(g_uart_screen_fd, "vis wifi1,1", strlen("vis wifi1,1"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis wifi1pic,1", strlen("vis wifi1pic,1"), 0, TRUE);
    usleep(10);

    //lcg: 发送WiFi1名称;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".wifi1.txt=\"            ");

    memset(asd, 0, 256);
    sprintf(asd, " %s\"", G_wifinameset.wifi_info[num].name);
    strcat(Lo_send, asd);

    for (i = 0; i < strlen(Lo_send); i++)
    {
    }

    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    //lcg: 无WiFi时隐藏wifi1控件;
    utils_uart_send_string(g_uart_screen_fd, "vis wifi1,0", strlen("vis wifi1,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis wifi1pic,0", strlen("vis wifi1pic,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis wifi1st,0", strlen("vis wifi1st,0"), 0, TRUE);
    usleep(10);

    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".wifi1.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  usleep(10);

  //lcg: 显示当前页第2个WiFi(wifi2);
  num = G_wifinameset.paga * 3 + 1;
  if (num < G_wifinameset.sum)
  {
    utils_uart_send_string(g_uart_screen_fd, "vis wifi2,1", strlen("vis wifi2,1"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis wifi2pic,1", strlen("vis wifi2pic,1"), 0, TRUE);
    usleep(10);
    //lcg: 开放WiFi隐藏加密图标;
    if (G_wifinameset.wifi_info[num].is_open == 1)
    {
      utils_uart_send_string(g_uart_screen_fd, "vis wifi2st,0", strlen("vis wifi2st,0"), 0, TRUE);
      usleep(10);
    }
    else
    {
      utils_uart_send_string(g_uart_screen_fd, "vis wifi2st,1", strlen("vis wifi2st,1"), 0, TRUE);
      usleep(10);
    }

    //lcg: 发送WiFi2名称;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".wifi2.txt=\"            ");

    memset(asd, 0, 256);
    sprintf(asd, " %s\"", G_wifinameset.wifi_info[num].name);
    strcat(Lo_send, asd);

    for (i = 0; i < strlen(Lo_send); i++)
    {
    }

    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    //lcg: 无WiFi时隐藏wifi2控件;
    utils_uart_send_string(g_uart_screen_fd, "vis wifi2,0", strlen("vis wifi2,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis wifi2pic,0", strlen("vis wifi2pic,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis wifi2st,0", strlen("vis wifi2st,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".wifi2.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  usleep(10);

  //lcg: 显示当前页第3个WiFi(wifi3);
  num = G_wifinameset.paga * 3 + 2;
  if (num < G_wifinameset.sum)
  {
    utils_uart_send_string(g_uart_screen_fd, "vis wifi3,1", strlen("vis wifi3,1"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis wifi3pic,1", strlen("vis wifi3pic,1"), 0, TRUE);
    usleep(10);
    //lcg: 开放WiFi隐藏加密图标;
    if (G_wifinameset.wifi_info[num].is_open == 1)
    {
      utils_uart_send_string(g_uart_screen_fd, "vis wifi3st,0", strlen("vis wifi3st,0"), 0, TRUE);
      usleep(10);
    }
    else
    {
      utils_uart_send_string(g_uart_screen_fd, "vis wifi3st,1", strlen("vis wifi3st,1"), 0, TRUE);
      usleep(10);
    }

    //lcg: 发送WiFi3名称;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".wifi3.txt=\"            ");

    memset(asd, 0, 256);
    sprintf(asd, " %s\"", G_wifinameset.wifi_info[num].name);
    strcat(Lo_send, asd);

    for (i = 0; i < strlen(Lo_send); i++)
    {
    }

    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    //lcg: 无WiFi时隐藏wifi3控件;
    utils_uart_send_string(g_uart_screen_fd, "vis wifi3,0", strlen("vis wifi3,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis wifi3pic,0", strlen("vis wifi3pic,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis wifi3st,0", strlen("vis wifi3st,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".wifi3.txt=\"           ");
    strcat(Lo_send, "\"");

    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  usleep(10);

  //lcg: 设置上一页按钮(b0)状态;
  if (G_wifinameset.paga == 0)
  {
    //lcg: 第一页禁用上一页按钮;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b0.pic=29", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b0.pic2=29", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    //lcg: 非第一页启用上一页按钮;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b0.pic=28", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b0.pic2=319", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);

  //lcg: 设置下一页按钮(b3)状态;
  if (((G_wifinameset.paga + 1) * 3) >= G_wifinameset.sum)
  {
    //lcg: 最后一页禁用下一页按钮;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=26", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=26", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    //lcg: 非最后一页启用下一页按钮;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=27", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=320", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  pthread_mutex_unlock(&g_uart_screen_lock);   //lcg: 解锁串口互斥量;
}

/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_char_should_escape                                            */
/* 功能: 判断字符是否需要转义(用于Linux命令行参数)                  */
/* 参数: c - 待检测的字符                                         */
/* 返回值: int - 1需要转义, 0不需要                                */
/* 说明: 检测空白字符/引号/特殊符号等需要转义的字符           */
/*****************************************************************/
static int wifi_manage_pthread_char_should_escape(char c)
{
  switch (c)
  {
  //lcg: 空白类字符;
  case ' ':
  case '\t':
  case '\n':
  case '\r':
  //lcg: 引号类;
  case '\'':
  case '"':
  case '`':
  //lcg: 特殊符号;
  case '\\':
  case '$':
  case '*':
  case '?':
  case '[':
  case ']':
  case '#':
  case '&':
  case '|':
  case ';':
  case '<':
  case '>':
  case '(':
  case ')':
  case '{':
  case '}':
  case '~':
  case '!':
  case ',':
  case '=':
  //lcg: 其他可能需要转义的符号;
  case ':':
  case '%':
  case '+':
    return 1;
  default:
    return 0;
  }
}

/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_str_escape_linux_special_chars                               */
/* 功能: 将字符串中的特殊字符进行转义处理                          */
/* 参数: input - 待处理的字符串指针(将被原地修改)                 */
/* 返回值: 无                                                     */
/* 说明: 遍历输入字符串，对需要转义的字符前加反斜杠             */
/*       用于WiFi密码等包含特殊字符的参数处理                   */
/*****************************************************************/
void wifi_manage_pthread_str_escape_linux_special_chars(char *input)
{
  if (!input)
    return;
  size_t input_len = strlen(input);    //lcg: 获取输入字符串长度;
  char output[255] = {0};              //lcg: 输出缓冲区;

  size_t j = 0;
  for (size_t i = 0; i < input_len; i++)
  {
    char c = input[i];
    if (wifi_manage_pthread_char_should_escape(c))
    {
      output[j++] = '\\';              //lcg: 添加转义符;
      output[j++] = c;                 //lcg: 添加原字符;
    }
    else
    {
      output[j++] = c;                 //lcg: 直接添加;
    }
  }
  output[j] = '\0';                    //lcg: 终止字符串;
  strcpy(input, output);               //lcg: 复制回原缓冲区;
}

/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_nmcli_connect_wifi                                              */
/* 功能: 使用nmcli命令连接指定WiFi                                  */
/* 参数: num - WiFi列表索引号                                      */
/* 返回值: int - 0成功, -1失败                                     */
/* 说明: 通过nmcli device wifi connect命令连接WiFi              */
/*       连接前会对密码进行特殊字符转义处理                       */
/*****************************************************************/
int wifi_manage_pthread_nmcli_connect_wifi(int num)
{
  char wificmd[255] = {0};             //lcg: WiFi连接命令缓冲区;
  wifi_manage_pthread_str_escape_linux_special_chars(G_wifinameset.wifi_info[num].password); //lcg: 转义密码特殊字符;
  snprintf(wificmd, 255, "nmcli device wifi connect %s password %s", G_wifinameset.wifi_info[num].name, G_wifinameset.wifi_info[num].password);
  if (!system(wificmd)){
    printf("连接成功\n");                //lcg: nmcli返回0表示成功;
    return 0;
  }
  else{
    printf("连接失败\n");                //lcg: nmcli返回非0表示失败;
    return -1;
  }
}


/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_close_wifi                            */
/* 功能: 断开当前WiFi连接                                          */
/* 参数: 无                                                       */
/* 返回值: int - 0成功, -1失败                                     */
/* 说明: 通过wpa_supplicant接口获取当前网络ID，禁用该网络并断开    */
/*       断开后更新全局WiFi图标状态                              */
int wifi_manage_pthread_close_current_wifi()
{
    char path[64];                     //lcg: wpa_supplicant控制接口路径;
    snprintf(path, sizeof(path), "/var/run/wpa_supplicant/wlan0");
    struct wpa_ctrl *ctrl_conn = wpa_ctrl_open(path); //lcg: 打开控制接口;
    if (!ctrl_conn) {
        return -1;                     //lcg: 打开失败返回-1;
    }
    char recv_buf[4096];               //lcg: 接收缓冲区;
    size_t recv_len;
    int ret;
    //lcg: 获取当前WiFi状态;
    recv_len = sizeof(recv_buf) - 1;
    memset(recv_buf, 0, sizeof(recv_buf));
    ret = wpa_ctrl_request(ctrl_conn, "STATUS", strlen("STATUS"), recv_buf, &recv_len, NULL);
    int current_id = -1;               //lcg: 当前网络ID;
    if (ret == 0 && recv_len > 0) {
        recv_buf[recv_len] = '\0';     //lcg: 显式终止字符串;
        char *id_line = strstr(recv_buf, "\nid=");
        if (id_line) {
            //lcg: 解析网络ID;
            int pos;
            if (sscanf(id_line + 4, "%d%n", &current_id, &pos) == 1 && id_line[4 + pos] != '\0') {
            }
        }
    }
    //lcg: 禁用当前网络;
    if (current_id >= 0) {
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "DISABLE_NETWORK %d", current_id);
        recv_len = sizeof(recv_buf) - 1;
        memset(recv_buf, 0, sizeof(recv_buf));
        ret = wpa_ctrl_request(ctrl_conn, cmd, strlen(cmd), recv_buf, &recv_len, NULL);
    }
    //lcg: 主动断开连接;
    recv_len = sizeof(recv_buf) - 1;
    memset(recv_buf, 0, sizeof(recv_buf));
    wpa_ctrl_request(ctrl_conn, "DISCONNECT", strlen("DISCONNECT"), recv_buf, &recv_len, NULL);
    utils_Global_Control("0", 0, 2, 0); //lcg: 更新全局WiFi图标状态;
    wpa_ctrl_close(ctrl_conn);         //lcg: 关闭控制接口;
    return 0;
}

/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_move_exchange_wifi                              */
/* 功能: 将指定索引的WiFi与第0个WiFi交换位置                       */
/* 参数: num - 要移动到首位的WiFi索引号                          */
/* 返回值: 无                                                     */
/* 说明: 用于将当前连接的WiFi置顶显示                             */
/*       交换名称、长度、信号强度、开放标志等属性                 */
/*****************************************************************/
void wifi_manage_pthread_move_exchange_wifi(int num)
{
  Wifi_Name Lo_wifi = {0};             //lcg: 临时存储第0个WiFi信息;

  //lcg: 保存第0个WiFi信息到临时变量;
  memset(Lo_wifi.name, 0, 64);
  strcat(Lo_wifi.name, G_wifinameset.wifi_info[0].name);
  Lo_wifi.namelength = G_wifinameset.wifi_info[0].namelength;
  Lo_wifi.passlength = G_wifinameset.wifi_info[0].passlength;
  Lo_wifi.fields = G_wifinameset.wifi_info[0].fields;
  Lo_wifi.is_open = G_wifinameset.wifi_info[0].is_open;

  //lcg: 将第num个WiFi信息复制到第0个位置;
  memset(G_wifinameset.wifi_info[0].name, 0, 64);
  strcat(G_wifinameset.wifi_info[0].name, G_wifinameset.wifi_info[num].name);
  G_wifinameset.wifi_info[0].namelength = G_wifinameset.wifi_info[num].namelength;
  G_wifinameset.wifi_info[0].passlength = G_wifinameset.wifi_info[num].passlength;
  G_wifinameset.wifi_info[0].fields = G_wifinameset.wifi_info[num].fields;
  G_wifinameset.wifi_info[0].is_open = G_wifinameset.wifi_info[num].is_open;

  //lcg: 将临时变量(原第0个)复制到第num个位置;
  memset(G_wifinameset.wifi_info[num].name, 0, 64);
  strcat(G_wifinameset.wifi_info[num].name, Lo_wifi.name);
  G_wifinameset.wifi_info[num].namelength = Lo_wifi.namelength;
  G_wifinameset.wifi_info[num].passlength = Lo_wifi.passlength;
  G_wifinameset.wifi_info[num].fields = Lo_wifi.fields;
  G_wifinameset.wifi_info[num].is_open = Lo_wifi.is_open;

  printf("G_wifinameset.wifi_info[0].name %s\n", G_wifinameset.wifi_info[0].name);
}

/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_start_get_current_connected_wifi                            */
/* 功能: 开机时获取当前已连接的WiFi名称                            */
/* 参数: 无                                                       */
/* 返回值: int - 0成功, -1失败                                     */
/* 说明: 通过wpa_supplicant的STATUS命令获取当前连接的WiFi SSID   */
/*       解码SSID并存储到G_wifinameset.nameing                    */
/*****************************************************************/
int wifi_manage_pthread_start_get_current_connected_wifi()
{
  char path[64] = {"\0"};              //lcg: wpa_supplicant控制接口路径;
  sprintf(path, "/var/run/wpa_supplicant/wlan0");

  static struct wpa_ctrl *mon_conn;    //lcg: wpa控制接口句柄;
  mon_conn = wpa_ctrl_open(path);      //lcg: 打开控制接口;

  char Lo_data[4096] = {0};            //lcg: 数据缓冲区;

  if (!mon_conn)
  {
    return -1;                         //lcg: 打开失败返回-1;
  }

  char secvBuff[4096] = {"\0"};        //lcg: 接收缓冲区;
  size_t reply_len;

  int ret;
  reply_len = 2048;

  char name[64];                       //lcg: WiFi名称缓冲区;

  memset(secvBuff, 0, 4096);

  //lcg: 发送STATUS命令获取当前连接状态;
  ret = wpa_ctrl_request(mon_conn, "STATUS", strlen("STATUS"), secvBuff, &reply_len, NULL);
  if (-2 == ret)
  {
    return -1;                         //lcg: 超时返回-1;
  }
  else if (ret < 0)
  {
    return -1;                         //lcg: 其他错误返回-1;
  }

  //lcg: 解析STATUS输出中的SSID;
  if (secvBuff != NULL && strstr(secvBuff, "ssid=") != NULL)
  {
    char *Lo_p = strstr(secvBuff, "\nssid=");
    memset(Lo_data, 0, 4096);

    //lcg: 将找到的子串复制到Lo_data;
    strcat(Lo_data, Lo_p);

    if (Lo_p == NULL)
    {
      printf("Error: Cannot find '\\nssid=' in secvBuff\n");
      return -1;
    }

    //lcg: 解码SSID字符串;
    unsigned char decoded_buffer[4096] = {0};
    size_t decoded_len = utils_printf_decode(decoded_buffer, sizeof(decoded_buffer), Lo_data);

    printf("Decoded data: %s\n", decoded_buffer);

    if (decoded_len == 0)
    {
      printf("Error: utils_printf_decode returned zero length.\n");
      return -1;
    }

    //lcg: 清空相关变量;
    memset(G_wifinameset.nameing, 0, 64);
    memset(name, 0, 64);

    //lcg: 提取ssid=后面的内容;
    int i;
    for (i = 0; i < decoded_len; i++)
    {
      if (decoded_buffer[i] == '=')
      {
        i = i + 1;
        break;
      }
    }

    //lcg: 复制WiFi名称到name变量;
    int j = 0;
    for (; i < decoded_len; i++)
    {
      if (decoded_buffer[i] != '\n' && j < 31)
      {
        name[j] = decoded_buffer[i];
        j++;
      }
      else
      {
        name[j] = '\0';                //lcg: 确保字符串结束;
        break;
      }
    }

    printf("name  %s -- %zu\n", name, strlen(name));

    //lcg: 存储到全局变量;
    strcat(G_wifinameset.nameing, name);
    printf("G_wifinameset.wifi_info[0].name  %s -- %zu\n", G_wifinameset.wifi_info[0].name, strlen(G_wifinameset.wifi_info[0].name));
  }

  wpa_ctrl_close(mon_conn);            //lcg: 关闭控制接口;

  return 0;
}

/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_reconnect_saved_wifi                            */
/* 功能: 重新连接之前已保存的WiFi网络                              */
/* 参数: 无                                                       */
/* 返回值: int - 0成功, -1失败                                     */
/* 说明: 通过SELECT_NETWORK和ENABLE_NETWORK命令重新连接            */
/*       网络ID默认为0                                            */
/*****************************************************************/
int wifi_manage_pthread_reconnect_saved_wifi()
{
  char path[64] = {"\0"};              //lcg: wpa_supplicant控制接口路径;
  sprintf(path, "/var/run/wpa_supplicant/wlan0");

  static struct wpa_ctrl *mon_conn;    //lcg: wpa控制接口句柄;
  mon_conn = wpa_ctrl_open(path);      //lcg: 打开控制接口;

  if (!mon_conn)
  {
    return 0;                          //lcg: 打开失败返回0;
  }

  char secvBuff[4096] = {"\0"};        //lcg: 接收缓冲区;
  
  int ret;
  
  memset(secvBuff, 0, 4096);
  
  char reply[4096] = {0};              //lcg: 响应缓冲区;
  size_t reply_len = sizeof(reply) - 1;
  
  //lcg: 获取已保存的网络列表;
  ret = wpa_ctrl_request(mon_conn, "LIST_NETWORKS", strlen("LIST_NETWORKS"),
                         reply, &reply_len, NULL);
  if (ret >= 0)
  {
  }
  else
  {
    perror("Failed to list saved networks");
    return -1;
  }
  
  int network_id = 0;                  //lcg: 默认使用网络ID 0;
  
  //lcg: 选择并连接网络;
  char cmd[64];
  sprintf(cmd, "SELECT_NETWORK %d", network_id);
  ret = wpa_ctrl_request(mon_conn, cmd, strlen(cmd), reply, &reply_len, NULL);
  if (ret < 0)
  {
    return -1;                         //lcg: 选择网络失败;
  }

  //lcg: 启用网络;
  sprintf(cmd, "ENABLE_NETWORK %d", network_id);
  ret = wpa_ctrl_request(mon_conn, cmd, strlen(cmd), reply, &reply_len, NULL);
  if (ret < 0)
  {
    return -1;                         //lcg: 启用网络失败;
  }
  wpa_ctrl_close(mon_conn);            //lcg: 关闭控制接口;

  return 0;
}

/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_clear_all_exist_wifi                                      */
/* 功能: 清除所有已保存的WiFi网络配置                              */
/* 参数: 无                                                       */
/* 返回值: 无                                                     */
/* 说明: 通过LIST_NETWORKS获取所有网络ID，逐个REMOVE_NETWORK       */
/*       最后调用SAVE_CONFIG保存配置                             */
/*****************************************************************/
void wifi_manage_pthread_clear_all_exist_wifi()
{
  char path[64] = {"\0"};              //lcg: wpa_supplicant控制接口路径;
  sprintf(path, "/var/run/wpa_supplicant/wlan0");
  struct wpa_ctrl *ctrl_conn = wpa_ctrl_open(path); //lcg: 打开控制接口;
  if (!ctrl_conn){
    printf("Failed to open connection to wpa_supplicant.\n");
    return;                            //lcg: 打开失败返回;
  }
  char resp_buf[4096] = {0};           //lcg: 响应缓冲区;
  size_t reply_len = sizeof(resp_buf) - 1;
  //lcg: 获取所有已保存的网络列表;
  if (wpa_ctrl_request(ctrl_conn, "LIST_NETWORKS", strlen("LIST_NETWORKS"), resp_buf, &reply_len, NULL) == 0){
    //lcg: 解析网络ID并逐个删除;
    char *line = strtok(resp_buf, "\n");
    while (line != NULL){
      if (sscanf(line, "%*d") == EOF){
        line = strtok(NULL, "\n");
        continue;
      }
      int network_id;
      if (sscanf(line, "%d", &network_id) == 1){
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "REMOVE_NETWORK %d", network_id);
        if (wpa_ctrl_request(ctrl_conn, cmd, strlen(cmd), resp_buf, &reply_len, NULL) < 0){
          printf("Failed to remove network %d\n", network_id);
        }
        else{
          printf("Successfully removed network %d\n", network_id);
        }
      }
      line = strtok(NULL, "\n");
    }
  }
  //lcg: 保存配置;
  if (wpa_ctrl_request(ctrl_conn, "SAVE_CONFIG", strlen("SAVE_CONFIG"), resp_buf, &reply_len, NULL) < 0){
    printf("Failed to save configuration.\n");
  }
  else{
    printf("Configuration saved successfully.\n");
  }
  wpa_ctrl_close(ctrl_conn);           //lcg: 关闭控制接口;
}

/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_select_wifi_scan                                     */
/* 功能: 触发WiFi扫描(当前未启用)                                   */
/* 参数: 无                                                       */
/* 返回值: 无                                                     */
/* 说明: 原设计用于发送SCAN命令触发WiFi扫描                       */
/*       当前已注释掉内部实现，为空函数                          */
/*****************************************************************/
void wifi_manage_pthread_select_wifi_scan()
{
}

/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_ssid_str_to_hex                                              */
/* 功能: 将字符串SSID转换为十六进制格式                            */
/* 参数: ssid - 原始SSID字符串                                     */
/*       hex_buf - 输出缓冲区                                     */
/*       hex_size - 输出缓冲区大小                                   */
/* 返回值: 无                                                     */
/* 说明: 用于wpa_supplicant设置SSID时避免特殊字符问题            */
/*****************************************************************/
void wifi_manage_pthread_ssid_str_to_hex(const char *ssid, char *hex_buf, size_t hex_size)
{
  if (!ssid || !hex_buf || hex_size == 0)
    return;
  size_t len = strlen(ssid);
  if (len * 2 + 1 > hex_size)
    return;                            //lcg: 防止缓冲区溢出;
  //lcg: 逐字符转换为十六进制;
  for (size_t i = 0; i < len; i++){
    snprintf(hex_buf + i * 2, hex_size - i * 2, "%02x", (unsigned char)ssid[i]);
  }
}

/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_connect_open_wifi                             */
/* 功能: 连接开放(无密码)WiFi网络                                  */
/* 参数: num - WiFi列表索引号                                      */
/* 返回值: int - 0成功, 负数失败                                   */
/* 说明: 通过wpa_supplicant添加网络，设置key_mgmt=NONE          */
/*       然后SELECT_NETWORK连接                                   */
/*****************************************************************/
int wifi_manage_pthread_connect_open_wifi(int num)
{
  //lcg: 断开当前WiFi;
  wifi_manage_pthread_close_current_wifi();
  sleep(3);
  //lcg: 打开wpa_supplicant控制接口;
  const char *ctrl_path = "/var/run/wpa_supplicant/wlan0";
  struct wpa_ctrl *ctrl = wpa_ctrl_open(ctrl_path);
  if (!ctrl){
    return -1;                         //lcg: 打开失败返回-1;
  }
  char reply[4096] = {0};              //lcg: 响应缓冲区;
  size_t reply_len = sizeof(reply);
  char cmd[256] = {0};                 //lcg: 命令缓冲区;
  int ret;
  //lcg: 添加新网络并获取network id;
  reply_len = sizeof(reply);
  memset(reply, 0, sizeof(reply));
  ret = wpa_ctrl_request(ctrl, "ADD_NETWORK", strlen("ADD_NETWORK"), reply, &reply_len, NULL);
  if (ret != 0){
    wpa_ctrl_close(ctrl);
    return -2;                         //lcg: ADD_NETWORK失败;
  }
  //lcg: 解析返回的network id;
  int net_id = atoi(reply);
  if (net_id < 0){
    wpa_ctrl_close(ctrl);
    return -3;                         //lcg: 无效的network id;
  }
  //lcg: 设置SSID(使用十六进制格式);
  char ssid_hex[64] = {0};
  wifi_manage_pthread_ssid_str_to_hex(G_wifinameset.wifi_info[num].name, ssid_hex, sizeof(ssid_hex));
  snprintf(cmd, sizeof(cmd), "SET_NETWORK %d ssid %s", net_id, ssid_hex);
  reply_len = sizeof(reply);
  memset(reply, 0, sizeof(reply));
  ret = wpa_ctrl_request(ctrl, cmd, strlen(cmd), reply, &reply_len, NULL);
  if (ret != 0 || strncmp(reply, "OK", 2) != 0){
    wpa_ctrl_close(ctrl);
    return -4;                         //lcg: 设置SSID失败;
  }
  //lcg: 设置key_mgmt为NONE(开放网络);
  snprintf(cmd, sizeof(cmd), "SET_NETWORK %d key_mgmt NONE", net_id);
  reply_len = sizeof(reply);
  memset(reply, 0, sizeof(reply));
  ret = wpa_ctrl_request(ctrl, cmd, strlen(cmd), reply, &reply_len, NULL);
  if (ret != 0 || strncmp(reply, "OK", 2) != 0){
    wpa_ctrl_close(ctrl);
    return -5;                         //lcg: 设置key_mgmt失败;
  }
  //lcg: 选择并连接该网络;
  snprintf(cmd, sizeof(cmd), "SELECT_NETWORK %d", net_id);
  reply_len = sizeof(reply);
  memset(reply, 0, sizeof(reply));
  ret = wpa_ctrl_request(ctrl, cmd, strlen(cmd), reply, &reply_len, NULL);
  if (ret != 0 || strncmp(reply, "OK", 2) != 0){
    wpa_ctrl_close(ctrl);
    return -6;                         //lcg: SELECT_NETWORK失败;
  }
  //lcg: 保存配置(可选);
  reply_len = sizeof(reply);
  memset(reply, 0, sizeof(reply));
  wpa_ctrl_request(ctrl, "SAVE_CONFIG", strlen("SAVE_CONFIG"), reply, &reply_len, NULL);
  wpa_ctrl_close(ctrl);                //lcg: 关闭控制接口;
  return 0;                            //lcg: 连接成功;
}

/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_connect_encrypted_wifi                              */
/* 功能: 连接加密WiFi网络                                          */
/* 参数: num - WiFi列表索引号                                      */
/* 返回值: int - 0成功, 负数失败                                   */
/* 说明: 通过wpa_supplicant添加网络，设置SSID和PSK密码            */
/*       然后SELECT_NETWORK连接                                   */
/*****************************************************************/
int wifi_manage_pthread_connect_encrypted_wifi(int num)
{
    //lcg: 断开当前连接;
    wifi_manage_pthread_close_current_wifi();
    sleep(3);
    //lcg: 打开控制接口;
    const char *ctrl_path = "/var/run/wpa_supplicant/wlan0";
    struct wpa_ctrl *ctrl = wpa_ctrl_open(ctrl_path);
    if (!ctrl) {
        return -1;                     //lcg: 打开失败;
    }
    char reply[4096];                  //lcg: 响应缓冲区;
    char cmd[256];                     //lcg: 命令缓冲区;
    size_t reply_len;
    int ret;
    //lcg: 添加新网络;
    reply_len = sizeof(reply);
    ret = wpa_ctrl_request(ctrl, "ADD_NETWORK", strlen("ADD_NETWORK"), reply, &reply_len, NULL);
    if (ret != 0) {
        wpa_ctrl_close(ctrl);
        return -2;                     //lcg: ADD_NETWORK失败;
    }
    //lcg: 解析network ID;
    char *endptr;
    long net_id = strtol(reply, &endptr, 10);
    if (reply == endptr || (*endptr != '\n' && *endptr != '\0')) {
        wpa_ctrl_close(ctrl);
        return -3;                     //lcg: 无效ID;
    }
    //lcg: 设置SSID(十六进制格式);
    char ssid_hex[65] = {0};
    wifi_manage_pthread_ssid_str_to_hex(G_wifinameset.wifi_info[num].name, ssid_hex, sizeof(ssid_hex));
    if (ssid_hex[0] == '\0') {
        wpa_ctrl_close(ctrl);
        return -4;                     //lcg: SSID无效;
    }
    snprintf(cmd, sizeof(cmd), "SET_NETWORK %ld ssid %s", net_id, ssid_hex);
    reply_len = sizeof(reply);
    ret = wpa_ctrl_request(ctrl, cmd, strlen(cmd), reply, &reply_len, NULL);
    if (ret != 0 || strncmp(reply, "OK", 2) != 0) {
        wpa_ctrl_close(ctrl);
        return -5;                     //lcg: 设置SSID失败;
    }
    //lcg: 设置PSK密码;
    const char *psk = G_wifinameset.wifi_info[num].password;
    if (!psk || strlen(psk) == 0) {
        wpa_ctrl_close(ctrl);
        return -6;                     //lcg: 密码为空;
    }
    snprintf(cmd, sizeof(cmd), "SET_NETWORK %ld psk \"%s\"", net_id, psk);
    reply_len = sizeof(reply);
    ret = wpa_ctrl_request(ctrl, cmd, strlen(cmd), reply, &reply_len, NULL);
    if (ret != 0 || strncmp(reply, "OK", 2) != 0) {
        wpa_ctrl_close(ctrl);
        return -7;                     //lcg: 设置PSK失败;
    }
    //lcg: 选择并连接该网络;
    snprintf(cmd, sizeof(cmd), "SELECT_NETWORK %ld", net_id);
    reply_len = sizeof(reply);
    ret = wpa_ctrl_request(ctrl, cmd, strlen(cmd), reply, &reply_len, NULL);
    if (ret != 0 || strncmp(reply, "OK", 2) != 0) {
        wpa_ctrl_close(ctrl);
        return -8;                     //lcg: SELECT_NETWORK失败;
    }
    //lcg: 保存配置(可选);
    reply_len = sizeof(reply);
    wpa_ctrl_request(ctrl, "SAVE_CONFIG", strlen("SAVE_CONFIG"), reply, &reply_len, NULL);
    wpa_ctrl_close(ctrl);              //lcg: 关闭控制接口;
    return 0;                          //lcg: 连接成功;
}




/*****************************************************************/
/* 作者: lancaigang260320                                         */
/* 文件: WifiManage_pthread.c                                     */
/* 函数: wifi_manage_pthread_main                                       */
/* 功能: WiFi管理主线程入口函数，轮询处理WiFi相关命令              */
/* 参数: arg - 线程参数指针(未使用)                               */
/* 返回值: void* - 线程返回值(NULL)                               */
/* 说明: 主循环监听G_CmdData命令，处理WiFi刷新和设置请求          */
/*       Data=0x01: 首次进入WiFi页面，刷新WiFi列表                */
/*       Data=0x02: 设置WiFi页面，刷新WiFi列表                    */
/*       升级过程中(g_updating_process_flag==1)暂停处理             */
/*****************************************************************/
void *wifi_manage_pthread_main(void *arg)
{
  while (1){
    //lcg: 升级过程中线程不允许串口屏收发数据;
    if (g_updating_process_flag == 1){
      usleep(10000);
      continue;
    }
    //lcg: 处理首次进入WiFi页面的刷新请求(Data=0x01);
    if (G_CmdData.PthreadID == WIFIPHREAD && G_CmdData.Data == 0x01 && G_CmdData.states == 1){
      wifi_manage_pthread_select_wifi_scan();          //lcg: 触发WiFi扫描;
      usleep(100000);                  //lcg: 等待100ms让扫描完成;
      G_Wifi_Refresh = 1;              //lcg: 设置WiFi刷新标志;
      wifi_manage_pthread_get_scan_wifi_result();       //lcg: 获取WiFi扫描结果;
      G_wifinameset.paga = 0;          //lcg: 重置分页索引;
      wifi_manage_pthread_wifilist_page_send("firstwifi"); //lcg: 发送到首次WiFi页面;
      G_CmdData.states = 0;            //lcg: 清除命令状态;
    }
    //lcg: 处理设置WiFi页面的刷新请求(Data=0x02);
    if (G_CmdData.PthreadID == WIFIPHREAD && G_CmdData.Data == 0x02 && G_CmdData.states == 1){
      wifi_manage_pthread_select_wifi_scan();          //lcg: 触发WiFi扫描;
      usleep(100000);                  //lcg: 等待100ms让扫描完成;
      wifi_manage_pthread_get_scan_wifi_result();       //lcg: 获取WiFi扫描结果;
      G_wifinameset.paga = 0;          //lcg: 重置分页索引;
      wifi_manage_pthread_wifilist_page_send("setwifi"); //lcg: 发送到设置WiFi页面;
      G_CmdData.states = 0;            //lcg: 清除命令状态;
    }
    usleep(10000);                     //lcg: 线程休眠10ms避免CPU占用过高;
  }
}








