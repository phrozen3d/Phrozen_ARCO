#include "Global.h"

extern CMDData G_CmdData;
extern Wifi_Name_Set G_wifinameset;

extern int G_Uartfd;

/***************************************************
函数名称：WifiManage_pthread
输入参数：
返 回 值:
功能描述: wifi 处理线程
***************************************************/
void *WifiManage_pthread(void *arg)
{

  while (1)
  {
    // lancaigang240408：升级过程中线程不允许串口屏收发数据
    if (G_UpdateInProcessFlag == 1)
    {
      usleep(10000);
      continue;
    }

    if (G_CmdData.PthreadID == WIFIPHREAD && G_CmdData.Data == 0x01 && G_CmdData.states == 1)
    {
      select_wifi_networks();
      usleep(100000);
      G_Wifi_Refresh = 1;
      WifiManage_pthread_wifi();
      G_wifinameset.paga = 0;
      WifiManage_pthread_wifiSend("firstwifi");
      G_CmdData.states = 0;
    }
    if (G_CmdData.PthreadID == WIFIPHREAD && G_CmdData.Data == 0x02 && G_CmdData.states == 1)
    {
      select_wifi_networks();
      usleep(100000);
      WifiManage_pthread_wifi();
      G_wifinameset.paga = 0;
      WifiManage_pthread_wifiSend("setwifi");
      G_CmdData.states = 0;
    }

    usleep(10000);
  }
}

/***************************************************
函数名称：int WifiManage_pthread_wifi
输入参数：
返 回 值:
功能描述: 获取wifi信息
***************************************************/
int WifiManage_pthread_wifi(void)
{

  char path[64] = {"\0"};
  sprintf(path, WIFIPATH);

  static struct wpa_ctrl *Lo_conn;
  Lo_conn = wpa_ctrl_open(path);

  if (!Lo_conn)
  {
    // printf("wpa_error!\n");
    return -1;
  }
  else
  {
    // printf("Successful!\n");
  }

  char secvBuff[4096] = {"\0"};
  size_t reply_len;
  reply_len = 2048;
  memset(secvBuff, 0, 4096);

  int ret;
  ret = wpa_ctrl_request(Lo_conn, "SCAN_RESULTS", strlen("SCAN_RESULTS"), secvBuff, &reply_len, NULL);
  if (-2 == ret)
  {
    return ret;
  }
  else if (ret < 0)
  {
    return ret;
  }
  else if (0 == ret)
  {

    printf("SCAN_RESULTS: \n");
    printf("%s -- %d \n", secvBuff, reply_len);

    WifiManage_pthread_results(secvBuff);
  }

  wpa_ctrl_close(Lo_conn);

  return 0;
}

