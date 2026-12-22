#include "Global.h"

/***************************************************
函数名称：Usb_pthread
输入参数：
返 回 值:
功能描述:
***************************************************/
// typedef struct
// {
// char name[64];
// char type[16];
// }Word_Name;

// typedef struct
// {
//    Word_Name usb_info[50];
//    char path[128];
//    int sum;
//    int paga;
// }Usb_Name_Set;

void Usb_pthread_pic(const char *filename)
{

  // Utils_sendstring(G_Uartfd, "error", strlen("error"), 0, TRUE);
  usleep(10);
  G_Mode = 2;
  G_Bedmesh = 0;

  int i, j;
  char Lo_path[128];
  char Lo_send[256];
  char Lo_name[128];
  char Lo_png[128];
  char Lo_jpeg[128];

  memset(Lo_png, 0, 128);

#if MAIN_VERSION == MKS_VERSION
  sprintf(Lo_png, "/home/mks/printer_data/gcodes/%s", filename);
#else
  sprintf(Lo_png, "/home/prz/printer_data/gcodes/%s", filename);
#endif

  memset(Lo_jpeg, 0, 128);
  sprintf(Lo_jpeg, "./output.jpg");

  if (utils_pic_new(Lo_png) != 0)
  {
    G_Picsates = 0;
  }
  else
  {
    G_Picsates = 1;
  }

  G_printingdata.win_usb = 0;
  pthread_mutex_lock(&G_UartMute);
  // memset(Lo_send, 0, 256);
  // strcat(Lo_send, "page printplan");
  // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  usleep(10);

  // 图片
  G_Picsend = 1;
  if (G_Picsates == 1)
  {
    if (Utils_pic_send(Lo_jpeg) != 1)
    {
      G_Picsates = 0;
    }
  }
  printf("G_Picsates:%d\n", G_Picsates);
  if (G_Picsates == 1)
  {
    G_Picsates = 1;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "vis exp0,1");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }
  else
  {
    usleep(50000);
    printf("Utils_pic_send(Lo_jpeg) == 0\n");
    G_Picsates = 0;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "vis model,1");
    printf("Lo_send2:%s\n", Lo_send);
    printf("Lo_send2:%s\n", Lo_send);
    printf("Lo_send2:%s\n", Lo_send);
    printf("Lo_send2:%s\n", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(100);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(100);
  }

  G_Picsend = 0;

  sleep(2); // 等待图片发送完成

  pthread_mutex_unlock(&G_UartMute);

  G_Bedmesh = 0; // 不调平

  G_printingdata.win_usb = 0;

  pthread_mutex_lock(&G_UartMute);

  Utils_sendstring(G_Uartfd, "getready.get_num.val=5", strlen("getready.get_num.val=5"), 0, TRUE);

  usleep(10);
  memset(Lo_send, 0, 256);
  strcat(Lo_send, "page getready"); // printing
  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  usleep(10);

  memset(Lo_send, 0, 256);
  sprintf(Lo_send, "t0.txt=\"%d%%\"", 0);
  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

  usleep(10);
  memset(Lo_send, 0, 256);
  strcat(Lo_send, "page getready"); // printing
  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  usleep(10);

  memset(Lo_send, 0, 256);
  sprintf(Lo_send, "t0.txt=\"%d%%\"", 0);
  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

  G_temp_real_time = 1;

  pthread_mutex_unlock(&G_UartMute);
}

extern Usb_Name_Set G_usbnameset;
void *Usb_pthread(void *arg)
{

  while (1)
  {
    // lancaigang240408：升级过程中线程不允许串口屏收发数据
    if (G_UpdateInProcessFlag == 1)
    {
      usleep(10000);
      continue;
    }

    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x01 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 1;
      // printf("usb1\n");
      G_usbnameset.printing = G_usbnameset.paga * 3;
      Usb_pthread_usbSkip(G_usbnameset.paga * 3);
      G_Picsend = 0;

      G_CmdData.states = 0;
    }
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x02 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 2;
      // printf("usb1\n");
      G_usbnameset.printing = G_usbnameset.paga * 3 + 1;
      Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 1);
      G_Picsend = 0;

      G_CmdData.states = 0;
    }
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x03 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 3;
      // printf("usb1\n");
      G_usbnameset.printing = G_usbnameset.paga * 3 + 2;
      Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 2);
      G_Picsend = 0;

      G_CmdData.states = 0;
    }

    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x04 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 4;
      // printf("local\n");
      G_localnameset.printing = G_localnameset.paga * 3;
      Usb_pthread_localSkip(G_localnameset.paga * 3);
      G_Picsend = 0;

      G_CmdData.states = 0;
    }
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x05 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 5;
      // printf("local\n");
      G_localnameset.printing = G_localnameset.paga * 3 + 1;
      Usb_pthread_localSkip(G_localnameset.paga * 3 + 1);
      G_Picsend = 0;

      G_CmdData.states = 0;
    }
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x06 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 6;
      // printf("local\n");
      G_localnameset.printing = G_localnameset.paga * 3 + 2;
      Usb_pthread_localSkip(G_localnameset.paga * 3 + 2);
      G_Picsend = 0;

      G_CmdData.states = 0;
    }

    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x07 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 7;
      // printf("his\n");
      G_hisnameset.printing = G_hisnameset.paga * 3;
      Usb_pthread_hisSkip(G_hisnameset.paga * 3);
      G_Picsend = 0;

      G_CmdData.states = 0;
    }
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x08 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 8;
      // printf("his\n");
      G_hisnameset.printing = G_hisnameset.paga * 3 + 1;
      Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 1);
      G_Picsend = 0;

      G_CmdData.states = 0;
    }
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x09 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 9;
      // printf("his\n");
      G_hisnameset.printing = G_hisnameset.paga * 3 + 2;
      Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 2);
      G_Picsend = 0;

      G_CmdData.states = 0;
    }
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x10 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      // G_First_print = 0;
      // G_printplan_states = 9;
      //  printf("his\n");
      // G_hisnameset.printing = G_hisnameset.paga * 3 + 2;
      Usb_pthread_pic(G_printingdata.print_file_path);
      G_Picsend = 0;

      G_CmdData.states = 0;
    }

    usleep(10000);
  }
}

