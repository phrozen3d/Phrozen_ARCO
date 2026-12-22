#include "Global.h"

extern int G_wifistates;

extern int G_app_client_fd; //客户端套接字

int Lo_fan_states = -1;
int Lo_countertime = 0;
/***************************************************
函数名称：TimeFind_pthread
输入参数：
返 回 值:
功能描述: 扫描，每五秒扫描一次
***************************************************/
void *TimeFind_pthread(void *arg)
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

  while (1)
  {
    // lancaigang240408：升级过程中线程不允许串口屏收发数据
    if (G_UpdateInProcessFlag == 1)
    {
      sleep(5);
      continue;
    }

    if (Lo_time_M84 < 240) // 120*5 = 600秒关闭电机一次非打印过程
    {
      if (G_webreadfd == 1)
      {
        Lo_time_M84++;
      }
    }
    else
    {
      Lo_time_M84 = 0;
      if (G_webreadfd == 1)
      {
        memset(Lo_send, 0, 256);
        strcat(Lo_send, "{\"id\":38948,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
        Websocket_pthread_client_send(Lo_send);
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
    //   //     pthread_mutex_lock(&G_UartMute);
    //   //     Utils_sendstring(G_Uartfd, "standby.PRINT_IP.txt=\"IP:127.0.0.1\"", strlen("standby.PRINT_IP.txt=\"IP:127.0.0.1\""), 0, TRUE);
    //   //     usleep(10);
    //   //     Utils_sendstring(G_Uartfd, "printing.PRINT_IP.txt=\"IP:127.0.0.1\"", strlen("printing.PRINT_IP.txt=\"IP:127.0.0.1\""), 0, TRUE);
    //   //     pthread_mutex_unlock(&G_UartMute);

    //   //     utils_Global_Control("0", 0, 2, 0); // 更新所有wifi图标
    //   //     G_wifistates = 0;
    //   //   }
    //   // }
    //   // else
    //   // {
    //   //   // ///printf("DEBUG:local_ip:%s\n", local_ip);
    //   //   if (G_wifistates == 0)
    //   //   {
    //   //     pthread_mutex_lock(&G_UartMute);
    //   //     memset(Lo_send, 0, 256);
    //   //     sprintf(Lo_send, "standby.PRINT_IP.txt=\"IP:%s\"", local_ip);
    //   //     Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    //   //     usleep(10);
    //   //     memset(Lo_send, 0, 256);
    //   //     sprintf(Lo_send, "printing.PRINT_IP.txt=\"IP:%s\"", local_ip);
    //   //     Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    //   //     usleep(10);
    //   //     pthread_mutex_unlock(&G_UartMute);

    //   //     // ///printf("DEBUG:local_ip:%s\n", local_ip);
    //   //     utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
    //   //     G_wifistates = 1;
    //   //   }
    //   // }

    //   G_Wifi_Refresh = 0;
    // }

    //////////////////////////////////////
    if (Lo_time > 5 && G_webreadfd == 1) // 5*5 = 25秒
    {

      Lo_time = 0;

      pthread_mutex_lock(&G_UartMute);
      Utils_sendstring(G_Uartfd, "demo.demo_txt.txt=\"scan_start\"", strlen("demo.demo_txt.txt=\"scan_start\""), 0, TRUE);
      pthread_mutex_unlock(&G_UartMute);
      sleep(1);
      Lo_conn = wpa_ctrl_open(Lo_path);
      if (!Lo_conn)
      {
        // ///printf("wpa_error!\n");
      }
      else
      {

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
      local_ip = utils_get_local_ip();
      if (local_ip == NULL)
      {

        if (G_wifistates == 1)
        {
          pthread_mutex_lock(&G_UartMute);
          Utils_sendstring(G_Uartfd, "standby.PRINT_IP.txt=\"IP:127.0.0.1\"", strlen("standby.PRINT_IP.txt=\"IP:127.0.0.1\""), 0, TRUE);
          usleep(10);
          Utils_sendstring(G_Uartfd, "printing.PRINT_IP.txt=\"IP:127.0.0.1\"", strlen("printing.PRINT_IP.txt=\"IP:127.0.0.1\""), 0, TRUE);
          pthread_mutex_unlock(&G_UartMute);

          utils_Global_Control("0", 0, 2, 0); // 更新所有wifi图标
          G_wifistates = 0;
        }
      }
      else
      {
        // ///printf("DEBUG:local_ip:%s\n", local_ip);
        if (G_wifistates == 0)
        {
          pthread_mutex_lock(&G_UartMute);
          memset(Lo_send, 0, 256);
          sprintf(Lo_send, "standby.PRINT_IP.txt=\"IP:%s\"", local_ip);
          Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
          usleep(10);
          memset(Lo_send, 0, 256);
          sprintf(Lo_send, "printing.PRINT_IP.txt=\"IP:%s\"", local_ip);
          Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
          usleep(10);
          pthread_mutex_unlock(&G_UartMute);

          // ///printf("DEBUG:local_ip:%s\n", local_ip);
          utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
          G_wifistates = 1;
        }
      }
      sleep(1);

      pthread_mutex_lock(&G_UartMute);
      Utils_sendstring(G_Uartfd, "demo.demo_txt.txt=\"scan_end\"", strlen("demo.demo_txt.txt=\"scan_end\""), 0, TRUE);
      pthread_mutex_unlock(&G_UartMute);
    }
    else
    {
      if (Lo_time < 100)
      {
        Lo_time++;
      }
    }

    /////////////////////////////////////////////////

    if (G_UpdateInProcessFlag != 1 && utils_get_amssater() == 1) // ams
    {
      if (G_AMSstate == 0)
      {
        /// printf("G_AMSstate == 1\n");
        G_AMSstate = 1;
        utis_pusbams_state();

        if (G_webreadfd == 1)
        {
          memset(Lo_send, 0, 256);
          sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p28\"}}");
          Websocket_pthread_client_send(Lo_send);
        }
      }
    }
    else
    {
      if (G_AMSstate == 1)
      {
        /// printf("G_AMSstate == 0\n");
        G_AMSstate = 0;
        utis_pusbams_state();
      }
    }

    if (utils_get_usbsater() == 1)
    {
      if (G_usbstates == 0)
      {
        /// printf("utils_get_usbsater() == 1\n");

#if MAIN_VERSION == MKS_VERSION
        utils_get_usbmount("/home/mks/printer_data/gcodes/USB_2");
        utils_get_usbmount("/home/mks/printer_data/gcodes/USB_1");
        utils_get_usbmount("/home/mks/printer_data/gcodes/USB");

#else
        utils_get_usbmount("/home/prz/printer_data/gcodes/USB_2");
        utils_get_usbmount("/home/prz/printer_data/gcodes/USB_1");
        utils_get_usbmount("/home/prz/printer_data/gcodes/USB");

#endif

        sleep(3);
        utils_usb_fddir(G_UsbPath);

        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "print.usb.pic=71", strlen("print.usb.pic=71"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "print.usb.pic2=134", strlen("print.usb.pic2=134"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "vis usbno,0", strlen("vis usbno,0"), 0, TRUE);

        pthread_mutex_unlock(&G_UartMute);

        G_usbnameset.paga = 0;
        Usb_pthread_usbSend("usb");

        sleep(1);

        utils_Global_Control("0", 0, 1, 2);

        G_usbstates = 1;
        utis_pusbams_state();
      }
    }
    else
    {
      // ///printf("0:%s\n", local_ip);
      if (G_usbstates == 1)
      {
        /// printf("utils_get_usbsater() == 0\n");
        // ///printf("DEBUG:local_ip:%s\n", local_ip);
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "print.usb.pic=72", strlen("print.usb.pic=72"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "print.usb.pic2=72", strlen("print.usb.pic2=72"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "vis usbno,1", strlen("vis usbno,1"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "usb.usbno.pic=151", strlen("usb.usbno.pic=151"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "usb.path.txt=\"\"", strlen("usb.path.txt=\"\""), 0, TRUE);

        pthread_mutex_unlock(&G_UartMute);
        utils_Global_Control("0", 0, 0, 2);
        G_usbstates = 0;
        utis_pusbams_state();
      }
    }

    // if (G_state == -1 && G_webreadfd == 1) // 断开但不在打印过程中
    if (G_state == -1)
    {

      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":65645,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
      Websocket_pthread_client_send(Lo_send);
      // memset(Lo_send, 0, 256);
      // strcat(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
      // Websocket_pthread_client_send(Lo_send);

      // Websocket_pthread_client_send(G_info);

      // memset(Lo_send, 0, 256);
      // sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p28\"}}");
      // Websocket_pthread_client_send(Lo_send);
      // G_webreadfd = 1;
    }

    if (G_state == -3 && G_webreadfd != 0xa)
    {

      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":64627,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
      Websocket_pthread_client_send(Lo_send);
      // memset(Lo_send, 0, 256);
      // strcat(Lo_send, "{\"id\":22577,\"method\":\"printer.restart\",\"jsonrpc\":\"2.0\"}");
      // Websocket_pthread_client_send(Lo_send);

      sleep(10);

      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":65645,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
      Websocket_pthread_client_send(Lo_send);
      // memset(Lo_send, 0, 256);
      // strcat(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
      // Websocket_pthread_client_send(Lo_send);

      sleep(2);

      Websocket_pthread_client_send(G_info);

      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p28\"}}");
      Websocket_pthread_client_send(Lo_send);
      G_webreadfd = 1;
    }

    if (G_state == -2)
    {
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":65667,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
      Websocket_pthread_client_send(Lo_send);
      sleep(5);
      // sleep(5);
      // memset(Lo_send, 0, 256);
      // strcat(Lo_send, "{\"id\":65668,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
      // Websocket_pthread_client_send(Lo_send);
      G_state = 0;
    }

    if (G_state == -5 && G_webreadfd != 0xa)
    {
      sleep(8);
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":64627,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
      Websocket_pthread_client_send(Lo_send);
      // memset(Lo_send, 0, 256);
      // strcat(Lo_send, "{\"id\":22577,\"method\":\"printer.restart\",\"jsonrpc\":\"2.0\"}");
      // Websocket_pthread_client_send(Lo_send);

      sleep(10);

      // memset(Lo_send, 0, 256);
      // strcat(Lo_send, "{\"id\":65667,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
      // Websocket_pthread_client_send(Lo_send);
      // // memset(Lo_send, 0, 256);
      // // strcat(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
      // // Websocket_pthread_client_send(Lo_send);

      // Websocket_pthread_client_send(G_info);

      // memset(Lo_send, 0, 256);
      // sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p28\"}}");
      // Websocket_pthread_client_send(Lo_send);
    }

    if (G_state == -6 && G_webreadfd != 0xa) // G_state=-6;打印取消
    {
      sleep(10);
      memset(Lo_send, 0, 256);
      strcat(Lo_send, "{\"id\":64627,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
      Websocket_pthread_client_send(Lo_send);
      // memset(Lo_send, 0, 256);
      // strcat(Lo_send, "{\"id\":22577,\"method\":\"printer.restart\",\"jsonrpc\":\"2.0\"}");
      // Websocket_pthread_client_send(Lo_send);

      sleep(7);

      G_state = -1;
    }

    if (G_WaitTime < G_SetWaitTime)
    {
      G_WaitTime++;
      if (G_WaitTime == G_SetWaitTime)
      {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "dim=5", strlen("dim=5"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
      }
    }

    // // 五秒读一次历史，避免历史为空
    // if (G_webreadfd == 1 && G_state != -1)
    // {
    // memset(Lo_send, 0, 256);
    // sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
    // Websocket_pthread_client_send(Lo_send);
    // }
    if (Lo_his_data < 120) // 120*5 = 600秒
    {
      if (G_webreadfd == 1)
      {
        Lo_his_data++;
      }
    }
    else
    {
      Lo_his_data = 0;
      if (G_webreadfd == 1 && G_state != -1)
      {
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
        Websocket_pthread_client_send(Lo_send);
      }
    }

    G_printingdata.out = 0;

    if (G_printingdata.G_waittime < 100 && G_printingdata.G_waittime_state == 1)
    {
      G_printingdata.G_waittime = G_printingdata.G_waittime + 5;
    }

    if (G_printingdata.LED_STATES_Standby == 1 && (G_webreadfd == 1 || G_webreadfd == 3))
    {
      if (G_LED == 1)
      {
        Websocket_pthread_client_send("{\"id\":31147,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P0 LED_State=1\"}}");
      }
      else
      {
        Websocket_pthread_client_send("{\"id\":31146,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P0 LED_State=0\"}}");
      }

      G_printingdata.LED_STATES_Standby = 0;
    }

    // 多色更新超时
    if (G_ams_update_state == 1)
    {
      G_ams_update_time++;
      /// printf("G_ams_update_time++\n");
      if (G_ams_update_time == 8 && G_ams_update_value <= 0)
      {
        /// printf("ams update time out\n");
        UDSClient_skip_amsupdate();
        G_ams_update_state = 0;
      }
      if (G_ams_update_value > 10)
      {
        G_ams_update_state = 0;
      }
    }

    // 取消打印超时

    if (G_print_cancel_states == 1)
    {
      /// printf("G_print_cancel\n");
      if (G_print_cancel < 15)
      {
        G_print_cancel++;
      }
      if (G_print_cancel == 15) // 只跳转一次
      {
        G_print_cancel++;
        G_print_cancel_states = 0;

        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
      }
    }

    if (G_print_pause_states == 1)
    {
      /// printf("G_print_cancel\n");
      if (G_print_pause < 15)
      {
        G_print_pause++;
      }
      if (G_print_pause == 15) // 只跳转一次
      {
        G_print_pause++;
        G_print_pause_states = 0;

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
        Utils_sendstring(G_Uartfd, "printing.b2.pic=102", strlen("printing.b2.pic=102"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
      }
    }

    if (G_chamber_fan_data.state == 1)
    {
      // 实际温度大于预设温度，开启风扇
      printf("G_chamber_fan_data.temp_actual: %d\n", G_chamber_fan_data.temp_actual);
      printf("G_chamber_fan_data.temp_plan: %d\n", G_chamber_fan_data.temp_plan);
      if (G_chamber_fan_data.temp_actual > G_chamber_fan_data.temp_plan && G_chamber_fan_data.temp_actual > -20)
      {
        printf("Turning fan ON\n");
        run_a_gcode("M106 P3 S200");
      }
      // 实际温度小于等于预设温度，关闭风扇
      else
      {
        printf("Turning fan OFF\n");
        run_a_gcode("M106 P3 S0");
      }
    }
    else
    {
      // printf("Turning fan OFF\n");
      // run_a_gcode("M106 P3 S0");
    }

    if (Lo_ram_data < 720) // 720 // 720*5 = 3600秒
    {
      Lo_ram_data++;
      printf("G_printingdata.free_ram %lf\n", G_printingdata.free_ram);
    }
    else
    {
      if (G_printingdata.free_ram < 0.3 && G_webreadfd == 1)
      {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "popup1.pop_num.val=25", strlen("popup1.pop_num.val=25"), 0, TRUE);
        usleep(10);
        pthread_mutex_unlock(&G_UartMute);
        Lo_ram_data = 0;
      }
      if (G_printingdata.free_ram >= 0.3)
      {
        Lo_ram_data = 0;
      }
    }

    if (++Lo_countertime >= 10)
    { // 先自增，再判断是否 >= 10
      if (G_printfinish > 0)
      {
        G_printfinish = 0;
      }
      Lo_countertime = 0; // 执行后重置计数器
    }

    if (G_ota_data.download_time > 0)
    {
      printf("G_ota_data.download_time: %d\n", G_ota_data.download_time);
      G_ota_data.download_time--;
      if (G_ota_data.download_time == 1)
      {
        G_ota_data.cancel_state = 1;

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

        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "pop_num.val=28", strlen("pop_num.val=28"), 0, TRUE);
        usleep(10);
        pthread_mutex_unlock(&G_UartMute);
      }
    }

    if (Lo_i++ >= 60)
    {
      printf("Lo_i : %d\n", Lo_i);
      if (G_ota_client_fd != -1)
      {
        printf("Lo_i : %d\n", Lo_i);
        printf("ota_update_nodowm_check Lo_i : %d\n", Lo_i);
        printf("ota_update_nodowm_check Lo_i : %d\n", Lo_i);
        // FW_VERSION
        //  构造 data 对象
        cJSON *data = cJSON_CreateObject();
        cJSON_AddNumberToObject(data, "old_version", FW_VERSION);
        // cJSON_AddNumberToObject(data, "ams_version", FW_VERSION);
        if (G_AMSstate == 1)
        {
          cJSON_AddNumberToObject(data, "ams_version", G_version_info.v_AMS_SN1.fwVersion); //
        }
        else
        {
          cJSON_AddNumberToObject(data, "ams_version", 0);
        }
        send_json_response(G_ota_client_fd, "ota_update_nodowm_check", NULL, data);
        cJSON_Delete(data); // 发送后释放 data
      }

      Lo_i = 0;
    }
    printf("Lo_i : %d\n", Lo_i);

    if (G_chamber_fan_data.temp_actual > -20) // 温度大于-20
    {
      if (Lo_fan_states != 1 && Lo_fan_states != -1)
      {
        cJSON *data = cJSON_CreateObject();
        cJSON_AddStringToObject(data, "setting", "");
        cJSON_AddBoolToObject(data, "connected", true);
        send_json_response(G_app_client_fd, "shield_status", NULL, data);
        usleep(10);
        cJSON_Delete(data); // 发送后释放 data
      }
      Lo_fan_states = 1;
    }
    else
    {
      if (Lo_fan_states != 0 && G_app_client_fd != -1)
      {
        cJSON *data = cJSON_CreateObject();
        cJSON_AddStringToObject(data, "setting", "");
        cJSON_AddBoolToObject(data, "connected", false);
        send_json_response(G_app_client_fd, "shield_status", NULL, data);
        usleep(10);
        cJSON_Delete(data); // 发送后释放 data
      }
      Lo_fan_states = 0;
    }

    sleep(5);
  }
}