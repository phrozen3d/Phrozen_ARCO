/*
*********************************************************************
作者: lancaigang260324
文件: TimeFind_pthread.c
功能: ARCO300 主板定时扫描线程模块
       本文件实现一个每 5 秒执行一次的周期性后台线程, 负责以下任务:

       1. OTA 升级保护: 升级进行中时阻塞所有串口屏通信;
       2. 电机自动关闭 (M84): 非打印状态下累计 600 秒后发送 M84 指令;
       3. WiFi 热点扫描 + IP 更新: 每 25 秒扫描一次 WiFi, 获取本机 IP
          并刷新串口屏待机页/打印页的 IP 显示与 WiFi 图标;
       4. AMS (多色耗材系统) 状态监控: 检测 AMS 插拔事件并推送状态;
       5. USB 存储器热插拔检测: 检测 U 盘插拔, 挂载路径并刷新文件列表;
       6. Klipper 状态异常恢复:
          g_klipper_abnormal_state_code=-1: 发送 server.info 查询连接;
          g_klipper_abnormal_state_code=-3: firmware_restart 恢复固件错误;
          g_klipper_abnormal_state_code=-2: server.info + 延时重置;
          g_klipper_abnormal_state_code=-5: firmware_restart 恢复打印停止错误;
          g_klipper_abnormal_state_code=-6: firmware_restart 恢复打印取消;
       7. 屏幕背光超时保护: 累计等待时间到达阈值后调暗背光 (dim=5);
       8. 打印历史刷新: 每 600 秒请求一次 server.history.list;
       9. LED 状态同步: 根据 g_dev_led_status 标志下发 LED_State 指令;
      10. AMS 固件升级超时: 超时自动跳过 AMS 升级;
      11. 打印取消/暂停超时跳转: 超时后跳转到 home/printing 页面;
      12. 护罩腔温风扇控制: 根据实际腔温与目标腔温控制 M106 P3;
      13. RAM 不足告警: 可用内存低于 0.3 时弹出警告页面;
      14. OTA 下载超时取消: 下载计时器到 1 时推送取消通知;
      15. OTA 版本心跳上报: 每 60 * 5 = 300 秒向 App 上报当前固件版本;
      16. 护罩传感器在线状态上报: 腔温传感器连接状态变化时通知 App.
*********************************************************************
*/
#include "Global.h"

//lancaigang260324: WiFi 连接状态标志 (0=断开, 1=已连接);
extern int G_wifistates;
//lancaigang260324: App TCP 客户端套接字 fd;
extern int G_app_client_fd;

//lancaigang260324: 护罩风扇传感器在线状态缓存 (-1=未知, 0=离线, 1=在线);
int Lo_fan_states = -1;
//lancaigang260324: 通用计数器, 用于 G_printfinish 清零周期控制;
int Lo_countertime = 0;