/***************************************************
函数名称：Usb_pthread_hisSkip
输入参数：页面名字
返 回 值:
功能描述: 历史打印页面
***************************************************/
void Usb_pthread_hisSkip(int num)
{
  G_usb_copy_local_data.state = 0;

  G_Mode = 2;
  G_Bedmesh = 0;

  int i, j;
  char Lo_path[128];
  char Lo_send[256];
  char Lo_name[128];
  char Lo_png[128];
  char Lo_jpeg[128];
  memset(Lo_send, 0, 256);
  char Lo_gcodepath[128];
  memset(Lo_gcodepath, 0, 256);

  memset(Lo_send, 0, 256);
  sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
  Websocket_pthread_client_send(Lo_send);
  usleep(10000);

  colorSet.Auto_Replace_state = 0;
  writeToJsonFile_init();

  if (num < G_hisnameset.sum)
  {

    memset(Lo_send, 0, 256);
    strcat(Lo_send, "{\"id\":49787,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR \\n    BED_MESH_PROFILE LOAD=phrozen\"}}");
    Websocket_pthread_client_send(Lo_send);

    if (G_AMSstate == 1)
    {
      pthread_mutex_lock(&G_UartMute);
      Utils_sendstring(G_Uartfd, "printplan.plan_judge.val=1", strlen("printplan.plan_judge.val=1"), 0, TRUE);
      pthread_mutex_unlock(&G_UartMute);
    }
    else
    {
      pthread_mutex_lock(&G_UartMute);
      Utils_sendstring(G_Uartfd, "printplan.plan_judge.val=0", strlen("printplan.plan_judge.val=0"), 0, TRUE);
      pthread_mutex_unlock(&G_UartMute);
    }

    printf("123G_hisnameset.his_info[num].printname:%s\n", G_hisnameset.his_info[num].printname);
    strcat(Lo_gcodepath, G_hisnameset.his_info[num].printname);
    for (j = 0; j < strlen(Lo_gcodepath); j++)
    {
      if (Lo_gcodepath[j] == '/')
      {
        break;
      }
    }
    if (j > 0 && j != strlen(Lo_gcodepath))
    {
      Lo_gcodepath[j] = '\0';
    }
    else
    {
      memset(Lo_gcodepath, 0, 256);
    }

    // printf("G_hisnameset.his_info[num].name:%s\n", G_hisnameset.his_info[num].name);

    memset(Lo_name, 0, 128);
    for (j = 0; j < strlen(G_hisnameset.his_info[num].name) - 5; j++)
    {
      if (G_hisnameset.his_info[num].name[j] == '.' & G_hisnameset.his_info[num].name[j + 1] == 'g' & G_hisnameset.his_info[num].name[j + 2] == 'c' & G_hisnameset.his_info[num].name[j + 3] == 'o' & G_hisnameset.his_info[num].name[j + 4] == 'd' & G_hisnameset.his_info[num].name[j + 5] == 'e')
      {
        Lo_name[j] = '\0';
        break;
      }
      Lo_name[j] = G_hisnameset.his_info[num].name[j];
    }
    // printf("Lo_name:%s\n", Lo_name);
    // if (strlen(Lo_name) < 32)
    // {
    //   memset(Lo_png, 0, 128);
    //   sprintf(Lo_png, "/home/mks/printer_data/gcodes/%s/.thumbs/%s-240x224.png", Lo_gcodepath, Lo_name);
    //   memset(Lo_jpeg, 0, 128);
    //   sprintf(Lo_jpeg, "/home/mks/printer_data/gcodes/%s/.thumbs/%s-240x224.jpg", Lo_gcodepath, Lo_name);
    //   png_to_jpg(Lo_png, Lo_jpeg);
    // }

    printf("Lo_gcodepath:%s\n", Lo_gcodepath);
    printf("Lo_name:%s\n", Lo_name);

    memset(Lo_png, 0, 128);
    // sprintf(Lo_png, "/home/mks/printer_data/gcodes/%s/%s.gcode", Lo_gcodepath, Lo_name);

#if MAIN_VERSION == MKS_VERSION
    sprintf(Lo_png, "/home/mks/printer_data/gcodes/%s", G_hisnameset.his_info[num].printname);
#else
    sprintf(Lo_png, "/home/prz/printer_data/gcodes/%s", G_hisnameset.his_info[num].printname);
#endif

    memset(Lo_jpeg, 0, 128);
    sprintf(Lo_jpeg, "./output.jpg");

    if (utils_pic_new(Lo_png) != 0)
    {
      G_Picsates = 0;
    }
    else
    {
      G_Picsates = 1;
    }

    G_printingdata.win_usb = 1;
    pthread_mutex_lock(&G_UartMute);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "page printplan");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "printplan.t0.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].name);
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "printplan.t0.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(50000);

    G_Picsend = 1;
    if (G_Picsates == 1)
    {
      if (Utils_pic_send(Lo_jpeg) != 1)
      {
        G_Picsates = 0;
      }
    }
    printf("G_Picsates:%d\n", G_Picsates);
    if (G_Picsates == 1)
    {
      G_Picsates = 1;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "vis exp0,1");
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);
    }
    else
    {
      usleep(50000);
      printf("Utils_pic_send(Lo_jpeg) == 0\n");
      G_Picsates = 0;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "vis model,1");
      printf("Lo_send2:%s\n", Lo_send);
      printf("Lo_send2:%s\n", Lo_send);
      printf("Lo_send2:%s\n", Lo_send);
      printf("Lo_send2:%s\n", Lo_send);
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(100);
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(100);
    }

    G_Picsend = 0;

    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printplan.t3.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_data : G_printingdata.extruder_FahData);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printplan.t4.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater_data : G_printingdata.heater_FahData);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "printplan.t7.txt=\"history\"", strlen("printplan.t7.txt=\"history\""), 0, TRUE);

    memset(G_printingdata.Print_name, 0, 128);
    strcat(G_printingdata.Print_name, G_hisnameset.his_info[num].name);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, "printplan.but.pic=281");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    // strcat(Lo_send, "printplan.pri.pic=284");
    strcat(Lo_send, "print_but.pco=65535");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_BM1\"}}");
    Websocket_pthread_client_send(Lo_send);

    G_Bedmesh = 1;

    Utils_sendstring(G_Uartfd, "printplan.xz.pic=168", strlen("printplan.xz.pic=168"), 0, TRUE);
    usleep(10);

    pthread_mutex_unlock(&G_UartMute);

    // printf("G_hisnameset.his_info[num].printname:%s\n", G_hisnameset.his_info[num].printname);

    G_localnameset.printing = num;
  }
}

