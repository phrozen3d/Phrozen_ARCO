/*
*********************************************************************
作者: lancaigang260324
文件: Usb_pthread.c
功能: USB/本地/历史文件浏览与打印准备模块
       本文件实现3D打印机文件管理系统的核心功能，主要包括:
       1. USB存储设备文件浏览 - 读取USB中的gcode文件并显示在串口屏上
       2. 本地存储文件浏览 - 读取打印机本地存储的gcode文件
       3. 历史打印记录管理 - 显示和选择历史打印过的文件
       4. 打印预览图片处理 - 提取gcode缩略图并发送到串口屏显示
       5. 文件选择与多选功能 - 支持单选和批量选择文件进行操作
       6. 串口屏UI通信 - 通过串口协议更新陶晶驰串口屏界面
       
       函数列表:
       - Usb_pthread_pic: 打印预览图片发送
       - Usb_pthread: USB线程主循环
       - Usb_pthread_hisSkip: 历史文件选择跳转
       - Usb_pthread_usbSkip: USB文件选择跳转
       - Usb_pthread_localSkip: 本地文件选择跳转
       - Usb_pthread_usbSend: USB文件列表显示
       - Usb_pthread_localSend: 本地文件列表显示
       - Usb_pthread_hisSend: 历史记录列表显示
       - Usb_pthread_localchooseSend: 本地文件多选界面
       - usb_pthread_usbfile_choose_send: USB文件多选界面
       - Usb_pthread_hischooseSend: 历史文件多选界面
       
       依赖: Global.h, 串口通信模块, Websocket模块, 图片处理模块
*********************************************************************
*/

// lancaigang260324: 全局头文件，包含系统配置、全局变量、线程同步等;
#include "Global.h"

/*
*********************************************************************
作者: lancaigang260324
文件: Usb_pthread.c
函数: Usb_pthread_pic
功能: 发送打印预览图片到串口屏并跳转到打印准备界面
参数:
  - filename : 要打印的gcode文件名
返回值: void - 无返回值
说明:
  主逻辑:
  1) 设置打印模式和调平标志
  2) 根据版本构建gcode文件完整路径
  3) 调用utils_pic_new提取gcode缩略图
  4) 发送图片到串口屏或显示默认模型图标
  5) 跳转到getready准备打印界面
  6) 更新进度显示和温度实时标志
*********************************************************************
*/
void Usb_pthread_pic(const char *filename)
{

  // lancaigang260324: 短暂延时后设置打印模式和调平标志;
  usleep(10);
  G_Mode = 2;
  G_Bedmesh = 0;

  // lancaigang260324: 定义局部变量用于路径和发送缓冲;
  int i, j;
  char Lo_path[128];
  char Lo_send[256];
  char Lo_name[128];
  char Lo_png[128];
  char Lo_jpeg[128];

  // lancaigang260324: 初始化png路径缓冲区;
  memset(Lo_png, 0, 128);

  // lancaigang260324: 根据版本宏构建gcode文件完整路径;
#if MAIN_VERSION == MKS_VERSION
  sprintf(Lo_png, "/home/mks/printer_data/gcodes/%s", filename);
#else
  sprintf(Lo_png, "/home/prz/printer_data/gcodes/%s", filename);
#endif

  // lancaigang260324: 设置输出jpg文件路径;
  memset(Lo_jpeg, 0, 128);
  sprintf(Lo_jpeg, "./output.jpg");

  // lancaigang260324: 调用图片提取函数处理gcode缩略图;
  if (utils_pic_new(Lo_png) != 0)
  {
    G_Picsates = 0;
  }
  else
  {
    G_Picsates = 1;
  }

  // lancaigang260324: 设置USB窗口标志并获取串口互斥锁;
  g_in_printing_data_st.win_usb = 0;
  pthread_mutex_lock(&g_uart_screen_lock);
  // lancaigang260324: 短暂延时确保通信稳定;
  usleep(10);

  // lancaigang260324: 设置图片发送标志;
  g_thumb_picture_send_flag = 1;
  // lancaigang260324: 如果图片状态有效则发送图片;
  if (G_Picsates == 1)
  {
    if (Utils_pic_send(Lo_jpeg) != 1)
    {
      G_Picsates = 0;
    }
  }
  // lancaigang260324: 打印图片状态用于调试;
  printf("G_Picsates:%d\n", G_Picsates);
  // lancaigang260324: 根据图片发送结果显示预览图或默认模型图标;
  if (G_Picsates == 1)
  {
    G_Picsates = 1;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "vis exp0,1");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }
  else
  {
    // lancaigang260324: 图片发送失败时显示默认模型图标;
    usleep(50000);
    printf("Utils_pic_send(Lo_jpeg) == 0\n");
    G_Picsates = 0;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "vis model,1");
    printf("Lo_send2:%s\n", Lo_send);
    printf("Lo_send2:%s\n", Lo_send);
    printf("Lo_send2:%s\n", Lo_send);
    printf("Lo_send2:%s\n", Lo_send);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(100);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(100);
  }

  // lancaigang260324: 清除图片发送标志;
  g_thumb_picture_send_flag = 0;

  // lancaigang260324: 等待图片发送完成;
  sleep(2);

  // lancaigang260324: 释放串口互斥锁;
  pthread_mutex_unlock(&g_uart_screen_lock);

  // lancaigang260324: 设置不调平标志;
  G_Bedmesh = 0;

  // lancaigang260324: 清除USB窗口标志;
  g_in_printing_data_st.win_usb = 0;

  // lancaigang260324: 再次获取串口互斥锁发送界面跳转指令;
  pthread_mutex_lock(&g_uart_screen_lock);

  // lancaigang260324: 设置准备界面的进度计数器;
  utils_uart_send_string(g_uart_screen_fd, "getready.get_num.val=5", strlen("getready.get_num.val=5"), 0, TRUE);

  // lancaigang260324: 跳转到getready准备打印界面;
  usleep(10);
  memset(Lo_send, 0, 256);
  strcat(Lo_send, "page getready");
  utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  usleep(10);

  // lancaigang260324: 初始化进度显示为0%;
  memset(Lo_send, 0, 256);
  sprintf(Lo_send, "t0.txt=\"%d%%\"", 0);
  utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

  // lancaigang260324: 再次发送界面跳转确保切换成功;
  usleep(10);
  memset(Lo_send, 0, 256);
  strcat(Lo_send, "page getready");
  utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  usleep(10);

  // lancaigang260324: 再次设置进度显示;
  memset(Lo_send, 0, 256);
  sprintf(Lo_send, "t0.txt=\"%d%%\"", 0);
  utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

  // lancaigang260324: 启用温度实时更新标志;
  G_temp_real_time = 1;

  // lancaigang260324: 释放串口互斥锁;
  pthread_mutex_unlock(&g_uart_screen_lock);
}

// lancaigang260324: 声明外部USB文件名集合全局变量;
extern Usb_Name_Set G_usbnameset;

/*
*********************************************************************
作者: lancaigang260324
文件: Usb_pthread.c
函数: Usb_pthread
功能: USB文件处理线程主循环，响应串口屏的文件选择命令
参数:
  - arg : 线程参数(未使用)
返回值: void* - 线程返回值
说明:
  主逻辑:
  1) 无限循环监听G_CmdData命令数据
  2) 升级过程中跳过处理避免冲突
  3) 根据Data值0x01-0x03处理USB文件选择(3项/页)
  4) 根据Data值0x04-0x06处理本地文件选择
  5) 根据Data值0x07-0x09处理历史文件选择
  6) Data值0x10处理打印预览图片请求
  7) 每次处理后清除命令状态标志
*********************************************************************
*/
void *Usb_pthread(void *arg)
{

  while (1)
  {
    // lancaigang260324: 升级过程中线程不允许串口屏收发数据;
    if (g_updating_process_flag == 1)
    {
      usleep(10000);
      continue;
    }

    // lancaigang260324: 处理USB文件第1项选择命令;
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x01 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 1;
      G_usbnameset.printing = G_usbnameset.paga * 3;
      Usb_pthread_usbSkip(G_usbnameset.paga * 3);
      g_thumb_picture_send_flag = 0;

      G_CmdData.states = 0;
    }
    // lancaigang260324: 处理USB文件第2项选择命令;
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x02 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 2;
      G_usbnameset.printing = G_usbnameset.paga * 3 + 1;
      Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 1);
      g_thumb_picture_send_flag = 0;

      G_CmdData.states = 0;
    }
    // lancaigang260324: 处理USB文件第3项选择命令;
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x03 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 3;
      G_usbnameset.printing = G_usbnameset.paga * 3 + 2;
      Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 2);
      g_thumb_picture_send_flag = 0;

      G_CmdData.states = 0;
    }

    // lancaigang260324: 处理本地文件第1项选择命令;
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x04 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 4;
      G_localnameset.printing = G_localnameset.paga * 3;
      Usb_pthread_localSkip(G_localnameset.paga * 3);
      g_thumb_picture_send_flag = 0;

      G_CmdData.states = 0;
    }
    // lancaigang260324: 处理本地文件第2项选择命令;
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x05 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 5;
      G_localnameset.printing = G_localnameset.paga * 3 + 1;
      Usb_pthread_localSkip(G_localnameset.paga * 3 + 1);
      g_thumb_picture_send_flag = 0;

      G_CmdData.states = 0;
    }
    // lancaigang260324: 处理本地文件第3项选择命令;
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x06 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 6;
      G_localnameset.printing = G_localnameset.paga * 3 + 2;
      Usb_pthread_localSkip(G_localnameset.paga * 3 + 2);
      g_thumb_picture_send_flag = 0;

      G_CmdData.states = 0;
    }

    // lancaigang260324: 处理历史文件第1项选择命令;
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x07 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 7;
      G_hisnameset.printing = G_hisnameset.paga * 3;
      Usb_pthread_hisSkip(G_hisnameset.paga * 3);
      g_thumb_picture_send_flag = 0;

      G_CmdData.states = 0;
    }
    // lancaigang260324: 处理历史文件第2项选择命令;
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x08 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 8;
      G_hisnameset.printing = G_hisnameset.paga * 3 + 1;
      Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 1);
      g_thumb_picture_send_flag = 0;

      G_CmdData.states = 0;
    }
    // lancaigang260324: 处理历史文件第3项选择命令;
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x09 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      G_First_print = 0;
      G_printplan_states = 9;
      G_hisnameset.printing = G_hisnameset.paga * 3 + 2;
      Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 2);
      g_thumb_picture_send_flag = 0;

      G_CmdData.states = 0;
    }
    // lancaigang260324: 处理打印预览图片请求命令;
    if (G_CmdData.PthreadID == USBPHREAD && G_CmdData.Data == 0x10 && G_CmdData.states == 1)
    {
      G_RESUME_ing = 0;
      Usb_pthread_pic(g_in_printing_data_st.print_file_path);
      g_thumb_picture_send_flag = 0;

      G_CmdData.states = 0;
    }

    // lancaigang260324: 线程循环延时10ms;
    usleep(10000);
  }
}