/***************************************************
函数名称：int WifiManage_pthread_results(char* scan_results)
输入参数：
返 回 值:
功能描述: 解析wifi信息名字解析并转换gbk码存入对应的结构体
***************************************************/
int WifiManage_pthread_results(char *scan_results)
{
  if (scan_results == NULL)
  {
    return -1;
  }

  char L_wifiname[64];
  int L_wifirepeat = 0;
  int num;
  if (G_wifistates == 1)
  {
    WifiManage_pthread_start_wifi();

    memset(G_wifinameset.wifi_info[0].name, 0, 64);
    G_wifinameset.wifi_info[0].namelength = strlen(G_wifinameset.nameing);
    strcat(G_wifinameset.wifi_info[0].name, G_wifinameset.nameing);

    printf("name %s -- %d\n", G_wifinameset.wifi_info[0].name, strlen(G_wifinameset.wifi_info[0].name));

    G_wifinameset.sum = 1;
  }
  else
  {
    G_wifinameset.sum = 0;
  }

  G_wifinameset.paga = 0;
  char buffer[4096];
  strcpy(buffer, scan_results);
  char *lines[128] = {0};
  int num_lines = 0;
  char *line = strtok(buffer, "\n");
  while (line != NULL)
  {
    lines[num_lines++] = line;
    line = strtok(NULL, "\n");
  }

  for (int i = 1; i < num_lines; ++i)
  {
    char *fields[5] = {0};
    int num_fields = 0;
    char ssid_line[256] = {0};
    memset(ssid_line, 0x00, sizeof(ssid_line));
    strcpy(ssid_line, lines[i]);
    int ssid_line_index = 0;

    char *field = strtok(lines[i], " \t");

    while (field != NULL)
    {
      if (4 == num_fields)
      {
        ssid_line_index = field - lines[i];
      }

      fields[num_fields++] = field;
      field = strtok(NULL, " \t");
      if (5 == num_fields)
      {
        break;
      }
    }

    if (num_fields < 5)
    {
      continue;
    }
    else
    {
      unsigned char ssid_name[192];
      unsigned char ssidgbk_name[192];
      memset(ssidgbk_name, 0, 192);
      memset(ssid_name, 0, 192);
      utils_printf_decode(ssid_name, 192, ssid_line + ssid_line_index);
      if (ssid_name[0] == '\x00')
      {
      }
      else
      {

        memset(L_wifiname, 0, 64);
        // 排除重复wifi
        for (num = 0; num < 64; num++)
        {
          if (num < strlen(ssid_name))
          {
            // printf("ssid_name: %02x\n", ssid_name[num]);
            L_wifiname[num] = ssid_name[num];
          }
          else
          {
            L_wifiname[num] = '\0';
            break;
          }
        }

        for (num = 0; num < G_wifinameset.sum; num++)
        {
          if (strcmp(L_wifiname, G_wifinameset.wifi_info[num].name) == 0)
          {
            L_wifirepeat = 1;
            break;
          }
        }
        // G_wifistates==1 && strlen(G_wifinameset.nameing) != 0 && strcmp(ssid_name,G_wifinameset.nameing)

        // for (num = 0; num < strlen(ssid_name) ; num++)
        // {
        //    printf("%lx ", ssid_name[num]);
        // }
        //  printf("\n");

        // 中文转GBK
        // utils_u2g(ssid_name, strlen(ssid_name), ssidgbk_name, sizeof(ssidgbk_name));

        // utils_g2u(ssidgbk_name, strlen(ssidgbk_name), ssid_name, sizeof(ssid_name));
        // strcat(ssidgbk_name, ssid_name);
        // // printf("ssidgbk_name :%s \n", ssidgbk_name);

        if (L_wifirepeat != 1)
        {

          int is_open = 0;
          char *security_field = fields[3];

          // 必须包含 [ESS]
          if (strstr(security_field, "[ESS]") != NULL)
          {
            // 检查是否不含任何加密标志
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
          G_wifinameset.wifi_info[G_wifinameset.sum].fields = atoi(fields[2]);

          //   char Lo_send[256];
          // sprintf(Lo_send, "wifi1.txt=\"         %s\"",  ssid_name);
          // // printf("asd:%s\n", Lo_send);
          // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

          for (num = 0; num < 64; num++)
          {
            if (num < strlen(ssid_name))
            {
              // // printf("ssid_name: %02x\n", ssid_name[num]);
              G_wifinameset.wifi_info[G_wifinameset.sum].name[num] = ssid_name[num];
            }
            else
            {
              G_wifinameset.wifi_info[G_wifinameset.sum].name[num] = '\0';
              break;
            }
          }
          if (G_wifinameset.sum < 50)
          {
            G_wifinameset.sum++;
          }

          // printf("ssidgbk_name :%s \n", ssidgbk_name);

          // memset(G_wifinameset.wifi_info[G_wifinameset.sum].name, 0, 64);
          // strcat(G_wifinameset.wifi_info[G_wifinameset.sum].name,ssidgbk_name);

          // for (num = 0; num < 32; num++)
          // {

          //   // printf("%lX ", G_wifinameset.wifi_info[G_wifinameset.sum].name[num]);
          // }
          // // printf("\n");

          // // printf("namelength :%d \n", strlen(ssidgbk_name));

          // for (num = 0; num < strlen(ssidgbk_name) + 1; num++)
          // {
          //   // printf("%lx ", ssidgbk_name[num]);
          // }
          // // printf("\n");
        }
        else
        {
          L_wifirepeat = 0;
        }
      }
    }

    if (strstr(fields[3], "ESS") && strstr(fields[3], "privacy") && strstr(fields[3], "hidden-ssid"))
    {
    }
    else
    {
    }
  }

  return 0;
}

/***************************************************
函数名称：int WifiManage_pthread_wifiSend()
输入参数：页面名字
返 回 值:
功能描述: 发信息到屏幕
***************************************************/
void WifiManage_pthread_wifiSend(char pagetable[])
{

  char Lo_send[256];
  char Lo_mac[18];
  memset(Lo_send, 0, 256);
  int num, i;

  pthread_mutex_lock(&G_UartMute);

  if (utils_get_local_ip() == NULL)
  {
    memset(Lo_send, 0, 256);
    num = G_wifinameset.paga * 3;
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ip.txt=\"IP:");
    strcat(Lo_send, "127.0.0.1"); // not acquired
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "standby.PRINT_IP.txt=\"IP:127.0.0.1\"", strlen("standby.PRINT_IP.txt=\"IP:127.0.0.1\""), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "printing.PRINT_IP.txt=\"IP:127.0.0.1\"", strlen("printing.PRINT_IP.txt=\"IP:127.0.0.1\""), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "standby.PRINT_IP.txt=\"IP:%s\"", utils_get_local_ip());
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printing.PRINT_IP.txt=\"IP:%s\"", utils_get_local_ip());
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    utils_get_local_mac("wlan0", Lo_mac);

    memset(Lo_send, 0, 256);
    num = G_wifinameset.paga * 3;
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ip.txt=\"IP:");
    strcat(Lo_send, utils_get_local_ip());
    strcat(Lo_send, " mac:");
    strcat(Lo_send, Lo_mac);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    if (strcmp(pagetable, "setwifi") == 0)
    {
      if (G_wifinameset.paga == 0)
      {
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1pic.pic=80", pagetable);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1.pic=75", pagetable);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1st.pic=77", pagetable);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      }
      else
      {

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1pic.pic=84", pagetable);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1.pic=76", pagetable);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1st.pic=81", pagetable);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      }
    }
    if (strcmp(pagetable, "firstwifi") == 0)
    {
      if (G_wifinameset.paga == 0)
      {
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1pic.pic=17", pagetable);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1.pic=14", pagetable);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1st.pic=22", pagetable);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      }
      else
      {

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1pic.pic=16", pagetable);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1.pic=15", pagetable);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "%s.wifi1st.pic=23", pagetable);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      }

      memset(Lo_send, 0, 256);
      strcat(Lo_send, "NoButLoad.No_ip.txt=\"IP:");
      strcat(Lo_send, utils_get_local_ip());
      strcat(Lo_send, "\"");
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    }
  }
  char asd[256];

  num = G_wifinameset.paga * 3;
  if (num < G_wifinameset.sum)
  {
    if (G_wifinameset.wifi_info[num].is_open == 1)
    {
      Utils_sendstring(G_Uartfd, "vis wifi1st,0", strlen("vis wifi1st,0"), 0, TRUE);
      usleep(10);
    }
    else
    {
      Utils_sendstring(G_Uartfd, "vis wifi1st,1", strlen("vis wifi1st,1"), 0, TRUE);
      usleep(10);
    }

    Utils_sendstring(G_Uartfd, "vis wifi1,1", strlen("vis wifi1,1"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis wifi1pic,1", strlen("vis wifi1pic,1"), 0, TRUE);
    usleep(10);
    // Utils_sendstring(G_Uartfd, "vis wifi1st,1", strlen("vis wifi1st,1"), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".wifi1.txt=\"            ");

    memset(asd, 0, 256);
    sprintf(asd, " %s\"", G_wifinameset.wifi_info[num].name);
    strcat(Lo_send, asd);

    // strcat(Lo_send, "\"");
    for (i = 0; i < strlen(Lo_send); i++)
    {
      // printf("%02x", Lo_send[i]);
    }
    // printf("\n");
    // sprintf(Lo_send,"%s.wifi1.txt=\"%s\"", pagetable, G_wifinameset.wifi_info[num].name);

    // printf("asd:%s\n", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    Utils_sendstring(G_Uartfd, "vis wifi1,0", strlen("vis wifi1,0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis wifi1pic,0", strlen("vis wifi1pic,0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis wifi1st,0", strlen("vis wifi1st,0"), 0, TRUE);
    usleep(10);

    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".wifi1.txt=\"           ");
    strcat(Lo_send, "\"");
    // printf("asd:%s\n", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  usleep(10);

  num = G_wifinameset.paga * 3 + 1;
  if (num < G_wifinameset.sum)
  {

    Utils_sendstring(G_Uartfd, "vis wifi2,1", strlen("vis wifi2,1"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis wifi2pic,1", strlen("vis wifi2pic,1"), 0, TRUE);
    usleep(10);
    if (G_wifinameset.wifi_info[num].is_open == 1)
    {
      Utils_sendstring(G_Uartfd, "vis wifi2st,0", strlen("vis wifi2st,0"), 0, TRUE);
      usleep(10);
    }
    else
    {
      Utils_sendstring(G_Uartfd, "vis wifi2st,1", strlen("vis wifi2st,1"), 0, TRUE);
      usleep(10);
    }


    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".wifi2.txt=\"            ");

    memset(asd, 0, 256);
    sprintf(asd, " %s\"", G_wifinameset.wifi_info[num].name);
    strcat(Lo_send, asd);
    // strcat(Lo_send, G_wifinameset.wifi_info[num].name);
    // strcat(Lo_send, "\"");
    for (i = 0; i < strlen(Lo_send); i++)
    {
      // printf("%02x", Lo_send[i]);
    }
    // printf("\n");

    // sprintf(Lo_send,"%s.wifi2.txt=\"%s\"", pagetable, G_wifinameset.wifi_info[num].name);

    // printf("asd:%s\n", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {

    Utils_sendstring(G_Uartfd, "vis wifi2,0", strlen("vis wifi2,0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis wifi2pic,0", strlen("vis wifi2pic,0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis wifi2st,0", strlen("vis wifi2st,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".wifi2.txt=\"           ");
    strcat(Lo_send, "\"");
    // printf("asd:%s\n", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  usleep(10);

  num = G_wifinameset.paga * 3 + 2;
  if (num < G_wifinameset.sum)
  {

    Utils_sendstring(G_Uartfd, "vis wifi3,1", strlen("vis wifi3,1"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis wifi3pic,1", strlen("vis wifi3pic,1"), 0, TRUE);
    usleep(10);
    if (G_wifinameset.wifi_info[num].is_open == 1)
    {
      Utils_sendstring(G_Uartfd, "vis wifi3st,0", strlen("vis wifi3st,0"), 0, TRUE);
      usleep(10);
    }
    else
    {
      Utils_sendstring(G_Uartfd, "vis wifi3st,1", strlen("vis wifi3st,1"), 0, TRUE);
      usleep(10);
    }


    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".wifi3.txt=\"            ");

    memset(asd, 0, 256);
    sprintf(asd, " %s\"", G_wifinameset.wifi_info[num].name);
    strcat(Lo_send, asd);
    // strcat(Lo_send, G_wifinameset.wifi_info[num].name);
    // strcat(Lo_send, "\"");

    // sprintf(Lo_send,"%s.wifi3.txt=\"%s\"", pagetable, G_wifinameset.wifi_info[num].name);

    for (i = 0; i < strlen(Lo_send); i++)
    {
      // printf("%02x", Lo_send[i]);
    }
    // printf("\n");
    // printf("asd:%s\n", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {

    Utils_sendstring(G_Uartfd, "vis wifi3,0", strlen("vis wifi3,0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis wifi3pic,0", strlen("vis wifi3pic,0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis wifi3st,0", strlen("vis wifi3st,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".wifi3.txt=\"           ");
    strcat(Lo_send, "\"");

    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  usleep(10);
  if (G_wifinameset.paga == 0)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b0.pic=29", pagetable);
    // printf("asd:%s\n", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b0.pic2=29", pagetable);
    // printf("asd:%s\n", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b0.pic=28", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b0.pic2=319", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);
  // printf("asd:\n");
  if (((G_wifinameset.paga + 1) * 3) >= G_wifinameset.sum)
  {
    // printf("1\n");
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=26", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=26", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    // printf("2\n");
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=27", pagetable);
    // // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=320", pagetable);
    // // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  pthread_mutex_unlock(&G_UartMute);
}

static int should_escape(char c)
{
  switch (c)
  {
  // 空白类字符
  case ' ':
  case '\t':
  case '\n':
  case '\r':
  // 引号类
  case '\'':
  case '"':
  case '`':
  // 特殊符号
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
  // 其他可能需要的符号
  case ':':
  case '%':
  case '+':
    return 1;
  default:
    return 0;
  }
}

void escape_linux_special_chars(char *input)
{
  if (!input)
    return;
  // 计算新字符串长度（最坏情况：每个字符都需要转义）
  size_t input_len = strlen(input);
  char output[255] = {0};

  size_t j = 0;
  for (size_t i = 0; i < input_len; i++)
  {
    char c = input[i];
    if (should_escape(c))
    {
      output[j++] = '\\'; // 添加转义符
      output[j++] = c;    // 添加原字符
    }
    else
    {
      output[j++] = c; // 直接添加
    }
  }
  output[j] = '\0'; // 终止字符串
  strcpy(input, output);
}

int wificonnect(int num) // const char *ssid, char *pwd
{
  char wificmd[255] = {0};
  escape_linux_special_chars(G_wifinameset.wifi_info[num].password);
  snprintf(wificmd, 255, "nmcli device wifi connect %s password %s", G_wifinameset.wifi_info[num].name, G_wifinameset.wifi_info[num].password);
  if (!system(wificmd))
  {
    printf("连接成功\n");
    return 0;
  }
  else
  {
    printf("连接失败\n");
    return -1;
  }
}


/***************************************************
函数名称：WifiManage_pthread_close_wifi
输入参数：
返 回 值:
功能描述: wifi断开
***************************************************/
// int WifiManage_pthread_close_wifi()
// {

//   char path[64] = {"\0"};
//   sprintf(path, "/var/run/wpa_supplicant/wlan0");

//   static struct wpa_ctrl *mon_conn;
//   mon_conn = wpa_ctrl_open(path);

//   if (!mon_conn)
//   {
//     // printf("wpa_error!\n");
//   }
//   else
//   {
//     // printf("Successful!\n");
//   }

//   char secvBuff[4096] = {"\0"};
//   size_t reply_len;

//   int ret;
//   reply_len = 2048;

//   memset(secvBuff, 0, 4096);

//   ret = wpa_ctrl_request(mon_conn, "DISABLE_NETWORK 0", strlen("DISABLE_NETWORK 0"), secvBuff, &reply_len, NULL);
//   if (-2 == ret)
//   {
//   }
//   else if (ret < 0)
//   {
//   }
//   else if (0 == ret)
//   {

//     // printf("SCAN_RESULTS: \n");

//     // printf("psk  %s -- %d", secvBuff, reply_len);

//     if (strncmp(secvBuff, "OK", 2) != 0)
//     {
//       return -1;
//     }

//     // printf("\n");
//   }

//   utils_Global_Control("0", 0, 2, 0); // 更新所有wifi图标
//   wpa_ctrl_close(mon_conn);

//   return 0;
// }

int WifiManage_pthread_close_wifi()
{
    char path[64];
    snprintf(path, sizeof(path), "/var/run/wpa_supplicant/wlan0"); // 更安全

    struct wpa_ctrl *ctrl_conn = wpa_ctrl_open(path);
    if (!ctrl_conn) {
        return -1;
    }

    char recv_buf[4096];
    size_t recv_len;
    int ret;

    // 获取状态
    recv_len = sizeof(recv_buf) - 1;
    memset(recv_buf, 0, sizeof(recv_buf));
    ret = wpa_ctrl_request(ctrl_conn, "STATUS", strlen("STATUS"), recv_buf, &recv_len, NULL);

    int current_id = -1;
    if (ret == 0 && recv_len > 0) {
        recv_buf[recv_len] = '\0'; // 显式终止（防御性编程）
        char *id_line = strstr(recv_buf, "\nid=");
        if (id_line) {
            // 使用 %n 检查转换是否完整（可选）
            int pos;
            if (sscanf(id_line + 4, "%d%n", &current_id, &pos) == 1 && id_line[4 + pos] != '\0') {
                // 确保后面不是非法字符（如字母），但通常不需要
            }
        }
    }

    if (current_id >= 0) {
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "DISABLE_NETWORK %d", current_id);
        recv_len = sizeof(recv_buf) - 1;
        memset(recv_buf, 0, sizeof(recv_buf));
        ret = wpa_ctrl_request(ctrl_conn, cmd, strlen(cmd), recv_buf, &recv_len, NULL);
        // 可忽略错误，继续断开
    }

    // 主动断开
    recv_len = sizeof(recv_buf) - 1;
    memset(recv_buf, 0, sizeof(recv_buf));
    wpa_ctrl_request(ctrl_conn, "DISCONNECT", strlen("DISCONNECT"), recv_buf, &recv_len, NULL);

    utils_Global_Control("0", 0, 2, 0);
    wpa_ctrl_close(ctrl_conn);
    return 0;
}

/***************************************************
函数名称：WifiManage_pthread_movewifi
输入参数：
返 回 值:
功能描述: 移动第几个WiFi到第0个位置
***************************************************/
void WifiManage_pthread_movewifi(int num)
{
  // typedef struct
  // {
  //    char name[32];
  //    char password[32];
  //    int namelength;
  //    int passlength;
  //    int fields;
  // } Wifi_Name;

  // typedef struct
  // {
  //    Wifi_Name wifi_info[50];
  //    int sum;
  //    int paga;
  // } Wifi_Name_Set;
  // extern Wifi_Name_Set G_wifinameset;

  Wifi_Name Lo_wifi = {0};
  // char Lo_data[32];

  memset(Lo_wifi.name, 0, 64);
  // memset(Lo_wifi.password, 0, 64);

  // printf("G_wifinameset.wifi_info[0].name %s\n", G_wifinameset.wifi_info[0].name);
  // // printf("G_wifinameset.wifi_info[0].pa %s\n", G_wifinameset.wifi_info[0].password);

  strcat(Lo_wifi.name, G_wifinameset.wifi_info[0].name);
  // strcat(Lo_wifi.password, G_wifinameset.wifi_info[0].password);
  Lo_wifi.namelength = G_wifinameset.wifi_info[0].namelength;
  Lo_wifi.passlength = G_wifinameset.wifi_info[0].passlength;
  Lo_wifi.fields = G_wifinameset.wifi_info[0].fields;
  Lo_wifi.is_open = G_wifinameset.wifi_info[0].is_open;

  memset(G_wifinameset.wifi_info[0].name, 0, 64);
  // memset(G_wifinameset.wifi_info[0].password, 0, 64);

  // printf("Lo_wifi.name %s\n", Lo_wifi.name);
  // // printf("Lo_wifi.password %s\n", Lo_wifi.password);
  // printf("G_wifinameset.wifi_info[num].name %s\n", G_wifinameset.wifi_info[num].name);
  //  // printf("G_wifinameset.wifi_info[num].pa %s\n", G_wifinameset.wifi_info[num].password);

  strcat(G_wifinameset.wifi_info[0].name, G_wifinameset.wifi_info[num].name);
  // strcat(G_wifinameset.wifi_info[0].password, G_wifinameset.wifi_info[num].password);
  G_wifinameset.wifi_info[0].namelength = G_wifinameset.wifi_info[num].namelength;
  G_wifinameset.wifi_info[0].passlength = G_wifinameset.wifi_info[num].passlength;
  G_wifinameset.wifi_info[0].fields = G_wifinameset.wifi_info[num].fields;
  G_wifinameset.wifi_info[0].is_open = G_wifinameset.wifi_info[num].is_open;

  // printf("G_wifinameset.wifi_info[0].name %s\n", G_wifinameset.wifi_info[0].name);
  // // printf("G_wifinameset.wifi_info[0].name %s\n", G_wifinameset.wifi_info[0].password);
  // printf("Lo_wifi.name %s\n", Lo_wifi.name);
  // // printf("Lo_wifi.password %s\n", Lo_wifi.password);

  memset(G_wifinameset.wifi_info[num].name, 0, 64);
  // memset(G_wifinameset.wifi_info[num].password, 0, 64);

  strcat(G_wifinameset.wifi_info[num].name, Lo_wifi.name);
  // strcat(G_wifinameset.wifi_info[num].password, Lo_wifi.password);
  G_wifinameset.wifi_info[num].namelength = Lo_wifi.namelength;
  G_wifinameset.wifi_info[num].passlength = Lo_wifi.passlength;
  G_wifinameset.wifi_info[num].fields = Lo_wifi.fields;
  G_wifinameset.wifi_info[num].is_open = Lo_wifi.is_open;

  printf("G_wifinameset.wifi_info[0].name %s\n", G_wifinameset.wifi_info[0].name);
  // // printf("G_wifinameset.wifi_info[num].pa %s\n", G_wifinameset.wifi_info[num].password);
}

/***************************************************
函数名称：WifiManage_pthread_start_wifi()
输入参数：
返 回 值:
功能描述: wifi开机确认wifi
***************************************************/
int WifiManage_pthread_start_wifi()
{

  //================================================

  //$ wpa_cli -i wlan0 set_network 0 ssid '"name"'
  //$ wpa_cli -i wlan0 set_network 0 psk '"psk"'
  //$ wpa_cli -i wlan0 enable_network 0

  char path[64] = {"\0"};
  sprintf(path, "/var/run/wpa_supplicant/wlan0");

  static struct wpa_ctrl *mon_conn;
  mon_conn = wpa_ctrl_open(path);

  char Lo_data[4096] = {0};

  if (!mon_conn)
  {
    // printf("wpa_error!\n");
    return -1;
  }
  else
  {
    // printf("Successful!\n");
  }

  char secvBuff[4096] = {"\0"};
  size_t reply_len;

  int ret;
  reply_len = 2048;

  char name[64];

  memset(secvBuff, 0, 4096);

  // memset(cmd, 0x00, sizeof(cmd));
  // status
  // sprintf(cmd, "SET_NETWORK 0 ssid \"%s\"", G_wifinameset.wifi_info[num].name);

  ret = wpa_ctrl_request(mon_conn, "STATUS", strlen("STATUS"), secvBuff, &reply_len, NULL);
  if (-2 == ret)
  {
    return -1;
  }
  else if (ret < 0)
  {
    return -1;
  }
  else if (0 == ret)
  {

    // printf("SCAN_RESULTS: \n");

    // printf("ssid  %s -- %d", secvBuff, reply_len);

    // printf("\n");
  }
  if (secvBuff != NULL && strstr(secvBuff, "ssid=") != NULL)
  {
    char *Lo_p = strstr(secvBuff, "\nssid=");
    memset(Lo_data, 0, 4096);

    // 将找到的子串复制到 Lo_data
    strcat(Lo_data, Lo_p);

    if (Lo_p == NULL)
    {
      printf("Error: Cannot find '\\nssid=' in secvBuff\n");
      return -1;
    }

    // 调用解码函数，解码 Lo_data
    unsigned char decoded_buffer[4096] = {0}; // 创建一个缓冲区用于存储解码后的数据
    size_t decoded_len = utils_printf_decode(decoded_buffer, sizeof(decoded_buffer), Lo_data);

    // 打印解码后的内容，便于调试
    printf("Decoded data: %s\n", decoded_buffer);

    if (decoded_len == 0)
    {
      printf("Error: utils_printf_decode returned zero length.\n");
      return -1;
    }

    // 清空相关变量
    memset(G_wifinameset.nameing, 0, 64);
    memset(name, 0, 64);

    // 提取 ssid 后的内容（从解码后的数据中提取）
    int i;
    for (i = 0; i < decoded_len; i++)
    {
      if (decoded_buffer[i] == '=')
      {
        i = i + 1;
        break;
      }
    }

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
        name[j] = '\0'; // 确保字符串以 '\0' 结尾
        break;
      }
    }

    printf("name  %s -- %d\n", name, strlen(name));

    // 转换 UTF-8 编码的字符串为宽字符（如果需要）
    // memset(G_wifinameset.wifi_info[0].name, 0, sizeof(G_wifinameset.wifi_info[0].name));
    // utils_u2g(name, strlen(name), G_wifinameset.wifi_info[0].name, sizeof(G_wifinameset.wifi_info[0].name));
    strcat(G_wifinameset.nameing, name);
    printf("G_wifinameset.wifi_info[0].name  %s -- %d\n", G_wifinameset.wifi_info[0].name, strlen(G_wifinameset.wifi_info[0].name));
  }
  // if (strstr(secvBuff, "ssid=") != NULL)
  // {

  //   char *Lo_p = strstr(secvBuff, "\nssid=");
  //   memset(Lo_data, 0, 4096);
  //   strcat(Lo_data, Lo_p);

  //   memset(G_wifinameset.nameing, 0, 64);
  //   memset(name, 0, 64);

  //   // printf("Lo_data  %s -- %d\n", Lo_data, strlen(Lo_data));

  //   // 转码

  //   int i;
  //   for (i = 0; i < strlen(Lo_data); i++)
  //   {
  //     if (Lo_data[i] == '=')
  //     {
  //       i = i + 1;
  //       break;
  //     }
  //   }
  //   int j = 0;
  //   for (i; i < strlen(Lo_data); i++)
  //   {
  //     if (Lo_data[i + 1] != '\n' && j < 31)
  //     {
  //       name[j] = Lo_data[i];
  //       j++;
  //     }
  //     else
  //     {
  //       name[j] = Lo_data[i];
  //       name[j + 1] = '\0';
  //       break;
  //     }
  //   }

  //   printf("name  %s -- %d\n", name, strlen(name));

  //   // utils_u2g(name, strlen(name), G_wifinameset.nameing, sizeof(G_wifinameset.nameing));
  //   strcat(G_wifinameset.nameing, name);
  //   printf("G_wifinameset.nameing  %s -- %d\n", G_wifinameset.nameing, strlen(G_wifinameset.nameing));
  // }

  wpa_ctrl_close(mon_conn);

  return 0;
}

/***************************************************
函数名称：WifiManage_pthread_again_wifi
输入参数：
返 回 值:
功能描述: wifi重新连接
***************************************************/
int WifiManage_pthread_again_wifi()
{

  char path[64] = {"\0"};
  sprintf(path, "/var/run/wpa_supplicant/wlan0");

  static struct wpa_ctrl *mon_conn;
  mon_conn = wpa_ctrl_open(path);

  if (!mon_conn)
  {
    return 0;
  }
  else
  {
    // printf("Successful!\n");
  }

  char secvBuff[4096] = {"\0"};

  int ret;

  memset(secvBuff, 0, 4096);

  char reply[4096] = {0};
  size_t reply_len = sizeof(reply) - 1;

  ret = wpa_ctrl_request(mon_conn, "LIST_NETWORKS", strlen("LIST_NETWORKS"),
                         reply, &reply_len, NULL);
  if (ret >= 0)
  {
    // printf("%s\n", reply);
  }
  else
  {
    perror("Failed to list saved networks");
    return -1;
  }

  // 假设network_ids是从list_saved_networks输出中解析得到的第一个网络ID
  int network_id = 0; // 替换为实际解析得到的ID

  // 选择并连接网络
  char cmd[64];
  sprintf(cmd, "SELECT_NETWORK %d", network_id);
  ret = wpa_ctrl_request(mon_conn, cmd, strlen(cmd), reply, &reply_len, NULL);
  if (ret < 0)
  {
    // perror("Failed to select network");
    return -1;
  }

  // 启用网络
  sprintf(cmd, "ENABLE_NETWORK %d", network_id);
  ret = wpa_ctrl_request(mon_conn, cmd, strlen(cmd), reply, &reply_len, NULL);
  if (ret < 0)
  {
    // perror("Failed to enable network");
    return -1;
  }
  wpa_ctrl_close(mon_conn);

  return 0;
}

/***************************************************
函数名称：clear_wifi_networks
输入参数：
返 回 值:
功能描述: wifi取消配置
***************************************************/
void clear_wifi_networks()
{
  char path[64] = {"\0"};
  sprintf(path, "/var/run/wpa_supplicant/wlan0");

  struct wpa_ctrl *ctrl_conn = wpa_ctrl_open(path);
  if (!ctrl_conn)
  {
    printf("Failed to open connection to wpa_supplicant.\n");
    return;
  }

  char resp_buf[4096] = {0};
  size_t reply_len = sizeof(resp_buf) - 1;

  // 发送 LIST_NETWORKS 命令获取所有已保存网络的ID
  if (wpa_ctrl_request(ctrl_conn, "LIST_NETWORKS", strlen("LIST_NETWORKS"), resp_buf, &reply_len, NULL) == 0)
  {
    // 解析resp_buf中的网络ID，并为每个网络发送REMOVE_NETWORK命令
    char *line = strtok(resp_buf, "\n");
    while (line != NULL)
    {
      if (sscanf(line, "%*d") == EOF) // 跳过表头行
      {
        line = strtok(NULL, "\n");
        continue;
      }
      int network_id;
      if (sscanf(line, "%d", &network_id) == 1)
      {
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "REMOVE_NETWORK %d", network_id);
        if (wpa_ctrl_request(ctrl_conn, cmd, strlen(cmd), resp_buf, &reply_len, NULL) < 0)
        {
          printf("Failed to remove network %d\n", network_id);
        }
        else
        {
          printf("Successfully removed network %d\n", network_id);
        }
      }
      line = strtok(NULL, "\n");
    }
  }

  // 最后发送 SAVE_CONFIG 命令保存更改
  if (wpa_ctrl_request(ctrl_conn, "SAVE_CONFIG", strlen("SAVE_CONFIG"), resp_buf, &reply_len, NULL) < 0)
  {
    printf("Failed to save configuration.\n");
  }
  else
  {
    printf("Configuration saved successfully.\n");
  }

  wpa_ctrl_close(ctrl_conn);
}

void select_wifi_networks()
{
  // char Lo_replyBuff[4096] = {"\0"};
  // char path[64] = {"\0"};
  // size_t Lo_len;
  // Lo_len = 2048;
  // int Lo_ret;
  // sprintf(path, "/var/run/wpa_supplicant/wlan0");

  // struct wpa_ctrl *Lo_conn = wpa_ctrl_open(path);
  // if (!Lo_conn)
  // {
  //   // printf("wpa_error!\n");
  // }
  // else
  // {

  //   memset(Lo_replyBuff, 0, 4096);

  //   Lo_ret = wpa_ctrl_request(Lo_conn, "SCAN", strlen("SCAN"), Lo_replyBuff, &Lo_len, NULL);
  //   if (-2 == Lo_ret)
  //   {
  //   }
  //   else if (Lo_ret < 0)
  //   {
  //   }
  //   else if (0 == Lo_ret)
  //   {

  //     // printf("扫描成功：%s \n", Lo_replyBuff);
  //   }
  // }

  // wpa_ctrl_close(Lo_conn);
}

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "wpa_ctrl.h" // 假设你已包含 wpa_supplicant 的头文件

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// 辅助函数：将字符串 SSID 转为十六进制格式（无引号）
void ssid_to_hex(const char *ssid, char *hex_buf, size_t hex_size)
{
  if (!ssid || !hex_buf || hex_size == 0)
    return;
  size_t len = strlen(ssid);
  if (len * 2 + 1 > hex_size)
    return; // 防止溢出

  for (size_t i = 0; i < len; i++)
  {
    snprintf(hex_buf + i * 2, hex_size - i * 2, "%02x", (unsigned char)ssid[i]);
  }
}

int WifiManage_connect_open_wifi(int num)
{
  // 1. 可选：断开当前 WiFi
  WifiManage_pthread_close_wifi();
  sleep(3);

  // 2. 打开 wpa_supplicant 控制接口
  const char *ctrl_path = "/var/run/wpa_supplicant/wlan0";
  struct wpa_ctrl *ctrl = wpa_ctrl_open(ctrl_path);
  if (!ctrl)
  {
    return -1;
  }

  char reply[4096] = {0};
  size_t reply_len = sizeof(reply);
  char cmd[256] = {0};
  int ret;

  // 3. 添加新网络 → 获取 network id
  reply_len = sizeof(reply);
  memset(reply, 0, sizeof(reply));
  ret = wpa_ctrl_request(ctrl, "ADD_NETWORK", strlen("ADD_NETWORK"), reply, &reply_len, NULL);
  if (ret != 0)
  {
    wpa_ctrl_close(ctrl);
    return -2;
  }

  // 解析返回的 network id（如 "3\n"）
  int net_id = atoi(reply);
  if (net_id < 0)
  {
    wpa_ctrl_close(ctrl);
    return -3;
  }

  // 4. 设置 SSID（使用十六进制，更可靠）
  char ssid_hex[64] = {0};
  ssid_to_hex(G_wifinameset.wifi_info[num].name, ssid_hex, sizeof(ssid_hex));

  snprintf(cmd, sizeof(cmd), "SET_NETWORK %d ssid %s", net_id, ssid_hex);
  reply_len = sizeof(reply);
  memset(reply, 0, sizeof(reply));
  ret = wpa_ctrl_request(ctrl, cmd, strlen(cmd), reply, &reply_len, NULL);
  if (ret != 0 || strncmp(reply, "OK", 2) != 0)
  {
    wpa_ctrl_close(ctrl);
    return -4;
  }

  // 5. 设置 key_mgmt 为 NONE
  snprintf(cmd, sizeof(cmd), "SET_NETWORK %d key_mgmt NONE", net_id);
  reply_len = sizeof(reply);
  memset(reply, 0, sizeof(reply));
  ret = wpa_ctrl_request(ctrl, cmd, strlen(cmd), reply, &reply_len, NULL);
  if (ret != 0 || strncmp(reply, "OK", 2) != 0)
  {
    wpa_ctrl_close(ctrl);
    return -5;
  }

  // 6. 【关键】强制选择该网络（会自动断开旧连接）
  snprintf(cmd, sizeof(cmd), "SELECT_NETWORK %d", net_id);
  reply_len = sizeof(reply);
  memset(reply, 0, sizeof(reply));
  ret = wpa_ctrl_request(ctrl, cmd, strlen(cmd), reply, &reply_len, NULL);
  if (ret != 0 || strncmp(reply, "OK", 2) != 0)
  {
    wpa_ctrl_close(ctrl);
    return -6;
  }

  // 7. （可选）保存配置
  reply_len = sizeof(reply);
  memset(reply, 0, sizeof(reply));
  wpa_ctrl_request(ctrl, "SAVE_CONFIG", strlen("SAVE_CONFIG"), reply, &reply_len, NULL);
  // SAVE_CONFIG 失败通常不影响临时连接，故不严格检查

  // 8. 关闭控制接口
  wpa_ctrl_close(ctrl);

  return 0; // 成功
}


int WifiManage_pthread_add_wifi(int num)
{
    // 1. 断开当前连接
    WifiManage_pthread_close_wifi();
    sleep(3);

    // 2. 打开控制接口
    const char *ctrl_path = "/var/run/wpa_supplicant/wlan0";
    struct wpa_ctrl *ctrl = wpa_ctrl_open(ctrl_path);
    if (!ctrl) {
        return -1;
    }

    char reply[4096];
    char cmd[256];
    size_t reply_len;
    int ret;

    // 3. 添加新网络
    reply_len = sizeof(reply);
    ret = wpa_ctrl_request(ctrl, "ADD_NETWORK", strlen("ADD_NETWORK"), reply, &reply_len, NULL);
    if (ret != 0) {
        wpa_ctrl_close(ctrl);
        return -2;
    }

    // 4. 解析 network ID
    char *endptr;
    long net_id = strtol(reply, &endptr, 10);
    if (reply == endptr || (*endptr != '\n' && *endptr != '\0')) {
        wpa_ctrl_close(ctrl);
        return -3; // 无效 ID
    }

    // 5. 设置 SSID（十六进制，无引号）
    char ssid_hex[65] = {0}; // 32*2 + '\0'
    ssid_to_hex(G_wifinameset.wifi_info[num].name, ssid_hex, sizeof(ssid_hex));
    if (ssid_hex[0] == '\0') {
        wpa_ctrl_close(ctrl);
        return -4; // SSID 无效
    }

    snprintf(cmd, sizeof(cmd), "SET_NETWORK %ld ssid %s", net_id, ssid_hex);
    reply_len = sizeof(reply);
    ret = wpa_ctrl_request(ctrl, cmd, strlen(cmd), reply, &reply_len, NULL);
    if (ret != 0 || strncmp(reply, "OK", 2) != 0) {
        wpa_ctrl_close(ctrl);
        return -5;
    }

    // 6. 设置 PSK（直接传原始密码，不加引号）
    const char *psk = G_wifinameset.wifi_info[num].password;
    if (!psk || strlen(psk) == 0) {
        wpa_ctrl_close(ctrl);
        return -6; // 密码为空
    }

    // 注意：这里不加引号！wpa_supplicant 会自动处理
    snprintf(cmd, sizeof(cmd), "SET_NETWORK %ld psk \"%s\"", net_id, psk);
    reply_len = sizeof(reply);
    ret = wpa_ctrl_request(ctrl, cmd, strlen(cmd), reply, &reply_len, NULL);
    if (ret != 0 || strncmp(reply, "OK", 2) != 0) {
        wpa_ctrl_close(ctrl);
        return -7;
    }

    // 7. 【关键】选择并连接该网络
    snprintf(cmd, sizeof(cmd), "SELECT_NETWORK %ld", net_id);
    reply_len = sizeof(reply);
    ret = wpa_ctrl_request(ctrl, cmd, strlen(cmd), reply, &reply_len, NULL);
    if (ret != 0 || strncmp(reply, "OK", 2) != 0) {
        wpa_ctrl_close(ctrl);
        return -8;
    }

    // 8. 保存配置（可选）
    reply_len = sizeof(reply);
    wpa_ctrl_request(ctrl, "SAVE_CONFIG", strlen("SAVE_CONFIG"), reply, &reply_len, NULL);
    // 不严格检查 SAVE_CONFIG 结果

    wpa_ctrl_close(ctrl);
    return 0; // 成功
}


// /***************************************************
// 函数名称：WifiManage_pthread_add_wifi()
// 输入参数：
// 返 回 值:
// 功能描述: wifi连接
// ***************************************************/
// int WifiManage_pthread_add_wifi(int num)
// {
// #if MAIN_VERSION == MKS_VERSION
//   // 使用 MKS 主板的代码
//   //================================================

//   //$ wpa_cli -i wlan0 set_network 0 ssid '"name"'
//   //$ wpa_cli -i wlan0 set_network 0 psk '"psk"'
//   //$ wpa_cli -i wlan0 enable_network 0

//   // 断开wifi
//   WifiManage_pthread_close_wifi();
//   sleep(3);

//   char path[64] = {"\0"};
//   sprintf(path, "/var/run/wpa_supplicant/wlan0");

//   static struct wpa_ctrl *mon_conn;
//   mon_conn = wpa_ctrl_open(path);

//   if (!mon_conn)
//   {
//     // printf("wpa_error!\n");
//   }
//   else
//   {
//     // printf("Successful!\n");
//   }

//   char secvBuff[4096] = {"\0"};
//   size_t reply_len;

//   int ret;
//   reply_len = 2048;

//   memset(secvBuff, 0, 4096);

//   char cmd[64];

//   ret = wpa_ctrl_request(mon_conn, "ADD_NETWORK", strlen("ADD_NETWORK"), secvBuff, &reply_len, NULL);
//   if (-2 == ret)
//   {
//   }
//   else if (ret < 0)
//   {
//   }
//   else if (0 == ret)
//   {

//     // printf("ADD_NETWORK: \n");

//     // printf("ssid  %s -- %d", secvBuff, reply_len);

//     // if(strncmp(secvBuff,"OK",2) != 0)
//     // {
//     //   return -1;
//     // }

//     // printf("\n");
//   }

//   memset(secvBuff, 0, 4096);

//   memset(cmd, 0x00, sizeof(cmd));
//   sprintf(cmd, "SET_NETWORK 0 ssid \"%s\"", G_wifinameset.wifi_info[num].name);

//   ret = wpa_ctrl_request(mon_conn, cmd, strlen(cmd), secvBuff, &reply_len, NULL);
//   if (-2 == ret)
//   {
//   }
//   else if (ret < 0)
//   {
//   }
//   else if (0 == ret)
//   {

//     // printf("SCAN_RESULTS: \n");

//     // printf("ssid  %s -- %d", secvBuff, reply_len);

//     if (strncmp(secvBuff, "OK", 2) != 0)
//     {
//       return -1;
//     }

//     // printf("\n");
//   }

//   memset(secvBuff, 0, 4096);

//   memset(cmd, 0x00, sizeof(cmd));
//   sprintf(cmd, "SET_NETWORK 0 psk \"%s\"", G_wifinameset.wifi_info[num].password);

//   ret = wpa_ctrl_request(mon_conn, cmd, strlen(cmd), secvBuff, &reply_len, NULL);
//   if (-2 == ret)
//   {
//   }
//   else if (ret < 0)
//   {
//   }
//   else if (0 == ret)
//   {

//     // printf("SCAN_RESULTS: \n");

//     // printf("psk  %s -- %d", secvBuff, reply_len);

//     if (strncmp(secvBuff, "OK", 2) != 0)
//     {
//       return -1;
//     }

//     // printf("\n");
//   }

//   memset(secvBuff, 0, 4096);

//   memset(cmd, 0x00, sizeof(cmd));
//   snprintf(cmd, sizeof(cmd) - 1, "ENABLE_NETWORK 0");

//   ret = wpa_ctrl_request(mon_conn, cmd, strlen(cmd), secvBuff, &reply_len, NULL);
//   if (-2 == ret)
//   {
//   }
//   else if (ret < 0)
//   {
//   }
//   else if (0 == ret)
//   {

//     // printf("SCAN_RESULTS: \n");

//     // printf("enable  %s -- %d", secvBuff, reply_len);

//     if (strncmp(secvBuff, "OK", 2) != 0)
//     {
//       return -1;
//     }

//     // printf("\n");
//   }

//   memset(secvBuff, 0, 4096);
//   memset(cmd, 0x00, sizeof(cmd));

//   ret = wpa_ctrl_request(mon_conn, "SAVE_CONFIG", strlen("SAVE_CONFIG"), secvBuff, &reply_len, NULL);
//   if (-2 == ret)
//   {
//   }
//   else if (ret < 0)
//   {
//   }
//   else if (0 == ret)
//   {

//     // printf("SAVE_CONFIG: \n");

//     // printf("enable  %s -- %d", secvBuff, reply_len);

//     if (strncmp(secvBuff, "OK", 2) != 0)
//     {
//       return -1;
//     }

//     // printf("\n");
//   }

//   wpa_ctrl_close(mon_conn);

//   return 0;

// #else
//   // 使用自研主板的代码
//   wificonnect(num);
// #endif
// }