/***************************************************
函数名称：Usb_pthread_usbSkip
输入参数：页面名字
返 回 值:
功能描述: 准备打印页面
***************************************************/
void Usb_pthread_usbSkip(int num)
{
  G_usb_copy_local_data.state = 0;

  G_Mode = 0;
  G_Bedmesh = 0;

  int i, j;
  char Lo_path[128];
  char Lo_send[256];
  char Lo_name[128];
  char Lo_png[128];
  char Lo_jpeg[128];
  memset(Lo_send, 0, 256);

  memset(Lo_send, 0, 256);
  sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
  Websocket_pthread_client_send(Lo_send);
  usleep(10000);

  colorSet.Auto_Replace_state = 0;
  writeToJsonFile_init();

  if (num < G_usbnameset.sum)
  {

    if (strcmp(G_usbnameset.usb_info[num].type, "gcode") == 0)
    {

      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":49787,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR \\n    BED_MESH_PROFILE LOAD=phrozen\"}}");
      Websocket_pthread_client_send(Lo_send);

      if (G_AMSstate == 1)
      {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "printplan.plan_judge.val=1", strlen("printplan.plan_judge.val=1"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
      }
      else
      {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "printplan.plan_judge.val=0", strlen("printplan.plan_judge.val=0"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
      }

      printf("1");
      memset(Lo_name, 0, 128);
      for (j = 0; j < strlen(G_usbnameset.usb_info[num].name) - 5; j++)
      {
        if (G_usbnameset.usb_info[num].name[j] == '.' & G_usbnameset.usb_info[num].name[j + 1] == 'g' & G_usbnameset.usb_info[num].name[j + 2] == 'c' & G_usbnameset.usb_info[num].name[j + 3] == 'o' & G_usbnameset.usb_info[num].name[j + 4] == 'd' & G_usbnameset.usb_info[num].name[j + 5] == 'e')
        {
          Lo_name[j] = '\0';
          break;
        }
        Lo_name[j] = G_usbnameset.usb_info[num].name[j];
      }
      printf("2");

      memset(Lo_png, 0, 128);

#if MAIN_VERSION == MKS_VERSION
      sprintf(Lo_png, "/home/mks/printer_data/gcodes/%s/%s.gcode", G_usbnameset.relativepath, Lo_name);
#else
      sprintf(Lo_png, "/home/prz/printer_data/gcodes/%s/%s.gcode", G_usbnameset.relativepath, Lo_name);
#endif

      memset(Lo_jpeg, 0, 128);
      // sprintf(Lo_jpeg, "/home/mks/printer_data/gcodes/%s/.thumbs/%s-240x224.jpg", G_usbnameset.relativepath, Lo_name);
      sprintf(Lo_jpeg, "./output.jpg");

      // png_to_jpg(Lo_png, Lo_jpeg);
      if (utils_pic_new(Lo_png) != 0)
      {
        G_Picsates = 0;
      }
      else
      {
        G_Picsates = 1;
      }

      printf("3");
      G_printingdata.win_usb = 1;
      pthread_mutex_lock(&G_UartMute);
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "page printplan");
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "printplan.t0.txt=\"");
      strcat(Lo_send, G_localnameset.local_info[num].name);
      strcat(Lo_send, "\"");
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

      usleep(10);
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "printplan.t0.txt=\"");
      strcat(Lo_send, G_usbnameset.usb_info[num].name);
      strcat(Lo_send, "\"");
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

      usleep(50000);

      // 图片
      G_Picsend = 1;
      if (G_Picsates == 1)
      {
        if (Utils_pic_send(Lo_jpeg) != 1)
        {
          G_Picsates = 0;
        }
      }
      printf("G_Picsates:%d\n", G_Picsates);
      if (G_Picsates == 1)
      {
        G_Picsates = 1;
        memset(Lo_send, 0, 256);
        strcat(Lo_send, "vis exp0,1");
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(10);
      }
      else
      {
        usleep(50000);
        printf("Utils_pic_send(Lo_jpeg) == 0\n");
        G_Picsates = 0;
        memset(Lo_send, 0, 256);
        strcat(Lo_send, "vis model,1");
        printf("Lo_send2:%s\n", Lo_send);
        printf("Lo_send2:%s\n", Lo_send);
        printf("Lo_send2:%s\n", Lo_send);
        printf("Lo_send2:%s\n", Lo_send);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(100);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(100);
      }

      G_Picsend = 0;

      usleep(10);
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "printplan.t3.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_data : G_printingdata.extruder_FahData);
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "printplan.t4.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater_data : G_printingdata.heater_FahData);
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);
      Utils_sendstring(G_Uartfd, "printplan.t7.txt=\"usb\"", strlen("printplan.t7.txt=\"usb\""), 0, TRUE);

      memset(G_printingdata.Print_name, 0, 128);
      strcat(G_printingdata.Print_name, G_usbnameset.usb_info[num].name);
      usleep(10);

      memset(Lo_send, 0, 256);
      strcat(Lo_send, "printplan.but.pic=281");
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      // strcat(Lo_send, "printplan.pri.pic=284");
      strcat(Lo_send, "print_but.pco=65535");
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_BM1\"}}");
      Websocket_pthread_client_send(Lo_send);

      G_Bedmesh = 1;
      Utils_sendstring(G_Uartfd, "printplan.xz.pic=168", strlen("printplan.xz.pic=168"), 0, TRUE);
      usleep(10);

      pthread_mutex_unlock(&G_UartMute);
      printf("5/n");
      G_usbnameset.printing = num;
    }
    // else if (strcmp(G_usbnameset.usb_info[num].type, "tft") == 0)
    // {
    //   pthread_mutex_lock(&G_UartMute);
    //   Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
    //   Utils_sendstring(G_Uartfd, "p0.pic=63", strlen("p0.pic=63"), 0, TRUE);
    //   memset(G_Updatepath, 0, 200);
    //   sprintf(G_Updatepath, "%s/%s", G_UsbPath, G_usbnameset.usb_info[num].name);
    //   pthread_mutex_unlock(&G_UartMute);
    // }
    else if (strcmp(G_usbnameset.usb_info[num].type, "cfg") == 0)
    {
      printf("cfg\n");
    }
    else if (strcmp(G_usbnameset.usb_info[num].type, "folder") == 0)
    {
      if (strcmp(G_usbnameset.usb_info[num].name, "..") == 0)
      {
        memset(Lo_path, 0, 128);
        strcat(Lo_path, G_usbnameset.path);
        for (i = strlen(Lo_path); i > 0; i--)
        {
          if (G_usbnameset.path[i] == '/')
          {
            Lo_path[i] = 0;
            break;
          }
          else
          {
            Lo_path[i] = 0;
          }
        }
        // printf("Lo_path: %s\n", Lo_path);
        utils_usb_fddir(Lo_path);
        G_usbnameset.paga = 0;
        Usb_pthread_usbSend("usb");
      }
      else
      {

        memset(Lo_path, 0, 128);
        strcat(Lo_path, G_usbnameset.path);
        strcat(Lo_path, "/");
        strcat(Lo_path, G_usbnameset.usb_info[num].name);
        utils_usb_fddir(Lo_path);
        G_usbnameset.paga = 0;
        Usb_pthread_usbSend("usb");
      }
    }
  }
}