/*
*********************************************************************
作者: lancaigang260324
文件: Usb_pthread.c
函数: Usb_pthread_hisSkip
功能: 处理历史打印文件选择，跳转到打印准备界面
参数:
  - num : 历史文件列表中的索引号
返回值: void - 无返回值
说明:
  主逻辑:
  1) 重置USB复制状态和打印模式
  2) 发送Websocket命令执行p114脚本
  3) 初始化颜色设置和JSON文件
  4) 发送热床网格清除和加载命令
  5) 根据AMS状态设置plan_judge标志
  6) 从文件名提取不含扩展名的名称
  7) 提取并发送gcode缩略图到串口屏
  8) 更新界面温度显示和文件名
  9) 发送热床调平命令并设置状态
*********************************************************************
*/
void Usb_pthread_hisSkip(int num)
{
  // lancaigang260324: 重置USB复制到本地的状态;
  G_usb_copy_local_data.state = 0;

  // lancaigang260324: 设置打印模式为历史模式，清除调平标志;
  G_Mode = 2;
  G_Bedmesh = 0;

  // lancaigang260324: 定义局部变量用于路径和缓冲;
  int i, j;
  char Lo_path[128];
  char Lo_send[256];
  char Lo_name[128];
  char Lo_png[128];
  char Lo_jpeg[128];
  memset(Lo_send, 0, 256);
  char Lo_gcodepath[128];
  memset(Lo_gcodepath, 0, 256);

  // lancaigang260324: 发送Websocket命令执行p114脚本;
  memset(Lo_send, 0, 256);
  sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
  websocket_pthread_client_send(Lo_send);
  usleep(10000);

  // lancaigang260324: 重置自动换色状态和初始化JSON配置;
  colorSet.Auto_Replace_state = 0;
  writeToJsonFile_init();

  // lancaigang260324: 检查索引是否在有效范围内;
  if (num < G_hisnameset.sum)
  {

    // lancaigang260324: 发送热床网格清除和加载phrozen配置命令;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "{\"id\":49787,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR \\n    BED_MESH_PROFILE LOAD=phrozen\"}}");
    websocket_pthread_client_send(Lo_send);

    // lancaigang260324: 根据AMS状态设置打印计划判断标志;
    if (G_AMSstate == 1)
    {
      pthread_mutex_lock(&g_uart_screen_lock);
      utils_uart_send_string(g_uart_screen_fd, "printplan.plan_judge.val=1", strlen("printplan.plan_judge.val=1"), 0, TRUE);
      pthread_mutex_unlock(&g_uart_screen_lock);
    }
    else
    {
      pthread_mutex_lock(&g_uart_screen_lock);
      utils_uart_send_string(g_uart_screen_fd, "printplan.plan_judge.val=0", strlen("printplan.plan_judge.val=0"), 0, TRUE);
      pthread_mutex_unlock(&g_uart_screen_lock);
    }

    // lancaigang260324: 打印调试信息并提取gcode路径;
    printf("123G_hisnameset.his_info[num].printname:%s\n", G_hisnameset.his_info[num].printname);
    strcat(Lo_gcodepath, G_hisnameset.his_info[num].printname);
    // lancaigang260324: 查找路径中的斜杠分隔符;
    for (j = 0; j < strlen(Lo_gcodepath); j++)
    {
      if (Lo_gcodepath[j] == '/')
      {
        break;
      }
    }
    // lancaigang260324: 截断路径获取目录部分;
    if (j > 0 && j != strlen(Lo_gcodepath))
    {
      Lo_gcodepath[j] = '\0';
    }
    else
    {
      memset(Lo_gcodepath, 0, 256);
    }

    // lancaigang260324: 从完整文件名中提取不含.gcode扩展名的名称;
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

    // lancaigang260324: 打印路径和名称调试信息;
    printf("Lo_gcodepath:%s\n", Lo_gcodepath);
    printf("Lo_name:%s\n", Lo_name);

    // lancaigang260324: 根据版本宏构建gcode文件完整路径;
    memset(Lo_png, 0, 128);

#if MAIN_VERSION == MKS_VERSION
    sprintf(Lo_png, "/home/mks/printer_data/gcodes/%s", G_hisnameset.his_info[num].printname);
#else
    sprintf(Lo_png, "/home/prz/printer_data/gcodes/%s", G_hisnameset.his_info[num].printname);
#endif

    // lancaigang260324: 设置输出jpg文件路径;
    memset(Lo_jpeg, 0, 128);
    sprintf(Lo_jpeg, "./output.jpg");

    // lancaigang260324: 调用图片提取函数处理gcode缩略图;
    if (utils_pic_new(Lo_png) != 0)
    {
      G_Picsates = 0;
    }
    else
    {
      G_Picsates = 1;
    }

    // lancaigang260324: 设置USB窗口标志并获取串口互斥锁;
    g_in_printing_data_st.win_usb = 1;
    pthread_mutex_lock(&g_uart_screen_lock);
    // lancaigang260324: 跳转到printplan打印计划界面;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "page printplan");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 发送本地文件名到界面t0控件;
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "printplan.t0.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 发送历史文件名到界面t0控件;
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "printplan.t0.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 等待界面刷新后发送图片;
    usleep(50000);

    // lancaigang260324: 设置图片发送标志并发送图片;
    g_thumb_picture_send_flag = 1;
    if (G_Picsates == 1)
    {
      if (Utils_pic_send(Lo_jpeg) != 1)
      {
        G_Picsates = 0;
      }
    }
    // lancaigang260324: 打印图片状态调试信息;
    printf("G_Picsates:%d\n", G_Picsates);
    // lancaigang260324: 根据图片发送结果显示预览图或默认模型图标;
    if (G_Picsates == 1)
    {
      G_Picsates = 1;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "vis exp0,1");
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);
    }
    else
    {
      // lancaigang260324: 图片发送失败时显示默认模型图标;
      usleep(50000);
      printf("Utils_pic_send(Lo_jpeg) == 0\n");
      G_Picsates = 0;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "vis model,1");
      printf("Lo_send2:%s\n", Lo_send);
      printf("Lo_send2:%s\n", Lo_send);
      printf("Lo_send2:%s\n", Lo_send);
      printf("Lo_send2:%s\n", Lo_send);
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(100);
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(100);
    }

    // lancaigang260324: 清除图片发送标志;
    g_thumb_picture_send_flag = 0;

    // lancaigang260324: 更新挤出机温度显示;
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printplan.t3.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_data : g_in_printing_data_st.extruder_FahData);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    // lancaigang260324: 更新热床温度显示;
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printplan.t4.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater_data : g_in_printing_data_st.heater_FahData);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    // lancaigang260324: 设置来源标识为history;
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "printplan.t7.txt=\"history\"", strlen("printplan.t7.txt=\"history\""), 0, TRUE);

    // lancaigang260324: 保存当前打印文件名;
    memset(g_in_printing_data_st.Print_name, 0, 128);
    strcat(g_in_printing_data_st.Print_name, G_hisnameset.his_info[num].name);
    usleep(10);

    // lancaigang260324: 设置按钮图片;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "printplan.but.pic=281");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置打印按钮颜色为白色;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "print_but.pco=65535");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 发送热床调平PRZ_BM1命令;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_BM1\"}}");
    websocket_pthread_client_send(Lo_send);

    // lancaigang260324: 设置调平标志;
    G_Bedmesh = 1;

    // lancaigang260324: 设置选择图标为勾选状态;
    utils_uart_send_string(g_uart_screen_fd, "printplan.xz.pic=168", strlen("printplan.xz.pic=168"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 释放串口互斥锁;
    pthread_mutex_unlock(&g_uart_screen_lock);

    // lancaigang260324: 更新当前打印索引;
    G_localnameset.printing = num;
  }
}