/*
*********************************************************************
作者: lancaigang260324
文件: TimeFind_pthread.c
函数: time_find_5s_task_pthread
功能: 定时扫描线程主体, 每 5 秒执行一轮周期性任务
参数:
  - arg : pthread 传入参数 (未使用)
返回值: void*
  - NULL : 线程退出 (实际不退出, 内部永久循环)
说明:
  线程初始化后进入永久循环, 每轮末尾 sleep(5) 隔 5 秒;
  包含 WiFi 扫描/IP 刷新/AMS 检测/USB 检测/
  Klipper 异常恢复/LED 同步/屏保/护罩风扇控制/OTA 超时等全部周期任务.
*********************************************************************
*/
void *time_find_5s_task_pthread(void *arg)
{
  int Lo_ret;
  char Lo_path[64] = {"\0"};
  sprintf(Lo_path, WIFIPATH);
  char Lo_replyBuff[4096] = {"\0"};
  size_t Lo_len;
  int Lo_time = 5;
  int Lo_time_M84 = 0;
  int Lo_his_data = 0;
  int Lo_ram_data = 0;
  char Lo_send[256];
  int Lo_i = 0;
  memset(Lo_send, 0, 256);
  static struct wpa_ctrl *Lo_conn;
  Lo_len = 2048;
  char *local_ip;
  while (1){
    // lancaigang260324: OTA 升级进行中线程不允许串口屏收发数据;
    if (g_updating_process_flag == 1){
      //lancaigang260324: 休眠 5 秒后继续循环;
      sleep(5);
      continue;
    }
    // lancaigang260324: 非打印状态下每 120*5=600 秒发送 M84 关闭电机;
    if (Lo_time_M84 < 240){
      if (g_printer_status_readfd == 1){
        Lo_time_M84++;
      }
    }
    else{
      Lo_time_M84 = 0;
      if (g_printer_status_readfd == 1){
        memset(Lo_send, 0, 256);
        //lancaigang260324: 发送 M84 命令关闭电机;
        strcat(Lo_send, "{\"id\":38948,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
        websocket_pthread_client_send(Lo_send);
      }
    }
    // /////////////////////////////////////////////
    // if (G_Wifi_Refresh == 1)
    // {
    //   Lo_conn = wpa_ctrl_open(Lo_path);
    //   if (!Lo_conn)
    //   {
    //     // ///printf("wpa_error!\n");
    //   }
    //   else
    //   {
    //     memset(Lo_replyBuff, 0, 4096);
    //     Lo_ret = wpa_ctrl_request(Lo_conn, "SCAN", strlen("SCAN"), Lo_replyBuff, &Lo_len, NULL);
    //     if (-2 == Lo_ret)
    //     {
    //     }
    //     else if (Lo_ret < 0)
    //     {
    //     }
    //     else if (0 == Lo_ret)
    //     {
    //       // ///printf("扫描成功：%s \n", Lo_replyBuff);
    //     }
    //   }
    //   wpa_ctrl_close(Lo_conn);
    //   // sleep(1);
    //   // local_ip = utils_get_local_ip();
    //   // if (local_ip == NULL)
    //   // {
    //   //   if (G_wifistates == 1)
    //   //   {
    //   //     pthread_mutex_lock(&g_uart_screen_lock);
    //   //     utils_uart_send_string(g_uart_screen_fd, "standby.PRINT_IP.txt=\"IP:127.0.0.1\"", strlen("standby.PRINT_IP.txt=\"IP:127.0.0.1\""), 0, TRUE);
    //   //     usleep(10);
    //   //     utils_uart_send_string(g_uart_screen_fd, "printing.PRINT_IP.txt=\"IP:127.0.0.1\"", strlen("printing.PRINT_IP.txt=\"IP:127.0.0.1\""), 0, TRUE);
    //   //     pthread_mutex_unlock(&g_uart_screen_lock);
    //   //     utils_Global_Control("0", 0, 2, 0); // 更新所有wifi图标
    //   //     G_wifistates = 0;
    //   //   }
    //   // }
    //   // else
    //   // {
    //   //   // ///printf("DEBUG:local_ip:%s\n", local_ip);
    //   //   if (G_wifistates == 0)
    //   //   {
    //   //     pthread_mutex_lock(&g_uart_screen_lock);
    //   //     memset(Lo_send, 0, 256);
    //   //     sprintf(Lo_send, "standby.PRINT_IP.txt=\"IP:%s\"", local_ip);
    //   //     utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    //   //     usleep(10);
    //   //     memset(Lo_send, 0, 256);
    //   //     sprintf(Lo_send, "printing.PRINT_IP.txt=\"IP:%s\"", local_ip);
    //   //     utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    //   //     usleep(10);
    //   //     pthread_mutex_unlock(&g_uart_screen_lock);

    //   //     // ///printf("DEBUG:local_ip:%s\n", local_ip);
    //   //     utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
    //   //     G_wifistates = 1;
    //   //   }
    //   // }
    //   G_Wifi_Refresh = 0;
    // }
    // lancaigang260324: 每 5*5=25 秒扫描 WiFi 并刷新 IP 显示;
    if (Lo_time > 5 && g_printer_status_readfd == 1){
      Lo_time = 0;
      // lancaigang260324: 通知串口屏开始扫描;
      pthread_mutex_lock(&g_uart_screen_lock);
      utils_uart_send_string(g_uart_screen_fd, "demo.demo_txt.txt=\"scan_start\"", strlen("demo.demo_txt.txt=\"scan_start\""), 0, TRUE);
      pthread_mutex_unlock(&g_uart_screen_lock);
      sleep(1);
      Lo_conn = wpa_ctrl_open(Lo_path);
      if (!Lo_conn){
        // lancaigang260324: wpa_ctrl 打开失败, 跳过扫描;
      }
      else{
        memset(Lo_replyBuff, 0, 4096);
        Lo_ret = wpa_ctrl_request(Lo_conn, "SCAN", strlen("SCAN"), Lo_replyBuff, &Lo_len, NULL);
        if (-2 == Lo_ret)
        {
        }
        else if (Lo_ret < 0)
        {
        }
        else if (0 == Lo_ret)
        {

          // ///printf("扫描成功：%s \n", Lo_replyBuff);
        }
      }
      wpa_ctrl_close(Lo_conn);
      sleep(1);
      // lancaigang260324: 获取本机 IP, 分类处理 IP 为空与有效两种情况;
      local_ip = utils_get_local_ip();
      if (local_ip == NULL)
      {
        // lancaigang260324: IP 为空, WiFi 已断开, 展示 127.0.0.1 并更新 WiFi 图标为断开;
        if (G_wifistates == 1)
        {
          pthread_mutex_lock(&g_uart_screen_lock);
          utils_uart_send_string(g_uart_screen_fd, "standby.PRINT_IP.txt=\"IP:127.0.0.1\"", strlen("standby.PRINT_IP.txt=\"IP:127.0.0.1\""), 0, TRUE);
          usleep(10);
          utils_uart_send_string(g_uart_screen_fd, "printing.PRINT_IP.txt=\"IP:127.0.0.1\"", strlen("printing.PRINT_IP.txt=\"IP:127.0.0.1\""), 0, TRUE);
          pthread_mutex_unlock(&g_uart_screen_lock);

          // lancaigang260324: 将 WiFi 图标切换为断开状态;
          utils_Global_Control("0", 0, 2, 0);
          G_wifistates = 0;
        }
      }
      else
      {
        // lancaigang260324: IP 有效, WiFi 已连接, 更新带 IP 地址并展示已连接图标;
        if (G_wifistates == 0)
        {
          pthread_mutex_lock(&g_uart_screen_lock);
          memset(Lo_send, 0, 256);
          sprintf(Lo_send, "standby.PRINT_IP.txt=\"IP:%s\"", local_ip);
          utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
          usleep(10);
          memset(Lo_send, 0, 256);
          sprintf(Lo_send, "printing.PRINT_IP.txt=\"IP:%s\"", local_ip);
          utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
          usleep(10);
          pthread_mutex_unlock(&g_uart_screen_lock);

          // lancaigang260324: 将 WiFi 图标切换为已连接状态;
          utils_Global_Control("0", 0, 2, 1);
          G_wifistates = 1;
        }
      }
      sleep(1);

      pthread_mutex_lock(&g_uart_screen_lock);
      utils_uart_send_string(g_uart_screen_fd, "demo.demo_txt.txt=\"scan_end\"", strlen("demo.demo_txt.txt=\"scan_end\""), 0, TRUE);
      pthread_mutex_unlock(&g_uart_screen_lock);
    }
    else
    {
      if (Lo_time < 100)
      {
        Lo_time++;
      }
    }

    // lancaigang260324: AMS 插入检测, 非升级状态下第一次检测到则更新状态并下发 p28 指令;
    static int g_ams_disconnect_count_tf = 0;
    #define AMS_DISCONNECT_THRESHOLD_TF 3  //lcg260409: AMS掉线去抖阈值, 3次×5秒=15秒;
    if (g_updating_process_flag != 1 && utils_get_amssater() == 1)
    {
      // lancaigang260324: AMS 来自新插入状态;
      if (G_AMSstate == 0)
      {
        g_ams_disconnect_count_tf = 0;  //lcg260409: AMS上线立即响应, 重置去抖计数器;
        G_AMSstate = 1;
        utis_pusbams_state();

        if (g_printer_status_readfd == 1)
        {
          memset(Lo_send, 0, 256);
          sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p28\"}}");
          websocket_pthread_client_send(Lo_send);
        }
      }
      else
      {
        g_ams_disconnect_count_tf = 0;  //lcg260409: AMS在线, 重置去抖计数器;
      }
    }
    else
    {
      // lancaigang260324: AMS 已拔出, 重置状态;
      if (G_AMSstate == 1)
      {
        g_ams_disconnect_count_tf++;
        //lcg260409: AMS掉线去抖, 连续检测N次才确认掉线;
        if (g_ams_disconnect_count_tf >= AMS_DISCONNECT_THRESHOLD_TF) {
          G_AMSstate = 0;
          g_ams_disconnect_count_tf = 0;
          utis_pusbams_state();
        }
      }
    }

    // lancaigang260324: USB 存储器插入检测;
    static int g_usb_disconnect_count = 0;
    #define USB_DISCONNECT_THRESHOLD 3  //lcg260409: USB掉线去抖阈值, 3次×5秒=15秒;
    if (utils_get_usbsater() == 1)
    {
      // lancaigang260324: 第一次检测到 U 盘插入;
      if (G_usbstates == 0)
      {
        g_usb_disconnect_count = 0;  //lcg260409: USB上线立即响应, 重置去抖计数器;

#if MAIN_VERSION == MKS_VERSION
        // lancaigang260324: MKS 版本挂载路径;
        utils_get_usbmount("/home/mks/printer_data/gcodes/USB_2");
        utils_get_usbmount("/home/mks/printer_data/gcodes/USB_1");
        utils_get_usbmount("/home/mks/printer_data/gcodes/USB");

#else
        // lancaigang260324: PRZ 版本挂载路径;
        utils_get_usbmount("/home/prz/printer_data/gcodes/USB_2");
        utils_get_usbmount("/home/prz/printer_data/gcodes/USB_1");
        utils_get_usbmount("/home/prz/printer_data/gcodes/USB");

#endif

        sleep(3);
        // lancaigang260324: 读取 USB 根目录文件列表;
        utils_usb_fddir(G_UsbPath);

        pthread_mutex_lock(&g_uart_screen_lock);
        // lancaigang260324: 更新串口屏 USB 图标为插入状态;
        utils_uart_send_string(g_uart_screen_fd, "print.usb.pic=71", strlen("print.usb.pic=71"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "print.usb.pic2=134", strlen("print.usb.pic2=134"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "vis usbno,0", strlen("vis usbno,0"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);

        G_usbnameset.paga = 0;
        // lancaigang260324: 将 USB 文件列表内容发送到串口屏;
        Usb_pthread_usbSend("usb");

        sleep(1);
        // lancaigang260324: 刷新所有页面 USB 状态图标;
        utils_Global_Control("0", 0, 1, 2);

        G_usbstates = 1;
        utis_pusbams_state();
      }
      else
      {
        g_usb_disconnect_count = 0;  //lcg260409: USB在线, 重置去抖计数器;
      }
    }
    else
    {
      // lancaigang260324: U 盘已拔出, 重置 USB 图标和状态;
      if (G_usbstates == 1)
      {
        g_usb_disconnect_count++;
        //lcg260409: USB掉线去抖, 连续检测N次才确认掉线;
        if (g_usb_disconnect_count >= USB_DISCONNECT_THRESHOLD) {
          g_usb_disconnect_count = 0;
          pthread_mutex_lock(&g_uart_screen_lock);
          utils_uart_send_string(g_uart_screen_fd, "print.usb.pic=72", strlen("print.usb.pic=72"), 0, TRUE);
          usleep(10);
          utils_uart_send_string(g_uart_screen_fd, "print.usb.pic2=72", strlen("print.usb.pic2=72"), 0, TRUE);
          usleep(10);
          utils_uart_send_string(g_uart_screen_fd, "vis usbno,1", strlen("vis usbno,1"), 0, TRUE);
          usleep(10);
          utils_uart_send_string(g_uart_screen_fd, "usb.usbno.pic=151", strlen("usb.usbno.pic=151"), 0, TRUE);
          usleep(10);
          utils_uart_send_string(g_uart_screen_fd, "usb.path.txt=\"\"", strlen("usb.path.txt=\"\""), 0, TRUE);
          pthread_mutex_unlock(&g_uart_screen_lock);
          // lancaigang260324: 刷新所有页面 USB 拔出状态;
          utils_Global_Control("0", 0, 0, 2);
          G_usbstates = 0;
          utis_pusbams_state();
        }
      }
    }

    // lancaigang260324: g_klipper_abnormal_state_code=-1: WebSocket 断开, 向 Klipper 发送 server.info 查询连接;
    if (g_klipper_abnormal_state_code == -1)
    {
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":65645,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
      websocket_pthread_client_send(Lo_send);
    }

    // lancaigang260324: g_klipper_abnormal_state_code=-3: 固件错误, 发送 firmware_restart 后重新订阅;
    if (g_klipper_abnormal_state_code == -3 && g_printer_status_readfd != 0xa)
    {
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":64627,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
      websocket_pthread_client_send(Lo_send);

      // lancaigang260324: 等待固件重启完成;
      sleep(10);

      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":65645,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
      websocket_pthread_client_send(Lo_send);

      sleep(2);

      // lancaigang260324: 重新订阅打印机对象信息;
      websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p28\"}}");
      websocket_pthread_client_send(Lo_send);
      g_printer_status_readfd = 1;
    }

    // lancaigang260324: g_klipper_abnormal_state_code=-2: 连接异常, server.info 查询后延时重置状态;
    if (g_klipper_abnormal_state_code == -2)
    {
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":65667,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
      websocket_pthread_client_send(Lo_send);
      sleep(5);
      // lancaigang260324: 重置状态机为正常;
      g_klipper_abnormal_state_code = 0;
    }

    // lancaigang260324: g_klipper_abnormal_state_code=-5: 打印停止错误, firmware_restart 恢复;
    if (g_klipper_abnormal_state_code == -5 && g_printer_status_readfd != 0xa)
    {
      sleep(8);
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":64627,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
      websocket_pthread_client_send(Lo_send);

      // lancaigang260324: 等待固件重启;
      sleep(10);
    }

    // lancaigang260324: g_klipper_abnormal_state_code=-6: 打印取消错误, firmware_restart 后重置为 -1 重连;
    if (g_klipper_abnormal_state_code == -6 && g_printer_status_readfd != 0xa)
    {
      sleep(10);
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":64627,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
      websocket_pthread_client_send(Lo_send);

      sleep(7);
      // lancaigang260324: 重置为 -1 等待下一轮 server.info 查询;
      g_klipper_abnormal_state_code = -1;
    }

    // lancaigang260324: 屏幕背光超时保护, 累计等待时间到阈值后调暗 (dim=5);
    if (g_screensaver_wait_time_count < g_screensaver_set_wait_time){
      g_screensaver_wait_time_count++;
      //PRZ_LOG_DEBUG("g_screensaver_wait_time_count=%d", g_screensaver_wait_time_count);
      //PRZ_LOG_DEBUG("g_screensaver_set_wait_time=%d", g_screensaver_set_wait_time);
      // lancaigang260324: 到达超时阈值时发送调暗指令;
      if (g_screensaver_wait_time_count == g_screensaver_set_wait_time){
        pthread_mutex_lock(&g_uart_screen_lock);
        // lancaigang260324: 发送调暗指令;
        //PRZ_LOG_DEBUG("Sending dim=5 to UART screen");
        utils_uart_send_string(g_uart_screen_fd, "dim=5", strlen("dim=5"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
      }
    }

    // lancaigang260324: 每 120*5=600 秒请求一次打印历史列表;
    if (Lo_his_data < 120)
    {
      if (g_printer_status_readfd == 1)
      {
        Lo_his_data++;
      }
    }
    else
    {
      Lo_his_data = 0;
      if (g_printer_status_readfd == 1 && g_klipper_abnormal_state_code != -1)
      {
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
        websocket_pthread_client_send(Lo_send);
      }
    }

    // lancaigang260324: 重置印刷等待输出标志;
    g_in_printing_data_st.out = 0;

    // lancaigang260324: 打印等待时间累加 (100 内, 每轮 +5);
    if (g_in_printing_data_st.motor_cooling_wait_time_count < 100 && g_in_printing_data_st.motor_cooling_wait_time_flag == 1)
    {
      g_in_printing_data_st.motor_cooling_wait_time_count = g_in_printing_data_st.motor_cooling_wait_time_count + 5;
    }

    // lancaigang260324: LED 状态同步, 根据 g_dev_led_status 向 Klipper 下发命令;
    if (g_in_printing_data_st.LED_STATES_Standby == 1 && (g_printer_status_readfd == 1 || g_printer_status_readfd == 3))
    {
      // lancaigang260324: g_dev_led_status=1 开灯, g_dev_led_status=0 关灯;
      if (g_dev_led_status == 1)
      {
        websocket_pthread_client_send("{\"id\":31147,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P0 LED_State=1\"}}");
      }
      else
      {
        websocket_pthread_client_send("{\"id\":31146,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P0 LED_State=0\"}}");
      }

      g_in_printing_data_st.LED_STATES_Standby = 0;
    }

    // lancaigang260324: AMS 固件升级超时监测, 8*5=40 秒后自动跳过;
    if (G_ams_update_state == 1)
    {
      G_ams_update_time++;
      // lancaigang260324: 超过 8 轮且进度为 0 则判定超时;
      if (G_ams_update_time == 8 && G_ams_update_value <= 0)
      {
        UDSClient_skip_amsupdate();
        G_ams_update_state = 0;
      }
      // lancaigang260324: 进度超过 10% 认为升级正常进行;
      if (G_ams_update_value > 10)
      {
        G_ams_update_state = 0;
      }
    }

    //lcg260407: 通用升级进度超时检测(所有DriveCode), 60秒无进度更新则尝试UDS重连并重发命令;
    if (g_updating_process_flag == 1 && G_version_update.DriveCode > 0) {
        if (G_ams_update_value == g_upgrade_last_progress) {
            g_upgrade_stalled_count++;  //lcg260407: 进度未变化, 计数+1;
        } else {
            //lcg260407: 进度有更新, 重置计数;
            g_upgrade_last_progress = G_ams_update_value;
            g_upgrade_stalled_count = 0;
        }

        //lcg260407: 12轮×5秒=60秒无进度更新, 判定超时;
        if (g_upgrade_stalled_count >= 12) {
            utils_upgrade_log("[TIMEOUT] DriveCode=%d 升级60秒无进度(停在%d%%), 检查UDS连接...",
                             G_version_update.DriveCode, G_ams_update_value);
            g_upgrade_stalled_count = 0;  //lcg260407: 重置计数, 避免重复触发;

            //lcg260407: 检查UDS连接, 未连接则等待重连;
            if (unixSocketConnectToServerFlag != 1) {
                utils_upgrade_log("[TIMEOUT] UDS断连, 等待重连(最多15秒)...");
                int uds_retry = 0;
                while (unixSocketConnectToServerFlag != 1 && uds_retry < 15) {
                    sleep(1);
                    uds_retry++;
                }

                if (unixSocketConnectToServerFlag != 1) {
                    //lcg260407: 重连失败, 终止升级;
                    utils_upgrade_log("[TIMEOUT] UDS重连失败, 终止升级");
                    g_updating_process_flag = 0;
                    g_upgrade_last_progress = -1;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    continue;  //lcg260407: 跳过本轮后续处理;
                }
                utils_upgrade_log("[TIMEOUT] UDS重连成功(等待%d秒)", uds_retry);
            }

            //lcg260407: UDS连接正常/已重连, 重发当前组件升级命令;
            utils_upgrade_log("[TIMEOUT] 重发升级命令: DriveCode=%d", G_version_update.DriveCode);
            char resend_cmd[512];
            memset(resend_cmd, 0, sizeof(resend_cmd));

            switch (G_version_update.DriveCode) {
                case 7:  //lcg260407: AMS Hub;
                    sprintf(resend_cmd,
                        "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":7}}",
                        G_version_update.V_AMs_hub, G_ALLUpdatePath);
                    break;
                case 1:  //lcg260407: AMS SN1;
                    sprintf(resend_cmd,
                        "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":1}}",
                        G_version_update.v_AMS_SN1, G_ALLUpdatePath);
                    break;
                case 11:  //lcg260407: HMI串口屏;
                    sprintf(resend_cmd,
                        "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":11}}",
                        G_version_update.v_ui, G_ALLUpdatePath);
                    break;
                case 16:  //lcg260407: Klipper固件;
                    sprintf(resend_cmd,
                        "{\"Cluster_ID\":0,\"Command\":507,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"/tmp/\"}}",
                        G_version_update.v_klipper_phrozen);
                    break;
                default:
                    utils_upgrade_log("[TIMEOUT] 未知DriveCode=%d, 无法重发", G_version_update.DriveCode);
                    break;
            }

            if (strlen(resend_cmd) > 0) {
                UDSClient_VirtualAppSendJson(strlen(resend_cmd), (uint8 *)resend_cmd);
                utils_upgrade_log("[TIMEOUT] 重发命令成功, 等待进度恢复...");
            }
        }
    }

    // lancaigang260324: 打印取消超时处理, 15*5=75 秒后跳转到 home 页;
    if (G_print_cancel_states == 1)
    {
      if (G_print_cancel < 15)
      {
        G_print_cancel++;
      }
      // lancaigang260324: 计数达 15 时跳转一次;
      if (G_print_cancel == 15)
      {
        G_print_cancel++;
        G_print_cancel_states = 0;

        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
      }
    }

    // lancaigang260324: 打印暂停超时处理, 15*5=75 秒后跳转到 printing 页;
    if (G_print_pause_states == 1)
    {
      if (G_print_pause < 15)
      {
        G_print_pause++;
      }
      // lancaigang260324: 计数达 15 时跳转一次;
      if (G_print_pause == 15)
      {
        G_print_pause++;
        G_print_pause_states = 0;

        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);
        // lancaigang260324: 若当前有层预览图则显示预览按鈕;
        if (G_Picsates == 1)
        {
          memset(Lo_send, 0, 256);
          strcat(Lo_send, "vis exp0,1");
          utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
          usleep(10);
        }
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "printing.b2.pic=102", strlen("printing.b2.pic=102"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
      }
    }

    // lancaigang260324: 护罩腔温风扇控制, 实际温度超过目标则开启 M106 P3;
    if (G_chamber_fan_data.state == 1)
    {
      printf("G_chamber_fan_data.temp_actual: %d\n", G_chamber_fan_data.temp_actual);
      printf("G_chamber_fan_data.temp_plan: %d\n", G_chamber_fan_data.temp_plan);
      // lancaigang260324: 实际腔温大于目标腔温且传感器在线时开启风扇;
      if (G_chamber_fan_data.temp_actual > G_chamber_fan_data.temp_plan && G_chamber_fan_data.temp_actual > -20)
      {
        printf("Turning fan ON\n");
        //run_a_gcode("M106 P3 S200");
        //lancaigang260324:改为255，铠甲风扇开到最大，防止风扇有些抖动；
        run_a_gcode("M106 P3 S255");
      }
      // lancaigang260324: 实际腔温小于等于目标则关闭风扇;
      else
      {
        printf("Turning fan OFF\n");
        //lancaigang260324：关闭铠甲风扇；
        run_a_gcode("M106 P3 S0");
      }
    }

    // lancaigang260324: RAM 内存不足告警, 爍 720*5=3600 秒检测一次;
    if (Lo_ram_data < 720)
    {
      Lo_ram_data++;
      printf("g_in_printing_data_st.free_ram %lf\n", g_in_printing_data_st.free_ram);
    }
    else
    {
      // lancaigang260324: 可用内存低于 0.3GB 且已连接时弹出警告;
      if (g_in_printing_data_st.free_ram < 0.3 && g_printer_status_readfd == 1)
      {
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=25", strlen("popup1.pop_num.val=25"), 0, TRUE);
        usleep(10);
        pthread_mutex_unlock(&g_uart_screen_lock);
        Lo_ram_data = 0;
      }
      // lancaigang260324: 内存恰当, 重置计数器;
      if (g_in_printing_data_st.free_ram >= 0.3)
      {
        Lo_ram_data = 0;
      }
    }

    // lancaigang260324: G_printfinish 定期清零, 每 10*5=50 秒清一次;
    if (++Lo_countertime >= 10)
    {
      if (G_printfinish > 0)
      {
        G_printfinish = 0;
      }
      // lancaigang260324: 执行后重置计数器;
      Lo_countertime = 0;
    }

    // lancaigang260324: OTA 下载超时取消监测, 计时器倒数至 1 时推送取消通知;
    if (G_ota_data.download_time > 0)
    {
      printf("G_ota_data.download_time: %d\n", G_ota_data.download_time);
      G_ota_data.download_time--;
      // lancaigang260324: 倒数至 1 时详发 ota_update_cancel_dowming 帧并弹出串口屏警告;
      if (G_ota_data.download_time == 1)
      {
        G_ota_data.cancel_state = 1;

        cJSON *data = cJSON_CreateObject();
        cJSON_AddNumberToObject(data, "old_version", FW_VERSION);
        // lancaigang260324: 如有 AMS 则附带 AMS 固件版本;
        if (G_AMSstate == 1)
        {
          cJSON_AddNumberToObject(data, "ams_version", G_version_info.v_AMS_SN1.fwVersion);
        }
        else
        {
          cJSON_AddNumberToObject(data, "ams_version", 0);
        }
        tcpserver_send_json_response(G_ota_client_fd, "ota_update_cancel_dowming", NULL, data);
        // lancaigang260324: 发送后释放 data 对象;
        cJSON_Delete(data);

        // lancaigang260324: 串口屏弹出超时提示弹窗;
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "pop_num.val=28", strlen("pop_num.val=28"), 0, TRUE);
        usleep(10);
        pthread_mutex_unlock(&g_uart_screen_lock);
      }
    }

    // lancaigang260324: OTA 版本心跳上报, 每 60*5=300 秒向 App 上报当前固件版本;
    if (Lo_i++ >= 60)
    {
      printf("Lo_i : %d\n", Lo_i);
      // lancaigang260324: App 已连接时才发送;
      if (G_ota_client_fd != -1)
      {
        printf("ota_update_nodowm_check Lo_i : %d\n", Lo_i);
        cJSON *data = cJSON_CreateObject();
        cJSON_AddNumberToObject(data, "old_version", FW_VERSION);
        // lancaigang260324: 如有 AMS 则附带 AMS 固件版本;
        if (G_AMSstate == 1)
        {
          cJSON_AddNumberToObject(data, "ams_version", G_version_info.v_AMS_SN1.fwVersion);
        }
        else
        {
          cJSON_AddNumberToObject(data, "ams_version", 0);
        }
        tcpserver_send_json_response(G_ota_client_fd, "ota_update_nodowm_check", NULL, data);
        // lancaigang260324: 发送后释放 data 对象;
        cJSON_Delete(data);
      }

      Lo_i = 0;
    }
    printf("Lo_i : %d\n", Lo_i);

    // lancaigang260324: 护罩腔温传感器在线状态上报, 连接状态变化时推送 shield_status;
    if (G_chamber_fan_data.temp_actual > -20)
    {
      // lancaigang260324: 传感器已在线且状态首次发生变化时通知 App;
      if (Lo_fan_states != 1 && Lo_fan_states != -1)
      {
        cJSON *data = cJSON_CreateObject();
        cJSON_AddStringToObject(data, "setting", "");
        cJSON_AddBoolToObject(data, "connected", true);
        tcpserver_send_json_response(G_app_client_fd, "shield_status", NULL, data);
        usleep(10);
        // lancaigang260324: 发送后释放 data 对象;
        cJSON_Delete(data);
      }
      Lo_fan_states = 1;
    }
    else
    {
      // lancaigang260324: 传感器离线且 App 已连接时通知断开;
      if (Lo_fan_states != 0 && G_app_client_fd != -1)
      {
        cJSON *data = cJSON_CreateObject();
        cJSON_AddStringToObject(data, "setting", "");
        cJSON_AddBoolToObject(data, "connected", false);
        tcpserver_send_json_response(G_app_client_fd, "shield_status", NULL, data);
        usleep(10);
        // lancaigang260324: 发送后释放 data 对象;
        cJSON_Delete(data);
      }
      Lo_fan_states = 0;
    }

    // lancaigang260324: 每轮最后 sleep(5) 隔 5 秒进入下一循环;
    sleep(5);
  }
}