/***************************************************
函数名称：Usb_pthread_localSkip
输入参数：页面名字
返 回 值:
功能描述: 本地准备打印页面
***************************************************/
void Usb_pthread_localSkip(int num)
{

  G_Mode = 1;
  G_Bedmesh = 0;

  int i, j;
  char Lo_path[128];
  char Lo_send[256];
  char Lo_name[128];
  char Lo_png[128];
  char Lo_jpeg[128];
  memset(Lo_send, 0, 256);

  memset(Lo_send, 0, 256);
  sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
  Websocket_pthread_client_send(Lo_send);
  usleep(10000);

  colorSet.Auto_Replace_state = 0;
  writeToJsonFile_init();

  if (num < G_localnameset.sum)
  {

    if (strcmp(G_localnameset.local_info[num].type, "gcode") == 0)
    {
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":49787,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR \\n    BED_MESH_PROFILE LOAD=phrozen\"}}");
      Websocket_pthread_client_send(Lo_send);

      if (G_AMSstate == 1)
      {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "printplan.plan_judge.val=1", strlen("printplan.plan_judge.val=1"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
      }
      else
      {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "printplan.plan_judge.val=0", strlen("printplan.plan_judge.val=0"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
      }

      printf("G_localnameset.local_info[num].name:%s\n", G_localnameset.local_info[num].name);
      memset(Lo_name, 0, 128);
      for (j = 0; j < strlen(G_localnameset.local_info[num].name) - 5; j++)
      {
        if (G_localnameset.local_info[num].name[j] == '.' & G_localnameset.local_info[num].name[j + 1] == 'g' & G_localnameset.local_info[num].name[j + 2] == 'c' & G_localnameset.local_info[num].name[j + 3] == 'o' & G_localnameset.local_info[num].name[j + 4] == 'd' & G_localnameset.local_info[num].name[j + 5] == 'e')
        {
          Lo_name[j] = '\0';
          break;
        }
        Lo_name[j] = G_localnameset.local_info[num].name[j];
      }
      // if (strlen(Lo_name) < 32)
      // {
      //   memset(Lo_png, 0, 128);
      //   sprintf(Lo_png, "/home/mks/printer_data/gcodes/%s/.thumbs/%s-240x224.png", G_localnameset.relativepath, Lo_name);
      //   printf("png:%s\n", Lo_png);
      //   memset(Lo_jpeg, 0, 128);
      //   sprintf(Lo_jpeg, "/home/mks/printer_data/gcodes/%s/.thumbs/%s-240x224.jpg", G_localnameset.relativepath, Lo_name);
      //   png_to_jpg(Lo_png, Lo_jpeg);
      // }
      memset(Lo_png, 0, 128);

#if MAIN_VERSION == MKS_VERSION
      sprintf(Lo_png, "/home/mks/printer_data/gcodes/%s/%s.gcode", G_localnameset.relativepath, Lo_name);
#else
      sprintf(Lo_png, "/home/prz/printer_data/gcodes/%s/%s.gcode", G_localnameset.relativepath, Lo_name);
#endif

      memset(Lo_jpeg, 0, 128);
      sprintf(Lo_jpeg, "./output.jpg");

      if (utils_pic_new(Lo_png) != 0)
      {
        G_Picsates = 0;
      }
      else
      {
        G_Picsates = 1;
      }

      G_printingdata.win_usb = 1;
      pthread_mutex_lock(&G_UartMute);
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "page printplan");
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

      usleep(10);
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "printplan.t0.txt=\"");
      strcat(Lo_send, G_localnameset.local_info[num].name);
      strcat(Lo_send, "\"");
      printf("Lo_send1:%s\n", Lo_send);
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

      usleep(50000);

      // 图片
      G_Picsend = 1;
      if (G_Picsates == 1)
      {
        if (Utils_pic_send(Lo_jpeg) != 1)
        {
          G_Picsates = 0;
        }
      }
      printf("G_Picsates:%d\n", G_Picsates);
      if (G_Picsates == 1)
      {
        G_Picsates = 1;
        memset(Lo_send, 0, 256);
        strcat(Lo_send, "vis exp0,1");
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(10);
      }
      else
      {
        usleep(50000);
        printf("Utils_pic_send(Lo_jpeg) == 0\n");
        G_Picsates = 0;
        memset(Lo_send, 0, 256);
        strcat(Lo_send, "vis model,1");
        printf("Lo_send2:%s\n", Lo_send);
        printf("Lo_send2:%s\n", Lo_send);
        printf("Lo_send2:%s\n", Lo_send);
        printf("Lo_send2:%s\n", Lo_send);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(100);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(100);
      }

      G_Picsend = 0;

      usleep(10);
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "printplan.t3.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_data : G_printingdata.extruder_FahData);
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "printplan.t4.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater_data : G_printingdata.heater_FahData);
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);
      Utils_sendstring(G_Uartfd, "printplan.t7.txt=\"local\"", strlen("printplan.t7.txt=\"local\""), 0, TRUE);

      memset(G_printingdata.Print_name, 0, 128);
      strcat(G_printingdata.Print_name, G_localnameset.local_info[num].name);
      usleep(10);

      memset(Lo_send, 0, 256);
      strcat(Lo_send, "printplan.but.pic=281");
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      // strcat(Lo_send, "printplan.pri.pic=284");
      strcat(Lo_send, "print_but.pco=65535");
      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_BM1\"}}");
      Websocket_pthread_client_send(Lo_send);

      G_Bedmesh = 1;
      Utils_sendstring(G_Uartfd, "printplan.xz.pic=168", strlen("printplan.xz.pic=168"), 0, TRUE);
      usleep(10);

      pthread_mutex_unlock(&G_UartMute);

      G_localnameset.printing = num;
    }
    // else if (strcmp(G_localnameset.local_info[num].type, "tft") == 0)
    // {
    //   pthread_mutex_lock(&G_UartMute);
    //   Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
    //   Utils_sendstring(G_Uartfd, "p0.pic=63", strlen("p0.pic=63"), 0, TRUE);
    //   memset(G_Updatepath, 0, 200);
    //   sprintf(G_Updatepath, "%s/%s", G_LocalPath, G_localnameset.local_info[num].name);
    //   pthread_mutex_unlock(&G_UartMute);
    // }
    else if (strcmp(G_localnameset.local_info[num].type, "folder") == 0)
    {
      if (strcmp(G_localnameset.local_info[num].name, "..") == 0)
      {
        memset(Lo_path, 0, 128);
        strcat(Lo_path, G_localnameset.path);
        for (i = strlen(Lo_path); i > 0; i--)
        {
          if (G_localnameset.path[i] == '/')
          {
            Lo_path[i] = 0;
            break;
          }
          else
          {
            Lo_path[i] = 0;
          }
        }
        // printf("Lo_path: %s\n", Lo_path);
        utils_local_fddir(Lo_path);
        G_localnameset.paga = 0;
        Usb_pthread_localSend("local");
      }
      else
      {

        memset(Lo_path, 0, 128);
        strcat(Lo_path, G_localnameset.path);
        strcat(Lo_path, "/");
        strcat(Lo_path, G_localnameset.local_info[num].name);
        utils_local_fddir(Lo_path);
        G_localnameset.paga = 0;
        Usb_pthread_localSend("local");
      }
    }
  }
}

/***************************************************
函数名称：int Usb_pthread_usbSend()
输入参数：页面名字
返 回 值:
功能描述: 发信息到屏幕
***************************************************/
void Usb_pthread_usbSend(char pagetable[])
{

  char Lo_send[256];
  memset(Lo_send, 0, 256);
  int num, i;
  char *Lo_path = NULL;
  Lo_path = G_usbnameset.path;
  Lo_path = Lo_path + 29;

  pthread_mutex_lock(&G_UartMute);

  memset(Lo_send, 0, 256);
  strcat(Lo_send, pagetable);
  strcat(Lo_send, ".path.txt=\"");
  // strcat(Lo_send, G_usbnameset.path);
  strcat(Lo_send, Lo_path);
  strcat(Lo_send, "\"");
  // printf("asd:%s", Lo_send);
  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  usleep(10);

  num = G_usbnameset.paga * 3;

  if (num < G_usbnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis p0,1", strlen("vis p0,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis usb1,1", strlen("vis usb1,1"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ut1.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].name);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".t0.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].type);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.p0.pic=%d", pagetable, G_usbnameset.usb_info[num].pic);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis p0,0", strlen("vis p0,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis usb1,0", strlen("vis usb1,0"), 0, TRUE);
    usleep(10);

    Utils_sendstring(G_Uartfd, "p0.pic=112", strlen("p0.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ut1.txt=\"           ");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".t0.txt=\"");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);

  num = G_usbnameset.paga * 3 + 1;

  if (num < G_usbnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis p1,1", strlen("vis p1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis usb2,1", strlen("vis usb2,1"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ut2.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].name);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".t1.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].type);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.p1.pic=%d", pagetable, G_usbnameset.usb_info[num].pic);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis p1,0", strlen("vis p1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis usb2,0", strlen("vis usb2,0"), 0, TRUE);
    usleep(10);

    Utils_sendstring(G_Uartfd, "p1.pic=112", strlen("p1.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ut2.txt=\"           ");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".t1.txt=\"");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }
  usleep(10);

  num = G_usbnameset.paga * 3 + 2;

  if (num < G_usbnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis p2,1", strlen("vis p2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis usb3,1", strlen("vis usb3,1"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ut3.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].name);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".t2.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].type);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.p2.pic=%d", pagetable, G_usbnameset.usb_info[num].pic);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis p2,0", strlen("vis p2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis usb3,0", strlen("vis usb3,0"), 0, TRUE);
    usleep(10);

    Utils_sendstring(G_Uartfd, "p2.pic=112", strlen("p2.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ut3.txt=\"           ");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".t2.txt=\"");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);
  if (G_usbnameset.paga == 0)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b0.pic=29", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b0.pic2=29", pagetable);
    // printf("asd:%s", Lo_send);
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
  if (((G_usbnameset.paga + 1) * 3) >= G_usbnameset.sum)
  {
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
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=27", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=320", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  pthread_mutex_unlock(&G_UartMute);
}