/*
*********************************************************************
作者: lancaigang260324
文件: Usb_pthread.c
函数: Usb_pthread_usbSkip
功能: 处理USB文件选择，支持gcode文件打印和文件夹导航
参数:
  - num : USB文件列表中的索引号
返回值: void - 无返回值
说明:
  主逻辑:
  1) 重置USB复制状态和打印模式
  2) 发送Websocket命令执行p114脚本
  3) 判断文件类型：gcode则准备打印，folder则导航
  4) 提取并发送gcode缩略图到串口屏
  5) 更新界面温度显示和文件名
  6) 文件夹导航支持返回上级目录
*********************************************************************
*/
void Usb_pthread_usbSkip(int num)
{
  // lancaigang260324: 重置USB复制到本地的状态;
  G_usb_copy_local_data.state = 0;

  // lancaigang260324: 设置打印模式为USB模式，清除调平标志;
  G_Mode = 0;
  G_Bedmesh = 0;

  // lancaigang260324: 定义局部变量用于路径和缓冲;
  int i, j;
  char Lo_path[128];
  char Lo_send[256];
  char Lo_name[128];
  // lancaigang260324: 使用512字节缓冲防止路径过长溢出;
  char Lo_png[512];
  char Lo_jpeg[128];
  memset(Lo_send, 0, 256);

  // lancaigang260324: 发送Websocket命令执行p114脚本;
  memset(Lo_send, 0, 256);
  sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
  websocket_pthread_client_send(Lo_send);
  usleep(10000);

  // lancaigang260324: 重置自动换色状态和初始化JSON配置;
  colorSet.Auto_Replace_state = 0;
  writeToJsonFile_init();

  // lancaigang260324: 检查索引是否在有效范围内;
  if (num < G_usbnameset.sum)
  {

    // lancaigang260324: 如果是gcode文件则进入打印准备流程;
    if (strcmp(G_usbnameset.usb_info[num].type, "gcode") == 0)
    {

      // lancaigang260324: 发送热床网格清除和加载phrozen配置命令;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":49787,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR \\n    BED_MESH_PROFILE LOAD=phrozen\"}}");
      websocket_pthread_client_send(Lo_send);

      // lancaigang260324: 根据AMS状态设置打印计划判断标志;
      if (G_AMSstate == 1)
      {
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "printplan.plan_judge.val=1", strlen("printplan.plan_judge.val=1"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
      }
      else
      {
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "printplan.plan_judge.val=0", strlen("printplan.plan_judge.val=0"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
      }

      // lancaigang260324: 从完整文件名中提取不含.gcode扩展名的名称;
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

      // lancaigang260324: 根据版本宏构建gcode文件完整路径;
      memset(Lo_png, 0, 128);

#if MAIN_VERSION == MKS_VERSION
      snprintf(Lo_png, sizeof(Lo_png), "/home/mks/printer_data/gcodes/%s/%s.gcode", G_usbnameset.relativepath, Lo_name);
#else
      snprintf(Lo_png, sizeof(Lo_png), "/home/prz/printer_data/gcodes/%s/%s.gcode", G_usbnameset.relativepath, Lo_name);
#endif

      // lancaigang260324: 设置输出jpg文件路径;
      memset(Lo_jpeg, 0, 128);
      sprintf(Lo_jpeg, "./output.jpg");

      // lancaigang260324: 调用图片提取函数处理gcode缩略图;
      if (utils_pic_new(Lo_png) != 0)
      {
        G_Picsates = 0;
      }
      else
      {
        G_Picsates = 1;
      }

      // lancaigang260324: 设置USB窗口标志并获取串口互斥锁;
      printf("3");
      g_in_printing_data_st.win_usb = 1;
      pthread_mutex_lock(&g_uart_screen_lock);
      // lancaigang260324: 跳转到printplan打印计划界面;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "page printplan");
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      // lancaigang260324: 发送本地文件名到界面t0控件;
      usleep(10);
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "printplan.t0.txt=\"");
      strcat(Lo_send, G_localnameset.local_info[num].name);
      strcat(Lo_send, "\"");
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

      // lancaigang260324: 发送USB文件名到界面t0控件;
      usleep(10);
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "printplan.t0.txt=\"");
      strcat(Lo_send, G_usbnameset.usb_info[num].name);
      strcat(Lo_send, "\"");
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

      // lancaigang260324: 等待界面刷新后发送图片;
      usleep(50000);

      // lancaigang260324: 设置图片发送标志并发送图片;
      g_thumb_picture_send_flag = 1;
      if (G_Picsates == 1)
      {
        if (Utils_pic_send(Lo_jpeg) != 1)
        {
          G_Picsates = 0;
          // lancaigang260330: 缩略图发送失败或超时，UI将显示默认模型图标;
          PRZ_LOG_ERROR("Usb_pthread_usbSkip: 缩略图发送失败或超时, 将显示默认图标\n");
        }
      }
      // lancaigang260324: 打印图片状态调试信息;
      printf("G_Picsates:%d\n", G_Picsates);
      // lancaigang260324: 根据图片发送结果显示预览图或默认模型图标;
      if (G_Picsates == 1)
      {
        G_Picsates = 1;
        memset(Lo_send, 0, 256);
        strcat(Lo_send, "vis exp0,1");
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(10);
      }
      else
      {
        // lancaigang260324: 图片发送失败时显示默认模型图标;
        usleep(50000);
        printf("Utils_pic_send(Lo_jpeg) == 0\n");
        G_Picsates = 0;
        memset(Lo_send, 0, 256);
        strcat(Lo_send, "vis model,1");
        printf("Lo_send2:%s\n", Lo_send);
        printf("Lo_send2:%s\n", Lo_send);
        printf("Lo_send2:%s\n", Lo_send);
        printf("Lo_send2:%s\n", Lo_send);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(100);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(100);
      }

      // lancaigang260324: 清除图片发送标志;
      g_thumb_picture_send_flag = 0;

      // lancaigang260324: 更新挤出机温度显示;
      usleep(10);
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "printplan.t3.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_data : g_in_printing_data_st.extruder_FahData);
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      // lancaigang260324: 更新热床温度显示;
      usleep(10);
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "printplan.t4.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater_data : g_in_printing_data_st.heater_FahData);
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      // lancaigang260324: 设置来源标识为usb;
      usleep(10);
      utils_uart_send_string(g_uart_screen_fd, "printplan.t7.txt=\"usb\"", strlen("printplan.t7.txt=\"usb\""), 0, TRUE);

      // lancaigang260324: 保存当前打印文件名;
      memset(g_in_printing_data_st.Print_name, 0, 128);
      strcat(g_in_printing_data_st.Print_name, G_usbnameset.usb_info[num].name);
      usleep(10);

      // lancaigang260324: 设置按钮图片;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "printplan.but.pic=281");
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);

      // lancaigang260324: 设置打印按钮颜色为白色;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "print_but.pco=65535");
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);

      // lancaigang260324: 发送热床调平PRZ_BM1命令;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_BM1\"}}");
      websocket_pthread_client_send(Lo_send);

      // lancaigang260324: 设置调平标志和选择图标;
      G_Bedmesh = 1;
      utils_uart_send_string(g_uart_screen_fd, "printplan.xz.pic=168", strlen("printplan.xz.pic=168"), 0, TRUE);
      usleep(10);

      // lancaigang260324: 释放串口互斥锁;
      pthread_mutex_unlock(&g_uart_screen_lock);
      printf("5/n");
      // lancaigang260324: 更新当前打印索引;
      G_usbnameset.printing = num;
    }
    // lancaigang260324: 如果是cfg配置文件则打印日志;
    else if (strcmp(G_usbnameset.usb_info[num].type, "cfg") == 0)
    {
      printf("cfg\n");
    }
    // lancaigang260324: 如果是文件夹则进行目录导航;
    else if (strcmp(G_usbnameset.usb_info[num].type, "folder") == 0)
    {
      // lancaigang260324: 处理返回上级目录;
      if (strcmp(G_usbnameset.usb_info[num].name, "..") == 0)
      {
        // lancaigang260324: 构建上级目录路径;
        memset(Lo_path, 0, 128);
        strcat(Lo_path, G_usbnameset.path);
        // lancaigang260324: 从路径末尾向前查找斜杠;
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
        // lancaigang260324: 读取上级目录文件列表;
        utils_usb_fddir(Lo_path);
        G_usbnameset.paga = 0;
        Usb_pthread_usbSend("usb");
      }
      else
      {
        // lancaigang260324: 构建子目录路径;
        memset(Lo_path, 0, 128);
        strcat(Lo_path, G_usbnameset.path);
        strcat(Lo_path, "/");
        strcat(Lo_path, G_usbnameset.usb_info[num].name);
        // lancaigang260324: 读取子目录文件列表;
        utils_usb_fddir(Lo_path);
        G_usbnameset.paga = 0;
        Usb_pthread_usbSend("usb");
      }
    }
  }
}