/***************************************************
函数名称：int Usb_pthread_localSend() 本地文档
输入参数：页面名字
返 回 值:
功能描述: 发信息到屏幕
***************************************************/
void Usb_pthread_localSend(char pagetable[])
{

  char Lo_send[256];
  memset(Lo_send, 0, 256);
  int num, i;
  char *Lo_path = NULL;
  Lo_path = G_localnameset.path;
  Lo_path = Lo_path + 29;

  pthread_mutex_lock(&G_UartMute);

  memset(Lo_send, 0, 256);
  strcat(Lo_send, pagetable);
  strcat(Lo_send, ".lolpath.txt=\"");
  // strcat(Lo_send, G_usbnameset.path);
  strcat(Lo_send, Lo_path);
  strcat(Lo_send, "\"");
  // printf("asd:%s", Lo_send);
  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  usleep(10);

  num = G_localnameset.paga * 3;

  if (num < G_localnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis pl0,1", strlen("vis pl0,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis lol1,1", strlen("vis lol1,1"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".lt1.txt=\"");
    // if (strlen(G_localnameset.local_info[num].name) > 25)
    // {
    //   strncat(Lo_send, G_localnameset.local_info[num].name,25);
    //   strcat(Lo_send, "...");
    // }
    // else
    // {
    //   strcat(Lo_send, G_localnameset.local_info[num].name);
    // }
    strcat(Lo_send, G_localnameset.local_info[num].name);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tl0.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].type);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "pl0.pic=%d", G_localnameset.local_info[num].pic);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis pl0,0", strlen("vis pl0,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis lol1,0", strlen("vis lol1,0"), 0, TRUE);
    usleep(10);

    Utils_sendstring(G_Uartfd, "pl0.pic=112", strlen("pl0.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".lt1.txt=\"           ");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tl0.txt=\"");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);

  num = G_localnameset.paga * 3 + 1;

  if (num < G_localnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis pl1,1", strlen("vis pl1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis lol2,1", strlen("vis lol2,1"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".lt2.txt=\"");
    // if (strlen( G_localnameset.local_info[num].name) > 25)
    // {
    //   strncat(Lo_send, G_localnameset.local_info[num].name,25);
    //   strcat(Lo_send, "...");
    // }
    // else
    // {
    //   strcat(Lo_send, G_localnameset.local_info[num].name);
    // }
    strcat(Lo_send, G_localnameset.local_info[num].name);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tl1.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].type);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "pl1.pic=%d", G_localnameset.local_info[num].pic);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis pl1,0", strlen("vis pl1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis lol2,0", strlen("vis lol2,0"), 0, TRUE);
    usleep(10);

    Utils_sendstring(G_Uartfd, "pl1.pic=112", strlen("pl1.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".lt2.txt=\"           ");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tl1.txt=\"");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }
  usleep(10);

  num = G_localnameset.paga * 3 + 2;

  if (num < G_localnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis pl2,1", strlen("vis pl2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis lol3,1", strlen("vis lol3,1"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".lt3.txt=\"");
    // if (strlen( G_localnameset.local_info[num].name) > 25)
    // {
    //   strncat(Lo_send, G_localnameset.local_info[num].name,25);
    //   strcat(Lo_send, "...");
    // }
    // else
    // {
    //   strcat(Lo_send, G_localnameset.local_info[num].name);
    // }
    strcat(Lo_send, G_localnameset.local_info[num].name);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tl2.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].type);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "pl2.pic=%d", G_localnameset.local_info[num].pic);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis pl2,0", strlen("vis pl2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis lol3,0", strlen("vis lol3,0"), 0, TRUE);
    usleep(10);

    Utils_sendstring(G_Uartfd, "pl2.pic=112", strlen("pl2.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".lt3.txt=\"           ");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tl2.txt=\"");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  usleep(10);
  if (G_localnameset.paga == 0)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b2.pic=29", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b2.pic2=29", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b2.pic=28", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b2.pic2=319", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);

  if (((G_localnameset.paga + 1) * 3) >= G_localnameset.sum)
  {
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
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=27", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=320", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  pthread_mutex_unlock(&G_UartMute);
}

/***************************************************
函数名称：int Usb_pthread_hisSend() 历史文档
输入参数：页面名字
返 回 值:
功能描述: 发信息到屏幕    history
***************************************************/
void Usb_pthread_hisSend(char pagetable[])
{

  char Lo_send[256];
  memset(Lo_send, 0, 256);
  int num, i;
  char *Lo_path = NULL;
  Lo_path = G_hisnameset.path;
  Lo_path = Lo_path + 29;

  pthread_mutex_lock(&G_UartMute);

  num = G_hisnameset.paga * 3;

  if (num < G_hisnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis h1,1", strlen("vis h1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis hp1,1", strlen("vis hp1,1"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h1.pic=%d", pagetable, G_hisnameset.his_info[num].p_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp1.pic=%d", pagetable, G_hisnameset.his_info[num].hp_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.s1.pic=%d", pagetable, G_hisnameset.his_info[num].status_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.st1.pic=%d", pagetable, G_hisnameset.his_info[num].status_char);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name1.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name1_c.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data1.txt=\"%d/%02d/%02d\"", pagetable, G_hisnameset.his_info[num].Year, G_hisnameset.his_info[num].Mon, G_hisnameset.his_info[num].Day);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime1.txt=\"%02d:%02d:%02d\"", pagetable, G_hisnameset.his_info[num].Hour, G_hisnameset.his_info[num].Min, G_hisnameset.his_info[num].Second);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis s1,1", strlen("vis s1,1"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis st1,1", strlen("vis st1,1"), 0, TRUE);
    // usleep(10);
  }
  else
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis h1,0", strlen("vis h1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis hp1,0", strlen("vis hp1,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis s1,0", strlen("vis s1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis t1,0", strlen("vis t1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis st1,0", strlen("vis st1,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h1.pic=%d", pagetable, 250);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp1.pic=%d", pagetable, 112);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name1.txt=\"  ");
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name1_c.txt=\"  ");
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data1.txt=\"  \"", pagetable);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime1.txt=\"  \"", pagetable);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }
  usleep(10);

  num = G_hisnameset.paga * 3 + 1;

  if (num < G_hisnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis h2,1", strlen("vis h2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis hp2,1", strlen("vis hp2,1"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h2.pic=%d", pagetable, G_hisnameset.his_info[num].p_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp2.pic=%d", pagetable, G_hisnameset.his_info[num].hp_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.s2.pic=%d", pagetable, G_hisnameset.his_info[num].status_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.st2.pic=%d", pagetable, G_hisnameset.his_info[num].status_char);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name2.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name2_c.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data2.txt=\"%d/%02d/%02d\"", pagetable, G_hisnameset.his_info[num].Year, G_hisnameset.his_info[num].Mon, G_hisnameset.his_info[num].Day);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime2.txt=\"%02d:%02d:%02d\"", pagetable, G_hisnameset.his_info[num].Hour, G_hisnameset.his_info[num].Min, G_hisnameset.his_info[num].Second);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis s2,1", strlen("vis s2,1"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis t2,1", strlen("vis t2,1"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis st2,1", strlen("vis st2,1"), 0, TRUE);
    // usleep(10);
  }
  else
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis h2,0", strlen("vis h2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis hp2,0", strlen("vis hp2,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis s2,0", strlen("vis s2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis t2,0", strlen("vis t2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis st2,0", strlen("vis st2,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h2.pic=%d", pagetable, 250);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp2.pic=%d", pagetable, 112);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name2.txt=\"  ");
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name2_c.txt=\"  ");
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data2.txt=\"  \"", pagetable);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime2.txt=\"  \"", pagetable);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }
  usleep(10);

  num = G_hisnameset.paga * 3 + 2;

  if (num < G_hisnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis h3,1", strlen("vis h3,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis hp3,1", strlen("vis hp3,1"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h3.pic=%d", pagetable, G_hisnameset.his_info[num].p_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp3.pic=%d", pagetable, G_hisnameset.his_info[num].hp_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.s3.pic=%d", pagetable, G_hisnameset.his_info[num].status_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.st3.pic=%d", pagetable, G_hisnameset.his_info[num].status_char);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name3.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name3_c.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data3.txt=\"%d/%02d/%02d\"", pagetable, G_hisnameset.his_info[num].Year, G_hisnameset.his_info[num].Mon, G_hisnameset.his_info[num].Day);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime3.txt=\"%02d:%02d:%02d\"", pagetable, G_hisnameset.his_info[num].Hour, G_hisnameset.his_info[num].Min, G_hisnameset.his_info[num].Second);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis s3,1", strlen("vis s3,1"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis t3,1", strlen("vis t3,1"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis st3,1", strlen("vis st3,1"), 0, TRUE);
    // usleep(10);
  }
  else
  {
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis h3,0", strlen("vis h3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis hp3,0", strlen("vis hp3,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis s3,0", strlen("vis s3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis t3,0", strlen("vis t3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis st3,0", strlen("vis st3,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h3.pic=%d", pagetable, 250);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp3.pic=%d", pagetable, 112);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name3.txt=\"  ");
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name3_c.txt=\"  ");
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data3.txt=\"  \"", pagetable);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime3.txt=\"  \"", pagetable);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }

  usleep(10);
  if (G_hisnameset.paga == 0)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=29", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=29", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=28", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=319", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);

  if (((G_hisnameset.paga + 1) * 3) >= G_hisnameset.sum)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=26", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=26", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=27", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=320", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  pthread_mutex_unlock(&G_UartMute);
}