/*
*********************************************************************
作者: lancaigang260324
文件: Usb_pthread.c
函数: Usb_pthread_localSkip
功能: 处理本地文件选择，支持gcode文件打印和文件夹导航
参数:
  - num : 本地文件列表中的索引号
返回值: void - 无返回值
说明:
  主逻辑:
  1) 设置打印模式为本地模式，清除调平标志
  2) 发送Websocket命令执行p114脚本
  3) 判断文件类型：gcode则准备打印，folder则导航
  4) 提取并发送gcode缩略图到串口屏
  5) 更新界面温度显示和文件名
  6) 文件夹导航支持返回上级目录
*********************************************************************
*/
void Usb_pthread_localSkip(int num)
{

  // lancaigang260324: 设置打印模式为本地模式，清除调平标志;
  G_Mode = 1;
  G_Bedmesh = 0;

  // lancaigang260324: 定义局部变量用于路径和缓冲;
  int i, j;
  char Lo_path[128];
  char Lo_send[256];
  char Lo_name[128];
  // lancaigang260324: 使用512字节缓冲防止路径过长溢出;
  char Lo_png[512];
  char Lo_jpeg[128];
  memset(Lo_send, 0, 256);

  // lancaigang260324: 发送Websocket命令执行p114脚本;
  memset(Lo_send, 0, 256);
  sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
  websocket_pthread_client_send(Lo_send);
  usleep(10000);

  // lancaigang260324: 重置自动换色状态和初始化JSON配置;
  colorSet.Auto_Replace_state = 0;
  writeToJsonFile_init();

  // lancaigang260324: 检查索引是否在有效范围内;
  if (num < G_localnameset.sum)
  {

    // lancaigang260324: 如果是gcode文件则进入打印准备流程;
    if (strcmp(G_localnameset.local_info[num].type, "gcode") == 0)
    {
      // lancaigang260324: 发送热床网格清除和加载phrozen配置命令;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":49787,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR \\n    BED_MESH_PROFILE LOAD=phrozen\"}}");
      websocket_pthread_client_send(Lo_send);

      // lancaigang260324: 根据AMS状态设置打印计划判断标志;
      if (G_AMSstate == 1)
      {
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "printplan.plan_judge.val=1", strlen("printplan.plan_judge.val=1"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
      }
      else
      {
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "printplan.plan_judge.val=0", strlen("printplan.plan_judge.val=0"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
      }

      // lancaigang260324: 打印调试信息并提取不含扩展名的文件名;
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
      // lancaigang260324: 根据版本宏构建gcode文件完整路径;
      memset(Lo_png, 0, 128);

#if MAIN_VERSION == MKS_VERSION
      snprintf(Lo_png, sizeof(Lo_png), "/home/mks/printer_data/gcodes/%s/%s.gcode", G_localnameset.relativepath, Lo_name);
#else
      snprintf(Lo_png, sizeof(Lo_png), "/home/prz/printer_data/gcodes/%s/%s.gcode", G_localnameset.relativepath, Lo_name);
#endif

      // lancaigang260324: 设置输出jpg文件路径;
      memset(Lo_jpeg, 0, 128);
      sprintf(Lo_jpeg, "./output.jpg");

      // lancaigang260324: 调用图片提取函数处理gcode缩略图;
      if (utils_pic_new(Lo_png) != 0)
      {
        G_Picsates = 0;
      }
      else
      {
        G_Picsates = 1;
      }

      // lancaigang260324: 设置USB窗口标志并获取串口互斥锁;
      g_in_printing_data_st.win_usb = 1;
      pthread_mutex_lock(&g_uart_screen_lock);
      // lancaigang260324: 跳转到printplan打印计划界面;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "page printplan");
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

      // lancaigang260324: 发送本地文件名到界面t0控件;
      usleep(10);
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "printplan.t0.txt=\"");
      strcat(Lo_send, G_localnameset.local_info[num].name);
      strcat(Lo_send, "\"");
      printf("Lo_send1:%s\n", Lo_send);
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

      // lancaigang260324: 等待界面刷新后发送图片;
      usleep(50000);

      // lancaigang260324: 设置图片发送标志并发送图片;
      g_thumb_picture_send_flag = 1;
      if (G_Picsates == 1)
      {
        if (Utils_pic_send(Lo_jpeg) != 1)
        {
          G_Picsates = 0;
          // lancaigang260330: 缩略图发送失败或超时，UI将显示默认模型图标;
          PRZ_LOG_ERROR("Usb_pthread_localSkip: 缩略图发送失败或超时, 将显示默认图标\n");
        }
      }
      // lancaigang260324: 打印图片状态调试信息;
      printf("G_Picsates:%d\n", G_Picsates);
      // lancaigang260324: 根据图片发送结果显示预览图或默认模型图标;
      if (G_Picsates == 1)
      {
        G_Picsates = 1;
        memset(Lo_send, 0, 256);
        strcat(Lo_send, "vis exp0,1");
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(10);
      }
      else
      {
        // lancaigang260324: 图片发送失败时显示默认模型图标;
        usleep(50000);
        printf("Utils_pic_send(Lo_jpeg) == 0\n");
        G_Picsates = 0;
        memset(Lo_send, 0, 256);
        strcat(Lo_send, "vis model,1");
        printf("Lo_send2:%s\n", Lo_send);
        printf("Lo_send2:%s\n", Lo_send);
        printf("Lo_send2:%s\n", Lo_send);
        printf("Lo_send2:%s\n", Lo_send);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(100);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(100);
      }

      // lancaigang260324: 清除图片发送标志;
      g_thumb_picture_send_flag = 0;

      // lancaigang260324: 更新挤出机温度显示;
      usleep(10);
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "printplan.t3.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_data : g_in_printing_data_st.extruder_FahData);
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      // lancaigang260324: 更新热床温度显示;
      usleep(10);
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "printplan.t4.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater_data : g_in_printing_data_st.heater_FahData);
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      // lancaigang260324: 设置来源标识为local;
      usleep(10);
      utils_uart_send_string(g_uart_screen_fd, "printplan.t7.txt=\"local\"", strlen("printplan.t7.txt=\"local\""), 0, TRUE);

      // lancaigang260324: 保存当前打印文件名;
      memset(g_in_printing_data_st.Print_name, 0, 128);
      strcat(g_in_printing_data_st.Print_name, G_localnameset.local_info[num].name);
      usleep(10);

      // lancaigang260324: 设置按钮图片;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "printplan.but.pic=281");
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);

      // lancaigang260324: 设置打印按钮颜色为白色;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "print_but.pco=65535");
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
      usleep(10);

      // lancaigang260324: 发送热床调平PRZ_BM1命令;
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_BM1\"}}");
      websocket_pthread_client_send(Lo_send);

      // lancaigang260324: 设置调平标志和选择图标;
      G_Bedmesh = 1;
      utils_uart_send_string(g_uart_screen_fd, "printplan.xz.pic=168", strlen("printplan.xz.pic=168"), 0, TRUE);
      usleep(10);

      // lancaigang260324: 释放串口互斥锁;
      pthread_mutex_unlock(&g_uart_screen_lock);

      // lancaigang260324: 更新当前打印索引;
      G_localnameset.printing = num;
    }
    // lancaigang260324: 如果是文件夹则进行目录导航;
    else if (strcmp(G_localnameset.local_info[num].type, "folder") == 0)
    {
      // lancaigang260324: 处理返回上级目录;
      if (strcmp(G_localnameset.local_info[num].name, "..") == 0)
      {
        // lancaigang260324: 构建上级目录路径;
        memset(Lo_path, 0, 128);
        strcat(Lo_path, G_localnameset.path);
        // lancaigang260324: 从路径末尾向前查找斜杠;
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
        // lancaigang260324: 读取上级目录文件列表;
        utils_local_fddir(Lo_path);
        G_localnameset.paga = 0;
        Usb_pthread_localSend("local");
      }
      else
      {
        // lancaigang260324: 构建子目录路径;
        memset(Lo_path, 0, 128);
        strcat(Lo_path, G_localnameset.path);
        strcat(Lo_path, "/");
        strcat(Lo_path, G_localnameset.local_info[num].name);
        // lancaigang260324: 读取子目录文件列表;
        utils_local_fddir(Lo_path);
        G_localnameset.paga = 0;
        Usb_pthread_localSend("local");
      }
    }
  }
}