/***************************************************
函数名称：int Usb_pthread_localchooseSend() 本地文档
输入参数：页面选择
返 回 值:
功能描述: 发信息到屏幕
***************************************************/
void Usb_pthread_localchooseSend(char pagetable[])
{

  char Lo_send[256];
  memset(Lo_send, 0, 256);
  int num, i;
  char *Lo_path = NULL;
  Lo_path = G_localnameset.path;
  Lo_path = Lo_path + 29;

  pthread_mutex_lock(&G_UartMute);

  if (G_choosedata_multi_local.sum > 0)
  {
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "del.pic=165", strlen("del.pic=165"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "del.pic2=166", strlen("del.pic2=166"), 0, TRUE);
    usleep(10);

    if (G_usbstates == 1)
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "cp.pic=162", strlen("cp.pic=162"), 0, TRUE);
      // usleep(10);
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "cp.pic2=163", strlen("cp.pic2=163"), 0, TRUE);
      usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "cp.pic=164", strlen("cp.pic=164"), 0, TRUE);
      // usleep(10);
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "cp.pic2=164", strlen("cp.pic2=164"), 0, TRUE);
      usleep(10);
    }
  }
  else
  {
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "del.pic=167", strlen("del.pic=167"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "del.pic2=167", strlen("del.pic2=167"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "cp.pic=164", strlen("cp.pic=164"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "cp.pic2=164", strlen("cp.pic2=164"), 0, TRUE);
    usleep(10);
  }

  memset(Lo_send, 0, 256);
  strcat(Lo_send, pagetable);
  strcat(Lo_send, ".chpath.txt=\"");
  // strcat(Lo_send, G_localnameset.path);
  strcat(Lo_send, Lo_path);
  strcat(Lo_send, "\"");
  // printf("asd:%s", Lo_send);
  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  usleep(10);

  num = G_localnameset.paga * 3;

  if (num < G_localnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x1,1", strlen("vis x1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis zx1,1", strlen("vis zx1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis px1,1", strlen("vis px1,1"), 0, TRUE);
    usleep(10);

    if (G_choosedata_multi_local.G_choosedata[G_localnameset.paga * 3 + 0] == 1)
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x1.pic=75", strlen("x1.pic=75"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "zx1.pic=168", strlen("zx1.pic=168"), 0, TRUE);
      usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x1.pic=76", strlen("x1.pic=76"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "zx1.pic=169", strlen("zx1.pic=169"), 0, TRUE);
      usleep(10);
    }

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt1.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].name);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx1.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].type);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px1.pic=%d", pagetable, G_localnameset.local_info[num].pic);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis zx1,1", strlen("vis zx1,1"), 0, TRUE);
  }
  else
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x1,0", strlen("vis x1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis zx1,0", strlen("vis zx1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis px1,0", strlen("vis px1,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x1.pic=%d", 76);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis zx1,0", strlen("vis zx1,0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "px1.pic=112", strlen("px1.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt1.txt=\"           ");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx1.txt=\"");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);

  num = G_localnameset.paga * 3 + 1;

  if (num < G_localnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x2,1", strlen("vis x2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis zx2,1", strlen("vis zx2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis px2,1", strlen("vis px2,1"), 0, TRUE);
    usleep(10);

    if (G_choosedata_multi_local.G_choosedata[G_localnameset.paga * 3 + 1] == 1)
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x2.pic=75", strlen("x2.pic=75"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "zx2.pic=168", strlen("zx2.pic=168"), 0, TRUE);
      usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x2.pic=76", strlen("x2.pic=76"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "zx2.pic=169", strlen("zx2.pic=169"), 0, TRUE);
      usleep(10);
    }

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt2.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].name);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx2.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].type);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px2.pic=%d", pagetable, G_localnameset.local_info[num].pic);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis zx2,1", strlen("vis zx2,1"), 0, TRUE);
  }
  else
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x2,0", strlen("vis x2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis zx2,0", strlen("vis zx2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis px2,0", strlen("vis px2,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x2.pic=%d", 76);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis zx2,0", strlen("vis zx2,0"), 0, TRUE);
    usleep(10);

    Utils_sendstring(G_Uartfd, "px2.pic=112", strlen("px2.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt2.txt=\"           ");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx2.txt=\"");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }
  usleep(10);

  num = G_localnameset.paga * 3 + 2;

  if (num < G_localnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x3,1", strlen("vis x3,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis zx3,1", strlen("vis zx3,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis px3,1", strlen("vis px3,1"), 0, TRUE);
    usleep(10);

    if (G_choosedata_multi_local.G_choosedata[G_localnameset.paga * 3 + 2] == 1)
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x3.pic=75", strlen("x3.pic=75"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "zx3.pic=168", strlen("zx3.pic=168"), 0, TRUE);
      usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x3.pic=76", strlen("x3.pic=76"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "zx3.pic=169", strlen("zx3.pic=169"), 0, TRUE);
      usleep(10);
    }

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt3.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].name);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx3.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].type);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px3.pic=%d", pagetable, G_localnameset.local_info[num].pic);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis zx3,1", strlen("vis zx3,1"), 0, TRUE);
  }
  else
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x3,0", strlen("vis x3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis zx3,0", strlen("vis zx3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis px3,0", strlen("vis px3,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x3.pic=%d", 76);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "vis zx3,0", strlen("vis zx3,0"), 0, TRUE);
    usleep(10);
    Utils_sendstring(G_Uartfd, "px3.pic=112", strlen("px3.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt3.txt=\"           ");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx3.txt=\"");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);
  if (G_localnameset.paga == 0)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=29", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=29", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=28", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=319", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);
  if (((G_localnameset.paga + 1) * 3) >= G_localnameset.sum)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic=26", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic2=26", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic=27", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic2=320", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  pthread_mutex_unlock(&G_UartMute);
}