/*
*********************************************************************
作者: lancaigang260324
文件: Usb_pthread.c
函数: Usb_pthread_usbSend
功能: 发送USB文件列表信息到串口屏显示
参数:
  - pagetable : 串口屏页面名称
返回值: void - 无返回值
说明:
  主逻辑:
  1) 获取串口互斥锁
  2) 发送当前路径到path文本控件
  3) 循环处理当前页的3个文件项
  4) 每项设置名称、类型、图标，控制可见性
  5) 根据页码设置上下翻页按钮状态
  6) 释放串口互斥锁
*********************************************************************
*/
void Usb_pthread_usbSend(char pagetable[])
{

  // lancaigang260324: 定义发送缓冲区和局部变量;
  char Lo_send[256];
  memset(Lo_send, 0, 256);
  int num, i;
  // lancaigang260324: 提取相对路径(跳过前29个字符的绝对路径前缀);
  char *Lo_path = NULL;
  Lo_path = G_usbnameset.path;
  Lo_path = Lo_path + 29;

  // lancaigang260324: 获取串口互斥锁;
  pthread_mutex_lock(&g_uart_screen_lock);

  // lancaigang260324: 发送当前路径到path文本控件;
  memset(Lo_send, 0, 256);
  strcat(Lo_send, pagetable);
  strcat(Lo_send, ".path.txt=\"");
  strcat(Lo_send, Lo_path);
  strcat(Lo_send, "\"");
  utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  usleep(10);

  // lancaigang260324: 计算当前页第1项的索引;
  num = G_usbnameset.paga * 3;

  // lancaigang260324: 处理第1个文件项显示;
  if (num < G_usbnameset.sum)
  {

    // lancaigang260324: 显示第1项图片和文本控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis p0,1", strlen("vis p0,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis usb1,1", strlen("vis usb1,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第1项文件名;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ut1.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第1项文件类型;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".t0.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].type);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第1项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.p0.pic=%d", pagetable, G_usbnameset.usb_info[num].pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    // lancaigang260324: 隐藏第1项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis p0,0", strlen("vis p0,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis usb1,0", strlen("vis usb1,0"), 0, TRUE);
    usleep(10);

    utils_uart_send_string(g_uart_screen_fd, "p0.pic=112", strlen("p0.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ut1.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".t0.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);

  // lancaigang260324: 计算当前页第2项的索引;
  num = G_usbnameset.paga * 3 + 1;

  // lancaigang260324: 处理第2个文件项显示;
  if (num < G_usbnameset.sum)
  {

    // lancaigang260324: 显示第2项图片和文本控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis p1,1", strlen("vis p1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis usb2,1", strlen("vis usb2,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第2项文件名;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ut2.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第2项文件类型;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".t1.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].type);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第2项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.p1.pic=%d", pagetable, G_usbnameset.usb_info[num].pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {

    // lancaigang260324: 隐藏第2项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis p1,0", strlen("vis p1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis usb2,0", strlen("vis usb2,0"), 0, TRUE);
    usleep(10);

    utils_uart_send_string(g_uart_screen_fd, "p1.pic=112", strlen("p1.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ut2.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".t1.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }
  usleep(10);

  // lancaigang260324: 计算当前页第3项的索引;
  num = G_usbnameset.paga * 3 + 2;

  // lancaigang260324: 处理第3个文件项显示;
  if (num < G_usbnameset.sum)
  {

    // lancaigang260324: 显示第3项图片和文本控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis p2,1", strlen("vis p2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis usb3,1", strlen("vis usb3,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第3项文件名;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ut3.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第3项文件类型;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".t2.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].type);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);

    // lancaigang260324: 设置第3项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.p2.pic=%d", pagetable, G_usbnameset.usb_info[num].pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {

    // lancaigang260324: 隐藏第3项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis p2,0", strlen("vis p2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis usb3,0", strlen("vis usb3,0"), 0, TRUE);
    usleep(10);

    utils_uart_send_string(g_uart_screen_fd, "p2.pic=112", strlen("p2.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".ut3.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".t2.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);
  // lancaigang260324: 设置上翻页按钮状态(第一页时禁用);
  if (G_usbnameset.paga == 0)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b0.pic=29", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b0.pic2=29", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b0.pic=28", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b0.pic2=319", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);
  // lancaigang260324: 设置下翻页按钮状态(最后一页时禁用);
  if (((G_usbnameset.paga + 1) * 3) >= G_usbnameset.sum)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=26", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=26", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=27", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=320", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  // lancaigang260324: 释放串口互斥锁;
  pthread_mutex_unlock(&g_uart_screen_lock);
}

/*
*********************************************************************
作者: lancaigang260324
文件: Usb_pthread.c
函数: Usb_pthread_localSend
功能: 发送本地文件列表信息到串口屏显示
参数:
  - pagetable : 串口屏页面名称
返回值: void - 无返回值
说明:
  主逻辑:
  1) 获取串口互斥锁
  2) 发送当前路径到lolpath文本控件
  3) 循环处理当前页的3个文件项
  4) 每项设置名称、类型、图标，控制可见性
  5) 根据页码设置上下翻页按钮状态
  6) 释放串口互斥锁
*********************************************************************
*/
void Usb_pthread_localSend(char pagetable[])
{

  // lancaigang260324: 定义发送缓冲区和局部变量;
  char Lo_send[256];
  memset(Lo_send, 0, 256);
  int num, i;
  // lancaigang260324: 提取相对路径(跳过前29个字符的绝对路径前缀);
  char *Lo_path = NULL;
  Lo_path = G_localnameset.path;
  Lo_path = Lo_path + 29;

  // lancaigang260324: 获取串口互斥锁;
  pthread_mutex_lock(&g_uart_screen_lock);

  // lancaigang260324: 发送当前路径到lolpath文本控件;
  memset(Lo_send, 0, 256);
  strcat(Lo_send, pagetable);
  strcat(Lo_send, ".lolpath.txt=\"");
  strcat(Lo_send, Lo_path);
  strcat(Lo_send, "\"");
  utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  usleep(10);

  // lancaigang260324: 计算当前页第1项的索引;
  num = G_localnameset.paga * 3;

  // lancaigang260324: 处理第1个文件项显示;
  if (num < G_localnameset.sum)
  {

    // lancaigang260324: 显示第1项图片和文本控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis pl0,1", strlen("vis pl0,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis lol1,1", strlen("vis lol1,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第1项文件名;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".lt1.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第1项文件类型;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tl0.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].type);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第1项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "pl0.pic=%d", G_localnameset.local_info[num].pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    // lancaigang260324: 隐藏第1项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis pl0,0", strlen("vis pl0,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis lol1,0", strlen("vis lol1,0"), 0, TRUE);
    usleep(10);

    utils_uart_send_string(g_uart_screen_fd, "pl0.pic=112", strlen("pl0.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".lt1.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tl0.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);

  // lancaigang260324: 计算当前页第2项的索引;
  num = G_localnameset.paga * 3 + 1;

  // lancaigang260324: 处理第2个文件项显示;
  if (num < G_localnameset.sum)
  {

    // lancaigang260324: 显示第2项图片和文本控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis pl1,1", strlen("vis pl1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis lol2,1", strlen("vis lol2,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第2项文件名;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".lt2.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第2项文件类型;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tl1.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].type);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第2项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "pl1.pic=%d", G_localnameset.local_info[num].pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {

    // lancaigang260324: 隐藏第2项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis pl1,0", strlen("vis pl1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis lol2,0", strlen("vis lol2,0"), 0, TRUE);
    usleep(10);

    utils_uart_send_string(g_uart_screen_fd, "pl1.pic=112", strlen("pl1.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".lt2.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tl1.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }
  usleep(10);

  // lancaigang260324: 计算当前页第3项的索引;
  num = G_localnameset.paga * 3 + 2;

  // lancaigang260324: 处理第3个文件项显示;
  if (num < G_localnameset.sum)
  {

    // lancaigang260324: 显示第3项图片和文本控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis pl2,1", strlen("vis pl2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis lol3,1", strlen("vis lol3,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第3项文件名;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".lt3.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第3项文件类型;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tl2.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].type);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);

    // lancaigang260324: 设置第3项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "pl2.pic=%d", G_localnameset.local_info[num].pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {

    // lancaigang260324: 隐藏第3项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis pl2,0", strlen("vis pl2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis lol3,0", strlen("vis lol3,0"), 0, TRUE);
    usleep(10);

    utils_uart_send_string(g_uart_screen_fd, "pl2.pic=112", strlen("pl2.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".lt3.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tl2.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  usleep(10);
  // lancaigang260324: 设置上翻页按钮状态(第一页时禁用);
  if (G_localnameset.paga == 0)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b2.pic=29", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b2.pic2=29", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b2.pic=28", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b2.pic2=319", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);

  // lancaigang260324: 设置下翻页按钮状态(最后一页时禁用);
  if (((G_localnameset.paga + 1) * 3) >= G_localnameset.sum)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=26", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=26", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=27", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=320", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  // lancaigang260324: 释放串口互斥锁;
  pthread_mutex_unlock(&g_uart_screen_lock);
}

/*
*********************************************************************
作者: lancaigang260324
文件: Usb_pthread.c
函数: Usb_pthread_hisSend
功能: 发送历史打印记录列表信息到串口屏显示
参数:
  - pagetable : 串口屏页面名称
返回值: void - 无返回值
说明:
  主逻辑:
  1) 获取串口互斥锁
  2) 循环处理当前页的3条历史记录
  3) 每项设置文件名、日期时间、状态图标
  4) 控制各控件可见性
  5) 根据页码设置上下翻页按钮状态
  6) 释放串口互斥锁
*********************************************************************
*/
void Usb_pthread_hisSend(char pagetable[])
{

  // lancaigang260324: 定义发送缓冲区和局部变量;
  char Lo_send[256];
  memset(Lo_send, 0, 256);
  int num, i;
  // lancaigang260324: 提取相对路径(跳过前29个字符的绝对路径前缀);
  char *Lo_path = NULL;
  Lo_path = G_hisnameset.path;
  Lo_path = Lo_path + 29;

  // lancaigang260324: 获取串口互斥锁;
  pthread_mutex_lock(&g_uart_screen_lock);

  // lancaigang260324: 计算当前页第1条记录的索引;
  num = G_hisnameset.paga * 3;

  // lancaigang260324: 处理第1条历史记录显示;
  if (num < G_hisnameset.sum)
  {

    // lancaigang260324: 显示第1条记录的控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis h1,1", strlen("vis h1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis hp1,1", strlen("vis hp1,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第1条记录的打印图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h1.pic=%d", pagetable, G_hisnameset.his_info[num].p_pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 设置第1条记录的缩略图;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp1.pic=%d", pagetable, G_hisnameset.his_info[num].hp_pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 设置第1条记录的状态图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.s1.pic=%d", pagetable, G_hisnameset.his_info[num].status_pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 设置第1条记录的状态文字图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.st1.pic=%d", pagetable, G_hisnameset.his_info[num].status_char);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 设置第1条记录的文件名;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name1.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    // lancaigang260324: 设置第1条记录的备用文件名控件;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name1_c.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 设置第1条记录的日期;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data1.txt=\"%d/%02d/%02d\"", pagetable, G_hisnameset.his_info[num].Year, G_hisnameset.his_info[num].Mon, G_hisnameset.his_info[num].Day);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 设置第1条记录的时间;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime1.txt=\"%02d:%02d:%02d\"", pagetable, G_hisnameset.his_info[num].Hour, G_hisnameset.his_info[num].Min, G_hisnameset.his_info[num].Second);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 显示第1条记录的状态和时间控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis s1,1", strlen("vis s1,1"), 0, TRUE);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis st1,1", strlen("vis st1,1"), 0, TRUE);
  }
  else
  {

    // lancaigang260324: 隐藏第1条记录的控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis h1,0", strlen("vis h1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis hp1,0", strlen("vis hp1,0"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 隐藏状态和时间控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis s1,0", strlen("vis s1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis t1,0", strlen("vis t1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis st1,0", strlen("vis st1,0"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置默认图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h1.pic=%d", pagetable, 250);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp1.pic=%d", pagetable, 112);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 清空文件名;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name1.txt=\"  ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name1_c.txt=\"  ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 清空日期时间;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data1.txt=\"  \"", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime1.txt=\"  \"", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }
  usleep(10);

  // lancaigang260324: 计算当前页第2条记录的索引;
  num = G_hisnameset.paga * 3 + 1;

  // lancaigang260324: 处理第2条历史记录显示;
  if (num < G_hisnameset.sum)
  {

    // lancaigang260324: 显示第2条记录的控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis h2,1", strlen("vis h2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis hp2,1", strlen("vis hp2,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第2条记录的各项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h2.pic=%d", pagetable, G_hisnameset.his_info[num].p_pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp2.pic=%d", pagetable, G_hisnameset.his_info[num].hp_pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.s2.pic=%d", pagetable, G_hisnameset.his_info[num].status_pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.st2.pic=%d", pagetable, G_hisnameset.his_info[num].status_char);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 设置第2条记录的文件名;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name2.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name2_c.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 设置第2条记录的日期时间;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data2.txt=\"%d/%02d/%02d\"", pagetable, G_hisnameset.his_info[num].Year, G_hisnameset.his_info[num].Mon, G_hisnameset.his_info[num].Day);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime2.txt=\"%02d:%02d:%02d\"", pagetable, G_hisnameset.his_info[num].Hour, G_hisnameset.his_info[num].Min, G_hisnameset.his_info[num].Second);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 显示状态控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis s2,1", strlen("vis s2,1"), 0, TRUE);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis t2,1", strlen("vis t2,1"), 0, TRUE);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis st2,1", strlen("vis st2,1"), 0, TRUE);
  }
  else
  {

    // lancaigang260324: 隐藏第2条记录的控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis h2,0", strlen("vis h2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis hp2,0", strlen("vis hp2,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis s2,0", strlen("vis s2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis t2,0", strlen("vis t2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis st2,0", strlen("vis st2,0"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置默认图标和清空内容;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h2.pic=%d", pagetable, 250);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp2.pic=%d", pagetable, 112);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name2.txt=\"  ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name2_c.txt=\"  ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data2.txt=\"  \"", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime2.txt=\"  \"", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }
  usleep(10);

  // lancaigang260324: 计算当前页第3条记录的索引;
  num = G_hisnameset.paga * 3 + 2;

  // lancaigang260324: 处理第3条历史记录显示;
  if (num < G_hisnameset.sum)
  {

    // lancaigang260324: 显示第3条记录的控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis h3,1", strlen("vis h3,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis hp3,1", strlen("vis hp3,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第3条记录的各项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h3.pic=%d", pagetable, G_hisnameset.his_info[num].p_pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp3.pic=%d", pagetable, G_hisnameset.his_info[num].hp_pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.s3.pic=%d", pagetable, G_hisnameset.his_info[num].status_pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.st3.pic=%d", pagetable, G_hisnameset.his_info[num].status_char);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 设置第3条记录的文件名;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name3.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name3_c.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 设置第3条记录的日期时间;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data3.txt=\"%d/%02d/%02d\"", pagetable, G_hisnameset.his_info[num].Year, G_hisnameset.his_info[num].Mon, G_hisnameset.his_info[num].Day);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime3.txt=\"%02d:%02d:%02d\"", pagetable, G_hisnameset.his_info[num].Hour, G_hisnameset.his_info[num].Min, G_hisnameset.his_info[num].Second);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    // lancaigang260324: 显示状态控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis s3,1", strlen("vis s3,1"), 0, TRUE);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis t3,1", strlen("vis t3,1"), 0, TRUE);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis st3,1", strlen("vis st3,1"), 0, TRUE);
  }
  else
  {
    // lancaigang260324: 隐藏第3条记录的控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis h3,0", strlen("vis h3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis hp3,0", strlen("vis hp3,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis s3,0", strlen("vis s3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis t3,0", strlen("vis t3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis st3,0", strlen("vis st3,0"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置默认图标和清空内容;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.h3.pic=%d", pagetable, 250);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.hp3.pic=%d", pagetable, 112);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name3.txt=\"  ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".name3_c.txt=\"  ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.data3.txt=\"  \"", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.datatime3.txt=\"  \"", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }

  usleep(10);
  // lancaigang260324: 设置上翻页按钮状态(第一页时禁用);
  if (G_hisnameset.paga == 0)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=29", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=29", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic=28", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b3.pic2=319", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);

  // lancaigang260324: 设置下翻页按钮状态(最后一页时禁用);
  if (((G_hisnameset.paga + 1) * 3) >= G_hisnameset.sum)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=26", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=26", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=27", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=320", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  // lancaigang260324: 释放串口互斥锁;
  pthread_mutex_unlock(&g_uart_screen_lock);
}

/*
*********************************************************************
作者: lancaigang260324
文件: Usb_pthread.c
函数: Usb_pthread_localchooseSend
功能: 发送本地文件多选列表信息到串口屏显示
参数:
  - pagetable : 串口屏页面名称
返回值: void - 无返回值
说明:
  主逻辑:
  1) 获取串口互斥锁
  2) 根据选中数量设置删除/复制按钮状态
  3) 发送当前路径到chpath控件
  4) 循环处理当前页的3个文件项
  5) 每项根据选中状态设置勾选框图标
  6) 设置翻页按钮状态
*********************************************************************
*/
void Usb_pthread_localchooseSend(char pagetable[])
{

  // lancaigang260324: 定义发送缓冲区和局部变量;
  char Lo_send[256];
  memset(Lo_send, 0, 256);
  int num, i;
  // lancaigang260324: 提取相对路径(跳过前29个字符的绝对路径前缀);
  char *Lo_path = NULL;
  Lo_path = G_localnameset.path;
  Lo_path = Lo_path + 29;

  // lancaigang260324: 获取串口互斥锁;
  pthread_mutex_lock(&g_uart_screen_lock);

  // lancaigang260324: 根据选中数量设置删除和复制按钮状态;
  if (g_file_choose_multi_local_file_st.sum > 0)
  {
    // lancaigang260324: 有选中文件时启用删除按钮;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "del.pic=165", strlen("del.pic=165"), 0, TRUE);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "del.pic2=166", strlen("del.pic2=166"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 根据USB状态设置复制按钮;
    if (G_usbstates == 1)
    {
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "cp.pic=162", strlen("cp.pic=162"), 0, TRUE);
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "cp.pic2=163", strlen("cp.pic2=163"), 0, TRUE);
      usleep(10);
    }
    else
    {
      // lancaigang260324: USB未连接时禁用复制按钮;
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "cp.pic=164", strlen("cp.pic=164"), 0, TRUE);
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "cp.pic2=164", strlen("cp.pic2=164"), 0, TRUE);
      usleep(10);
    }
  }
  else
  {
    // lancaigang260324: 无选中文件时禁用删除和复制按钮;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "del.pic=167", strlen("del.pic=167"), 0, TRUE);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "del.pic2=167", strlen("del.pic2=167"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "cp.pic=164", strlen("cp.pic=164"), 0, TRUE);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "cp.pic2=164", strlen("cp.pic2=164"), 0, TRUE);
    usleep(10);
  }

  // lancaigang260324: 发送当前路径到chpath控件;
  memset(Lo_send, 0, 256);
  strcat(Lo_send, pagetable);
  strcat(Lo_send, ".chpath.txt=\"");
  strcat(Lo_send, Lo_path);
  strcat(Lo_send, "\"");
  utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  usleep(10);

  // lancaigang260324: 计算当前页第1项的索引;
  num = G_localnameset.paga * 3;

  // lancaigang260324: 处理第1个文件项显示;
  if (num < G_localnameset.sum)
  {

    // lancaigang260324: 显示第1项的各控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x1,1", strlen("vis x1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx1,1", strlen("vis zx1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px1,1", strlen("vis px1,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 根据选中状态设置勾选框图标;
    if (g_file_choose_multi_local_file_st.multi_fille_choosed[G_localnameset.paga * 3 + 0] == 1)
    {
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x1.pic=75", strlen("x1.pic=75"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx1.pic=168", strlen("zx1.pic=168"), 0, TRUE);
      usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x1.pic=76", strlen("x1.pic=76"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx1.pic=169", strlen("zx1.pic=169"), 0, TRUE);
      usleep(10);
    }

    // lancaigang260324: 设置第1项文件名;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt1.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第1项文件类型;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx1.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].type);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第1项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px1.pic=%d", pagetable, G_localnameset.local_info[num].pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx1,1", strlen("vis zx1,1"), 0, TRUE);
  }
  else
  {

    // lancaigang260324: 隐藏第1项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x1,0", strlen("vis x1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx1,0", strlen("vis zx1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px1,0", strlen("vis px1,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x1.pic=%d", 76);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx1,0", strlen("vis zx1,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "px1.pic=112", strlen("px1.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt1.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx1.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);

  // lancaigang260324: 计算当前页第2项的索引;
  num = G_localnameset.paga * 3 + 1;

  // lancaigang260324: 处理第2个文件项显示;
  if (num < G_localnameset.sum)
  {

    // lancaigang260324: 显示第2项的各控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x2,1", strlen("vis x2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx2,1", strlen("vis zx2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px2,1", strlen("vis px2,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 根据选中状态设置勾选框图标;
    if (g_file_choose_multi_local_file_st.multi_fille_choosed[G_localnameset.paga * 3 + 1] == 1)
    {
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x2.pic=75", strlen("x2.pic=75"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx2.pic=168", strlen("zx2.pic=168"), 0, TRUE);
      usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x2.pic=76", strlen("x2.pic=76"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx2.pic=169", strlen("zx2.pic=169"), 0, TRUE);
      usleep(10);
    }

    // lancaigang260324: 设置第2项文件名和类型;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt2.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx2.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].type);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第2项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px2.pic=%d", pagetable, G_localnameset.local_info[num].pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx2,1", strlen("vis zx2,1"), 0, TRUE);
  }
  else
  {

    // lancaigang260324: 隐藏第2项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x2,0", strlen("vis x2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx2,0", strlen("vis zx2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px2,0", strlen("vis px2,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x2.pic=%d", 76);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx2,0", strlen("vis zx2,0"), 0, TRUE);
    usleep(10);

    utils_uart_send_string(g_uart_screen_fd, "px2.pic=112", strlen("px2.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt2.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx2.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }
  usleep(10);

  // lancaigang260324: 计算当前页第3项的索引;
  num = G_localnameset.paga * 3 + 2;

  // lancaigang260324: 处理第3个文件项显示;
  if (num < G_localnameset.sum)
  {

    // lancaigang260324: 显示第3项的各控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x3,1", strlen("vis x3,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx3,1", strlen("vis zx3,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px3,1", strlen("vis px3,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 根据选中状态设置勾选框图标;
    if (g_file_choose_multi_local_file_st.multi_fille_choosed[G_localnameset.paga * 3 + 2] == 1)
    {
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x3.pic=75", strlen("x3.pic=75"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx3.pic=168", strlen("zx3.pic=168"), 0, TRUE);
      usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x3.pic=76", strlen("x3.pic=76"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx3.pic=169", strlen("zx3.pic=169"), 0, TRUE);
      usleep(10);
    }

    // lancaigang260324: 设置第3项文件名和类型;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt3.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx3.txt=\"");
    strcat(Lo_send, G_localnameset.local_info[num].type);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);

    // lancaigang260324: 设置第3项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px3.pic=%d", pagetable, G_localnameset.local_info[num].pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx3,1", strlen("vis zx3,1"), 0, TRUE);
  }
  else
  {

    // lancaigang260324: 隐藏第3项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x3,0", strlen("vis x3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx3,0", strlen("vis zx3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px3,0", strlen("vis px3,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x3.pic=%d", 76);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx3,0", strlen("vis zx3,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "px3.pic=112", strlen("px3.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt3.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx3.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);
  // lancaigang260324: 设置上翻页按钮状态;
  if (G_localnameset.paga == 0)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=29", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=29", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=28", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=319", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);
  // lancaigang260324: 设置下翻页按钮状态;
  if (((G_localnameset.paga + 1) * 3) >= G_localnameset.sum)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic=26", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic2=26", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic=27", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic2=320", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  // lancaigang260324: 释放串口互斥锁;
  pthread_mutex_unlock(&g_uart_screen_lock);
}

/*
*********************************************************************
作者: lancaigang260324
文件: Usb_pthread.c
函数: usb_pthread_usbfile_choose_send
功能: 发送USB文件多选列表信息到串口屏显示
参数:
  - pagetable : 串口屏页面名称
返回值: void - 无返回值
说明:
  主逻辑:
  1) 获取串口互斥锁
  2) 根据选中数量设置删除/复制按钮状态
  3) 发送当前路径到chpath控件
  4) 循环处理当前页的3个文件项
  5) 每项根据选中状态设置勾选框图标
  6) 设置翻页按钮状态
*********************************************************************
*/
void usb_pthread_usbfile_choose_send(char pagetable[])
{
  // lancaigang260324: 定义发送缓冲区和局部变量;
  char Lo_send[256];
  memset(Lo_send, 0, 256);
  int num, i;
  // lancaigang260324: 提取相对路径(跳过前29个字符的绝对路径前缀);
  char *Lo_path = NULL;
  Lo_path = G_usbnameset.path;
  Lo_path = Lo_path + 29;
  // lancaigang260324: 获取串口互斥锁;
  pthread_mutex_lock(&g_uart_screen_lock);
  // lancaigang260324: 根据选中数量设置删除和复制按钮状态;
  if (g_file_choose_multi_usb_file_st.sum > 0){
    // lancaigang260324: 有选中文件时启用删除按钮;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "del.pic=165", strlen("del.pic=165"), 0, TRUE);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "del.pic2=166", strlen("del.pic2=166"), 0, TRUE);
    usleep(10);
    // lancaigang260324: 根据本地存储状态设置复制按钮;
    if (G_usbstates == 1){
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "cp.pic=162", strlen("cp.pic=162"), 0, TRUE);
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "cp.pic2=163", strlen("cp.pic2=163"), 0, TRUE);
      usleep(10);
    }
    else{
      // lancaigang260324: 本地存储不可用时禁用复制按钮;
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "cp.pic=164", strlen("cp.pic=164"), 0, TRUE);
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "cp.pic2=164", strlen("cp.pic2=164"), 0, TRUE);
      usleep(10);
    }
  }
  else{
    // lancaigang260324: 无选中文件时禁用删除和复制按钮;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "del.pic=167", strlen("del.pic=167"), 0, TRUE);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "del.pic2=167", strlen("del.pic2=167"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "cp.pic=164", strlen("cp.pic=164"), 0, TRUE);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "cp.pic2=164", strlen("cp.pic2=164"), 0, TRUE);
    usleep(10);
  }
  // lancaigang260324: 发送当前路径到chpath控件;
  memset(Lo_send, 0, 256);
  strcat(Lo_send, pagetable);
  strcat(Lo_send, ".chpath.txt=\"");
  strcat(Lo_send, Lo_path);
  strcat(Lo_send, "\"");
  utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  usleep(10);
  // lancaigang260324: 计算当前页第1项的索引;
  num = G_usbnameset.paga * 3;
  // lancaigang260324: 处理第1个文件项显示;
  if (num < G_usbnameset.sum){
    // lancaigang260324: 显示第1项的各控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x1,1", strlen("vis x1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx1,1", strlen("vis zx1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px1,1", strlen("vis px1,1"), 0, TRUE);
    usleep(10);
    // lancaigang260324: 根据选中状态设置勾选框图标;
    if (g_file_choose_multi_usb_file_st.multi_fille_choosed[G_usbnameset.paga * 3 + 0] == 1){
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x1.pic=75", strlen("x1.pic=75"), 0, TRUE);
      usleep(10);
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx1.pic=168", strlen("zx1.pic=168"), 0, TRUE);
      usleep(10);
    }
    else{
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x1.pic=76", strlen("x1.pic=76"), 0, TRUE);
      usleep(10);
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx1.pic=169", strlen("zx1.pic=169"), 0, TRUE);
      usleep(10);
    }
    // lancaigang260324: 设置第1项文件名;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt1.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    // lancaigang260324: 设置第1项文件类型;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx1.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].type);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    // lancaigang260324: 设置第1项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px1.pic=%d", pagetable, G_usbnameset.usb_info[num].pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx1,1", strlen("vis zx1,1"), 0, TRUE);
  }
  else{
    // lancaigang260324: 隐藏第1项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x1,0", strlen("vis x1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx1,0", strlen("vis zx1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px1,0", strlen("vis px1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x1.pic=%d", 76);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx1,0", strlen("vis zx1,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "px1.pic=112", strlen("px1.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt1.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx1.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);
  // lancaigang260324: 计算当前页第2项的索引;
  num = G_usbnameset.paga * 3 + 1;
  // lancaigang260324: 处理第2个文件项显示;
  if (num < G_usbnameset.sum){
    // lancaigang260324: 显示第2项的各控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x2,1", strlen("vis x2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx2,1", strlen("vis zx2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px2,1", strlen("vis px2,1"), 0, TRUE);
    usleep(10);
    // lancaigang260324: 根据选中状态设置勾选框图标;
    if (g_file_choose_multi_usb_file_st.multi_fille_choosed[G_usbnameset.paga * 3 + 1] == 1){
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x2.pic=75", strlen("x2.pic=75"), 0, TRUE);
      usleep(10);
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx2.pic=168", strlen("zx2.pic=168"), 0, TRUE);
      usleep(10);
    }
    else{
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x2.pic=76", strlen("x2.pic=76"), 0, TRUE);
      usleep(10);
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx2.pic=169", strlen("zx2.pic=169"), 0, TRUE);
      usleep(10);
    }
    // lancaigang260324: 设置第2项文件名和类型;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt2.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx2.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].type);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    // lancaigang260324: 设置第2项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px2.pic=%d", pagetable, G_usbnameset.usb_info[num].pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx2,1", strlen("vis zx2,1"), 0, TRUE);
  }
  else{
    // lancaigang260324: 隐藏第2项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x2,0", strlen("vis x2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx2,0", strlen("vis zx2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px2,0", strlen("vis px2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x2.pic=%d", 76);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx2,0", strlen("vis zx2,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "px2.pic=112", strlen("px2.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt2.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx2.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }
  usleep(10);
  // lancaigang260324: 计算当前页第3项的索引;
  num = G_usbnameset.paga * 3 + 2;
  // lancaigang260324: 处理第3个文件项显示;
  if (num < G_usbnameset.sum){
    // lancaigang260324: 显示第3项的各控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x3,1", strlen("vis x3,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx3,1", strlen("vis zx3,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px3,1", strlen("vis px3,1"), 0, TRUE);
    usleep(10);
    // lancaigang260324: 根据选中状态设置勾选框图标;
    if (g_file_choose_multi_usb_file_st.multi_fille_choosed[G_usbnameset.paga * 3 + 2] == 1){
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x3.pic=75", strlen("x3.pic=75"), 0, TRUE);
      usleep(10);
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx3.pic=168", strlen("zx3.pic=168"), 0, TRUE);
      usleep(10);
    }
    else{
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x3.pic=76", strlen("x3.pic=76"), 0, TRUE);
      usleep(10);
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx3.pic=169", strlen("zx3.pic=169"), 0, TRUE);
      usleep(10);
    }
    // lancaigang260324: 设置第3项文件名和类型;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt3.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx3.txt=\"");
    strcat(Lo_send, G_usbnameset.usb_info[num].type);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    // lancaigang260324: 设置第3项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px3.pic=%d", pagetable, G_usbnameset.usb_info[num].pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx3,1", strlen("vis zx3,1"), 0, TRUE);
  }
  else{
    // lancaigang260324: 隐藏第3项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x3,0", strlen("vis x3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx3,0", strlen("vis zx3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px3,0", strlen("vis px3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x3.pic=%d", 76);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx3,0", strlen("vis zx3,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "px3.pic=112", strlen("px3.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt3.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx3.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);
  // lancaigang260324: 设置上翻页按钮状态;
  if (G_usbnameset.paga == 0){
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=29", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=29", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else{
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=28", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=319", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);
  // lancaigang260324: 设置下翻页按钮状态;
  if (((G_usbnameset.paga + 1) * 3) >= G_usbnameset.sum){
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic=26", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic2=26", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else{
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic=27", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic2=320", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  // lancaigang260324: 释放串口互斥锁;
  pthread_mutex_unlock(&g_uart_screen_lock);
}



/*
*********************************************************************
作者: lancaigang260324
文件: Usb_pthread.c
函数: Usb_pthread_hischooseSend
功能: 发送历史文件多选列表信息到串口屏显示
参数:
  - pagetable : 串口屏页面名称
返回值: void - 无返回值
说明:
  主逻辑:
  1) 获取串口互斥锁
  2) 根据选中数量设置删除按钮状态
  3) 循环处理当前页的3个历史记录项
  4) 每项根据选中状态设置勾选框图标
  5) 设置翻页按钮状态
*********************************************************************
*/
void Usb_pthread_hischooseSend(char pagetable[])
{

  // lancaigang260324: 定义发送缓冲区和局部变量;
  char Lo_send[256];
  memset(Lo_send, 0, 256);
  int num, i;

  // lancaigang260324: 获取串口互斥锁;
  pthread_mutex_lock(&g_uart_screen_lock);

  // lancaigang260324: 根据选中数量设置删除按钮状态;
  if (g_file_choose_multi_history_file_st.sum > 0)
  {
    // lancaigang260324: 有选中文件时启用删除按钮;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "del.pic=165", strlen("del.pic=165"), 0, TRUE);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "del.pic2=166", strlen("del.pic2=166"), 0, TRUE);
    usleep(10);
  }
  else
  {
    // lancaigang260324: 无选中文件时禁用删除按钮;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "del.pic=167", strlen("del.pic=167"), 0, TRUE);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "del.pic2=167", strlen("del.pic2=167"), 0, TRUE);
    usleep(10);
  }

  // lancaigang260324: 计算当前页第1项的索引;
  num = G_hisnameset.paga * 3;

  // lancaigang260324: 处理第1个历史记录项显示;
  if (num < G_hisnameset.sum)
  {

    // lancaigang260324: 显示第1项的各控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x1,1", strlen("vis x1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx1,1", strlen("vis zx1,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px1,1", strlen("vis px1,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 根据选中状态设置勾选框图标;
    if (g_file_choose_multi_history_file_st.multi_fille_choosed[G_hisnameset.paga * 3 + 0] == 1)
    {
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x1.pic=75", strlen("x1.pic=75"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx1.pic=168", strlen("zx1.pic=168"), 0, TRUE);
      usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x1.pic=76", strlen("x1.pic=76"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx1.pic=169", strlen("zx1.pic=169"), 0, TRUE);
      usleep(10);
    }

    // lancaigang260324: 设置第1项文件名;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt1.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第1项日期;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.tx1.txt=\"%d/%02d/%02d\"", pagetable, G_hisnameset.his_info[num].Year, G_hisnameset.his_info[num].Mon, G_hisnameset.his_info[num].Day);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第1项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px1.pic=%d", pagetable, G_hisnameset.his_info[num].p_pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx1,1", strlen("vis zx1,1"), 0, TRUE);
  }
  else
  {

    // lancaigang260324: 隐藏第1项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x1,0", strlen("vis x1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx1,0", strlen("vis zx1,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px1,0", strlen("vis px1,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x1.pic=%d", 76);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx1,0", strlen("vis zx1,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "px1.pic=112", strlen("px1.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt1.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx1.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);

  // lancaigang260324: 计算当前页第2项的索引;
  num = G_hisnameset.paga * 3 + 1;

  // lancaigang260324: 处理第2个历史记录项显示;
  if (num < G_hisnameset.sum)
  {

    // lancaigang260324: 显示第2项的各控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x2,1", strlen("vis x2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx2,1", strlen("vis zx2,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px2,1", strlen("vis px2,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 根据选中状态设置勾选框图标;
    if (g_file_choose_multi_history_file_st.multi_fille_choosed[G_hisnameset.paga * 3 + 1] == 1)
    {
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x2.pic=75", strlen("x2.pic=75"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx2.pic=168", strlen("zx2.pic=168"), 0, TRUE);
      usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x2.pic=76", strlen("x2.pic=76"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx2.pic=169", strlen("zx2.pic=169"), 0, TRUE);
      usleep(10);
    }

    // lancaigang260324: 设置第2项文件名和类型;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt2.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.tx2.txt=\"%d/%02d/%02d\"", pagetable, G_hisnameset.his_info[num].Year, G_hisnameset.his_info[num].Mon, G_hisnameset.his_info[num].Day);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // lancaigang260324: 设置第2项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px2.pic=%d", pagetable, G_hisnameset.his_info[num].p_pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx2,1", strlen("vis zx2,1"), 0, TRUE);
  }
  else
  {

    // lancaigang260324: 隐藏第2项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x2,0", strlen("vis x2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx2,0", strlen("vis zx2,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px2,0", strlen("vis px2,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x2.pic=%d", 76);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx2,0", strlen("vis zx2,0"), 0, TRUE);
    usleep(10);

    utils_uart_send_string(g_uart_screen_fd, "px2.pic=112", strlen("px2.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt2.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx2.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
  }
  usleep(10);

  // lancaigang260324: 计算当前页第3项的索引;
  num = G_hisnameset.paga * 3 + 2;

  // lancaigang260324: 处理第3个历史记录项显示;
  if (num < G_hisnameset.sum)
  {

    // lancaigang260324: 显示第3项的各控件;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x3,1", strlen("vis x3,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx3,1", strlen("vis zx3,1"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px3,1", strlen("vis px3,1"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 根据选中状态设置勾选框图标;
    if (g_file_choose_multi_history_file_st.multi_fille_choosed[G_hisnameset.paga * 3 + 2] == 1)
    {
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x3.pic=75", strlen("x3.pic=75"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx3.pic=168", strlen("zx3.pic=168"), 0, TRUE);
      usleep(10);
    }
    else
    {
      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "x3.pic=76", strlen("x3.pic=76"), 0, TRUE);
      usleep(10);

      memset(Lo_send, 0, 256);
      utils_uart_send_string(g_uart_screen_fd, "zx3.pic=169", strlen("zx3.pic=169"), 0, TRUE);
      usleep(10);
    }

    // lancaigang260324: 设置第3项文件名和类型;
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt3.txt=\"");
    strcat(Lo_send, G_hisnameset.his_info[num].name);
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.tx3.txt=\"%d/%02d/%02d\"", pagetable, G_hisnameset.his_info[num].Year, G_hisnameset.his_info[num].Mon, G_hisnameset.his_info[num].Day);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

    usleep(10);

    // lancaigang260324: 设置第3项图标;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.px3.pic=%d", pagetable, G_hisnameset.his_info[num].p_pic);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx3,1", strlen("vis zx3,1"), 0, TRUE);
  }
  else
  {

    // lancaigang260324: 隐藏第3项控件并清空内容;
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis x3,0", strlen("vis x3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis zx3,0", strlen("vis zx3,0"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    utils_uart_send_string(g_uart_screen_fd, "vis px3,0", strlen("vis px3,0"), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "x3.pic=%d", 76);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "vis zx3,0", strlen("vis zx3,0"), 0, TRUE);
    usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "px3.pic=112", strlen("px3.pic=112"), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".xt3.txt=\"           ");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    strcat(Lo_send, pagetable);
    strcat(Lo_send, ".tx3.txt=\"");
    strcat(Lo_send, "\"");
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);
  // lancaigang260324: 设置上翻页按钮状态;
  if (G_hisnameset.paga == 0)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=29", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=29", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic=28", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b4.pic2=319", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  usleep(10);
  // lancaigang260324: 设置下翻页按钮状态;
  if (((G_hisnameset.paga + 1) * 3) >= G_hisnameset.sum)
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic=26", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic2=26", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }
  else
  {
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic=27", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "%s.b5.pic2=320", pagetable);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
  }

  // lancaigang260324: 释放串口互斥锁;
  pthread_mutex_unlock(&g_uart_screen_lock);
}