/***************************************************
函数名称：int Usb_pthread_usbchooseSend()
输入参数：页面名字
返 回 值:
功能描述: 发信息到屏幕
***************************************************/
void Usb_pthread_usbchooseSend(char pagetable[])
{

  char Lo_send[256];
  memset(Lo_send, 0, 256);
  int num, i;
  char *Lo_path = NULL;
  Lo_path = G_usbnameset.path;
  Lo_path = Lo_path + 29;

  pthread_mutex_lock(&G_UartMute);

  if (G_choosedata_multi_usb.sum > 0)
  {
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "del.pic=165", strlen("del.pic=165"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "del.pic2=166", strlen("del.pic2=166"), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "cp.pic=162", strlen("cp.pic=162"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "cp.pic2=163", strlen("cp.pic2=163"), 0, TRUE);
    // usleep(10);
  }
  else
  {
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "del.pic=167", strlen("del.pic=167"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "del.pic2=167", strlen("del.pic2=167"), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "cp.pic=164", strlen("cp.pic=164"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "cp.pic2=164", strlen("cp.pic2=164"), 0, TRUE);
    // usleep(10);
  }

  memset(Lo_send, 0, 256);
  strcat(Lo_send, pagetable);
  strcat(Lo_send, ".chpath.txt=\"");
  // strcat(Lo_send, G_usbnameset.path);
  strcat(Lo_send, Lo_path);
  strcat(Lo_send, "\"");
  // printf("asd:%s", Lo_send);
  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  // usleep(10);

  num = G_usbnameset.paga * 3;

  if (num < G_usbnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x1,1", strlen("vis x1,1"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis zx1,1", strlen("vis zx1,1"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis px1,1", strlen("vis px1,1"), 0, TRUE);
    // usleep(10);

    if (G_choosedata_multi_usb.G_choosedata[G_usbnameset.paga * 3 + 0] == 1)
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x1.pic=75", strlen("x1.pic=75"), 0, TRUE);
      // usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "zx1.pic=168", strlen("zx1.pic=168"), 0, TRUE);
      // usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x1.pic=76", strlen("x1.pic=76"), 0, TRUE);
      // usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "zx1.pic=169", strlen("zx1.pic=169"), 0, TRUE);
      // usleep(10);
    }

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt1.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].name);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx1.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].type);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px1.pic=%d", pagetable, G_usbnameset.usb_info[num].pic);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);
    Utils_sendstring(G_Uartfd, "vis zx1,1", strlen("vis zx1,1"), 0, TRUE);
  }
  else
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x1,0", strlen("vis x1,0"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis zx1,0", strlen("vis zx1,0"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis px1,0", strlen("vis px1,0"), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x1.pic=%d", 76);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);
    Utils_sendstring(G_Uartfd, "vis zx1,0", strlen("vis zx1,0"), 0, TRUE);
    // usleep(10);
    Utils_sendstring(G_Uartfd, "px1.pic=112", strlen("px1.pic=112"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt1.txt=\"           ");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx1.txt=\"");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  // usleep(10);

  num = G_usbnameset.paga * 3 + 1;

  if (num < G_usbnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x2,1", strlen("vis x2,1"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis zx2,1", strlen("vis zx2,1"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis px2,1", strlen("vis px2,1"), 0, TRUE);
    // usleep(10);

    if (G_choosedata_multi_usb.G_choosedata[G_usbnameset.paga * 3 + 1] == 1)
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x2.pic=75", strlen("x2.pic=75"), 0, TRUE);
      // usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "zx2.pic=168", strlen("zx2.pic=168"), 0, TRUE);
      // usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x2.pic=76", strlen("x2.pic=76"), 0, TRUE);
      // usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "zx2.pic=169", strlen("zx2.pic=169"), 0, TRUE);
      // usleep(10);
    }

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt2.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].name);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx2.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].type);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px2.pic=%d", pagetable, G_usbnameset.usb_info[num].pic);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);
    Utils_sendstring(G_Uartfd, "vis zx2,1", strlen("vis zx2,1"), 0, TRUE);
  }
  else
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x2,0", strlen("vis x2,0"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis zx2,0", strlen("vis zx2,0"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis px2,0", strlen("vis px2,0"), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x2.pic=%d", 76);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    Utils_sendstring(G_Uartfd, "vis zx2,0", strlen("vis zx2,0"), 0, TRUE);
    // usleep(10);

    Utils_sendstring(G_Uartfd, "px2.pic=112", strlen("px2.pic=112"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt2.txt=\"           ");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx2.txt=\"");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);
  }

  num = G_usbnameset.paga * 3 + 2;

  if (num < G_usbnameset.sum)
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x3,1", strlen("vis x3,1"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis zx3,1", strlen("vis zx3,1"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis px3,1", strlen("vis px3,1"), 0, TRUE);
    // usleep(10);

    if (G_choosedata_multi_usb.G_choosedata[G_usbnameset.paga * 3 + 2] == 1)
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x3.pic=75", strlen("x3.pic=75"), 0, TRUE);
      // usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "zx3.pic=168", strlen("zx3.pic=168"), 0, TRUE);
      // usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x3.pic=76", strlen("x3.pic=76"), 0, TRUE);
      // usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "zx3.pic=169", strlen("zx3.pic=169"), 0, TRUE);
      // usleep(10);
    }

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt3.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].name);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx3.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].type);
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px3.pic=%d", pagetable, G_usbnameset.usb_info[num].pic);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);
    Utils_sendstring(G_Uartfd, "vis zx3,1", strlen("vis zx3,1"), 0, TRUE);
  }
  else
  {

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x3,0", strlen("vis x3,0"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis zx3,0", strlen("vis zx3,0"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis px3,0", strlen("vis px3,0"), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x3.pic=%d", 76);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);
    Utils_sendstring(G_Uartfd, "vis zx3,0", strlen("vis zx3,0"), 0, TRUE);
    // usleep(10);
    Utils_sendstring(G_Uartfd, "px3.pic=112", strlen("px3.pic=112"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt3.txt=\"           ");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx3.txt=\"");
    strcat(Lo_send, "\"");
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  if (G_usbnameset.paga == 0)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=29", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=29", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=28", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=319", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);
  if (((G_usbnameset.paga + 1) * 3) >= G_usbnameset.sum)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic=26", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic2=26", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic=27", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic2=320", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  pthread_mutex_unlock(&G_UartMute);
}

/***************************************************
函数名称：int Usb_pthread_hischooseSend() 历史文档
输入参数：页面名字
返 回 值:
功能描述: 发信息到屏幕    history
***************************************************/
void Usb_pthread_hischooseSend(char pagetable[])
{

  char Lo_send[256];
  memset(Lo_send, 0, 256);
  int num, i;
  char *Lo_path = NULL;
  Lo_path = G_hisnameset.path;
  Lo_path = Lo_path + 29;

  pthread_mutex_lock(&G_UartMute);

  if (G_choosedata_multi_his.sum > 0)
  {
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "del.pic=165", strlen("del.pic=165"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "del.pic2=166", strlen("del.pic2=166"), 0, TRUE);
    usleep(10);
  }
  else
  {
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "del.pic=167", strlen("del.pic=167"), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "del.pic2=167", strlen("del.pic2=167"), 0, TRUE);
    usleep(10);
  }

  num = G_hisnameset.paga * 3;

  if (num < G_hisnameset.sum)
  {
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis h1,1", strlen("vis h1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis hp1,1", strlen("vis hp1,1"), 0, TRUE);
    usleep(10);

    // memset(Lo_send, 0, 256);
    // sprintf(Lo_send, "%s.h1.pic=%d", pagetable, 250);
    // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    if (G_choosedata_multi_his.G_choosedata[G_hisnameset.paga * 3 + 0] == 1)
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "h1.pic=249", strlen("h1.pic=249"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x1.pic=168", strlen("x1.pic=168"), 0, TRUE);
      usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "h1.pic=250", strlen("h1.pic=250"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x1.pic=169", strlen("x1.pic=169"), 0, TRUE);
      usleep(10);
    }

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp1.pic=%d", pagetable, G_hisnameset.his_info[num].hp_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.s1.pic=%d", pagetable, G_hisnameset.his_info[num].status_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.st1.pic=%d", pagetable, G_hisnameset.his_info[num].status_char);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name1.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name1_c.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data1.txt=\"%d/%02d/%02d\"", pagetable, G_hisnameset.his_info[num].Year, G_hisnameset.his_info[num].Mon, G_hisnameset.his_info[num].Day);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime1.txt=\"%02d:%02d:%02d\"", pagetable, G_hisnameset.his_info[num].Hour, G_hisnameset.his_info[num].Min, G_hisnameset.his_info[num].Second);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis s1,1", strlen("vis s1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis st1,1", strlen("vis st1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x1,1", strlen("vis x1,1"), 0, TRUE);
    usleep(10);
  }
  else
  {
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis h1,0", strlen("vis h1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis hp1,0", strlen("vis hp1,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis s1,0", strlen("vis s1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis t1,0", strlen("vis t1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis st1,0", strlen("vis st1,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h1.pic=%d", pagetable, 250);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp1.pic=%d", pagetable, 112);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name1.txt=\"  ");
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name1_c.txt=\"  ");
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data1.txt=\"  \"", pagetable);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime1.txt=\"  \"", pagetable);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x1,0", strlen("vis x1,0"), 0, TRUE);
    usleep(10);
  }
  usleep(10);

  num = G_hisnameset.paga * 3 + 1;

  if (num < G_hisnameset.sum)
  {
    // memset(Lo_send, 0, 256);
    // sprintf(Lo_send, "%s.h2.pic=%d", pagetable, 250);
    // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis h2,1", strlen("vis h2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis hp2,1", strlen("vis hp2,1"), 0, TRUE);
    usleep(10);

    if (G_choosedata_multi_his.G_choosedata[G_hisnameset.paga * 3 + 1] == 1)
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "h2.pic=249", strlen("h2.pic=249"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x2.pic=168", strlen("x2.pic=168"), 0, TRUE);
      usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x2.pic=169", strlen("x2.pic=169"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "h2.pic=250", strlen("h2.pic=250"), 0, TRUE);
      usleep(10);
    }

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp2.pic=%d", pagetable, G_hisnameset.his_info[num].hp_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.s2.pic=%d", pagetable, G_hisnameset.his_info[num].status_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.st2.pic=%d", pagetable, G_hisnameset.his_info[num].status_char);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name2.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name2_c.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data2.txt=\"%d/%02d/%02d\"", pagetable, G_hisnameset.his_info[num].Year, G_hisnameset.his_info[num].Mon, G_hisnameset.his_info[num].Day);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime2.txt=\"%02d:%02d:%02d\"", pagetable, G_hisnameset.his_info[num].Hour, G_hisnameset.his_info[num].Min, G_hisnameset.his_info[num].Second);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis s2,1", strlen("vis s2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis t2,1", strlen("vis t2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis st2,1", strlen("vis st2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x2,1", strlen("vis x2,1"), 0, TRUE);
    usleep(10);
  }
  else
  {
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis h2,0", strlen("vis h2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis hp2,0", strlen("vis hp2,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis s2,0", strlen("vis s2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis t2,0", strlen("vis t2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis st2,0", strlen("vis st2,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h2.pic=%d", pagetable, 250);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp2.pic=%d", pagetable, 112);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name2.txt=\"  ");
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name2_c.txt=\"  ");
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data2.txt=\"  \"", pagetable);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime2.txt=\"  \"", pagetable);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x2,0", strlen("vis x2,0"), 0, TRUE);
    usleep(10);
  }
  usleep(10);

  num = G_hisnameset.paga * 3 + 2;

  if (num < G_hisnameset.sum)
  {
    // memset(Lo_send, 0, 256);
    // sprintf(Lo_send, "%s.h3.pic=%d", pagetable, 250);
    // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis h3,1", strlen("vis h3,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis hp3,1", strlen("vis hp3,1"), 0, TRUE);
    usleep(10);

    if (G_choosedata_multi_his.G_choosedata[G_hisnameset.paga * 3 + 2] == 1)
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "h3.pic=249", strlen("h3.pic=249"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x3.pic=168", strlen("x3.pic=168"), 0, TRUE);
      usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "h3.pic=250", strlen("h3.pic=250"), 0, TRUE);
      usleep(10);
      memset(Lo_send, 0, 256);
      Utils_sendstring(G_Uartfd, "x3.pic=169", strlen("x3.pic=169"), 0, TRUE);
      usleep(10);
    }

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp3.pic=%d", pagetable, G_hisnameset.his_info[num].hp_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.s3.pic=%d", pagetable, G_hisnameset.his_info[num].status_pic);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.st3.pic=%d", pagetable, G_hisnameset.his_info[num].status_char);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name3.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name3_c.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data3.txt=\"%d/%02d/%02d\"", pagetable, G_hisnameset.his_info[num].Year, G_hisnameset.his_info[num].Mon, G_hisnameset.his_info[num].Day);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime3.txt=\"%02d:%02d:%02d\"", pagetable, G_hisnameset.his_info[num].Hour, G_hisnameset.his_info[num].Min, G_hisnameset.his_info[num].Second);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis s3,1", strlen("vis s3,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis t3,1", strlen("vis t3,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis st3,1", strlen("vis st3,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x3,1", strlen("vis x3,1"), 0, TRUE);
    usleep(10);
  }
  else
  {
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis h3,0", strlen("vis h3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis hp3,0", strlen("vis hp3,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis s3,0", strlen("vis s3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis t3,0", strlen("vis t3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis st3,0", strlen("vis st3,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h3.pic=%d", pagetable, 250);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h3.pic=%d", pagetable, 112);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name3.txt=\"  ");
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name3_c.txt=\"  ");
    strcat(Lo_send, "\"");
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data3.txt=\"  \"", pagetable);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime3.txt=\"  \"", pagetable);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    Utils_sendstring(G_Uartfd, "vis x3,0", strlen("vis x3,0"), 0, TRUE);
    usleep(10);
  }

  usleep(10);
  if (G_hisnameset.paga == 0)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=29", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=29", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=28", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=319", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);

  if (((G_hisnameset.paga + 1) * 3) >= G_hisnameset.sum)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=26", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=26", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=27", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=320", pagetable);
    // printf("asd:%s", Lo_send);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  pthread_mutex_unlock(&G_UartMute);
}
