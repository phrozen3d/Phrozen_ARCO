#include "Global.h"
#include <math.h>

#define SERVER_ADDR "127.0.0.1"
#define SERVER_PORT 7125

extern int G_Websocketfd;
extern int G_webreadfd;

// int G_Suspend = 0;
// int G_Resume = 0;

int G_PAUSE = 0;
int G_PAUSE_order = 0;
int G_RESUME = 0;
int G_RESUME_ing = 0;
int G_RESUME_pause = 0;
int G_notresume = 0;

int G_printfinish = 0;

int G_printing_http = 0;

int G_state = 0;
int G_AMSstate = 0;
//\"bed_mesh\":null,\"configfile\":null,
// char G_info[2048] = "{\"id\":97083,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"webhooks\":null,\"mcu\":null,\"mcu MKS_THR\":null,\"gcode_macro GET_TIMELAPSE_SETUP\":null,\"gcode_macro _SET_TIMELAPSE_SETUP\":null,\"gcode_macro TIMELAPSE_TAKE_FRAME\":null,\"gcode_macro _TIMELAPSE_NEW_FRAME\":null,\"gcode_macro HYPERLAPSE\":null,\"gcode_macro TIMEL APSE_RENDER\":null,\"gcode_macro TEST_STREAM_DELAY\":null,\"heaters\":null,\"heater_bed\":null,\"heater_fan Fan0\":null,\"heater_fan Fan1\":null,\"fan\":null,\"heater_fan Fan3\":null,\"idle_timeout\":null,\"gcode_move\":null,\"probe\":null,\"stepper_enable\":null,\"tmc2209 stepper_x\":null,\"tmc2209 stepper_y\":null,\"tmc2209 stepper_z\":null,\"tmc2209 extruder\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"pause_resume\":null,\"display_status\":null,\"gcode_macro G40\":null,\"gcode_macro SHAPER_CALIBRATE\":null,\"gcode_macro G28\":null,\"gcode_macro G28XY\":null,\"gcode_macro G28X\":null,\"gcode_macro G28Y\":null,\"gcode_macro PRZ_CZ\":null,\"gcode_macro PRZ_SPITTING\":null,\"gcode_macro PG103\":null,\"gcode_macro PG104\":null,\"gcode_macro PG105\":null,\"gcode_macro PG101\":null,\"gcode_macro PG102\":null,\"gcode_macro PG106\":null,\"gcode_macro PG107\":null,\"gcode_macro PG108\":null,\"gcode_macro PRINT_END\":null,\"gcode_macro CANCEL_PRINT\":null,\"gcode_macro PAUSE\":null,\"gcode_macro RESUME\":null,\"gcode_macro M84\":null,\"gcode_macro G30\":null,\"gcode_macro START_PRINT\":null,\"gcode_macro M303\":null,\"gcode_macro G29\":null,\"motion_report\":null,\"query_endstops\":null,\"system_stats\":null,\"manual_probe\":null,\"toolhead\":null,\"extruder\":null}}}";
// char G_info[2048] = "{\"id\":73705,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"webhooks\":null,\"mcu\":null,\"mcu MKS_THR\":null,\"gcode_macro GET_TIMELAPSE_SETUP\":null,\"gcode_macro _SET_TIMELAPSE_SETUP\":null,\"gcode_macro TIMELAPSE_TAKE_FRAME\":null,\"gcode_macro _TIMELAPSE_NEW_FRAME\":null,\"gcode_macro HYPERLAPSE\":null,\"gcode_macro TIMELAPSE_RENDER\":null,\"gcode_macro TEST_STREAM_DELAY\":null,\"heaters\":null,\"fan_generic cooling_fan\":null,\"output_pin fan_assist\":null,\"heater_bed\":null,\"stepper_enable\":null,\"controller_fan board_fan\":null,\"fan\":null,\"idle_timeout\":null,\"gcode_move\":null,\"probe\":null,\"bed_mesh\":null,\"tmc2209 stepper_x\":null,\"tmc2209 stepper_y\":null,\"tmc2209 stepper_z\":null,\"tmc2209 extruder\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"pause_resume\":null,\"display_status\":null,\"motion_report\":null,\"query_endstops\":null,\"toolhead\":null,\"extruder\":null}}}";

#if MAIN_VERSION == MKS_VERSION
char G_info[2048] = "{\"id\":73705,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"webhooks\":null,\"mcu\":null,\"mcu MKS_THR\":null,\"gcode_macro GET_TIMELAPSE_SETUP\":null,\"gcode_macro _SET_TIMELAPSE_SETUP\":null,\"gcode_macro TIMELAPSE_TAKE_FRAME\":null,\"gcode_macro _TIMELAPSE_NEW_FRAME\":null,\"gcode_macro HYPERLAPSE\":null,\"gcode_macro TIMELAPSE_RENDER\":null,\"gcode_macro TEST_STREAM_DELAY\":null,\"heaters\":null,\"fan_generic cooling_fan\":null,\"output_pin fan_assist\":null,\"heater_bed\":null,\"temperature_sensor Chamber_sensor\":null,\"fan_generic Chamber_fan\":null,\"stepper_enable\":null,\"controller_fan board_fan\":null,\"fan\":null,\"idle_timeout\":null,\"gcode_move\":null,\"probe\":null,\"bed_mesh\":null,\"tmc2209 stepper_x\":null,\"tmc2209 stepper_y\":null,\"tmc2209 stepper_z\":null,\"tmc2209 extruder\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"pause_resume\":null,\"display_status\":null,\"motion_report\":null,\"query_endstops\":null,\"toolhead\":null,\"extruder\":null}}}";
#else
char G_info[2048] = "{\"id\":73705,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"webhooks\":null,\"mcu\":null,\"mcu PRZ_THR\":null,\"gcode_macro GET_TIMELAPSE_SETUP\":null,\"gcode_macro _SET_TIMELAPSE_SETUP\":null,\"gcode_macro TIMELAPSE_TAKE_FRAME\":null,\"gcode_macro _TIMELAPSE_NEW_FRAME\":null,\"gcode_macro HYPERLAPSE\":null,\"gcode_macro TIMELAPSE_RENDER\":null,\"gcode_macro TEST_STREAM_DELAY\":null,\"heaters\":null,\"fan_generic cooling_fan\":null,\"output_pin fan_assist\":null,\"heater_bed\":null,\"temperature_sensor Chamber_sensor\":null,\"fan_generic Chamber_fan\":null,\"stepper_enable\":null,\"controller_fan board_fan\":null,\"fan\":null,\"idle_timeout\":null,\"gcode_move\":null,\"probe\":null,\"bed_mesh\":null,\"tmc2209 stepper_x\":null,\"tmc2209 stepper_y\":null,\"tmc2209 stepper_z\":null,\"tmc2209 extruder\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"pause_resume\":null,\"display_status\":null,\"motion_report\":null,\"query_endstops\":null,\"toolhead\":null,\"extruder\":null}}}";
#endif

// char G_info[2048] = "{\"id\":73705,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"configfile\":{\"config\":{\"extruder\":null}}}}}";

char G_TemporaryPName[200];
/***************************************************
函数名称：Webreceive_pthread
输入参数：
返 回 值:
功能描述: 一直接收信息
***************************************************/
void *Webreceive_pthread(void *arg)
{

  Ws_DataType type;
  char recv_buff[2056 * 100] = {0};
  int rets;
  int Lo_num;
  char Lo_data[4];
  char Lo_compare[200] = "// probe at"; // 调平
  int Lo_int = 0;
  int i;
  int j;
  int Lo_min;
  int Lo_hour;

  int Lo_len;

  cJSON *root;
  cJSON *item = NULL;
  char *v_str = NULL;
  double v_double = 0.0;

  bool v_bool = false;
  // 将读取到的json字符串转换成json变量指针
  char *str_update = "notify_status_update";
  char *str_response = "notify_gcode_response";
  char Lo_send[256];
  char Lo_name[200];
  memset(Lo_send, 0, 256);
  char Lo_pause[200];
  char Lo_error[256];

  char Lo_png[128];
  char Lo_jpeg[128];

  int Lo_receiveNO = 0;
  int L_levelling_bed_temperature = 0;

  Websocket_pthread_client();

  // char send1[1024] = "{\"id\":66063,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}";
  // Websocket_pthread_client_send(send1);
  // char send2[1024] = "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}";
  // Websocket_pthread_client_send(send2);
  Websocket_pthread_client_send(G_info);

  // char send3[200] = "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p28\"}}";
  // Websocket_pthread_client_send(send3);
  char send4[200] = "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}";
  Websocket_pthread_client_send(send4);
  char send5[200] = "{\"id\":55489,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_ADC\"}}";
  Websocket_pthread_client_send(send5);
  G_webreadfd = 1;

  sleep(5);

  while (1)
  {
    // lancaigang240408：升级过程中线程不允许串口屏收发数据
    if (G_UpdateInProcessFlag == 1)
    {
      usleep(1000);
      continue;
    }

    memset(recv_buff, 0, 2056 * 100);
    rets = ws_recv(G_Websocketfd, recv_buff, sizeof(recv_buff), &type);
    if (rets == WDT_DISCONN)
    {

      if (G_Websocketfd != -1)
      {
        close(G_Websocketfd);
        G_Websocketfd = -1;
      }

      printf("websocket error\n");
      sleep(2);
      Websocket_pthread_client();
      sleep(5);
    }
    // printf("recv_buff:%s\n", recv_buff);

    // // kipper错误
    // if (strstr(recv_buff, "shutdown") != NULL && G_state != -1 && G_state != -5 && strstr(recv_buff, "\"id\":11111") != NULL && strstr(recv_buff, "11111") != NULL)
    // {
    //   Popup_pthread_setdata(1001, 0, "notify_klippy_shutdown,Please shut down and restart");
    //   Uart_pthread_cmddatasend(POPUP, 0X01, 0XFF, 1);
    //   G_state = -1;
    // }

    // // 连续五次空重连
    // if (strlen(recv_buff) == 0)
    // {
    //   // // ///printf("--receiveNO-- : %d\n", Lo_receiveNO);
    //   Lo_receiveNO = Lo_receiveNO + 1;
    //   if (Lo_receiveNO == 5)
    //   {
    //     Websocket_pthread_client();
    //     // char send2[1024] = "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}";
    //     // Websocket_pthread_client_send(send2);
    //     Websocket_pthread_client_send(G_info);
    //     Lo_receiveNO = 0;
    //   }
    // }
    // else
    // {
    //   Lo_receiveNO = 0;
    //   // ///printf("--Lo_receiveNO-- : %d\n", Lo_receiveNO);
    // }

    // 将读取到的json字符串转换成json变量指针
    root = cJSON_Parse(recv_buff);

    if (root != NULL)
    {

      if (G_confirm == 0)
      {
        G_confirm = 1;
        // 成功进入后再发一次p28
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p28\"}}");
        Websocket_pthread_client_send(Lo_send);
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\"}}");
        Websocket_pthread_client_send(Lo_send);
      }

      // 开关灯
      if (strstr(recv_buff, "P0 LED_GetState") != NULL)
      {
        Utils_get_led_status();
      }
      if (strstr(recv_buff, "P0 LED_SetState=1") != NULL)
      {
        Utils_on_led();
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "led.pic=69", strlen("led.pic=69"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "led.pic2=69", strlen("led.pic2=69"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "printing.b1.pic=53", strlen("printing.b1.pic=53"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "printing.b1.pic2=53", strlen("printing.b1.pic2=53"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "standby.b1.pic=53", strlen("standby.b1.pic=53"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "standby.b1.pic2=53", strlen("standby.b1.pic2=53"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
      }
      if (strstr(recv_buff, "P0 LED_SetState=0") != NULL)
      {
        Utils_off_led();
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "led.pic=70", strlen("led.pic=70"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "led.pic2=70", strlen("led.pic2=70"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "printing.b1.pic=52", strlen("printing.b1.pic=52"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "printing.b1.pic2=52", strlen("printing.b1.pic2=52"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "standby.b1.pic=52", strlen("standby.b1.pic=52"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "standby.b1.pic2=52", strlen("standby.b1.pic2=52"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
      }

      // memset(Lo_send, 0, 256);
      // strcat(Lo_send, "{\"id\":65645,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
      // Websocket_pthread_client_send(Lo_send);

      cJSON *id = cJSON_GetObjectItem(root, "id");
      // 处理个别id
      if (id != NULL)
      {
        if (id->valueint == 84848)
        {
          printf("recv_buff :%s\n", recv_buff);
          cJSON *result = cJSON_GetObjectItem(root, "result");
          if (result != NULL)
          {
            cJSON *state_message = cJSON_GetObjectItem(result, "state_message");
            if (state_message != NULL)
            {
              if (G_Picsend != 1)
              {
                pthread_mutex_lock(&G_UartMute);

                memset(Lo_error, 0, 256);
                snprintf(Lo_error, 200, "%s", state_message->valuestring);

                printf("Lo_send error:%s\n", Lo_error);
                remove_newlines(Lo_error, sizeof(Lo_error));
                printf("Lo_send error:%s\n", Lo_error);

                memset(Lo_send, 0, 256);
                snprintf(Lo_send, 250, "states.edata.txt=\"%s\"", Lo_error);

                printf("Lo_send error:%s\n", Lo_send);
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
              }
            }
          }
        }
        if (id->valueint == 65645)
        {
          // ///printf("----------%d\n", id->valueint);
          cJSON *result = cJSON_GetObjectItem(root, "result");
          if (result != NULL)
          {
            cJSON *klippy_state = cJSON_GetObjectItem(result, "klippy_state");
            //{"jsonrpc": "2.0", "result": {"klippy_connected": true, "klippy_state": "ready",
            if (klippy_state != NULL)
            {
              if (strcmp(klippy_state->valuestring, "ready") == 0)
              {
                // Websocket_pthread_client_send(G_info);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p28\"}}");
                Websocket_pthread_client_send(Lo_send);

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                // char Lo_send2[1024] = "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}";
                // Websocket_pthread_client_send(Lo_send2);
                Websocket_pthread_client_send(G_info);

                G_webreadfd = 1;
                G_state = 0;
              }
              // else
              // {
              //   // memset(Lo_send, 0, 256);
              //   // strcat(Lo_send, "{\"id\":65645,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
              //   // Websocket_pthread_client_send(Lo_send);
              // }
            }
          }
        }
        //{"jsonrpc": "2.0", "result": "ok", "id": 28888}
        if (id->valueint == 28888)
        {
          cJSON *result = cJSON_GetObjectItem(root, "result");
          if (result != NULL)
          {

            if (strstr(result->valuestring, "ok") != NULL)
            {
              G_Printplan = 1;
            }
          }
        }
        if (id->valueint == 51973)
        {
          cJSON *move_error = cJSON_GetObjectItem(root, "error");
          if (move_error != NULL)
          {
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "manual_num.val=1", strlen("manual_num.val=1"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
          }
        }
      }

      if (strstr(recv_buff, "stepper_enable") != NULL)
      {
        item = cJSON_GetObjectItem(root, "method");
        if (item != NULL && strcmp(item->valuestring, str_update) == 0)
        {
          // ///printf("notify_status_update\n");
          // notify_status_update
          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(root, "params");

          if (params != NULL)
          {

            cJSON *arr = cJSON_GetArrayItem(params, 0);

            if (arr != NULL)
            {

              cJSON *stepper_enable = cJSON_GetObjectItem(arr, "stepper_enable");
              if (stepper_enable != NULL)
              {
                // ///printf("--stepper_enable-- : %s\n", stepper_enable->valuestring);
                cJSON *steppers = cJSON_GetObjectItem(stepper_enable, "steppers");
                if (steppers != NULL)
                {

                  // ///printf("--steppers-- : %s\n", steppers->valuestring);
                  cJSON *stepper_x = cJSON_GetObjectItem(steppers, "stepper_x");
                  cJSON *stepper_y = cJSON_GetObjectItem(steppers, "stepper_y");
                  cJSON *stepper_z = cJSON_GetObjectItem(steppers, "stepper_z");

                  // ///printf("--stepper_x-- : %d\n", stepper_x->valueint);
                  // ///printf("--stepper_y-- : %d\n", stepper_y->valueint);
                  // ///printf("--stepper_z-- : %d\n", stepper_z->valueint);

                  if (stepper_x != NULL)
                  {
                    G_stepper.x = stepper_x->valueint;
                  }
                  if (stepper_y != NULL)
                  {
                    G_stepper.y = stepper_y->valueint;
                  }
                  if (stepper_z != NULL)
                  {
                    G_stepper.z = stepper_z->valueint;
                  }
                }
              }
            }
          }
        }
      }
    }

    if (((G_webreadfd == 4 && G_state != -1) || (G_webreadfd == 5 && G_state != -1) || (G_webreadfd == 6 && G_state != -1) || (G_webreadfd == 44 && G_state != -1)))
    {
      if (root != NULL)
      {
        //{"jsonrpc": "2.0", "method": "notify_status_update", "params": [{"temperature_fan Chamber_fan": {"temperature": -39.32}, "toolhead": {"estimated_print_time": 198.24097601190476}, "extruder": {"temperature": -62.69}}, 193.582944175]}
        cJSON *Lo_method = cJSON_GetObjectItem(root, "method");
        if (Lo_method != NULL)
        {
          if (strstr(recv_buff, "notify_status_update") != NULL)
          {
            G_print_before_error = 0;
          }
          else
          {
            G_print_before_error++;
          }

          if (G_print_before_error > 500)
          {
            /// ///printf("G_print_before_error : %d\n", G_print_before_error);
            G_print_before_error = 0;
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "pop_num.val=10", strlen("pop_num.val=10"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
          }
        }
      }
    }

    // 错误判断  G_webreadfd = 7和8时震动调配会重启kipper
    if (root != NULL && G_webreadfd != 2 && G_webreadfd != 7 && G_webreadfd != 8 && G_webreadfd != 9 && G_state != -1 && G_state != -3 && G_state != -5 && G_webreadfd != 0xa && G_state != -6 && G_state != -7) //&& G_printfinish != 1
    {
      // if (strstr(recv_buff, "!! Shutdown due to webhooks request") != NULL)
      // {
      //   Popup_pthread_setdata(1000, 0, "notify_klippy_disconnected,Please shut down and restart");
      //   Uart_pthread_cmddatasend(POPUP, 0X01, 0XFF, 1);
      //   G_state = -1;
      // }

      cJSON *Lo_disconnect = cJSON_GetObjectItem(root, "method");
      if (Lo_disconnect != NULL)
      {
        // ///printf("Lo_disconnect:%s \n", Lo_disconnect->valuestring);

        // 断开连接 !! Shutdown due to webhooks request
        if (strcmp(Lo_disconnect->valuestring, "notify_klippy_disconnected") == 0)
        {
          printf("notify_klippy_disconnected\n");
          printf("notify_klippy_disconnected\n");
          printf("notify_klippy_disconnected\n");
          printf("notify_klippy_disconnected\n");
          printf("notify_klippy_disconnected\n");

          if (G_printfinish != 1)
          {

            Popup_pthread_setdata(1000, 0, "notify_klippy_disconnected,Please shut down and restart");
            Uart_pthread_cmddatasend(POPUP, 0X01, 0XFF, 1);
            G_state = -1;
          }

          if (G_printfinish == 1) // 打印重启kLipper
          {

            sleep(2);

            clear_system_cache();

            sleep(2);

            G_webreadfd = 1;
            printf("printer.restart end G_webreadfd = 1;\n");

            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "page printfinish");
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);

            if (G_Picsates == 1)
            {
              memset(Lo_send, 0, 256);
              strcat(Lo_send, "vis exp0,1");
              Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
              usleep(10);
            }

            if (G_printingdata.filament_used > 1000)
            {
              memset(Lo_send, 0, 256);
              sprintf(Lo_send, "printfinish.t2.txt=\"%d.%dm\"", (G_printingdata.filament_used / 1000), (G_printingdata.filament_used % 1000));
              Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            }
            else
            {
              memset(Lo_send, 0, 256);
              sprintf(Lo_send, "printfinish.t2.txt=\"%d.%dcm\"", (G_printingdata.filament_used / 10), (G_printingdata.filament_used % 10));
              Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            }

            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "printfinish.t1.txt=\"%d H %d M\"", (G_printingdata.print_duration / 3600), ((G_printingdata.print_duration % 3600) / 60));
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

            G_webreadfd = 1;

            pthread_mutex_unlock(&G_UartMute);
            //}
            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // Websocket_pthread_client_send(Lo_send);
            Websocket_pthread_client_send(G_info);

            G_printfinish = 0;
          }
        }
        // 停止
        if (strcmp(Lo_disconnect->valuestring, "notify_klippy_shutdown") == 0)
        {
          printf("notify_klippy_shutdown\n");
          printf("notify_klippy_shutdown\n");
          printf("notify_klippy_shutdown\n");
          printf("notify_klippy_shutdown\n");

          if (G_printfinish != 1)
          {

            Popup_pthread_setdata(1001, 0, "notify_klippy_shutdown,Please shut down and restart");
            Uart_pthread_cmddatasend(POPUP, 0X01, 0XFF, 1);
            G_state = -1;

            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":84848,\"method\":\"printer.info\",\"jsonrpc\":\"2.0\"}");
            Websocket_pthread_client_send(Lo_send);
          }

          if (G_printfinish == 1)
          {

            sleep(2);

            clear_system_cache();

            sleep(2);

            G_webreadfd = 1;
            printf("printer.restart end G_webreadfd = 1;\n");

            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "page printfinish");
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);

            if (G_Picsates == 1)
            {
              memset(Lo_send, 0, 256);
              strcat(Lo_send, "vis exp0,1");
              Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
              usleep(10);
            }

            if (G_printingdata.filament_used > 1000)
            {
              memset(Lo_send, 0, 256);
              sprintf(Lo_send, "printfinish.t2.txt=\"%d.%dm\"", (G_printingdata.filament_used / 1000), (G_printingdata.filament_used % 1000));
              Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            }
            else
            {
              memset(Lo_send, 0, 256);
              sprintf(Lo_send, "printfinish.t2.txt=\"%d.%dcm\"", (G_printingdata.filament_used / 10), (G_printingdata.filament_used % 10));
              Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            }

            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "printfinish.t1.txt=\"%d H %d M\"", (G_printingdata.print_duration / 3600), ((G_printingdata.print_duration % 3600) / 60));
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

            G_webreadfd = 1;

            pthread_mutex_unlock(&G_UartMute);
            //}
            // memset(Lo_send, 0, 256);
            // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // Websocket_pthread_client_send(Lo_send);
            Websocket_pthread_client_send(G_info);

            G_printfinish = 0;
          }
        }
      }
      //{"jsonrpc": "2.0", "error": {"code": 503, "message": "Klippy Host not connected"}, "id": 94919}
      cJSON *Lo_error = cJSON_GetObjectItem(root, "error");
      if (Lo_error != NULL)
      {
        int code400 = 0;
        cJSON *code = cJSON_GetObjectItem(Lo_error, "code");
        cJSON *message = cJSON_GetObjectItem(Lo_error, "message");
        memset(Lo_send, 0, 256);
        if (code != NULL)
        {
          sprintf(Lo_send, "code: %d ", code->valueint);
          code400 = code->valueint;
        }
        if (code400 != 400) // 暂时屏蔽400
        {
          if (message != NULL)
          {
            strcat(Lo_send, "message: ");
            strcat(Lo_send, message->valuestring);
          }
          strcat(Lo_send, ",Please shut down and restart!");

          Popup_pthread_setdata(code->valueint, 0, Lo_send);
          Uart_pthread_cmddatasend(POPUP, 0X01, 0X04, 1);
        }
      }
    }
    // if(G_printfinish == 1)
    // {
    //   G_printfinish = 0;
    // }
    // printf("--G_webreadfd-- : %d\n", G_webreadfd);

    // 不做操作情况下跑这个
    if (G_webreadfd == 1 && G_state != -1)
    {
      // ///printf("--G_webreadfd-- : %d\n", G_webreadfd);

      if (root)
      {
        cJSON *id = cJSON_GetObjectItem(root, "id");
        // 处理个别id
        if (id != NULL)
        {
          if (id->valueint == 35356)
          {
            // ///printf("----------%d\n", id->valueint);
            cJSON *result = cJSON_GetObjectItem(root, "result");
            if (result != NULL)
            {
              cJSON *klippy_state = cJSON_GetObjectItem(result, "klippy_state");
              //{"jsonrpc": "2.0", "result": {"klippy_connected": true, "klippy_state": "ready",
              if (klippy_state != NULL)
              {
                if (strcmp(klippy_state->valuestring, "ready") == 0)
                {
                }
                else
                {
                  memset(Lo_send, 0, 256);
                  strcat(Lo_send, "{\"id\":62527,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
                  Websocket_pthread_client_send(Lo_send);
                }
              }
            }
          }
          // if (id->valueint == 65667 || id->valueint == 65668)
          // {
          //   // ///printf("----------%d\n", id->valueint);
          //   cJSON *result = cJSON_GetObjectItem(root, "result");
          //   if (result != NULL)
          //   {
          //     cJSON *klippy_state = cJSON_GetObjectItem(result, "klippy_state");
          //     //{"jsonrpc": "2.0", "result": {"klippy_connected": true, "klippy_state": "ready",
          //     if (klippy_state != NULL)
          //     {
          //       if (strcmp(klippy_state->valuestring, "ready") == 0)
          //       {
          //         Websocket_pthread_client_send(G_info);

          //         pthread_mutex_lock(&G_UartMute);
          //         Utils_sendstring(G_Uartfd, "page manual", strlen("page manual"), 0, TRUE);
          //         pthread_mutex_unlock(&G_UartMute);

          //         G_state = 0;
          //         G_webreadfd = 1;
          //       }
          //       else
          //       {
          //         memset(Lo_send, 0, 256);
          //         strcat(Lo_send, "{\"id\":62527,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
          //         Websocket_pthread_client_send(Lo_send);
          //         sleep(15);

          //         G_state = -2;
          //       }
          //     }
          //   }
          // }

          if (id->valueint == 81164)
          {
            // ///printf("----------%d\n", id->valueint);
            cJSON *result = cJSON_GetObjectItem(root, "result");
            if (result != NULL)
            {
              cJSON *disk_usage = cJSON_GetObjectItem(result, "disk_usage");
              //     "disk_usage":{
              // "total":6883446784,
              // "used":5402013696,
              // "free":1389559808}
              if (disk_usage != NULL)
              {
                cJSON *total = cJSON_GetObjectItem(disk_usage, "total");
                cJSON *used = cJSON_GetObjectItem(disk_usage, "used");
                cJSON *free = cJSON_GetObjectItem(disk_usage, "used");

                if (total != NULL && used != NULL && free != NULL)
                {
                  G_printingdata.total_ram = (total->valuedouble / 1024 / 1024 / 1024);
                  G_printingdata.used_ram = (used->valuedouble / 1024 / 1024 / 1024);
                  G_printingdata.free_ram = (free->valuedouble / 1024 / 1024 / 1024);

                  printf("G_printingdata.total_ram :%lf  %lf  %lf\n", G_printingdata.total_ram, G_printingdata.used_ram, G_printingdata.free_ram);

                  G_printingdata.free_ram = (G_printingdata.total_ram - 5) - (((G_printingdata.used_ram - 5) > 0) ? (G_printingdata.used_ram - 5) : 0);

                  pthread_mutex_lock(&G_UartMute);
                  memset(Lo_send, 0, 256);
                  // sprintf(Lo_send, "print.t0.txt=\"%0.1fG / %0.1fG\"", (used->valuedouble / 1024 / 1024 / 1024), (total->valuedouble / 1024 / 1024 / 1024));   //减去已有的5内存
                  sprintf(Lo_send, "print.t0.txt=\"%0.1fG / %0.1fG\"", (((G_printingdata.used_ram - 5) > 0) ? (G_printingdata.used_ram - 5) : 0), (G_printingdata.total_ram - 5));
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "print.j0.val=%d", (int)(((((G_printingdata.used_ram - 5) > 0) ? (G_printingdata.used_ram - 5) : 0) / (G_printingdata.total_ram - 5)) * 100));
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);
                }
              }
            }
          }

          if (id->valueint == 89052)
          {
            cJSON *result = cJSON_GetObjectItem(root, "result");
            if (result != NULL)
            {
              // ///printf("result  %s\n", result->valuestring);
              if (G_choosedata.stats == 1)
              {

                G_choosedata_multi_local.sum = 0;
                memset(G_choosedata_multi_local.G_choosedata, 0, 200);
                G_choosedata_multi_usb.sum = 0;
                memset(G_choosedata_multi_usb.G_choosedata, 0, 200);

                if (G_Choose == 1)
                {
                  utils_usb_fddir(G_UsbPath);

                  pthread_mutex_lock(&G_UartMute);
                  Utils_sendstring(G_Uartfd, "page choose", strlen("page choose"), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);

                  Usb_pthread_usbchooseSend("choose");
                }
                if (G_Choose == 2)
                {
                  utils_local_fddir(G_LocalPath);

                  pthread_mutex_lock(&G_UartMute);
                  Utils_sendstring(G_Uartfd, "page choose", strlen("page choose"), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);

                  Usb_pthread_localchooseSend("choose");
                }
                G_choosedata.stats = 0;
              }
            }
          }

          if (id->valueint == 11111)
          {
            int Lo_count = 0;
            int Lo_count_sum = 0;
            // ///printf("----------%d\n", id->valueint);
            cJSON *result = cJSON_GetObjectItem(root, "result");
            if (result != NULL)
            {
              cJSON *count = cJSON_GetObjectItem(result, "count");

              if (count != NULL)
              {
                if (count->valueint > 50)
                {
                  Lo_count = 50;
                }
                if (count->valueint < 50)
                {
                  Lo_count = count->valueint;
                }
              }
              // ///printf("时间----------------------------\n");
              cJSON *jobs = cJSON_GetObjectItem(result, "jobs");
              cJSON *arr = NULL;

              if (jobs != NULL)
              {
                G_hisnameset.sum = 0;
                // ///printf("时间jods----------------------------\n");
                for (Lo_count_sum = 0; Lo_count_sum < Lo_count; Lo_count_sum++)
                {
                  arr = cJSON_GetArrayItem(jobs, Lo_count_sum);
                  if (arr != NULL)
                  {
                    cJSON *start_time = cJSON_GetObjectItem(arr, "start_time");
                    cJSON *filename = cJSON_GetObjectItem(arr, "filename");
                    cJSON *exists = cJSON_GetObjectItem(arr, "exists");
                    cJSON *status = cJSON_GetObjectItem(arr, "status");
                    cJSON *his_total_duration = cJSON_GetObjectItem(arr, "total_duration");
                    cJSON *job_id = cJSON_GetObjectItem(arr, "job_id");

                    if (job_id != NULL)
                    {
                      // ///printf("job_id： %s\n", job_id->valuestring);
                      memset(G_hisnameset.his_info[G_hisnameset.sum].job_id, 0, 20);
                      strcat(G_hisnameset.his_info[G_hisnameset.sum].job_id, job_id->valuestring);
                    }
                    // total_duration

                    if (start_time != NULL) // 开始时间
                    {

                      time_t tick = (time_t)start_time->valueint;
                      struct tm tm;
                      char s[100];
                      // Times standard;
                      tm = *localtime(&tick);
                      strftime(s, sizeof(s), "%Y/%m/%d %H:%M:%S", &tm);
                      // ///printf("时间戳为：%d 转换成标准时间为： %s\n", (int)tick, s);

                      G_hisnameset.his_info[G_hisnameset.sum].Year = atoi(s);
                      G_hisnameset.his_info[G_hisnameset.sum].Mon = atoi(s + 5);
                      G_hisnameset.his_info[G_hisnameset.sum].Day = atoi(s + 8);

                      // G_hisnameset.his_info[G_hisnameset.sum].Hour = atoi(s + 11);
                      // G_hisnameset.his_info[G_hisnameset.sum].Min = atoi(s + 14);
                      // G_hisnameset.his_info[G_hisnameset.sum].Second = atoi(s + 17);
                    }

                    if (his_total_duration != NULL)
                    {

                      G_hisnameset.his_info[G_hisnameset.sum].Hour = his_total_duration->valueint / 3600;
                      G_hisnameset.his_info[G_hisnameset.sum].Min = (his_total_duration->valueint / 60) % 60;
                      G_hisnameset.his_info[G_hisnameset.sum].Second = his_total_duration->valueint % 60;
                    }

                    if (status != NULL) // 判断文件打印情况  //256完成 258 取消 257异常
                    {
                      if (strstr(status->valuestring, "cancelled") != NULL)
                      {
                        G_hisnameset.his_info[G_hisnameset.sum].status_pic = 258;
                        G_hisnameset.his_info[G_hisnameset.sum].status_char = 255;
                      }
                      else if (strstr(status->valuestring, "completed") != NULL)
                      {
                        G_hisnameset.his_info[G_hisnameset.sum].status_pic = 256;
                        G_hisnameset.his_info[G_hisnameset.sum].status_char = 253;
                      }
                      else
                      {
                        G_hisnameset.his_info[G_hisnameset.sum].status_pic = 257;
                        G_hisnameset.his_info[G_hisnameset.sum].status_char = 254;
                      }
                    }

                    if (filename != NULL)
                    {
                      ////////////////
                      memset(G_hisnameset.his_info[G_hisnameset.sum].name, 0, 64);
                      memset(G_hisnameset.his_info[G_hisnameset.sum].printname, 0, 64);
                      memset(Lo_send, 0, 256);
                      strcat(Lo_send, filename->valuestring);
                      strcat(G_hisnameset.his_info[G_hisnameset.sum].printname, filename->valuestring);

                      memset(Lo_name, 0, 200);
                      if (strrchr(Lo_send, '/') != NULL)
                      {
                        // ///printf("Lo_send%s  \n", Lo_send);
                        char *Lo_pname = strrchr(Lo_send, '/');
                        Lo_pname++;
                        // utils_u2g(Lo_pname, strlen(Lo_pname), Lo_name, sizeof(Lo_name));
                        strcat(Lo_name, Lo_pname);
                        // ///printf("Lo_name%s %d \n", Lo_name, strlen(Lo_name));
                        for (i = 0; i < strlen(Lo_name); i++)
                        {
                          // ///printf("i%d  \n", i);
                          if (Lo_name[i + 1] == '.' && Lo_name[i + 2] == 'g' && Lo_name[i + 3] == 'c' && Lo_name[i + 4] == 'o' && Lo_name[i + 5] == 'd')
                          {
                            // ///printf("i%d  \n", i);
                            G_hisnameset.his_info[G_hisnameset.sum].name[i] = Lo_name[i];
                            strcat(G_hisnameset.his_info[G_hisnameset.sum].name, ".gcode");
                            break;
                          }
                          else
                          {
                            // ///printf("i%d  \n", i);
                            G_hisnameset.his_info[G_hisnameset.sum].name[i] = Lo_name[i];
                          }
                        }
                      }
                      else
                      {
                        // ///printf("Lo_send%s  \n", Lo_send);
                        // 中文转GBK
                        // utils_u2g(Lo_send, strlen(Lo_send), Lo_name, sizeof(Lo_name));
                        strcat(Lo_name, Lo_send);
                        // for (i = 0; i < 4; i++)
                        // {

                        //   if (Lo_name[i] == ':')
                        //   {
                        //     break;
                        //   }
                        // }
                        // j = 0;
                        // i++;
                        // ///printf("Lo_name%s %d \n", Lo_name, strlen(Lo_name));
                        for (i = 0; i < strlen(Lo_name); i++)
                        {
                          // // ///printf("i%d  \n", i);
                          if (Lo_name[i + 1] == '.' && Lo_name[i + 2] == 'g' && Lo_name[i + 3] == 'c' && Lo_name[i + 4] == 'o' && Lo_name[i + 5] == 'd')
                          {
                            // // ///printf("i%d  \n", i);
                            G_hisnameset.his_info[G_hisnameset.sum].name[i] = Lo_name[i];
                            strcat(G_hisnameset.his_info[G_hisnameset.sum].name, ".gcode");
                            break;
                          }
                          else
                          {
                            // // ///printf("i%d  \n", i);
                            G_hisnameset.his_info[G_hisnameset.sum].name[i] = Lo_name[i];
                            j++;
                          }
                        }
                      }

                      // ///printf("G_hisnameset.his_info[G_hisnameset.sum].name : %s\n", G_hisnameset.his_info[G_hisnameset.sum].name);
                    }

                    if (exists != NULL) // 判断文件是否还在，是否可以再次打印
                    {
                      printf("G_hisnameset.his_info[G_hisnameset.sum].printname : %s\n", G_hisnameset.his_info[G_hisnameset.sum].printname);
                      G_hisnameset.his_info[G_hisnameset.sum].usb_isststes = replaceFirstInPlace(G_hisnameset.his_info[G_hisnameset.sum].printname, sizeof(G_hisnameset.his_info[G_hisnameset.sum].printname), ".tmp", G_PrintPath);
                      printf("G_hisnameset.his_info[G_hisnameset.sum].printname : %s\n", G_hisnameset.his_info[G_hisnameset.sum].printname);
                      memset(Lo_name, 0, 200);

#if MAIN_VERSION == MKS_VERSION
                      sprintf(Lo_name, "/home/mks/printer_data/gcodes/%s", G_hisnameset.his_info[G_hisnameset.sum].printname);
#else
                      sprintf(Lo_name, "/home/prz/printer_data/gcodes/%s", G_hisnameset.his_info[G_hisnameset.sum].printname);
#endif

                      if (checkFile(Lo_name) == 1) // exists->valueint == 1
                      {
                        // ///printf("ture\n");
                        G_hisnameset.his_info[G_hisnameset.sum].hp_pic = 111;
                        G_hisnameset.his_info[G_hisnameset.sum].p_pic = 250;
                      }
                      else
                      { // if (exists->valueint == 0)
                        // ///printf("false\n");
                        G_hisnameset.his_info[G_hisnameset.sum].hp_pic = 35;
                        G_hisnameset.his_info[G_hisnameset.sum].p_pic = 251;
                      }
                    }

                    G_hisnameset.sum++;
                  }
                }
              }
            }
          }
        }

        item = cJSON_GetObjectItem(root, "method");
        // ///printf("11_dat\n");

        if (item != NULL && strcmp(item->valuestring, str_update) == 0)
        {
          // ///printf("notify_status_update\n");
          // notify_status_update
          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(root, "params");

          if (params != NULL)
          {

            cJSON *arr = cJSON_GetArrayItem(params, 0);

            if (arr != NULL)
            {

              cJSON *heater_bed = cJSON_GetObjectItem(arr, "heater_bed");
              cJSON *extruder = cJSON_GetObjectItem(arr, "extruder");

              cJSON *gcode_move = cJSON_GetObjectItem(arr, "gcode_move");
              // cJSON *fan = cJSON_GetObjectItem(arr, "fan");

              // cJSON *output_pin_fan_assist = cJSON_GetObjectItem(arr, "output_pin fan_assist");

              // if (output_pin_fan_assist != NULL)
              // {

              //   cJSON *output_pin_fan_assist_value = cJSON_GetObjectItem(output_pin_fan_assist, "value");

              //   if (output_pin_fan_assist_value != NULL)
              //   {
              //     G_printingdata.assist_speed = (int)(output_pin_fan_assist_value->valuedouble * 100);
              //   }
              // }

              if (gcode_move != NULL)
              {

                cJSON *speed_factor = cJSON_GetObjectItem(gcode_move, "speed_factor");

                cJSON *extrude_factor = cJSON_GetObjectItem(gcode_move, "extrude_factor");

                cJSON *homing_origin = cJSON_GetObjectItem(gcode_move, "homing_origin");

                if (extrude_factor != NULL)
                {

                  pthread_mutex_lock(&G_UartMute);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "flow.flowdata.txt=\"%d%%\"", (int)(extrude_factor->valuedouble * 100));
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(100);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "flow.sp.val=%d", (int)(extrude_factor->valuedouble * 100));
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);

                  G_printingdata.extrude_factor = (int)(extrude_factor->valuedouble * 100);
                }

                if (speed_factor != NULL)
                {
                  // ///printf("speed_factor\n");
                  // heater_temperature->valueint;

                  // pthread_mutex_lock(&G_UartMute);
                  // memset(Lo_send, 0, 256);
                  // sprintf(Lo_send, "speed.pr.txt=\"%d\"", (int)(speed_factor->valuedouble * 100));
                  // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  // pthread_mutex_unlock(&G_UartMute);

                  G_printingdata.max_velocity = (int)(speed_factor->valuedouble * 100);
                }
              }

              // if (fan != NULL)
              // {
              //   cJSON *speed = cJSON_GetObjectItem(fan, "speed");

              //   if (speed != NULL)
              //   {
              //     // heater_temperature->valueint;

              //     // pthread_mutex_lock(&G_UartMute);

              //     // memset(Lo_send, 0, 256);
              //     // sprintf(Lo_send, "speed.fan.txt=\"%d\"", (int)(speed->valuedouble * 100));
              //     // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

              //     // pthread_mutex_unlock(&G_UartMute);

              //     G_printingdata.speed = (int)(speed->valuedouble * 100);
              //   }
              // }

              if (heater_bed != NULL)
              {
                // ///printf("heater_temperature\n");

                cJSON *heater_temperature = cJSON_GetObjectItem(heater_bed, "temperature");
                cJSON *heater_target = cJSON_GetObjectItem(heater_bed, "target");

                if (heater_temperature != NULL)
                {
                  // heater_temperature->valueint;
                  if ((G_printingdata.heater_data < ((int)heater_temperature->valueint)) || (G_printingdata.heater_data > ((int)heater_temperature->valueint)))
                  {
                    G_printingdata.heater_data = heater_temperature->valueint;
                    if (G_tempunit == 0)
                    {
                      pthread_mutex_lock(&G_UartMute);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "home.t1.txt=\"%d\"", heater_temperature->valueint);
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "temperature.he1.txt=\"%d\"", heater_temperature->valueint);
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                      pthread_mutex_lock(&G_UartMute);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "home.t1.txt=\"%d\"", (int)(G_printingdata.heater_data * 1.8 + 32));
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "temperature.he1.txt=\"%d\"", (int)(G_printingdata.heater_data * 1.8 + 32));
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      pthread_mutex_unlock(&G_UartMute);
                    }
                    /// ///printf("G_printingdata.extruder_data %d %d \n", (int)(G_printingdata.extruder_data * 1.8 + 32), (int)(G_printingdata.heater_data * 1.8 + 32));
                  }
                }

                if (heater_target != NULL)
                {
                  G_printingdata.heater_target = heater_target->valueint;
                  if (G_tempunit == 0)
                  {
                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "temperature.he.txt=\"%d\"", heater_target->valueint);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                  }
                  else
                  {
                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "temperature.he.txt=\"%d\"", (int)(G_printingdata.heater_target * 1.8 + 32));
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                  }
                }
              }

              if (extruder != NULL)
              {

                // ///printf("extruder_temperature\n");

                cJSON *extruder_temperature = cJSON_GetObjectItem(extruder, "temperature");
                cJSON *extruder_target = cJSON_GetObjectItem(extruder, "target");

                if (extruder_temperature != NULL)
                {
                  // extruder_temperature->valueint;
                  if ((G_printingdata.extruder_data < ((int)extruder_temperature->valueint)) || (G_printingdata.extruder_data > ((int)extruder_temperature->valueint)))
                  {
                    G_printingdata.extruder_data = extruder_temperature->valueint;

                    if (G_tempunit == 0)
                    {
                      // ///printf("2222222\n");
                      pthread_mutex_lock(&G_UartMute);

                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "home.t0.txt=\"%d\"", extruder_temperature->valueint);
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "extruder.ex.val=%d", extruder_temperature->valueint);
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "monochrome.ex.val=%d", extruder_temperature->valueint);
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "filament.ex.val=%d", extruder_temperature->valueint);
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "temperature.no1.txt=\"%d\"", extruder_temperature->valueint);
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "temperature.nozz.val=%d", G_printingdata.extruder_data);
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "demo.temp.txt=\"%d\"", G_printingdata.extruder_data);
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                      // ///printf("2222222\n");
                      pthread_mutex_lock(&G_UartMute);

                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "home.t0.txt=\"%d\"", (int)(G_printingdata.extruder_data * 1.8 + 32));
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "extruder.ex.val=%d", (int)(G_printingdata.extruder_data * 1.8 + 32));
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "monochrome.ex.val=%d", (int)(G_printingdata.extruder_data * 1.8 + 32));
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "filament.ex.val=%d", (int)(G_printingdata.extruder_data * 1.8 + 32));
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "temperature.no1.txt=\"%d\"", (int)(G_printingdata.extruder_data * 1.8 + 32));
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "temperature.nozz.val=%d", G_printingdata.extruder_data);
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "demo.temp.txt=\"%d\"", (int)(G_printingdata.extruder_data * 1.8 + 32));
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      pthread_mutex_unlock(&G_UartMute);
                    }

                    if (G_Firstextruder == 1)
                    {

                      pthread_mutex_lock(&G_UartMute);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "check.p2.pic=%d", G_printingdata.extruder_data % 10 + 300);
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "check.p1.pic=%d", ((G_printingdata.extruder_data % 100) / 10 + 300));
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                      usleep(10);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "check.p0.pic=%d", (G_printingdata.extruder_data / 100 + 300));
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                      usleep(10);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                  }
                }

                if (extruder_target != NULL)
                {
                  G_printingdata.extruder_target = extruder_target->valueint;
                  if (G_tempunit == 0)
                  {
                    pthread_mutex_lock(&G_UartMute);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "extruder.bex.txt=\"%d\"", extruder_target->valueint);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "temperature.no.txt=\"%d\"", extruder_target->valueint);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                  }
                  else
                  {
                    pthread_mutex_lock(&G_UartMute);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "extruder.bex.txt=\"%d\"", (int)(G_printingdata.extruder_target * 1.8 + 32));
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "temperature.no.txt=\"%d\"", (int)(G_printingdata.extruder_target * 1.8 + 32));
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                  }
                }
              }

              // 检测网页有没有打印
              cJSON *print_stats = cJSON_GetObjectItem(arr, "print_stats");
              if (print_stats != NULL)
              {
                printf("print_stats\n");

                // 让屏幕亮
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "dim=100", strlen("dim=100"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                cJSON *total_duration = cJSON_GetObjectItem(print_stats, "total_duration");

                if (total_duration != NULL)
                {
                  // ///printf("total_duration\n");
                  // total_duration->valueint;
                  if (total_duration->valueint > 0 & total_duration->valueint < 100)
                  {
                    if (plr_data.if_need_reprint == true && plr_data.states == 1)
                    {
                      G_webreadfd = 3; // 准备打印
                      plr_data.states = 0;
                    }
                    else
                    {
                      printf("total_duration1\n");
                      printf("total_duration2\n");
                      printf("total_duration3\n");
                      printf("total_duration4\n");
                      printf("total_duration5\n");
                      writeToJsonFile_init();

                      // G_Picsend = 1;
                      //  sleep(5);
                      // Utils_sendstring(G_Uartfd, "error", strlen("error"), 0, TRUE);

                      memset(G_printingdata.Print_name, 0, 128);
                      utils_Filename(G_TemporaryPName, G_printingdata.Print_name, 128);
                      printf("G_printingdata.Print_name:%s", G_printingdata.Print_name);

                      memset(G_printingdata.print_file_path, 0, 200);
                      utils_extractFilename(G_TemporaryPName, G_printingdata.print_file_path, 200);
                      printf("G_printingdata.print_file_path:%s\n", G_printingdata.print_file_path);

                      G_Picsates = 0;
                      printf("G_printingdata.print_file_path:%s\n", G_printingdata.print_file_path);

                      print_time_estimated_start(10);

                      sleep(5);

                      // usleep(10);
                      // char num[8] = {0x65, 0x23, 0x07, 0x07, 0xFF, 0xFF, 0xFF};
                      // Uart_pthread_cmd(num); // 通过串口发送图片
                      Usb_pthread_pic(G_printingdata.print_file_path);

                      // sleep(2);

                      // sleep(5);
                      //  G_Picsend = 1;
                      //  sleep(1);
                      //  Utils_sendstring(G_Uartfd, "error", strlen("error"), 0, TRUE);
                      //  usleep(10);
                      //  memset(Lo_png, 0, 128);
                      //  sprintf(Lo_png, "/home/mks/printer_data/gcodes/%s", G_printingdata.print_file_path);

                      // memset(Lo_jpeg, 0, 128);
                      // sprintf(Lo_jpeg, "./output.jpg");

                      // pthread_mutex_lock(&G_UartMute);

                      // if (utils_pic_new(Lo_png) != 0)
                      // {
                      //   G_Picsates = 0;
                      // }
                      // else
                      // {
                      //   G_Picsates = 1;
                      // }
                      // if (G_Picsates == 1 && Utils_pic_send(Lo_jpeg) == 1)
                      // {
                      //   G_Picsates = 1;
                      // }
                      // else
                      // {
                      //   G_Picsates = 0;
                      // }

                      // pthread_mutex_unlock(&G_UartMute);
                      // G_Picsend = 0;
                      //////////////////////////////
                      // G_Bedmesh = 0; // 不调平

                      // G_printingdata.win_usb = 0;

                      // pthread_mutex_lock(&G_UartMute);

                      // Utils_sendstring(G_Uartfd, "getready.get_num.val=5", strlen("getready.get_num.val=5"), 0, TRUE);

                      // usleep(10);
                      // memset(Lo_send, 0, 256);
                      // strcat(Lo_send, "page getready"); // printing
                      // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                      // usleep(10);

                      // if (G_Picsates == 1)
                      // {
                      //   // memset(Lo_send, 0, 256);
                      //   // strcat(Lo_send, "vis exp0,1");
                      //   // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                      //   usleep(10);
                      // }
                      // else
                      // {
                      //   G_Picsates = 0;
                      //   // memset(Lo_send, 0, 256);
                      //   // strcat(Lo_send, "vis exp0,0");
                      //   // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                      //   usleep(10);
                      // }

                      // memset(Lo_send, 0, 256);
                      // sprintf(Lo_send, "t0.txt=\"%d%%\"", 0);
                      // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                      // G_temp_real_time = 1;

                      // pthread_mutex_unlock(&G_UartMute);

                      // G_webreadfd = 4; // 准备打印
                      sleep(3);
                      G_webreadfd = 4; // 准备打印
                    }
                  }
                }
              }
            }
          }
        }

        // {"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["// +AMSCONNECT:0"]}
        if (item != NULL && strcmp(item->valuestring, str_response) == 0)
        {
          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(root, "params");

          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {

              if (strstr(arr->valuestring, "CANCEL:1,") != NULL)
              {
                if (G_print_cancel_states == 1 && G_print_cancel < 15)
                {
                  G_print_cancel_states = 0;
                  G_print_cancel = 16;
                  pthread_mutex_lock(&G_UartMute);
                  Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);
                }
              }

              if (strstr(arr->valuestring, "AMSCONNECT") != NULL)
              {
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":52219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
                Websocket_pthread_client_send(Lo_send);
              }

              if (strstr(arr->valuestring, "+P1END:") != NULL)
              {
                // G_timedata.sec = 3;

                G_CmdData.Addr = 0x01;
              }

              if (strstr(arr->valuestring, "+AMSERROR:2") != NULL) // 未连接多色
              {
                G_AMSstate = 0;
                utis_pusbams_state();
              }

              if (strstr(arr->valuestring, "dev_mode") != NULL)
              {
                // ///printf("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n");
                // G_AMSstate = 1;
                // utis_pusbams_state();

                memset(Lo_send, 0, 256);
                strcat(Lo_send, arr->valuestring);
                memmove(Lo_send, Lo_send + 2, strlen(Lo_send) - 1);
                // ///printf("Lo_send: %s\n", Lo_send);

                cJSON *amsroot = cJSON_Parse(Lo_send);

                if (amsroot != NULL)
                {
                  cJSON *active_dev_id = cJSON_GetObjectItem(amsroot, "active_dev_id");
                  if (active_dev_id != NULL)
                  {
                    G_active_dev_id = active_dev_id->valueint;
                    /// ///printf("G_active_dev_id %d\n", G_active_dev_id);
                  }

                  cJSON *entry_state = cJSON_GetObjectItem(amsroot, "entry_state");
                  if (entry_state != NULL && entry_state->valueint == -1)
                  {
                    G_AMSstate = 0;
                    utis_pusbams_state();
                  }
                  if (entry_state != NULL && entry_state->valueint != -1)
                  {
                    G_AMSstate = 1;
                    utis_pusbams_state();
                  }

                  if (entry_state != NULL && entry_state->valueint < 16 && entry_state->valueint >= 0)
                  {

                    G_AmsData.entry_state = entry_state->valueint;

                    // ///printf("entry_state->valueint: %d\n", G_AmsData.entry_state);

                    if ((G_AmsData.entry_state & 0B0001) == 0B0001)
                    {
                      G_AmsData.A1 = 1;
                    }
                    else
                    {
                      G_AmsData.A1 = 0;
                    }
                    if ((G_AmsData.entry_state & 0B0010) == 0B0010)
                    {
                      G_AmsData.A2 = 1;
                    }
                    else
                    {
                      G_AmsData.A2 = 0;
                    }
                    if ((G_AmsData.entry_state & 0B0100) == 0B0100)
                    {
                      G_AmsData.A3 = 1;
                    }
                    else
                    {
                      G_AmsData.A3 = 0;
                    }
                    if ((G_AmsData.entry_state & 0B1000) == 0B1000)
                    {
                      G_AmsData.A4 = 1;
                    }
                    else
                    {
                      G_AmsData.A4 = 0;
                    }
                  }

                  cJSON *park_state = cJSON_GetObjectItem(amsroot, "park_state");
                  if (park_state != NULL && park_state->valueint < 16 && park_state->valueint >= 0)
                  {
                    G_AmsData.park_state = park_state->valueint;

                    if ((G_AmsData.park_state & 0B0001) == 0B0001)
                    {
                      G_AmsData.A1 = 1;
                    }

                    if ((G_AmsData.park_state & 0B0010) == 0B0010)
                    {
                      G_AmsData.A2 = 1;
                    }

                    if ((G_AmsData.park_state & 0B0100) == 0B0100)
                    {
                      G_AmsData.A3 = 1;
                    }

                    if ((G_AmsData.park_state & 0B1000) == 0B1000)
                    {
                      G_AmsData.A4 = 1;
                    }
                  }

                  if (G_AMSstate == 1)
                  {
                    if (G_AmsData.A1 == 0 && G_AmsData.A2 == 0 && G_AmsData.A3 == 0 && G_AmsData.A4 == 0)
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "filament.fil_num.val=-2", strlen("filament.fil_num.val=-2"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                      if (G_AmsData.adc == 1)
                      {

                        if (G_AmsData.adc_val == 1)
                        {
                          pthread_mutex_lock(&G_UartMute);
                          Utils_sendstring(G_Uartfd, "filament.fil_num.val=1", strlen("filament.fil_num.val=1"), 0, TRUE);
                          pthread_mutex_unlock(&G_UartMute);
                        }
                        else if (G_AmsData.adc_val == 2)
                        {
                          pthread_mutex_lock(&G_UartMute);
                          Utils_sendstring(G_Uartfd, "filament.fil_num.val=2", strlen("filament.fil_num.val=2"), 0, TRUE);
                          pthread_mutex_unlock(&G_UartMute);
                        }
                        else if (G_AmsData.adc_val == 3)
                        {
                          pthread_mutex_lock(&G_UartMute);
                          Utils_sendstring(G_Uartfd, "filament.fil_num.val=3", strlen("filament.fil_num.val=3"), 0, TRUE);
                          pthread_mutex_unlock(&G_UartMute);
                        }
                        else if (G_AmsData.adc_val == 4)
                        {
                          pthread_mutex_lock(&G_UartMute);
                          Utils_sendstring(G_Uartfd, "filament.fil_num.val=4", strlen("filament.fil_num.val=4"), 0, TRUE);
                          pthread_mutex_unlock(&G_UartMute);
                        }
                        else
                        {
                          pthread_mutex_lock(&G_UartMute);
                          Utils_sendstring(G_Uartfd, "filament.fil_num.val=0", strlen("filament.fil_num.val=0"), 0, TRUE);
                          pthread_mutex_unlock(&G_UartMute);
                        }
                      }
                      else
                      {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "filament.fil_num.val=-1", strlen("filament.fil_num.val=-1"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                      }
                    }

                    if (G_AmsData.A1 != 0)
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "filament.ams1.val=1", strlen("filament.ams1.val=1"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "filament.ams1.val=0", strlen("filament.ams1.val=0"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    if (G_AmsData.A2 != 0)
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "filament.ams2.val=1", strlen("filament.ams2.val=1"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "filament.ams2.val=0", strlen("filament.ams2.val=0"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    if (G_AmsData.A3 != 0)
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "filament.ams3.val=1", strlen("filament.ams3.val=1"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "filament.ams3.val=0", strlen("filament.ams3.val=0"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    if (G_AmsData.A4 != 0)
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "filament.ams4.val=1", strlen("filament.ams4.val=1"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "filament.ams4.val=0", strlen("filament.ams4.val=0"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                  }

                  if (G_ams_ui_state == 1)
                  {

                    if (G_AmsData.A1 != 0)
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "vis CA1,1", strlen("vis CA1,1"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "vis CA1,0", strlen("vis CA1,0"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }

                    if (G_AmsData.A2 != 0)
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "vis CA2,1", strlen("vis CA3,1"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "vis CA2,0", strlen("vis CA2,0"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }

                    if (G_AmsData.A3 != 0)
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "vis CA3,1", strlen("vis CA3,1"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "vis CA3,0", strlen("vis CA3,0"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }

                    if (G_AmsData.A4 != 0)
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "vis CA4,1", strlen("vis CA4,1"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "vis CA4,0", strlen("vis CA4,0"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                  }
                }

                cJSON_Delete(amsroot);
              }
              // fila_exist:
              if (strstr(arr->valuestring, "fila_exist:") != NULL)
              {

                if (strstr(arr->valuestring, "fila_exist:False") != NULL)
                {
                  G_AmsData.adc = 0;
                }
                if (strstr(arr->valuestring, "fila_exist:True") != NULL)
                {
                  G_AmsData.adc = 1;
                }
                if (G_HE_sensor == 1)
                {
                  G_HE_sensor = 0;
                  printf("G_HE_sensor = %d\n", G_HE_sensor);
                  if (strstr(arr->valuestring, "0.999") != NULL || strstr(arr->valuestring, "0.00") != NULL || strstr(arr->valuestring, "1.00") != NULL)
                  {
                    main_SystemReset_update(1);
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "popup1.pop_num.val=30", strlen("popup1.pop_num.val=30"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);
                  }
                  else
                  {
                    if (G_AmsData.adc == 0)
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                      usleep(10);
                      Utils_sendstring(G_Uartfd, "popup1.pop_num.val=32", strlen("popup1.pop_num.val=32"), 0, TRUE);
                      usleep(10);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    else
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                      usleep(10);
                      Utils_sendstring(G_Uartfd, "popup1.pop_num.val=31", strlen("popup1.pop_num.val=31"), 0, TRUE);
                      usleep(10);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                  }
                }
              }

              if (strstr(arr->valuestring, "B:") != NULL && strstr(arr->valuestring, "T0:") != NULL)
              {
                memset(Lo_send, 0, 256);
                strcat(Lo_send, arr->valuestring); // 调平
                //{"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["B:60.0 /60.0 T0:163.3 /200.0"]}
                for (i = 0; i < strlen(Lo_send); i++)
                {
                  // // ///printf("11111111%d  %d\n", strlen(Lo_send), i);
                  if (Lo_send[i] == '/' && i < (strlen(Lo_send) / 2))
                  {
                    Lo_data[0] = Lo_send[i + 1];
                    Lo_data[1] = Lo_send[i + 2];
                    if (Lo_send[i + 3] != '.')
                    {
                      Lo_data[2] = Lo_send[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data  heater :%s\n", Lo_data);
                    G_printingdata.heater = atoi(Lo_data);
                  }

                  memset(Lo_data, 0, 4);

                  if (Lo_send[i] == '/' && i > (strlen(Lo_send) / 2))
                  {
                    Lo_data[0] = Lo_send[i + 1];
                    Lo_data[1] = Lo_send[i + 2];
                    if (Lo_send[i + 3] != '.')
                    {
                      Lo_data[2] = Lo_send[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data extruder :%s\n", Lo_data);

                    G_printingdata.extruder = atoi(Lo_data);
                  }
                }

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "temperature.he.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater : (int)(G_printingdata.heater * 1.8 + 32));
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "temperature.no.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder : (int)(G_printingdata.extruder * 1.8 + 32));
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
              }
            }
          }
        }
      }
    }

    if (G_webreadfd == 2 && G_state != -1)
    {

      if (root)
      {
        cJSON *id = cJSON_GetObjectItem(root, "id");
        // 处理个别id
        if (id != NULL)
        {
          if (id->valueint == 65667 || id->valueint == 65668)
          {
            // ///printf("----------%d\n", id->valueint);
            cJSON *result = cJSON_GetObjectItem(root, "result");
            if (result != NULL)
            {
              cJSON *klippy_state = cJSON_GetObjectItem(result, "klippy_state");
              //{"jsonrpc": "2.0", "result": {"klippy_connected": true, "klippy_state": "ready",
              if (klippy_state != NULL)
              {
                if (strcmp(klippy_state->valuestring, "ready") == 0)
                {
                  Websocket_pthread_client_send(G_info);

                  pthread_mutex_lock(&G_UartMute);
                  Utils_sendstring(G_Uartfd, "page manual", strlen("page manual"), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);

                  G_state = 0;
                  G_webreadfd = 1;
                }
                else
                {
                  memset(Lo_send, 0, 256);
                  strcat(Lo_send, "{\"id\":62527,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
                  Websocket_pthread_client_send(Lo_send);
                  sleep(15);

                  G_state = -2;
                }
              }
            }
          }
        }
      }
    }

    // 打印中
    if (G_webreadfd == 3 && G_state != -1)
    {
      if (root)
      {

        item = cJSON_GetObjectItem(root, "method");
        // ///printf("11_dat\n");
        // // /printf("--method-- : %s\n",item->valuestring);

        if (item != NULL && strcmp(item->valuestring, str_update) == 0)
        {

          cJSON *params = cJSON_GetObjectItem(root, "params");

          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {

              cJSON *heater_bed = cJSON_GetObjectItem(arr, "heater_bed");
              cJSON *extruder = cJSON_GetObjectItem(arr, "extruder");
              // cJSON *fan = cJSON_GetObjectItem(arr, "fan");
              cJSON *toolhead = cJSON_GetObjectItem(arr, "toolhead");
              cJSON *gcode_move = cJSON_GetObjectItem(arr, "gcode_move");
              cJSON *virtual_sdcard = cJSON_GetObjectItem(arr, "virtual_sdcard");
              cJSON *print_stats = cJSON_GetObjectItem(arr, "print_stats");
              // cJSON *output_pin_LED = cJSON_GetObjectItem(arr, "output_pin LED");
              cJSON *motion_report = cJSON_GetObjectItem(arr, "motion_report");

              if (gcode_move != NULL)
              {
                // gcode_move:{
                //   "speed_factor": 0.73
                // }
                cJSON *speed_factor = cJSON_GetObjectItem(gcode_move, "speed_factor");

                cJSON *extrude_factor = cJSON_GetObjectItem(gcode_move, "extrude_factor");

                cJSON *homing_origin = cJSON_GetObjectItem(gcode_move, "homing_origin");

                cJSON *Lo_speed = cJSON_GetObjectItem(gcode_move, "speed");

                if (Lo_speed != NULL)
                {
                  G_printingdata.Lo_speed = Lo_speed->valueint;
                }

                if (homing_origin != NULL)
                {
                  cJSON *z_offset = cJSON_GetArrayItem(homing_origin, 2);
                  if (z_offset != NULL && G_printingdata.z_offset != z_offset->valuedouble)
                  {
                    // pthread_mutex_lock(&G_UartMute);
                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "offdet.z_offset.txt=\"%0.3f\"", z_offset->valuedouble);
                    // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    // pthread_mutex_unlock(&G_UartMute);
                    // usleep(50);

                    G_printingdata.z_offset = z_offset->valuedouble;

                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "offdet.z_offset.txt=\"%0.3f\"", G_printingdata.z_offset);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                  }
                }

                if (extrude_factor != NULL)
                {
                  // ///printf("extrude_factor\n");

                  pthread_mutex_lock(&G_UartMute);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "flow.flowdata.txt=\"%d%%\"", (int)(extrude_factor->valuedouble * 100));
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(100);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "flow.sp.val=%d", (int)(extrude_factor->valuedouble * 100));
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);
                  usleep(50);

                  G_printingdata.extrude_factor = (int)(extrude_factor->valuedouble * 100);
                }

                if (speed_factor != NULL)
                {
                  /// ///printf("speed_factor\n");
                  // heater_temperature->valueint;

                  G_printingdata.max_velocity = (int)round(speed_factor->valuedouble * 100);
                  G_printingdata.Lo_speed_factor = speed_factor->valuedouble;

                  pthread_mutex_lock(&G_UartMute);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.t3.txt=\"%d\"", G_printingdata.max_velocity);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(100);
                  // memset(Lo_send, 0, 256);
                  // sprintf(Lo_send, "speed.pr.txt=\"%d\"", (int)(speed_factor->valuedouble * 100));
                  // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);
                  usleep(50);
                }
                //
                if (Lo_speed != NULL || speed_factor != NULL)
                {
                  //   get requestedSpeed () {
                  //   // Take into account the speed multiplier.
                  //   const multiplier = this.$store.state.printer.printer.gcode_move.speed_factor || 1
                  //   let speed = this.$store.state.printer.printer.gcode_move.speed || 0
                  //   speed = (speed * multiplier) / 60
                  //   return speed.toFixed()
                  // }

                  G_printingdata.requestedSpeed = (G_printingdata.Lo_speed * (G_printingdata.Lo_speed_factor <= 0 ? 1 : G_printingdata.Lo_speed_factor)) / 60;

                  pthread_mutex_lock(&G_UartMute);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.mm.txt=\"(%d\"", G_printingdata.requestedSpeed);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(50);
                  pthread_mutex_unlock(&G_UartMute);
                }

                cJSON *absolute_extrude = cJSON_GetObjectItem(gcode_move, "absolute_extrude");
                if (absolute_extrude != NULL)
                {
                  G_printingdata.absolute_e = (bool)absolute_extrude->valueint;
                }

                cJSON *gcode_position = cJSON_GetObjectItem(gcode_move, "gcode_position");
                if (gcode_position != NULL)
                {
                  cJSON *x_position = cJSON_GetArrayItem(gcode_position, 0);
                  if (x_position != NULL)
                  {
                    G_printingdata.x_position = x_position->valuedouble;
                  }

                  cJSON *y_position = cJSON_GetArrayItem(gcode_position, 1);
                  if (y_position != NULL)
                  {
                    G_printingdata.y_position = y_position->valuedouble;
                  }

                  cJSON *z_position = cJSON_GetArrayItem(gcode_position, 2);
                  if (z_position != NULL)
                  {
                    G_printingdata.z_position = z_position->valuedouble;
                  }

                  cJSON *e_position = cJSON_GetArrayItem(gcode_position, 3);
                  if (e_position != NULL)
                  {
                    G_printingdata.e_position = e_position->valuedouble;
                  }
                }
              }

              // if (fan != NULL)
              // {
              //   cJSON *speed = cJSON_GetObjectItem(fan, "speed");

              //   if (speed != NULL)
              //   {
              //     // heater_temperature->valueint;

              //     ///printf("111111111\n");
              //     ///printf("111111111\n");
              //     ///printf("111111111\n");
              //     ///printf("111111111\n");
              //     ///printf("111111111\n");

              //     ///printf("111111111:%d\n", (int)(speed->valuedouble * 100));
              //     pthread_mutex_lock(&G_UartMute);
              //     memset(Lo_send, 0, 256);
              //     sprintf(Lo_send, "printing.t4.txt=\"%d\"", (int)(speed->valuedouble * 100));
              //     Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

              //     usleep(50);

              //     // memset(Lo_send, 0, 256);
              //     // sprintf(Lo_send, "speed.fan.txt=\"%d\"", (int)(speed->valuedouble * 100));
              //     // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
              //     pthread_mutex_unlock(&G_UartMute);

              //     G_printingdata.speed = (int)(speed->valuedouble * 100);
              //   }
              // }

              if (heater_bed != NULL)
              {
                // ///printf("heater_temperature\n");

                cJSON *heater_temperature = cJSON_GetObjectItem(heater_bed, "temperature");
                cJSON *heater_target = cJSON_GetObjectItem(heater_bed, "target");

                if (heater_temperature != NULL)
                {
                  // heater_temperature->valueint;
                  if ((G_printingdata.heater_data < ((int)heater_temperature->valueint)) || (G_printingdata.heater_data > ((int)heater_temperature->valueint)))
                  {

                    G_printingdata.heater_data = heater_temperature->valueint;
                    // ///printf("111111111\n");
                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.t2.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater_data : G_printingdata.heater_FahData);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "temperature.he1.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater_data : G_printingdata.heater_FahData);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(50);

                    pthread_mutex_unlock(&G_UartMute);
                  }
                }

                if (heater_target != NULL)
                {

                  pthread_mutex_lock(&G_UartMute);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "temperature.he.txt=\"%d\"", heater_target->valueint);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(50);

                  pthread_mutex_unlock(&G_UartMute);

                  G_printingdata.heater_target = heater_target->valueint;
                }
              }

              if (extruder != NULL)
              {

                // ///printf("extruder_temperature\n");

                cJSON *extruder_temperature = cJSON_GetObjectItem(extruder, "temperature");
                cJSON *extruder_target = cJSON_GetObjectItem(extruder, "target");

                if (extruder_temperature != NULL)
                {
                  // extruder_temperature->valueint;

                  if ((G_printingdata.extruder_data < ((int)extruder_temperature->valueint)) || (G_printingdata.extruder_data > ((int)extruder_temperature->valueint)))
                  {
                    G_printingdata.extruder_data = extruder_temperature->valueint;
                    pthread_mutex_lock(&G_UartMute);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.t1.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_data : G_printingdata.extruder_FahData);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "temperature.no1.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_data : G_printingdata.extruder_FahData);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "temperature.nozz.val=%d", G_printingdata.extruder_data);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    pthread_mutex_unlock(&G_UartMute);
                  }
                }

                if (extruder_target != NULL)
                {
                  G_printingdata.extruder_target = extruder_target->valueint;
                  pthread_mutex_lock(&G_UartMute);

                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "extruder.bex.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_target : (int)(G_printingdata.extruder_target * 1.8 + 32));
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "temperature.no.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_target : (int)(G_printingdata.extruder_target * 1.8 + 32));
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                  pthread_mutex_unlock(&G_UartMute);
                }
              }

              if (print_stats != NULL)
              {
                // ///printf("print_stats\n");

                cJSON *filament_used = cJSON_GetObjectItem(print_stats, "filament_used");

                if (filament_used != NULL)
                {
                  // ///printf("filament_used\n");
                  // filament_used->valueint;
                  G_printingdata.filament_used = filament_used->valueint;
                }

                cJSON *total_duration = cJSON_GetObjectItem(print_stats, "total_duration");

                if (total_duration != NULL)
                {
                  // ///printf("total_duration\n");
                  // total_duration->valueint;
                  G_printingdata.total_duration = total_duration->valueint;
                }

                cJSON *print_duration = cJSON_GetObjectItem(print_stats, "print_duration");

                if (print_duration != NULL)
                {
                  // ///printf("print_duration\n");
                  // print_duration->valueint;
                  G_printingdata.print_duration = print_duration->valueint;
                  G_printingdata.time = print_duration->valuedouble;
                }

                cJSON *state = cJSON_GetObjectItem(print_stats, "state");

                if (state != NULL)
                {
                  // ///printf("state\n");
                  // standby
                  // cancelled取消
                  if (strcmp(state->valuestring, "standby") == 0)
                  {
                    clean_plr_data();

                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "page home");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    pthread_mutex_unlock(&G_UartMute);

                    G_webreadfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }

                  // cancelled取消
                  if (strcmp(state->valuestring, "cancelled") == 0)
                  {
                    clean_plr_data();

                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "page home");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    pthread_mutex_unlock(&G_UartMute);

                    Websocket_pthread_client_send(G_info);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    Websocket_pthread_client_send(Lo_send);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    Websocket_pthread_client_send(Lo_send);

                    G_webreadfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }

                  if (strcmp(state->valuestring, "complete") == 0)
                  {
                    // run_a_gcode("SET_GCODE_OFFSET z=0");

                    G_printfinish = 0; // 1
                    Lo_countertime = 0;

                    // memset(Lo_send, 0, 256);
                    // //{\"id\":31055,\"method\":\"machine.services.restart\",\"jsonrpc\":\"2.0\",\"params\":{\"service\":\"klipper\"}}
                    // sprintf(Lo_send, "{\"id\":31055,\"method\":\"machine.services.restart\",\"jsonrpc\":\"2.0\",\"params\":{\"service\":\"klipper\"}}");
                    // Websocket_pthread_client_send(Lo_send);

                    // system("systemctl restart klipper.service");

                    // sleep(1);

                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":89918,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
                    // Websocket_pthread_client_send(Lo_send);

                    printf("printer.restart G_webreadfd = ;\n");

                    // sleep(15);

                    // printf("sleep 15\n");

                    clean_plr_data();

                    sleep(3);

                    // clear_system_cache();

                    printf("sleep 15\n");
                    G_webreadfd = 1;
                    printf("printer.restart end G_webreadfd = 1;\n");

                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "page printfinish");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);

                    if (G_Picsates == 1)
                    {
                      memset(Lo_send, 0, 256);
                      strcat(Lo_send, "vis exp0,1");
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                      usleep(10);
                    }

                    if (G_printingdata.filament_used > 1000)
                    {
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "printfinish.t2.txt=\"%d.%dm\"", (G_printingdata.filament_used / 1000), (G_printingdata.filament_used % 1000));
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    }
                    else
                    {
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "printfinish.t2.txt=\"%d.%dcm\"", (G_printingdata.filament_used / 10), (G_printingdata.filament_used % 10));
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    }

                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printfinish.t1.txt=\"%d H %d M\"", (G_printingdata.print_duration / 3600), ((G_printingdata.print_duration % 3600) / 60));
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    G_webreadfd = 1;
                    sleep(1);
                    clean_plr_data();

                    pthread_mutex_unlock(&G_UartMute);
                    //}
                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // Websocket_pthread_client_send(Lo_send);
                    Websocket_pthread_client_send(G_info);

                    // sleep(5);

                    // clear_system_cache();
                  }

                  if (strcmp(state->valuestring, "error") == 0)
                  {
                    clean_plr_data();

                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);
                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "con.y=348", strlen("con.y=348"), 0, TRUE);
                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "but.y=326", strlen("but.y=326"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);

                    // pthread_mutex_lock(&G_UartMute);
                    // memset(Lo_send, 0, 256);
                    // strcat(Lo_send, "page home");
                    // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    // pthread_mutex_unlock(&G_UartMute);

                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // Websocket_pthread_client_send(Lo_send);
                    Websocket_pthread_client_send(G_info);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    Websocket_pthread_client_send(Lo_send);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    Websocket_pthread_client_send(Lo_send);

                    G_webreadfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }
                }
              }

              if (virtual_sdcard != NULL)
              {
                cJSON *file_position = cJSON_GetObjectItem(virtual_sdcard, "file_position");
                if (file_position != NULL)
                {
                  G_printingdata.file_position = file_position->valueint;
                }

                cJSON *progress = cJSON_GetObjectItem(virtual_sdcard, "progress");

                if (progress != NULL)
                {
                  // heater_temperature->valueint;

                  pthread_mutex_lock(&G_UartMute);
                  // memset(Lo_send, 0, 256);
                  // sprintf(Lo_send, "printing.t0.txt=\"%d\"", (int)(progress->valuedouble * 100));
                  // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.j0.val=%d", (int)(progress->valuedouble * 100));
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                  G_printingdata.schedule = (int)(progress->valuedouble * 100);

                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.num1.pic=%d", G_printingdata.schedule / 10 + 300);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.num2.pic=%d", (G_printingdata.schedule % 10 + 300));
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);

                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "standby.n0.pic=%d", (G_printingdata.schedule / 10) + 172);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "standby.n1.pic=%d", (G_printingdata.schedule % 10) + 172);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);

                  pthread_mutex_unlock(&G_UartMute);

                  G_printingdata.estimated_time = (int)(G_printingdata.time / progress->valuedouble);
                  // G_printingdata.remaining_time = (int)((G_printingdata.estimated_time - G_printingdata.print_duration) / (G_printingdata.max_velocity / 100));
                  // 去除速率算剩余时间·
                  G_printingdata.remaining_time = (int)((G_printingdata.estimated_time - G_printingdata.print_duration));

                  // ///printf("progress->valuedouble : %lf\n", progress->valuedouble);
                  // ///printf("G_printingdata.time : %lf\n", G_printingdata.time);
                  // ///printf("G_printingdata.max_velocity: %d\n", G_printingdata.max_velocity);

                  // ///printf("estimated_time : %d\n", G_printingdata.estimated_time);
                  // ///printf("remaining_time : %d\n", G_printingdata.remaining_time);

                  pthread_mutex_lock(&G_UartMute);

                  Lo_hour = G_printingdata.print_duration / 3600; // 打印的时间
                  Lo_min = (G_printingdata.print_duration / 60) - (Lo_hour * 60);

                  // ///printf("Lo_hour : %d\n", Lo_hour);
                  // ///printf("Lo_min : %d\n", Lo_min);

                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.t5.txt=\"%d\"", Lo_hour);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.t6.txt=\"%d\"", Lo_min);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                  Lo_hour = G_printingdata.remaining_time / 3600;
                  Lo_min = (G_printingdata.remaining_time / 60) - (Lo_hour * 60);

                  // ///printf("Lo_hour : %d\n", Lo_hour);
                  // ///printf("Lo_min : %d\n", Lo_min);

                  if (G_printingdata.print_time_estimated_states == 1 && (G_printingdata.print_time_total > G_printingdata.print_duration))
                  {
                    G_printingdata.print_Lo_time = (G_printingdata.print_time_total - G_printingdata.print_duration); /// ((int)G_printingdata.max_velocity / 100)
                    Lo_hour = G_printingdata.print_Lo_time / 3600;
                    Lo_min = (G_printingdata.print_Lo_time / 60) - (Lo_hour * 60);
                  }

                  if (Lo_hour == 0 && Lo_min == 0)
                  {
                    Lo_min = 1;
                  }
                  // if (Lo_hour < 0 || Lo_min < 0)
                  // {
                  //   Lo_hour = 0;
                  //   Lo_min = 1;
                  // }

                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.t15.txt=\"%d\"", Lo_hour);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.t16.txt=\"%d\"", Lo_min);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                  pthread_mutex_unlock(&G_UartMute);
                }
              }
            }
          }
        }

        // {"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["// Unknown command:\"P\""]}
        if (item != NULL && strcmp(item->valuestring, str_response) == 0)
        {
          // printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(root, "params");
          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {
              if (strstr(arr->valuestring, "Cmds_CmdT") != NULL)
              {
                G_RESUME_ing = 0;
                G_PAUSE_order = 0;
              }
              // printf("触发暂停\n");
              //  暂停判断，进线超时先恢复一次
              if (strstr(arr->valuestring, "// +PAUSE:") != NULL)
              {
                G_RESUME = 0;
                printf("触发暂停G_RESUME = 0\n");
                if (strstr(arr->valuestring, "// +PAUSE:10") != NULL)
                {
                  printf("手动暂停\n");
                  G_PAUSE_order = 4;
                  // pthread_mutex_lock(&G_UartMute);
                  // Utils_sendstring(G_Uartfd, "b2.pic=102", strlen("b2.pic=102"), 0, TRUE);
                  // pthread_mutex_unlock(&G_UartMute);

                  if (G_print_pause_states == 1 && 2 < 15)
                  {
                    G_print_pause_states = 0;
                    G_print_pause = 16;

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
                else
                {
                  memset(Lo_pause, 0, 200);
                  snprintf(Lo_pause, 200, "%s", arr->valuestring);
                  printf("Lo_pause : %s\n", Lo_pause);
                  printf("非手动暂停\n");
                  // 进料超时 (strstr(arr->valuestring, "+PAUSE:2") != NULL) ||
                  if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL) || (strstr(arr->valuestring, "// +PAUSE:g") != NULL) || (strstr(arr->valuestring, "// +PAUSE:c") != NULL) || (strstr(arr->valuestring, "// +PAUSE:7") != NULL) || (strstr(arr->valuestring, "// +PAUSE:f") != NULL) || (strstr(arr->valuestring, "// +PAUSE:e") != NULL) || (strstr(arr->valuestring, "// +PAUSE:d") != NULL) || (strstr(arr->valuestring, "// +PAUSE:2") != NULL) || (strstr(arr->valuestring, "// +PAUSE:c") != NULL) || (strstr(arr->valuestring, "// +PAUSE:3") != NULL) || (strstr(arr->valuestring, "// +PAUSE:4") != NULL) || (strstr(arr->valuestring, "// +PAUSE:5") != NULL) || (strstr(arr->valuestring, "// +PAUSE:6") != NULL) || (strstr(arr->valuestring, "// +PAUSE:9") != NULL) || (strstr(arr->valuestring, "// +PAUSE:a") != NULL))
                  {
                    printf("需要恢复的暂停\n");
                    if ((G_PAUSE_order < 4)) //&& G_PAUSE == 0  &&
                    {
                      printf("暂停次数小于4\n");
                      printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);

                      if (G_RESUME_ing == 0)
                      {
                        printf("非恢复中暂停\n");
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);

                        G_PAUSE_order++;
                        if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL))
                        {
                          G_PAUSE_order = 3;
                        }

                        memset(Lo_send, 0, 256);
                        strcat(Lo_send, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                        Websocket_pthread_client_send(Lo_send);
                        G_notresume = 1;
                        G_RESUME_ing = 1;
                      }
                      else
                      {
                        printf("恢复中暂停\n");
                        G_RESUME_pause = 1;
                      }
                      printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                    }
                    else
                    {
                      printf("暂停次数大于4\n");
                      printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                      G_PAUSE_order = 4;
                      Popup_pthread_setdata(1003, 2, arr->valuestring);
                      Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                    }
                  }
                  // else if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL))
                  // {
                  //   printf("非恢复中暂停\n");
                  //   pthread_mutex_lock(&G_UartMute);
                  //   Utils_sendstring(G_Uartfd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                  //   pthread_mutex_unlock(&G_UartMute);

                  //   G_PAUSE_order = 4;

                  //   memset(Lo_send, 0, 256);
                  //   strcat(Lo_send, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                  //   Websocket_pthread_client_send(Lo_send);
                  //   G_notresume = 1;
                  //   G_RESUME_ing = 1;
                  // }
                  else
                  {
                    printf("不需要恢复的暂停\n");
                    G_PAUSE_order = 4;
                    Popup_pthread_setdata(1003, 2, arr->valuestring);
                    Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                  }
                }
              }

              if (strstr(arr->valuestring, "// +RESUME:1,") != NULL) //&& G_PAUSE_order == 4
              {
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                // G_PAUSE = 1; //点击恢复后，有错误只能提示报错
                printf("恢复开始\n");
                G_RESUME = 1;
                G_RESUME_ing = 1;
                if (G_PAUSE_order == 4 && G_notresume != 1) // 不显示恢复弹窗
                {
                  printf("第四次恢复开始\n");
                  // G_PAUSE_order = 1;
                  pthread_mutex_lock(&G_UartMute);
                  Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);
                }
                G_notresume = 0;
              }
              if (strncmp(arr->valuestring, "// +RESUME:0,", 12) == 0) // 不成功
              {
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                // G_PAUSE = 0;
                G_RESUME_ing = 0;
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);

                // if (G_RESUME == 1)
                // {
                //   if (G_PAUSE_order == 4 && G_RESUME_pause != 1)
                //   {
                //     printf("第四次恢复结束\n");
                //     pthread_mutex_lock(&G_UartMute);
                //     Utils_sendstring(G_Uartfd, "page printing", strlen("page printing"), 0, TRUE);
                //     if (G_Picsates == 1)
                //     {
                //       memset(Lo_send, 0, 256);
                //       strcat(Lo_send, "vis exp0,1");
                //       Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                //       usleep(10);
                //     }
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "printing.b2.pic=103", strlen("printing.b2.pic=103"), 0, TRUE);
                //     pthread_mutex_unlock(&G_UartMute);
                //   }
                //   G_PAUSE_order = 0;
                //   G_RESUME = 0;
                // }
                if (G_PAUSE_order < 4) // G_RESUME_pause == 1 &&
                {
                  printf("恢复中暂停且次数小于4\n");

                  pthread_mutex_lock(&G_UartMute);
                  Utils_sendstring(G_Uartfd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);

                  G_PAUSE_order++;

                  memset(Lo_send, 0, 256);
                  strcat(Lo_send, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                  Websocket_pthread_client_send(Lo_send);
                  G_RESUME_ing = 1;
                  G_notresume = 1;
                }
                else
                {
                  printf("不需要恢复的暂停\n");
                  G_PAUSE_order = 4;
                  Popup_pthread_setdata(1003, 2, Lo_pause);
                  Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                }
                G_RESUME_pause = 0;
                // else
                // {
                //   G_RESUME_pause = 0;
                //   printf("不需要恢复的暂停\n");
                //   G_PAUSE_order = 4;
                //   Popup_pthread_setdata(1003, 2, arr->valuestring);
                //   Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                // }
              }
              if (strncmp(arr->valuestring, "// +RESUME:2,", 12) == 0) // 成功
              {
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                // G_PAUSE = 0;
                G_RESUME_ing = 0;
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);

                if (G_RESUME == 1) //&& G_RESUME_pause != 1
                {
                  printf("第四次恢复结束\n");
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
                  Utils_sendstring(G_Uartfd, "printing.b2.pic=103", strlen("printing.b2.pic=103"), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);

                  G_PAUSE_order = 0;
                  G_RESUME = 0;
                }
                // else
                // {
                //   printf("不需要恢复的暂停\n");
                //   G_PAUSE_order = 4;
                //   Popup_pthread_setdata(1003, 2, arr->valuestring);
                //   Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                // }
              }

              // if (strstr(arr->valuestring, "+MSG:1,1,") != NULL) // 成功
              // {
              //   printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
              //   // G_PAUSE = 0;
              //   G_RESUME_ing = 0;
              //   printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);

              //   if (G_RESUME == 1) //&& G_RESUME_pause != 1
              //   {
              //     printf("第四次恢复结束\n");
              //     pthread_mutex_lock(&G_UartMute);
              //     Utils_sendstring(G_Uartfd, "page printing", strlen("page printing"), 0, TRUE);
              //     if (G_Picsates == 1)
              //     {
              //       memset(Lo_send, 0, 256);
              //       strcat(Lo_send, "vis exp0,1");
              //       Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
              //       usleep(10);
              //     }
              //     usleep(10);
              //     Utils_sendstring(G_Uartfd, "printing.b2.pic=103", strlen("printing.b2.pic=103"), 0, TRUE);
              //     pthread_mutex_unlock(&G_UartMute);

              //     G_PAUSE_order = 0;
              //     G_RESUME = 0;
              //   }
              // }

              if (strstr(arr->valuestring, "B:") != NULL && strstr(arr->valuestring, "T0:") != NULL)
              {
                memset(Lo_send, 0, 256);
                strcat(Lo_send, arr->valuestring); // 调平
                //{"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["B:60.0 /60.0 T0:163.3 /200.0"]}
                for (i = 0; i < strlen(Lo_send); i++)
                {
                  // // ///printf("11111111%d  %d\n", strlen(Lo_send), i);
                  if (Lo_send[i] == '/' && i < (strlen(Lo_send) / 2))
                  {
                    Lo_data[0] = Lo_send[i + 1];
                    Lo_data[1] = Lo_send[i + 2];
                    if (Lo_send[i + 3] != '.')
                    {
                      Lo_data[2] = Lo_send[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data  heater :%s\n", Lo_data);
                    G_printingdata.heater = atoi(Lo_data);
                  }

                  memset(Lo_data, 0, 4);

                  if (Lo_send[i] == '/' && i > (strlen(Lo_send) / 2))
                  {
                    Lo_data[0] = Lo_send[i + 1];
                    Lo_data[1] = Lo_send[i + 2];
                    if (Lo_send[i + 3] != '.')
                    {
                      Lo_data[2] = Lo_send[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data extruder :%s\n", Lo_data);

                    G_printingdata.extruder = atoi(Lo_data);
                  }
                }

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "temperature.he.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater : (int)(G_printingdata.heater * 1.8 + 32));
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "temperature.no.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder : (int)(G_printingdata.extruder * 1.8 + 32));
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
              }
            }
          }
        }
      }
    }

    // 开始打印前的准备，调平前的喷头加热和清理喷嘴.4与44区分只发送一次命令
    if ((G_webreadfd == 4 && G_state != -1) || (G_webreadfd == 44 && G_state != -1))
    {
      // printf("--G_webreadfd-- : %d\n", G_webreadfd);
      if (root)
      {

        item = cJSON_GetObjectItem(root, "method");

        if (item != NULL && strcmp(item->valuestring, str_update) == 0)
        {
          cJSON *params = cJSON_GetObjectItem(root, "params");

          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {

              cJSON *print_stats = cJSON_GetObjectItem(arr, "print_stats");
              if (print_stats != NULL)
              {

                cJSON *print_duration = cJSON_GetObjectItem(print_stats, "print_duration");

                if (print_duration != NULL)
                {
                  // ///printf("print_duration\n");
                  // print_duration->valueint;
                  pthread_mutex_lock(&G_UartMute);

                  // Utils_sendstring(G_Uartfd, "vis t2,0", strlen("vis t2,0"), 0, TRUE);
                  // usleep(10);
                  // Utils_sendstring(G_Uartfd, "getready.p0.pic=90", strlen("getready.p0.pic=90"), 0, TRUE);
                  // usleep(10);

                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.cname.txt=\"%s\"", G_printingdata.Print_name);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printfinish.fname.txt=\"%s\"", G_printingdata.Print_name);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "standby.sname.txt=\"%s\"", G_printingdata.Print_name);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.t1.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_data : G_printingdata.extruder_FahData);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.t2.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater_data : G_printingdata.heater_FahData);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  if (G_printingdata.max_velocity == 0)
                  {
                    G_printingdata.max_velocity = 100;
                  } // 未定义打印速度就是正常100；
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.t3.txt=\"%d\"", G_printingdata.max_velocity);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  // memset(Lo_send, 0, 256);
                  // sprintf(Lo_send, "speed.pr.txt=\"%d\"", G_printingdata.max_velocity);
                  // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  // usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.t4.txt=\"0\"");
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  // memset(Lo_send, 0, 256);
                  // sprintf(Lo_send, "speed.fan.txt=\"0\"");
                  // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  // usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.b2.pic=103");
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                  // usleep(10);
                  // Utils_sendstring(G_Uartfd, "printing.t0.txt=\"0\"", strlen("printing.t0.txt=\"0\""), 0, TRUE);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.num1.pic=%d", 300);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.num2.pic=%d", 300);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);

                  usleep(10);
                  Utils_sendstring(G_Uartfd, "printing.j0.val=0", strlen("printing.j0.val=0"), 0, TRUE);

                  usleep(10);
                  Utils_sendstring(G_Uartfd, "page printing", strlen("page printing"), 0, TRUE);

                  usleep(10);
                  Utils_sendstring(G_Uartfd, "offdet.z_offset.txt=\"0.000\"", strlen("offdet.z_offset.txt=\"0.000\""), 0, TRUE);
                  G_printingdata.z_offset = 0.000;

                  if (G_Picsates == 1)
                  {
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "vis exp0,1");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                  }

                  pthread_mutex_unlock(&G_UartMute);

                  G_webreadfd = 3;
                }

                cJSON *state = cJSON_GetObjectItem(print_stats, "state");
                cJSON *message = cJSON_GetObjectItem(print_stats, "message");

                // "state": "error",
                if (state != NULL)
                {

                  if (strcmp(state->valuestring, "standby") == 0)
                  {
                    clean_plr_data();

                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "page home");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    pthread_mutex_unlock(&G_UartMute);

                    G_webreadfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }

                  if (strcmp(state->valuestring, "cancelled") == 0)
                  {
                    clean_plr_data();
                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "page home");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // Websocket_pthread_client_send(Lo_send);
                    Websocket_pthread_client_send(G_info);

                    pthread_mutex_unlock(&G_UartMute);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    Websocket_pthread_client_send(Lo_send);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    Websocket_pthread_client_send(Lo_send);

                    G_webreadfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }
                  if (strcmp(state->valuestring, "complete") == 0)
                  {
                    clean_plr_data();
                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "page home");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // Websocket_pthread_client_send(Lo_send);
                    Websocket_pthread_client_send(G_info);

                    pthread_mutex_unlock(&G_UartMute);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    Websocket_pthread_client_send(Lo_send);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    Websocket_pthread_client_send(Lo_send);

                    G_webreadfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }
                  if (strcmp(state->valuestring, "error") == 0)
                  {
                    clean_plr_data();
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);
                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "con.y=348", strlen("con.y=348"), 0, TRUE);
                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "but.y=326", strlen("but.y=326"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);

                    // pthread_mutex_lock(&G_UartMute);
                    // memset(Lo_send, 0, 256);
                    // strcat(Lo_send, "page home");
                    // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    // pthread_mutex_unlock(&G_UartMute);

                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // Websocket_pthread_client_send(Lo_send);
                    Websocket_pthread_client_send(G_info);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    Websocket_pthread_client_send(Lo_send);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    Websocket_pthread_client_send(Lo_send);

                    G_webreadfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }
                }
              }

              cJSON *heater_bed = cJSON_GetObjectItem(arr, "heater_bed");
              cJSON *extruder = cJSON_GetObjectItem(arr, "extruder");
              if (heater_bed != NULL && extruder != NULL)
              {

                cJSON *heater_target = cJSON_GetObjectItem(heater_bed, "target");
                cJSON *extruder_target = cJSON_GetObjectItem(extruder, "target");

                if (heater_target != NULL)
                {
                  G_printingdata.heater_target = heater_target->valueint;
                }
                if (extruder_target != NULL)
                {
                  G_printingdata.extruder_target = extruder_target->valueint;
                }

                cJSON *heater_temperature = cJSON_GetObjectItem(heater_bed, "temperature");
                cJSON *extruder_temperature = cJSON_GetObjectItem(extruder, "temperature");

                if (heater_temperature != NULL)
                {
                  G_printingdata.heater_data = heater_temperature->valueint;
                }
                if (extruder_temperature != NULL)
                {
                  G_printingdata.extruder_data = extruder_temperature->valueint;
                }
                Lo_int = (int)((200 - (abs((140 - G_printingdata.extruder_data)) + abs((60 - G_printingdata.heater_data)))) * 0.47);
                if (G_printingdata.levelling_bed_temperature != 0)
                {
                  Lo_int = (int)((200 - (abs((140 - G_printingdata.extruder_data)) + abs((G_printingdata.levelling_bed_temperature - G_printingdata.heater_data)))) * 0.47);
                }

                if (Lo_int < 95) // 防止百分比回退
                {
                  pthread_mutex_lock(&G_UartMute);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "t0.txt=\"%d%%\"", (Lo_int < 0) ? 0 : Lo_int);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);
                }
              }
            }
          }
        }

        if (item != NULL && strcmp(item->valuestring, str_response) == 0)
        {

          cJSON *params = cJSON_GetObjectItem(root, "params");

          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {

              if (strstr(arr->valuestring, "Unable to open file") != NULL || strstr(arr->valuestring, "No trigger on probe after full movement") != NULL || strstr(arr->valuestring, "No trigger on x after full movement") != NULL || strstr(arr->valuestring, "No trigger on y after full movement") != NULL || strstr(arr->valuestring, "No trigger on z after full movement") != NULL || strstr(arr->valuestring, "Probe samples exceed samples_tolerance") != NULL)
              {
                clean_plr_data();
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                Websocket_pthread_client_send(Lo_send);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                Websocket_pthread_client_send(Lo_send);

                G_webreadfd = 1;
                sleep(1);
                clean_plr_data();
              }

              //{"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["B:60.5 /60.0 T0:139.9 /140.0"]}
              if (strstr(arr->valuestring, "B:60") != NULL && strstr(arr->valuestring, "T0:140") != NULL)
              {

                // if (G_Bedmesh == 0)
                // {

                //   memset(Lo_compare, 0, 200);
                //   strcat(Lo_compare, arr->valuestring); // 调平
                //   pthread_mutex_lock(&G_UartMute);
                //   memset(Lo_send, 0, 256);
                //   sprintf(Lo_send, "t0.txt=\"%d%%\"", 98);
                //   Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                //   usleep(10);
                //   Utils_sendstring(G_Uartfd, "vis t0,0", strlen("vis t0,0"), 0, TRUE);
                //   usleep(10);
                //   Utils_sendstring(G_Uartfd, "getready.get_num.val=7", strlen("getready.get_num.val=7"), 0, TRUE);
                //   usleep(10);
                //   Utils_sendstring(G_Uartfd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                //   usleep(10);
                //   memset(Lo_send, 0, 256);
                //   sprintf(Lo_send, "t1.txt=\"%d%%\"", 0);
                //   Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                //   pthread_mutex_unlock(&G_UartMute);

                //   G_webreadfd = 6;
                //   Lo_num = 0; // 调平百分比
                // }
              }
              if (strstr(arr->valuestring, "Cmds_CmdT") != NULL)
              {
                G_RESUME_ing = 0;
                G_PAUSE_order = 0;
              }
              // 暂停判断，进线超时先恢复一次
              //  暂停判断，进线超时先恢复一次
              if (strstr(arr->valuestring, "// +PAUSE:") != NULL)
              {
                G_RESUME = 0;
                printf("触发暂停G_RESUME = 0\n");
                if (strstr(arr->valuestring, "// +PAUSE:10") != NULL)
                {
                  printf("手动暂停\n");
                  G_PAUSE_order = 4;
                  // pthread_mutex_lock(&G_UartMute);
                  // Utils_sendstring(G_Uartfd, "b2.pic=102", strlen("b2.pic=102"), 0, TRUE);
                  // pthread_mutex_unlock(&G_UartMute);

                  if (G_print_pause_states == 1 && G_print_pause < 15)
                  {
                    G_print_pause_states = 0;
                    G_print_pause = 16;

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
                else
                {
                  memset(Lo_pause, 0, 200);
                  snprintf(Lo_pause, 200, "%s", arr->valuestring);
                  printf("Lo_pause : %s\n", Lo_pause);
                  printf("非手动暂停\n");
                  // 进料超时 (strstr(arr->valuestring, "+PAUSE:2") != NULL) ||
                  if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL) || (strstr(arr->valuestring, "// +PAUSE:g") != NULL) || (strstr(arr->valuestring, "// +PAUSE:c") != NULL) || (strstr(arr->valuestring, "// +PAUSE:7") != NULL) || (strstr(arr->valuestring, "// +PAUSE:f") != NULL) || (strstr(arr->valuestring, "// +PAUSE:e") != NULL) || (strstr(arr->valuestring, "// +PAUSE:d") != NULL) || (strstr(arr->valuestring, "// +PAUSE:2") != NULL) || (strstr(arr->valuestring, "// +PAUSE:c") != NULL) || (strstr(arr->valuestring, "// +PAUSE:3") != NULL) || (strstr(arr->valuestring, "// +PAUSE:4") != NULL) || (strstr(arr->valuestring, "// +PAUSE:5") != NULL) || (strstr(arr->valuestring, "// +PAUSE:6") != NULL) || (strstr(arr->valuestring, "// +PAUSE:9") != NULL) || (strstr(arr->valuestring, "// +PAUSE:a") != NULL))
                  {
                    printf("需要恢复的暂停\n");
                    if ((G_PAUSE_order < 4)) //&& G_PAUSE == 0  &&
                    {
                      printf("暂停次数小于4\n");
                      printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);

                      if (G_RESUME_ing == 0)
                      {
                        printf("非恢复中暂停\n");
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);

                        G_PAUSE_order++;
                        if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL))
                        {
                          G_PAUSE_order = 3;
                        }

                        memset(Lo_send, 0, 256);
                        strcat(Lo_send, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                        Websocket_pthread_client_send(Lo_send);
                        G_notresume = 1;
                        G_RESUME_ing = 1;
                      }
                      else
                      {
                        printf("恢复中暂停\n");
                        G_RESUME_pause = 1;
                      }
                      printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                    }
                    else
                    {
                      printf("暂停次数大于4\n");
                      printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                      G_PAUSE_order = 4;
                      Popup_pthread_setdata(1003, 2, arr->valuestring);
                      Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                    }
                  }
                  // else if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL))
                  // {
                  //   printf("非恢复中暂停\n");
                  //   pthread_mutex_lock(&G_UartMute);
                  //   Utils_sendstring(G_Uartfd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                  //   pthread_mutex_unlock(&G_UartMute);

                  //   G_PAUSE_order = 4;

                  //   memset(Lo_send, 0, 256);
                  //   strcat(Lo_send, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                  //   Websocket_pthread_client_send(Lo_send);
                  //   G_notresume = 1;
                  //   G_RESUME_ing = 1;
                  // }
                  else
                  {
                    printf("不需要恢复的暂停\n");
                    G_PAUSE_order = 4;
                    Popup_pthread_setdata(1003, 2, arr->valuestring);
                    Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                  }
                }
              }

              if (strstr(arr->valuestring, "// +RESUME:1,") != NULL) //&& G_PAUSE_order == 4
              {
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                // G_PAUSE = 1; //点击恢复后，有错误只能提示报错
                printf("恢复开始\n");
                G_RESUME = 1;
                G_RESUME_ing = 1;
                if (G_PAUSE_order == 4 && G_notresume != 1) // 不显示恢复弹窗
                {
                  printf("第四次恢复开始\n");
                  // G_PAUSE_order = 1;
                  pthread_mutex_lock(&G_UartMute);
                  Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);
                }
                G_notresume = 0;
              }
              if (strncmp(arr->valuestring, "// +RESUME:0,", 12) == 0) // 不成功
              {
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                // G_PAUSE = 0;
                G_RESUME_ing = 0;
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);

                // if (G_RESUME == 1)
                // {
                //   if (G_PAUSE_order == 4 && G_RESUME_pause != 1)
                //   {
                //     printf("第四次恢复结束\n");
                //     pthread_mutex_lock(&G_UartMute);
                //     Utils_sendstring(G_Uartfd, "page printing", strlen("page printing"), 0, TRUE);
                //     if (G_Picsates == 1)
                //     {
                //       memset(Lo_send, 0, 256);
                //       strcat(Lo_send, "vis exp0,1");
                //       Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                //       usleep(10);
                //     }
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "printing.b2.pic=103", strlen("printing.b2.pic=103"), 0, TRUE);
                //     pthread_mutex_unlock(&G_UartMute);
                //   }
                //   G_PAUSE_order = 0;
                //   G_RESUME = 0;
                // }
                if (G_PAUSE_order < 4) // G_RESUME_pause == 1 &&
                {
                  printf("恢复中暂停且次数小于4\n");

                  pthread_mutex_lock(&G_UartMute);
                  Utils_sendstring(G_Uartfd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);

                  G_PAUSE_order++;

                  memset(Lo_send, 0, 256);
                  strcat(Lo_send, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                  Websocket_pthread_client_send(Lo_send);
                  G_RESUME_ing = 1;
                  G_notresume = 1;
                }
                else
                {
                  printf("不需要恢复的暂停\n");
                  G_PAUSE_order = 4;
                  Popup_pthread_setdata(1003, 2, Lo_pause);
                  Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                }
                G_RESUME_pause = 0;
                // else
                // {
                //   G_RESUME_pause = 0;
                //   printf("不需要恢复的暂停\n");
                //   G_PAUSE_order = 4;
                //   Popup_pthread_setdata(1003, 2, arr->valuestring);
                //   Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                // }
              }
              if (strncmp(arr->valuestring, "// +RESUME:2,", 12) == 0) // 成功
              {
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                // G_PAUSE = 0;
                G_RESUME_ing = 0;
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);

                if (G_RESUME == 1) //&& G_RESUME_pause != 1
                {
                  printf("第四次恢复结束\n");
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
                  Utils_sendstring(G_Uartfd, "printing.b2.pic=103", strlen("printing.b2.pic=103"), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);

                  G_PAUSE_order = 0;
                  G_RESUME = 0;
                }
                // else
                // {
                //   printf("不需要恢复的暂停\n");
                //   G_PAUSE_order = 4;
                //   Popup_pthread_setdata(1003, 2, arr->valuestring);
                //   Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                // }
              }

              if (strstr(arr->valuestring, "B:") != NULL && strstr(arr->valuestring, "T0:") != NULL)
              {
                memset(Lo_send, 0, 256);
                strcat(Lo_send, arr->valuestring); // 调平
                //{"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["B:60.0 /60.0 T0:163.3 /200.0"]}
                for (i = 0; i < strlen(Lo_send); i++)
                {
                  // // ///printf("11111111%d  %d\n", strlen(Lo_send), i);
                  if (Lo_send[i] == '/' && i < (strlen(Lo_send) / 2))
                  {
                    Lo_data[0] = Lo_send[i + 1];
                    Lo_data[1] = Lo_send[i + 2];
                    if (Lo_send[i + 3] != '.')
                    {
                      Lo_data[2] = Lo_send[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data  heater :%s\n", Lo_data);
                    G_printingdata.heater = atoi(Lo_data);
                  }

                  memset(Lo_data, 0, 4);

                  if (Lo_send[i] == '/' && i > (strlen(Lo_send) / 2))
                  {
                    Lo_data[0] = Lo_send[i + 1];
                    Lo_data[1] = Lo_send[i + 2];
                    if (Lo_send[i + 3] != '.')
                    {
                      Lo_data[2] = Lo_send[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data extruder :%s\n", Lo_data);

                    G_printingdata.extruder = atoi(Lo_data);
                  }
                }

                // pthread_mutex_lock(&G_UartMute);
                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "temperature.he.txt=\"%d\"", G_printingdata.heater);
                // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                // pthread_mutex_unlock(&G_UartMute);
                // pthread_mutex_lock(&G_UartMute);
                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "temperature.no.txt=\"%d\"", G_printingdata.extruder);
                // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                // pthread_mutex_unlock(&G_UartMute);

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "temperature.he.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater : (int)(G_printingdata.heater * 1.8 + 32));
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "temperature.no.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder : (int)(G_printingdata.extruder * 1.8 + 32));
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
              }

              if ((strstr(arr->valuestring, "HOMEING_State=1") != NULL)) //(strstr(arr->valuestring, "homing_override_end") != NULL) ||
              {

                if (G_Bedmesh == 1)
                {
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "{\"id\":51207,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"TP_PUT\"}}");
                  Websocket_pthread_client_send(Lo_send);
                  sleep(5);

                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "{\"id\":51507,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G30\"}}");
                  Websocket_pthread_client_send(Lo_send);

                  sleep(5);

                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "{\"id\":51512,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"TP_OUT\"}}");
                  Websocket_pthread_client_send(Lo_send);

                  pthread_mutex_lock(&G_UartMute);

                  // Utils_sendstring(G_Uartfd, "vis t0,0", strlen("vis t0,0"), 0, TRUE);
                  // usleep(10);
                  Utils_sendstring(G_Uartfd, "getready.get_num.val=3", strlen("getready.get_num.val=3"), 0, TRUE);
                  usleep(10);
                  // Utils_sendstring(G_Uartfd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                  // usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "t1.txt=\"%d%%\"", 0);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                  pthread_mutex_unlock(&G_UartMute);
                  G_webreadfd = 5;
                  Lo_num = 0; // 调平百分比
                }
                else
                {

                  pthread_mutex_lock(&G_UartMute);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "t0.txt=\"%d%%\"", 98);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  // Utils_sendstring(G_Uartfd, "vis t0,0", strlen("vis t0,0"), 0, TRUE);
                  // usleep(10);
                  Utils_sendstring(G_Uartfd, "getready.get_num.val=7", strlen("getready.get_num.val=7"), 0, TRUE);
                  usleep(10);
                  // Utils_sendstring(G_Uartfd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                  // usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "t1.txt=\"%d%%\"", 0);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                  pthread_mutex_unlock(&G_UartMute);

                  // 123123
                  if (G_printingdata.win_usb != 0)
                  {
                    Uart_pthread_cmddatasend(WEBSOCKET, 0X00, 0X01, 1);
                  }
                  G_webreadfd = 6;
                  Lo_num = 0; // 调平百分比
                }
              }
            }
          }
        }
      }

      L_levelling_bed_temperature = 60;
      if (G_printingdata.levelling_bed_temperature != 0)
      {
        L_levelling_bed_temperature = G_printingdata.levelling_bed_temperature;
      }
      printf(" L_levelling_bed_temperature = %d\n", L_levelling_bed_temperature);
      printf(" G_printingdata.levelling_bed_temperature = %d\n", G_printingdata.levelling_bed_temperature);
      printf(" G_printingdata.heater_data = %d\n", G_printingdata.heater_data);
      printf(" L_levelling_bed_temperature = %d\n", L_levelling_bed_temperature);
      printf(" G_printingdata.extruder_data = %d\n", G_printingdata.extruder_data);

      if (G_printingdata.extruder_data >= 138 && G_printingdata.extruder_data <= 142 && G_printingdata.heater_data >= (L_levelling_bed_temperature - 2) && G_printingdata.heater_data <= (L_levelling_bed_temperature + 2))
      {
        if (G_printingdata.G_waittime_state == 0)
        {
          G_printingdata.G_waittime_state = 1;
          G_printingdata.G_waittime = 0;
        }
        if (G_webreadfd == 4) // 60G_printingdata.G_waittime >=-》1 延时60秒关闭
        {
          G_webreadfd = 44;

          if (G_Bedmesh == 1)
          {
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "getready.get_num.val=2", strlen("getready.get_num.val=2"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
          }
          else
          {
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "getready.get_num.val=6", strlen("getready.get_num.val=6"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
          }
          sleep(2);
          memset(Lo_send, 0, 256);
          sprintf(Lo_send, "{\"id\":23107,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
          Websocket_pthread_client_send(Lo_send);

          // memset(Lo_send, 0, 256);
          // sprintf(Lo_send, "{\"id\":11504,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_WIPEMOUTH\"}}");
          // Websocket_pthread_client_send(Lo_send);

          sleep(11);
          memset(Lo_send, 0, 256);
          strcat(Lo_send, "{\"id\":86254,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P0 HOMEING_State=1\"}}");
          Websocket_pthread_client_send(Lo_send);
        }
      }
    }

    // 开始打印前的准备，加热前的调平
    if (G_webreadfd == 5 && G_state != -1)
    {
      // printf("--G_webreadfd-- : %d\n", G_webreadfd);
      if (root)
      {

        item = cJSON_GetObjectItem(root, "method");

        if (item != NULL && strcmp(item->valuestring, str_response) == 0)
        {
          // ///printf("notify_gcode_response\n");

          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(root, "params");
          cJSON *arr = cJSON_GetArrayItem(params, 0);

          // ///printf("--arr-- : %s\n", arr->valuestring);
          if (strstr(arr->valuestring, "probe at") != NULL)
          {

            if (strncmp(arr->valuestring, Lo_compare, 22) != 0)
            {
              memset(Lo_compare, 0, 200);
              strcat(Lo_compare, arr->valuestring); // 调平            1111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111111
              if (Lo_num + 3 < 100)
              {
                Lo_num = Lo_num + 3;
              }
              pthread_mutex_lock(&G_UartMute);
              memset(Lo_send, 0, 256);
              sprintf(Lo_send, "t1.txt=\"%d%%\"", Lo_num);
              Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
              pthread_mutex_unlock(&G_UartMute);
            }
          }

          // ///printf("--arr-- : %s\n", arr->valuestring);
          if (strncmp(arr->valuestring, "// Mesh Bed Leveling Complete", 24) == 0)
          {
            memset(Lo_compare, 0, 200);
            strcat(Lo_compare, "// probe at"); // 调平
            pthread_mutex_lock(&G_UartMute);
            // Utils_sendstring(G_Uartfd, "vis t1,0", strlen("vis t1,0"), 0, TRUE);
            // usleep(10);
            Utils_sendstring(G_Uartfd, "getready.get_num.val=4", strlen("getready.get_num.val=4"), 0, TRUE);
            // usleep(10);
            // Utils_sendstring(G_Uartfd, "vis t2,1", strlen("vis t2,1"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            G_webreadfd = 6;

            if (G_printingdata.win_usb != 0)
            {
              // 123123
              Uart_pthread_cmddatasend(WEBSOCKET, 0X00, 0X01, 1);
            }
          }

          if (strstr(arr->valuestring, "Unable to open file") != NULL || strstr(arr->valuestring, "No trigger on probe after full movement") != NULL || strstr(arr->valuestring, "No trigger on x after full movement") != NULL || strstr(arr->valuestring, "No trigger on y after full movement") != NULL || strstr(arr->valuestring, "No trigger on z after full movement") != NULL || strstr(arr->valuestring, "Probe samples exceed samples_tolerance") != NULL)
          {
            clean_plr_data();
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);

            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
            Websocket_pthread_client_send(Lo_send);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
            Websocket_pthread_client_send(Lo_send);

            G_webreadfd = 1;
            sleep(1);
            clean_plr_data();
          }
        }

        if (item != NULL && strcmp(item->valuestring, str_update) == 0)
        {

          // ///printf("notify_status_update\n");
          // ///printf("11111111111111111\n");

          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(root, "params");
          cJSON *arr = cJSON_GetArrayItem(params, 0);

          cJSON *heater_bed = cJSON_GetObjectItem(arr, "heater_bed");
          cJSON *extruder = cJSON_GetObjectItem(arr, "extruder");
          if (heater_bed != NULL && extruder != NULL)
          {
            cJSON *heater_temperature = cJSON_GetObjectItem(heater_bed, "temperature");
            cJSON *extruder_temperature = cJSON_GetObjectItem(extruder, "temperature");
            cJSON *heater_target = cJSON_GetObjectItem(heater_bed, "target");
            cJSON *extruder_target = cJSON_GetObjectItem(extruder, "target");

            if (heater_temperature != NULL)
            {
              G_printingdata.heater_data = heater_temperature->valueint;
            }
            if (extruder_temperature != NULL)
            {
              G_printingdata.extruder_data = extruder_temperature->valueint;
            }

            if (heater_target != NULL)
            {
              G_printingdata.heater_target = heater_target->valueint;
            }
            if (extruder_target != NULL)
            {
              G_printingdata.extruder_target = extruder_target->valueint;
            }
          }

          cJSON *print_stats = cJSON_GetObjectItem(arr, "print_stats");
          if (print_stats != NULL)
          {
            cJSON *state = cJSON_GetObjectItem(print_stats, "state");
            cJSON *message = cJSON_GetObjectItem(print_stats, "message");

            // "state": "error",
            if (state != NULL)
            {

              if (strcmp(state->valuestring, "standby") == 0)
              {
                clean_plr_data();

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "page home");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);

                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                // Websocket_pthread_client_send(Lo_send);

                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                // Websocket_pthread_client_send(Lo_send);
                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                // Websocket_pthread_client_send(Lo_send);

                G_webreadfd = 1;
                sleep(1);
                clean_plr_data();
              }

              if (strcmp(state->valuestring, "error") == 0)
              {

                clean_plr_data();

                // if (message != NULL)
                // {
                //   Popup_pthread_setdata(1002, 1, message->valuestring);
                // }
                // else
                // {
                //   Popup_pthread_setdata(1002, 1, " ");
                // }

                Uart_pthread_cmddatasend(POPUP, 0X01, 0X02, 1);

                G_webreadfd = 1;
                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                // Websocket_pthread_client_send(Lo_send);
                Websocket_pthread_client_send(G_info);
                sleep(1);
                clean_plr_data();
              }

              if (strcmp(state->valuestring, "cancelled") == 0)
              {
                clean_plr_data();

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "page home");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                // Websocket_pthread_client_send(Lo_send);
                Websocket_pthread_client_send(G_info);

                pthread_mutex_unlock(&G_UartMute);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                Websocket_pthread_client_send(Lo_send);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                Websocket_pthread_client_send(Lo_send);

                G_webreadfd = 1;
                sleep(1);
                clean_plr_data();
              }

              if (strcmp(state->valuestring, "complete") == 0)
              {
                clean_plr_data();

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "page home");
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                // Websocket_pthread_client_send(Lo_send);
                Websocket_pthread_client_send(G_info);

                pthread_mutex_unlock(&G_UartMute);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                Websocket_pthread_client_send(Lo_send);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                Websocket_pthread_client_send(Lo_send);

                G_webreadfd = 1;
                sleep(1);
                clean_plr_data();
              }
            }
          }
        }
      }
    }

    // 开始打印前的准备，打印前加热
    if (G_webreadfd == 6 && G_state != -1)
    {
      // printf("--G_webreadfd-- : %d\n", G_webreadfd);
      if (root)
      {
        item = cJSON_GetObjectItem(root, "method");

        if (item != NULL && strcmp(item->valuestring, str_update) == 0)
        {
          // ///printf("notify_status_update\n");
          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(root, "params");

          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {

              cJSON *extruder = cJSON_GetObjectItem(arr, "extruder");
              if (extruder != NULL)
              {
                cJSON *extruder_temperature = cJSON_GetObjectItem(extruder, "temperature");
                if (extruder_temperature != NULL)
                {
                  Lo_int = (int)((65 - abs((210 - extruder_temperature->valuedouble))) * 1.7);
                  if (Lo_int < 92) // 防止百分比回退
                  {

                    if (G_Bedmesh == 0)
                    {

                      pthread_mutex_lock(&G_UartMute);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "t1.txt=\"%d%%\"", (Lo_int < 0) ? 0 : Lo_int);
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    else if (G_Bedmesh == 1)
                    {

                      pthread_mutex_lock(&G_UartMute);
                      memset(Lo_send, 0, 256);
                      sprintf(Lo_send, "t2.txt=\"%d%%\"", (Lo_int < 0) ? 0 : Lo_int);
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                  }
                }
              }
              /*
                  "print_stats": {
                     "total_duration": 262.1149546249999,
                     "print_duration": 67.08110357399983,  //开始打印时间
                     "state": "complete"
                   },

             */
              cJSON *print_stats = cJSON_GetObjectItem(arr, "print_stats");

              if (print_stats != NULL)
              {

                // ///printf("print_stats\n");

                cJSON *print_duration = cJSON_GetObjectItem(print_stats, "print_duration");

                if (print_duration != NULL)
                {
                  // ///printf("print_duration\n");
                  // print_duration->valueint;
                  pthread_mutex_lock(&G_UartMute);

                  // Utils_sendstring(G_Uartfd, "vis t2,0", strlen("vis t2,0"), 0, TRUE);
                  // usleep(10);
                  // Utils_sendstring(G_Uartfd, "getready.p0.pic=90", strlen("getready.p0.pic=90"), 0, TRUE);
                  // usleep(10);

                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.cname.txt=\"%s\"", G_printingdata.Print_name);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printfinish.fname.txt=\"%s\"", G_printingdata.Print_name);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "standby.sname.txt=\"%s\"", G_printingdata.Print_name);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.t1.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_data : G_printingdata.extruder_FahData);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.t2.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater_data : G_printingdata.heater_FahData);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  if (G_printingdata.max_velocity == 0)
                  {
                    G_printingdata.max_velocity = 100;
                  } // 未定义打印速度就是正常100；
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.t3.txt=\"%d\"", G_printingdata.max_velocity);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  // memset(Lo_send, 0, 256);
                  // sprintf(Lo_send, "speed.pr.txt=\"%d\"", G_printingdata.max_velocity);
                  // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  // usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.t4.txt=\"0\"");
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  // memset(Lo_send, 0, 256);
                  // sprintf(Lo_send, "speed.fan.txt=\"0\"");
                  // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  // usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.b2.pic=103");
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                  // usleep(10);
                  // Utils_sendstring(G_Uartfd, "printing.t0.txt=\"0\"", strlen("printing.t0.txt=\"0\""), 0, TRUE);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.num1.pic=%d", 300);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.num2.pic=%d", 300);
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(10);

                  usleep(10);
                  Utils_sendstring(G_Uartfd, "printing.j0.val=0", strlen("printing.j0.val=0"), 0, TRUE);

                  usleep(10);
                  Utils_sendstring(G_Uartfd, "offdet.z_offset.txt=\"0.000\"", strlen("offdet.z_offset.txt=\"0.000\""), 0, TRUE);
                  G_printingdata.z_offset = 0.000;

                  usleep(10);
                  Utils_sendstring(G_Uartfd, "page printing", strlen("page printing"), 0, TRUE);

                  if (G_Picsates == 1)
                  {
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "vis exp0,1");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                  }

                  pthread_mutex_unlock(&G_UartMute);

                  G_webreadfd = 3;
                }

                cJSON *state = cJSON_GetObjectItem(print_stats, "state");

                if (state != NULL)
                {

                  if (strcmp(state->valuestring, "standby") == 0)
                  {
                    clean_plr_data();

                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "page home");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    pthread_mutex_unlock(&G_UartMute);

                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // Websocket_pthread_client_send(Lo_send);

                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    // Websocket_pthread_client_send(Lo_send);
                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    // Websocket_pthread_client_send(Lo_send);

                    G_webreadfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }

                  if (strcmp(state->valuestring, "cancelled") == 0)
                  {
                    clean_plr_data();
                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "page home");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);

                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // Websocket_pthread_client_send(Lo_send);
                    Websocket_pthread_client_send(G_info);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    Websocket_pthread_client_send(Lo_send);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    Websocket_pthread_client_send(Lo_send);

                    G_webreadfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }
                  if (strcmp(state->valuestring, "complete") == 0)
                  {
                    clean_plr_data();
                    pthread_mutex_lock(&G_UartMute);
                    memset(Lo_send, 0, 256);
                    strcat(Lo_send, "page home");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // Websocket_pthread_client_send(Lo_send);
                    Websocket_pthread_client_send(G_info);

                    pthread_mutex_unlock(&G_UartMute);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    Websocket_pthread_client_send(Lo_send);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    Websocket_pthread_client_send(Lo_send);

                    G_webreadfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }

                  if (strcmp(state->valuestring, "error") == 0)
                  {
                    clean_plr_data();
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);
                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "con.y=348", strlen("con.y=348"), 0, TRUE);
                    // usleep(10);
                    // Utils_sendstring(G_Uartfd, "but.y=326", strlen("but.y=326"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);

                    // pthread_mutex_lock(&G_UartMute);
                    // memset(Lo_send, 0, 256);
                    // strcat(Lo_send, "page home");
                    // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    // pthread_mutex_unlock(&G_UartMute);

                    // memset(Lo_send, 0, 256);
                    // sprintf(Lo_send, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // Websocket_pthread_client_send(Lo_send);
                    Websocket_pthread_client_send(G_info);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    Websocket_pthread_client_send(Lo_send);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    Websocket_pthread_client_send(Lo_send);

                    G_webreadfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }
                }
              }
            }
          }
        }

        // {"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["// Unknown command:\"P\""]}
        if (item != NULL && strcmp(item->valuestring, str_response) == 0)
        {
          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(root, "params");

          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {
              if (strstr(arr->valuestring, "Unable to open file") != NULL || strstr(arr->valuestring, "No trigger on probe after full movement") != NULL || strstr(arr->valuestring, "No trigger on x after full movement") != NULL || strstr(arr->valuestring, "No trigger on y after full movement") != NULL || strstr(arr->valuestring, "No trigger on z after full movement") != NULL || strstr(arr->valuestring, "Probe samples exceed samples_tolerance") != NULL)
              {
                clean_plr_data();
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                Websocket_pthread_client_send(Lo_send);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                Websocket_pthread_client_send(Lo_send);

                G_webreadfd = 1;
                sleep(1);
                clean_plr_data();
              }

              if (strstr(arr->valuestring, "Cmds_CmdT") != NULL)
              {
                G_RESUME_ing = 0;
                G_PAUSE_order = 0;
              }

              // 暂停判断，进线超时先恢复一次
              //  暂停判断，进线超时先恢复一次
              if (strstr(arr->valuestring, "// +PAUSE:") != NULL)
              {
                G_RESUME = 0;
                printf("触发暂停G_RESUME = 0\n");
                if (strstr(arr->valuestring, "// +PAUSE:10") != NULL)
                {
                  printf("手动暂停\n");
                  G_PAUSE_order = 4;
                  // pthread_mutex_lock(&G_UartMute);
                  // Utils_sendstring(G_Uartfd, "b2.pic=102", strlen("b2.pic=102"), 0, TRUE);
                  // pthread_mutex_unlock(&G_UartMute);

                  if (G_print_pause_states == 1 && G_print_pause < 15)
                  {
                    G_print_pause_states = 0;
                    G_print_pause = 16;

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
                else
                {
                  memset(Lo_pause, 0, 200);
                  snprintf(Lo_pause, 200, "%s", arr->valuestring);
                  printf("Lo_pause : %s\n", Lo_pause);
                  printf("非手动暂停\n");
                  // 进料超时 (strstr(arr->valuestring, "+PAUSE:2") != NULL) ||
                  if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL) || (strstr(arr->valuestring, "// +PAUSE:g") != NULL) || (strstr(arr->valuestring, "// +PAUSE:c") != NULL) || (strstr(arr->valuestring, "// +PAUSE:7") != NULL) || (strstr(arr->valuestring, "// +PAUSE:f") != NULL) || (strstr(arr->valuestring, "// +PAUSE:e") != NULL) || (strstr(arr->valuestring, "// +PAUSE:d") != NULL) || (strstr(arr->valuestring, "// +PAUSE:2") != NULL) || (strstr(arr->valuestring, "// +PAUSE:c") != NULL) || (strstr(arr->valuestring, "// +PAUSE:3") != NULL) || (strstr(arr->valuestring, "// +PAUSE:4") != NULL) || (strstr(arr->valuestring, "// +PAUSE:5") != NULL) || (strstr(arr->valuestring, "// +PAUSE:6") != NULL) || (strstr(arr->valuestring, "// +PAUSE:9") != NULL) || (strstr(arr->valuestring, "// +PAUSE:a") != NULL))
                  {
                    printf("需要恢复的暂停\n");
                    if ((G_PAUSE_order < 4)) //&& G_PAUSE == 0  &&
                    {
                      printf("暂停次数小于4\n");
                      printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);

                      if (G_RESUME_ing == 0)
                      {
                        printf("非恢复中暂停\n");
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);

                        G_PAUSE_order++;
                        if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL))
                        {
                          G_PAUSE_order = 3;
                        }

                        memset(Lo_send, 0, 256);
                        strcat(Lo_send, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                        Websocket_pthread_client_send(Lo_send);
                        G_notresume = 1;
                        G_RESUME_ing = 1;
                      }
                      else
                      {
                        printf("恢复中暂停\n");
                        G_RESUME_pause = 1;
                      }
                      printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                    }
                    else
                    {
                      printf("暂停次数大于4\n");
                      printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                      G_PAUSE_order = 4;
                      Popup_pthread_setdata(1003, 2, arr->valuestring);
                      Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                    }
                  }
                  // else if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL))
                  // {
                  //   printf("非恢复中暂停\n");
                  //   pthread_mutex_lock(&G_UartMute);
                  //   Utils_sendstring(G_Uartfd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                  //   pthread_mutex_unlock(&G_UartMute);

                  //   G_PAUSE_order = 4;

                  //   memset(Lo_send, 0, 256);
                  //   strcat(Lo_send, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                  //   Websocket_pthread_client_send(Lo_send);
                  //   G_notresume = 1;
                  //   G_RESUME_ing = 1;
                  // }
                  else
                  {
                    printf("不需要恢复的暂停\n");
                    G_PAUSE_order = 4;
                    Popup_pthread_setdata(1003, 2, arr->valuestring);
                    Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                  }
                }
              }

              if (strstr(arr->valuestring, "// +RESUME:1,") != NULL) //&& G_PAUSE_order == 4
              {
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                // G_PAUSE = 1; //点击恢复后，有错误只能提示报错
                printf("恢复开始\n");
                G_RESUME = 1;
                G_RESUME_ing = 1;
                if (G_PAUSE_order == 4 && G_notresume != 1) // 不显示恢复弹窗
                {
                  printf("第四次恢复开始\n");
                  // G_PAUSE_order = 1;
                  pthread_mutex_lock(&G_UartMute);
                  Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);
                }
                G_notresume = 0;
              }
              if (strncmp(arr->valuestring, "// +RESUME:0,", 12) == 0) // 不成功
              {
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                // G_PAUSE = 0;
                G_RESUME_ing = 0;
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);

                // if (G_RESUME == 1)
                // {
                //   if (G_PAUSE_order == 4 && G_RESUME_pause != 1)
                //   {
                //     printf("第四次恢复结束\n");
                //     pthread_mutex_lock(&G_UartMute);
                //     Utils_sendstring(G_Uartfd, "page printing", strlen("page printing"), 0, TRUE);
                //     if (G_Picsates == 1)
                //     {
                //       memset(Lo_send, 0, 256);
                //       strcat(Lo_send, "vis exp0,1");
                //       Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                //       usleep(10);
                //     }
                //     usleep(10);
                //     Utils_sendstring(G_Uartfd, "printing.b2.pic=103", strlen("printing.b2.pic=103"), 0, TRUE);
                //     pthread_mutex_unlock(&G_UartMute);
                //   }
                //   G_PAUSE_order = 0;
                //   G_RESUME = 0;
                // }
                if (G_PAUSE_order < 4) // G_RESUME_pause == 1 &&
                {
                  printf("恢复中暂停且次数小于4\n");

                  pthread_mutex_lock(&G_UartMute);
                  Utils_sendstring(G_Uartfd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);

                  G_PAUSE_order++;

                  memset(Lo_send, 0, 256);
                  strcat(Lo_send, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                  Websocket_pthread_client_send(Lo_send);
                  G_RESUME_ing = 1;
                  G_notresume = 1;
                }
                else
                {
                  printf("不需要恢复的暂停\n");
                  G_PAUSE_order = 4;
                  Popup_pthread_setdata(1003, 2, Lo_pause);
                  Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                }
                G_RESUME_pause = 0;
                // else
                // {
                //   G_RESUME_pause = 0;
                //   printf("不需要恢复的暂停\n");
                //   G_PAUSE_order = 4;
                //   Popup_pthread_setdata(1003, 2, arr->valuestring);
                //   Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                // }
              }
              if (strncmp(arr->valuestring, "// +RESUME:2,", 12) == 0) // 成功
              {
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                // G_PAUSE = 0;
                G_RESUME_ing = 0;
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);

                if (G_RESUME == 1) //&& G_RESUME_pause != 1
                {
                  printf("第四次恢复结束\n");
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
                  Utils_sendstring(G_Uartfd, "printing.b2.pic=103", strlen("printing.b2.pic=103"), 0, TRUE);
                  pthread_mutex_unlock(&G_UartMute);

                  G_PAUSE_order = 0;
                  G_RESUME = 0;
                }
                // else
                // {
                //   printf("不需要恢复的暂停\n");
                //   G_PAUSE_order = 4;
                //   Popup_pthread_setdata(1003, 2, arr->valuestring);
                //   Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
                // }
              }

              if (strstr(arr->valuestring, "B:") != NULL && strstr(arr->valuestring, "T0:") != NULL)
              {
                memset(Lo_send, 0, 256);
                strcat(Lo_send, arr->valuestring); // 调平
                //{"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["B:60.0 /60.0 T0:163.3 /200.0"]}
                for (i = 0; i < strlen(Lo_send); i++)
                {
                  // // ///printf("11111111%d  %d\n", strlen(Lo_send), i);
                  if (Lo_send[i] == '/' && i < (strlen(Lo_send) / 2))
                  {
                    Lo_data[0] = Lo_send[i + 1];
                    Lo_data[1] = Lo_send[i + 2];
                    if (Lo_send[i + 3] != '.')
                    {
                      Lo_data[2] = Lo_send[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data  heater :%s\n", Lo_data);
                    G_printingdata.heater = atoi(Lo_data);
                  }

                  memset(Lo_data, 0, 4);

                  if (Lo_send[i] == '/' && i > (strlen(Lo_send) / 2))
                  {
                    Lo_data[0] = Lo_send[i + 1];
                    Lo_data[1] = Lo_send[i + 2];
                    if (Lo_send[i + 3] != '.')
                    {
                      Lo_data[2] = Lo_send[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data extruder :%s\n", Lo_data);

                    G_printingdata.extruder = atoi(Lo_data);
                  }
                }

                // pthread_mutex_lock(&G_UartMute);
                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "temperature.he.txt=\"%d\"", G_printingdata.heater);
                // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                // pthread_mutex_unlock(&G_UartMute);
                // pthread_mutex_lock(&G_UartMute);
                // memset(Lo_send, 0, 256);
                // sprintf(Lo_send, "temperature.no.txt=\"%d\"", G_printingdata.extruder);
                // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                // pthread_mutex_unlock(&G_UartMute);

                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "temperature.he.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater : (int)(G_printingdata.heater * 1.8 + 32));
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
                pthread_mutex_lock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "temperature.no.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder : (int)(G_printingdata.extruder * 1.8 + 32));
                Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
              }
            }
          }
        }
      }
    }

    if (G_webreadfd == 7)
    {
      if (root)
      {

        item = cJSON_GetObjectItem(root, "method");

        if (G_printingdata.extruder_data >= 140 && G_printingdata.heater_data > 50 && G_First_calibrationNum == 2) //&& G_printingdata.extruder_data <= 142&& G_printingdata.extruder_data_sta == 1
        {

          sleep(2);
          G_First_calibrationNum = 3;
          pthread_mutex_lock(&G_UartMute);
          Utils_sendstring(G_Uartfd, "NO_num.val=3", strlen("NO_num.val=3"), 0, TRUE);
          pthread_mutex_unlock(&G_UartMute);
          usleep(1000);

          memset(Lo_send, 0, 256);
          strcat(Lo_send, "{\"id\":87245,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SHAPER_CALIBRATE\"}}");
          Websocket_pthread_client_send(Lo_send);

          sleep(12);

          memset(Lo_send, 0, 256);
          strcat(Lo_send, "{\"id\":57854,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SHAPER_END\"}}");
          Websocket_pthread_client_send(Lo_send);
        }

        if (G_printingdata.extruder_data >= 140 && G_printingdata.extruder_data <= 160 && G_First_calibrationNum == 4)
        {
          G_First_calibrationNum = 5;
          pthread_mutex_lock(&G_UartMute);
          Utils_sendstring(G_Uartfd, "NO_num.val=4", strlen("NO_num.val=4"), 0, TRUE);
          pthread_mutex_unlock(&G_UartMute);
          memset(Lo_send, 0, 256);
          strcat(Lo_send, "{\"id\":81413,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
          Websocket_pthread_client_send(Lo_send);
          sleep(10);
          usleep(10);
          memset(Lo_send, 0, 256);
          strcat(Lo_send, "{\"id\":82213,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S0\"}}");
          Websocket_pthread_client_send(Lo_send);
          usleep(1000);
          memset(Lo_send, 0, 256);
          strcat(Lo_send, "{\"id\":54564,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_WIPEMOUTH\"}}");
          Websocket_pthread_client_send(Lo_send);
          usleep(1000);
          memset(Lo_send, 0, 256);
          strcat(Lo_send, "{\"id\":15434,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR\"}}");
          Websocket_pthread_client_send(Lo_send);
          usleep(1000);
          memset(Lo_send, 0, 256);
          strcat(Lo_send, "{\"id\":76675,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CALIBRATE PROFILE=phrozen\"}}");
          Websocket_pthread_client_send(Lo_send);
          sleep(5);
          memset(Lo_send, 0, 256);
          strcat(Lo_send, "{\"id\":50862,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_PROBE_END\"}}");
          Websocket_pthread_client_send(Lo_send);
        }

        if (item != NULL && strcmp(item->valuestring, str_update) == 0)
        {

          cJSON *params = cJSON_GetObjectItem(root, "params");

          if (params != NULL)
          {

            cJSON *arr = cJSON_GetArrayItem(params, 0);

            if (arr != NULL)
            {

              cJSON *extruder = cJSON_GetObjectItem(arr, "extruder");

              if (extruder != NULL)
              {

                cJSON *extruder_temperature = cJSON_GetObjectItem(extruder, "temperature");
                cJSON *extruder_target = cJSON_GetObjectItem(extruder, "target");

                if (extruder_target != NULL)
                {
                  if (extruder_target->valueint == 140 && G_First_calibrationNum == 1)
                  {
                    G_First_calibrationNum = 2;
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "NO_num.val=2", strlen("NO_num.val=2"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                  }
                }
              }
            }
          }
        }

        if (item != NULL && strcmp(item->valuestring, str_response) == 0)
        {
          // ///printf("notify_gcode_response\n");

          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(root, "params");
          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {
              if (strstr(arr->valuestring, "B:") != NULL && strstr(arr->valuestring, "T0:") != NULL && G_First_calibrationNum == 1) //
              {
                /// ///printf("--G_First_calibrationNum-- : %d\n", G_First_calibrationNum);
                G_First_calibrationNum = 2;
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "NO_num.val=2", strlen("NO_num.val=2"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);
              }
              // PID parameters: pid_Kp=30.183 pid_Ki=3.658 pid_Kd=62.253
              // 第一次开机做完热敏校准后做这个
              if (strstr(arr->valuestring, "SHAPER_END") != NULL && G_First_calibrationNum == 3)
              {
                G_First_calibrationNum = 4;

                usleep(1000);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":53221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
                Websocket_pthread_client_send(Lo_send);
                usleep(1000);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":12254,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
                Websocket_pthread_client_send(Lo_send);
              }
              // Probe samples exceed samples_tolerance调频报错
              if (strstr(arr->valuestring, "Probe samples exceed samples_tolerance") != NULL)
              {
                Popup_pthread_setdata(1002, 1, "Probe samples exceed samples_tolerance!");

                Uart_pthread_cmddatasend(POPUP, 0X01, 0X05, 1);
              }

              if (strstr(arr->valuestring, "BED_PROBE_END") != NULL)
              {
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "{\"id\":86373,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SAVE_CONFIG\"}}");
                Websocket_pthread_client_send(Lo_send);

                sleep(10);
                G_First_calibrationNum = 5;
                sleep(8); // 5
                G_state = -2;

                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "NO_num.val=5", strlen("NO_num.val=5"), 0, TRUE);
                pthread_mutex_unlock(&G_UartMute);

                // memset(Lo_send, 0, 256);
                // strcat(Lo_send, "{\"id\":65646,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
                // Websocket_pthread_client_send(Lo_send);
              }
            }
          }
        }

        cJSON *id = cJSON_GetObjectItem(root, "id");
        // 处理个别id
        if (id != NULL)
        {
          if ((id->valueint == 65667) && G_First_calibrationNum == 5)
          {
            // ///printf("----------%d\n", id->valueint);
            cJSON *result = cJSON_GetObjectItem(root, "result");
            if (result != NULL)
            {
              cJSON *klippy_state = cJSON_GetObjectItem(result, "klippy_state");
              //{"jsonrpc": "2.0", "result": {"klippy_connected": true, "klippy_state": "ready",
              if (klippy_state != NULL)
              {
                if (strcmp(klippy_state->valuestring, "ready") == 0)
                {

                  Websocket_pthread_client_send(G_info);

                  sleep(5);

                  if (G_printingdata.print_test == 0)
                  {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                    G_state = 0;
                    G_webreadfd = 1;
                  }
                  if (G_printingdata.print_test == 1)
                  {
                    G_printingdata.print_test = 0;

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":60415,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_PROFILE LOAD=\\\"phrozen\\\"\"}}");
                    Websocket_pthread_client_send(Lo_send);

                    sleep(3);
                    G_First_print = 1;

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":72626,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"FDM_TEST.gcode\"}}");
                    Websocket_pthread_client_send(Lo_send);

                    memset(G_printingdata.Print_name, 0, 128);
                    sprintf(G_printingdata.Print_name, "%s", "FDM_TEST.gcode");

                    sleep(1);

                    pthread_mutex_lock(&G_UartMute);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.cname.txt=\"%s\"", G_printingdata.Print_name);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printfinish.fname.txt=\"%s\"", G_printingdata.Print_name);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.t1.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_data : G_printingdata.extruder_FahData);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.t2.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater_data : G_printingdata.heater_FahData);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    if (G_printingdata.max_velocity == 0)
                    {
                      G_printingdata.max_velocity = 100;
                    }
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.t3.txt=\"%d\"", G_printingdata.max_velocity);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.t4.txt=\"0\"");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.b2.pic=103");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.num1.pic=%d", 300);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.num2.pic=%d", 300);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);

                    usleep(10);
                    Utils_sendstring(G_Uartfd, "printing.j0.val=0", strlen("printing.j0.val=0"), 0, TRUE);

                    usleep(10);
                    Utils_sendstring(G_Uartfd, "page printing", strlen("page printing"), 0, TRUE);

                    usleep(10);
                    Utils_sendstring(G_Uartfd, "offdet.z_offset.txt=\"0.000\"", strlen("offdet.z_offset.txt=\"0.000\""), 0, TRUE);
                    G_printingdata.z_offset = 0.000;

                    // // 图片
                    G_Picsend = 1;
                    sleep(2);

#if MAIN_VERSION == MKS_VERSION
                    if (Utils_pic_send("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.jpg") == 1)
                    {
                      G_Picsates = 1;
                    }
                    else
                    {
                      G_Picsates = 0;
                    }
#else
                    if (Utils_pic_send("/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.jpg") == 1)
                    {
                      G_Picsates = 1;
                    }
                    else
                    {
                      G_Picsates = 0;
                    }
#endif

                    G_Picsend = 0;
                    if (G_Picsates == 1)
                    {
                      memset(Lo_send, 0, 256);
                      strcat(Lo_send, "vis exp0,1");
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                      usleep(10);
                    }

                    pthread_mutex_unlock(&G_UartMute);

                    G_state = 0;
                    G_webreadfd = 3;
                  }
                  if (G_printingdata.print_test == 2)
                  {
                    G_printingdata.print_test = 0;

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":60415,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_PROFILE LOAD=\\\"phrozen\\\"\"}}");
                    Websocket_pthread_client_send(Lo_send);

                    // // 图片
                    // G_Picsend = 1;
                    // sleep(2);
                    // if (Utils_pic_send("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.jpg") == 1)
                    // {
                    //   G_Picsates = 1;
                    // }
                    // else
                    // {
                    //   G_Picsates = 0;
                    // }

                    // G_Picsend = 0;

                    sleep(3);
                    G_First_print = 1;

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":72626,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"FDM_TEST.gcode\"}}");
                    Websocket_pthread_client_send(Lo_send);

                    memset(G_printingdata.Print_name, 0, 128);
                    sprintf(G_printingdata.Print_name, "%s", "FDM_TEST.gcode");

                    sleep(1);

                    pthread_mutex_lock(&G_UartMute);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.cname.txt=\"%s\"", G_printingdata.Print_name);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printfinish.fname.txt=\"%s\"", G_printingdata.Print_name);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.t1.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_data : G_printingdata.extruder_FahData);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.t2.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater_data : G_printingdata.heater_FahData);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    if (G_printingdata.max_velocity == 0)
                    {
                      G_printingdata.max_velocity = 100;
                    }
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.t3.txt=\"%d\"", G_printingdata.max_velocity);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.t4.txt=\"0\"");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.b2.pic=103");
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.num1.pic=%d", 300);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "printing.num2.pic=%d", 300);
                    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                    usleep(10);

                    usleep(10);
                    Utils_sendstring(G_Uartfd, "printing.j0.val=0", strlen("printing.j0.val=0"), 0, TRUE);

                    usleep(10);
                    Utils_sendstring(G_Uartfd, "page printing", strlen("page printing"), 0, TRUE);

                    usleep(10);
                    Utils_sendstring(G_Uartfd, "offdet.z_offset.txt=\"0.000\"", strlen("offdet.z_offset.txt=\"0.000\""), 0, TRUE);
                    G_printingdata.z_offset = 0.000;

                    G_Picsend = 1;
                    sleep(2);

#if MAIN_VERSION == MKS_VERSION
                    if (Utils_pic_send("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.jpg") == 1)
                    {
                      G_Picsates = 1;
                    }
                    else
                    {
                      G_Picsates = 0;
                    }
#else
                    if (Utils_pic_send("/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.jpg") == 1)
                    {
                      G_Picsates = 1;
                    }
                    else
                    {
                      G_Picsates = 0;
                    }
#endif

                    G_Picsend = 0;

                    if (G_Picsates == 1)
                    {
                      memset(Lo_send, 0, 256);
                      strcat(Lo_send, "vis exp0,1");
                      Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                      usleep(10);
                    }

                    pthread_mutex_unlock(&G_UartMute);

                    G_state = 0;
                    G_webreadfd = 3;
                  }
                }
                else
                {

                  // memset(Lo_send, 0, 256);
                  // strcat(Lo_send, "{\"id\":65645,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
                  // Websocket_pthread_client_send(Lo_send);
                  // memset(Lo_send, 0, 256);
                  // strcat(Lo_send, "{\"id\":65646,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
                  // Websocket_pthread_client_send(Lo_send);
                  memset(Lo_send, 0, 256);
                  strcat(Lo_send, "{\"id\":62127,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
                  Websocket_pthread_client_send(Lo_send);
                  sleep(15);
                  // usleep(10);
                  // memset(Lo_send, 0, 256);
                  // strcat(Lo_send, "{\"id\":23571,\"method\":\"printer.restart\",\"jsonrpc\":\"2.0\"}");
                  // Websocket_pthread_client_send(Lo_send);
                  // usleep(10);
                  // memset(Lo_send, 0, 256);
                  // strcat(Lo_send, "{\"id\":65777,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
                  // Websocket_pthread_client_send(Lo_send);
                  // usleep(10);
                  // memset(Lo_send, 0, 256);
                  // strcat(Lo_send, "{\"id\":65888,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
                  // Websocket_pthread_client_send(Lo_send);
                  G_state = -2;
                }
              }
            }
          }
        }
      }
    }

    if (G_webreadfd == 9)
    {
      // ///printf("--G_webreadfd-- : %d\n", G_webreadfd);

      if (root)
      {

        item = cJSON_GetObjectItem(root, "method");

        if (G_calibration == 3)
        {
          pthread_mutex_lock(&G_UartMute);
          memset(Lo_send, 0, 256);
          sprintf(Lo_send, "auto.temp_data.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_data : (int)(G_printingdata.extruder_data * 1.8 + 32));
          Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
          pthread_mutex_unlock(&G_UartMute);
        }

        if (G_calibration == 5)
        {
          pthread_mutex_lock(&G_UartMute);
          memset(Lo_send, 0, 256);
          sprintf(Lo_send, "auto.temp_data.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater_data : (int)(G_printingdata.heater_data * 1.8 + 32));
          Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
          pthread_mutex_unlock(&G_UartMute);
        }

        if (G_calibration == 4)
        {
          pthread_mutex_lock(&G_UartMute);
          memset(Lo_send, 0, 256);
          sprintf(Lo_send, "auto.t1.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.heater_data : (int)(G_printingdata.heater_data * 1.8 + 32));
          Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

          memset(Lo_send, 0, 256);
          sprintf(Lo_send, "auto.t0.txt=\"%d\"", (G_tempunit == 0) ? G_printingdata.extruder_data : (int)(G_printingdata.extruder_data * 1.8 + 32));
          Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
          usleep(10);

          pthread_mutex_unlock(&G_UartMute);

          // if (item != NULL && strcmp(item->valuestring, str_update) == 0)
          // {
          //   // ///printf("notify_status_update\n");
          //   // notify_status_update
          //   // ///printf("--method-- : %s\n", item->valuestring);
          //   cJSON *params = cJSON_GetObjectItem(root, "params");

          //   if (params != NULL)
          //   {
          //     cJSON *arr = cJSON_GetArrayItem(params, 0);
          //     if (arr != NULL)
          //     {

          //       cJSON *heater_bed = cJSON_GetObjectItem(arr, "heater_bed");
          //       cJSON *extruder = cJSON_GetObjectItem(arr, "extruder");

          //       if (heater_bed != NULL)
          //       {
          //         // ///printf("heater_temperature\n");

          //         cJSON *heater_temperature = cJSON_GetObjectItem(heater_bed, "temperature");

          //         if (heater_temperature != NULL)
          //         {
          //           // heater_temperature->valueint;
          //           if ((G_printingdata.heater_data < ((int)heater_temperature->valueint)) || (G_printingdata.heater_data > ((int)heater_temperature->valueint)))
          //           {
          //             // ///printf("111111111\n");
          //             pthread_mutex_lock(&G_UartMute);
          //             memset(Lo_send, 0, 256);
          //             sprintf(Lo_send, "auto.t1.txt=\"%d\"", heater_temperature->valueint);
          //             Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

          //             pthread_mutex_unlock(&G_UartMute);

          //             G_printingdata.heater_data = heater_temperature->valueint;
          //           }
          //         }
          //       }

          //       if (extruder != NULL)
          //       {

          //         // ///printf("extruder_temperature\n");

          //         cJSON *extruder_temperature = cJSON_GetObjectItem(extruder, "temperature");

          //         if (extruder_temperature != NULL)
          //         {
          //           // extruder_temperature->valueint;

          //           if ((G_printingdata.extruder_data < ((int)extruder_temperature->valueint)) || (G_printingdata.extruder_data > ((int)extruder_temperature->valueint)))
          //           {

          //             pthread_mutex_lock(&G_UartMute);

          //             memset(Lo_send, 0, 256);
          //             sprintf(Lo_send, "auto.t0.txt=\"%d\"", extruder_temperature->valueint);
          //             Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
          //             usleep(10);

          //             pthread_mutex_unlock(&G_UartMute);

          //             G_printingdata.extruder_data = extruder_temperature->valueint;
          //           }
          //         }
          //       }
          //     }
          //   }
          // }
        }

        if (item != NULL && strcmp(item->valuestring, str_response) == 0)
        {
          cJSON *params = cJSON_GetObjectItem(root, "params");
          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {
              // Probe samples exceed samples_tolerance调频报错
              if (strstr(arr->valuestring, "Probe samples exceed samples_tolerance") != NULL)
              {
                Popup_pthread_setdata(1002, 1, "Probe samples exceed samples_tolerance!");
                Uart_pthread_cmddatasend(POPUP, 0X01, 0X05, 1);
              }

              if (strncmp(arr->valuestring, "// Klipper state: Disconnect", 24) == 0)
              {
                sleep(15);
                G_state = -2;
              }
            }
          }
        }

        cJSON *id = cJSON_GetObjectItem(root, "id");
        // ///printf("1111111111111111111\n");
        // 处理个别id
        if (id != NULL)
        {
          // ///printf("1111111111111111111%d\n", id->valueint);
          if (id->valueint == 65667 || id->valueint == 65668)
          {
            // ///printf("----------%d\n", id->valueint);
            cJSON *result = cJSON_GetObjectItem(root, "result");
            if (result != NULL)
            {
              cJSON *klippy_state = cJSON_GetObjectItem(result, "klippy_state");
              //{"jsonrpc": "2.0", "result": {"klippy_connected": true, "klippy_state": "ready",
              if (klippy_state != NULL)
              {
                if (strcmp(klippy_state->valuestring, "ready") == 0)
                {
                  Websocket_pthread_client_send(G_info);

                  if (G_calibration == 5)
                  {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "her_data.val=1", strlen("her_data.val=1"), 0, TRUE);
                    usleep(10);
                    Utils_sendstring(G_Uartfd, "page herdware", strlen("page herdware"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&G_UartMute);
                    if (G_herdware_data.state == 0)
                    {
                      pthread_mutex_lock(&G_UartMute);
                      Utils_sendstring(G_Uartfd, "vis bed_pic,1", strlen("vis bed_pic,1"), 0, TRUE);
                      pthread_mutex_unlock(&G_UartMute);
                    }
                    G_herdware_data.state = 0;
                  }
                  else
                  {
                    pthread_mutex_lock(&G_UartMute);
                    Utils_sendstring(G_Uartfd, "her_data.val=0", strlen("her_data.val=0"), 0, TRUE);
                    usleep(50);
                    Utils_sendstring(G_Uartfd, "page herdware", strlen("page herdware"), 0, TRUE);
                    pthread_mutex_unlock(&G_UartMute);
                    if (G_herdware_data.state == 0)
                    {

                      if (G_calibration == 1 || G_calibration == 4)
                      {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "vis auto_pic,1", strlen("vis auto_pic,1"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                      }
                      if (G_calibration == 2)
                      {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "vis res_pic,1", strlen("vis res_pic,1"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                      }
                      if (G_calibration == 3)
                      {
                        pthread_mutex_lock(&G_UartMute);
                        Utils_sendstring(G_Uartfd, "vis tem_pic,1", strlen("vis tem_pic,1"), 0, TRUE);
                        pthread_mutex_unlock(&G_UartMute);
                      }
                    }
                    G_herdware_data.state = 0;

                    // if (G_calibration == 1 || G_calibration == 4)
                    // {
                    //   G_herdware_data.Auto = 1;
                    // }
                    // if (G_calibration == 2)
                    // {
                    //   G_herdware_data.Reson = 1;
                    // }
                    // if (G_calibration == 3)
                    // {
                    //   G_herdware_data.Temp = 1;
                    // }

                    // if (G_herdware_data.Auto == 1)
                    // {
                    //   Utils_sendstring(G_Uartfd, "vis auto_pic,1", strlen("vis auto_pic,1"), 0, TRUE);
                    // }
                    // if (G_herdware_data.Reson == 1)
                    // {
                    //   Utils_sendstring(G_Uartfd, "vis res_pic,1", strlen("vis res_pic,1"), 0, TRUE);
                    // }
                    // if (G_herdware_data.Temp == 1)
                    // {
                    //   Utils_sendstring(G_Uartfd, "vis tem_pic,1", strlen("vis tem_pic,1"), 0, TRUE);
                    // }
                  }

                  G_state = 0;
                  G_webreadfd = 1;
                  // G_Vibrate = 0;
                }
                else
                {
                  memset(Lo_send, 0, 256);
                  strcat(Lo_send, "{\"id\":62527,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
                  Websocket_pthread_client_send(Lo_send);
                  sleep(15); // 15

                  G_state = -2;
                }
              }
            }
          }
        }
      }
    }

    if (root)
    {

      item = cJSON_GetObjectItem(root, "method");
      if (item != NULL && strcmp(item->valuestring, str_update) == 0)
      {
        cJSON *params = cJSON_GetObjectItem(root, "params");

        if (params != NULL)
        {
          cJSON *arr = cJSON_GetArrayItem(params, 0);
          if (arr != NULL)
          {
            cJSON *gcode_move = cJSON_GetObjectItem(arr, "gcode_move");

            if (gcode_move != NULL)
            {

              cJSON *absolute_extrude = cJSON_GetObjectItem(gcode_move, "absolute_extrude");
              if (absolute_extrude != NULL)
              {
                G_printingdata.absolute_e = (bool)absolute_extrude->valueint;
              }

              cJSON *gcode_position = cJSON_GetObjectItem(gcode_move, "gcode_position");
              if (gcode_position != NULL)
              {
                cJSON *x_position = cJSON_GetArrayItem(gcode_position, 0);
                if (x_position != NULL)
                {
                  G_printingdata.x_position = x_position->valuedouble;
                }

                cJSON *y_position = cJSON_GetArrayItem(gcode_position, 1);
                if (y_position != NULL)
                {
                  G_printingdata.y_position = y_position->valuedouble;
                }

                cJSON *z_position = cJSON_GetArrayItem(gcode_position, 2);
                if (z_position != NULL)
                {
                  G_printingdata.z_position = z_position->valuedouble;
                  G_printer_position_z = G_printingdata.z_position;
                }

                cJSON *e_position = cJSON_GetArrayItem(gcode_position, 3);
                if (e_position != NULL)
                {
                  G_printingdata.e_position = e_position->valuedouble;
                }
              }
            }
          }
        }
      }

      if (item != NULL && strcmp(item->valuestring, str_response) == 0)
      {
        // ///printf("--method-- : %s\n", item->valuestring);
        cJSON *params = cJSON_GetObjectItem(root, "params");

        if (params != NULL)
        {
          // 记录终端日志
          // logger_log(recv_buff);

          cJSON *arr = cJSON_GetArrayItem(params, 0);
          if (arr != NULL)
          {
            if (G_calibration == 6)
            {
              if (strstr(arr->valuestring, "// +PAUSE:8,") != NULL)
              {
                G_calibration = 0;
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "popup1.pop_num.val=24", strlen("popup1.pop_num.val=24"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":35007,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
                Websocket_pthread_client_send(Lo_send);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=0\"}}");
                Websocket_pthread_client_send(Lo_send);
              }

              if (strstr(arr->valuestring, "// +P11:1,1") != NULL)
              {
                G_calibration = 0;
                pthread_mutex_lock(&G_UartMute);
                Utils_sendstring(G_Uartfd, "her_data.val=2", strlen("her_data.val=2"), 0, TRUE);
                usleep(10);
                Utils_sendstring(G_Uartfd, "page herdware", strlen("page herdware"), 0, TRUE);
                usleep(10);

                Utils_sendstring(G_Uartfd, "vis cut2_pic,1", strlen("vis cut2_pic,1"), 0, TRUE);

                pthread_mutex_unlock(&G_UartMute);
                memset(Lo_send, 0, 256);
                sprintf(Lo_send, "{\"id\":35007,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
                Websocket_pthread_client_send(Lo_send);
                memset(Lo_send, 0, 256);
                strcat(Lo_send, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=0\"}}");
                Websocket_pthread_client_send(Lo_send);
              }
            }

            if (strstr(arr->valuestring, "ARCO_PRINT_END_OK") != NULL)
            {
#if MAIN_VERSION == MKS_VERSION
              clear_directory("/home/mks/printer_data/gcodes/.tmp");
#else
              clear_directory("/home/prz/printer_data/gcodes/.tmp");
#endif
            }
            //{"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["File opened:D1219_ELMO_new.gcode Size:5394407"]}
            if (strstr(arr->valuestring, "File opened:") != NULL)
            {

              memset(G_TemporaryPName, 0, 200);
              strcat(G_TemporaryPName, arr->valuestring);

              printf("G_TemporaryPName_web:%s\n", G_TemporaryPName);
            }
            if (strstr(arr->valuestring, "G_printer_position_z_init_M84") != NULL)
            {
              sleep(5);
              memset(Lo_send, 0, 256);
              sprintf(Lo_send, "{\"id\":54139,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_KINEMATIC_POSITION Z=%d\"}}", G_printer_position_z);
              Websocket_pthread_client_send(Lo_send);
            }

            // if (strstr(arr->valuestring, "PAUSE:") != NULL)
            // {
            //   Popup_pthread_setdata(1003, 2, arr->valuestring);
            //   Uart_pthread_cmddatasend(POPUP, 0X01, 0X03, 1);
            // }
          }
        }
      }

      // if (G_AMSstate_states == 1)
      // {
      //   // if (G_AMSstate_states == 1)
      //   // {

      //   if (strstr(recv_buff, "// +Zero:0") != NULL)
      //   {

      //     if (G_AmsData.com == 1)
      //     {
      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=10", strlen("tip_stats.val=10"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }
      //     if (G_AmsData.com == 4)
      //     {
      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=31", strlen("tip_stats.val=31"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }

      //     if (G_AmsData.com == 2 || G_AmsData.com == 3)
      //     {
      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=21", strlen("tip_stats.val=21"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }

      //     ///printf("// +Zero:0\n");
      //     ///printf("// +Zero:0\n");
      //     ///printf("// +Zero:0\n");
      //     ///printf("// +Zero:0\n");
      //     ///printf("// +Zero:0\n");
      //     ///printf("// +Zero:0\n");
      //   }
      //   if (strstr(recv_buff, "// +Cut:0") != NULL)
      //   {

      //     if (G_AmsData.com == 1)
      //     {

      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=11", strlen("tip_stats.val=11"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }

      //     if (G_AmsData.com == 2 || G_AmsData.com == 3)
      //     {
      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=22", strlen("tip_stats.val=22"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }

      //     ///printf("// +Cut:0\n");
      //     ///printf("// +Cut:0\n");
      //     ///printf("// +Cut:0\n");
      //     ///printf("// +Cut:0\n");
      //     ///printf("// +Cut:0\n");
      //     ///printf("// +Cut:0\n");
      //   }

      //   if (strstr(recv_buff, "// SZBP1S1:Ed") != NULL) //|| strstr(recv_buff, "// SZBP1S0:Ed") != NULL
      //   {

      //     ///printf("1111111111111111\n");

      //     utils_amsdate(recv_buff);
      //   }
      //   if (strstr(recv_buff, "// T1P1Old:St") != NULL || strstr(recv_buff, "// T2P1Old:St") != NULL || strstr(recv_buff, "// T3P1Old:St") != NULL || strstr(recv_buff, "// T4P1Old:St") != NULL)
      //   {
      //     if (G_AmsData.com == 1)
      //     {

      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=12", strlen("tip_stats.val=12"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }
      //     ///printf("// old\n");
      //     ///printf("// old\n");
      //     ///printf("// old\n");
      //     ///printf("// old\n");
      //     ///printf("// old\n");
      //     ///printf("// old\n");
      //   }

      //   if (strstr(recv_buff, "// T1P1Old:Ed") != NULL || strstr(recv_buff, "// T2P1Old:Ed") != NULL || strstr(recv_buff, "// T3P1Old:Ed") != NULL || strstr(recv_buff, "// T4P1Old:Ed") != NULL)
      //   {

      //     pthread_mutex_lock(&G_UartMute);
      //     Utils_sendstring(G_Uartfd, "vis BA,0", strlen("vis BA,0"), 0, TRUE);
      //     usleep(10);
      //     Utils_sendstring(G_Uartfd, "vis PT,0", strlen("vis PT,0"), 0, TRUE);
      //     usleep(10);
      //     Utils_sendstring(G_Uartfd, "vis X,0", strlen("vis X,0"), 0, TRUE);
      //     usleep(10);
      //     Utils_sendstring(G_Uartfd, "vis CA1,0", strlen("vis CA1,0"), 0, TRUE);
      //     usleep(10);
      //     Utils_sendstring(G_Uartfd, "vis CA2,0", strlen("vis CA2,0"), 0, TRUE);
      //     usleep(10);
      //     Utils_sendstring(G_Uartfd, "vis CA3,0", strlen("vis CA3,0"), 0, TRUE);
      //     usleep(10);
      //     Utils_sendstring(G_Uartfd, "vis CA4,0", strlen("vis CA4,0"), 0, TRUE);
      //     usleep(10);
      //     Utils_sendstring(G_Uartfd, "vis BA,0", strlen("vis BA,0"), 0, TRUE);
      //     pthread_mutex_unlock(&G_UartMute);
      //   }

      //   if (strstr(recv_buff, "// T1P2New:St") != NULL || strstr(recv_buff, "// T2P2New:St") != NULL || strstr(recv_buff, "// T3P2New:St") != NULL || strstr(recv_buff, "// T4P2New:St") != NULL)
      //   {
      //     if (G_AmsData.com == 1)
      //     {

      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=13", strlen("tip_stats.val=13"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }
      //     if (G_AmsData.com == 4)
      //     {

      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=32", strlen("tip_stats.val=32"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }
      //     ///printf("// New\n");
      //     ///printf("// New\n");
      //     ///printf("// New\n");
      //     ///printf("// New\n");
      //     ///printf("// New\n");
      //     ///printf("// New\n");
      //   }

      //   if (strstr(recv_buff, "// T1P2New:Ed") != NULL || strstr(recv_buff, "// T2P2New:Ed") != NULL || strstr(recv_buff, "// T3P2New:Ed") != NULL || strstr(recv_buff, "// T4P2New:Ed") != NULL)
      //   {
      //     ///printf("1111111111111111\n");

      //     utils_amsdate(recv_buff);

      //     if (G_AmsData.A4 == 1 || G_AmsData.A4 == 2 || G_AmsData.A4 == 3 || G_AmsData.A4 == 4)
      //     {
      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=2", strlen("tip_stats.val=2"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }
      //     else
      //     {
      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=1", strlen("tip_stats.val=1"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }
      //     G_AmsData.com = 0;
      //   }

      //   if (strstr(recv_buff, "// B1:St") != NULL || strstr(recv_buff, "// B2:St") != NULL || strstr(recv_buff, "// B3:St") != NULL || strstr(recv_buff, "// B4:St") != NULL)
      //   {
      //     if (G_AmsData.com == 2 || G_AmsData.com == 3)
      //     {
      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=23", strlen("tip_stats.val=23"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }
      //     ///printf("BST\n");
      //     ///printf("BST\n");
      //     ///printf("BST\n");
      //     ///printf("BST\n");
      //     ///printf("BST\n");
      //     ///printf("BST\n");
      //   }

      //   if (strstr(recv_buff, "// B1:Ed") != NULL || strstr(recv_buff, "// B2:Ed") != NULL || strstr(recv_buff, "// B3:Ed") != NULL || strstr(recv_buff, "// B4:Ed") != NULL)
      //   {
      //     ///printf("1111111111111111\n");
      //     utils_amsdate(recv_buff);

      //     if (G_AmsData.A4 == 1 || G_AmsData.A4 == 2 || G_AmsData.A4 == 3 || G_AmsData.A4 == 4)
      //     {
      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=2", strlen("tip_stats.val=2"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }
      //     else
      //     {
      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=1", strlen("tip_stats.val=1"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }
      //     G_AmsData.com = 0;
      //   }

      //   if (strstr(recv_buff, "// D1:St") != NULL || strstr(recv_buff, "// D2:St") != NULL || strstr(recv_buff, "// D3:St") != NULL || strstr(recv_buff, "// D4:St") != NULL)
      //   {
      //     if (G_AmsData.com == 2 || G_AmsData.com == 3)
      //     {
      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=23", strlen("tip_stats.val=23"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }
      //     ///printf("DST\n");
      //     ///printf("DST\n");
      //     ///printf("DST\n");
      //     ///printf("DST\n");
      //     ///printf("DST\n");
      //     ///printf("DST\n");
      //   }

      //   if (strstr(recv_buff, "// D1:Ed") != NULL || strstr(recv_buff, "// D2:Ed") != NULL || strstr(recv_buff, "// D3:Ed") != NULL || strstr(recv_buff, "// D4:Ed") != NULL)
      //   {
      //     ///printf("1111111111111111\n");
      //     utils_amsdate(recv_buff);

      //     if (G_AmsData.A4 == 1 || G_AmsData.A4 == 2 || G_AmsData.A4 == 3 || G_AmsData.A4 == 4)
      //     {
      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=2", strlen("tip_stats.val=2"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }
      //     else
      //     {
      //       pthread_mutex_lock(&G_UartMute);
      //       Utils_sendstring(G_Uartfd, "tip_stats.val=1", strlen("tip_stats.val=1"), 0, TRUE);
      //       pthread_mutex_unlock(&G_UartMute);
      //     }
      //     G_AmsData.com = 0;
      //   }

      //   // Idle3:Ed
      //   if (strstr(recv_buff, "// Idle1:Ed") != NULL || strstr(recv_buff, "// Idle2:Ed") != NULL || strstr(recv_buff, "// Idle3:Ed") != NULL || strstr(recv_buff, "// Idle4:Ed") != NULL)
      //   {
      //     ///printf("1111111111111111\n");
      //     // 提取每个字符串中的数字
      //     int Ey = atoi(strstr(recv_buff, "Ey,") + 3); // 从"Ey,"后提取数字

      //     if (Ey < 16 && Ey >= 0)
      //     {

      //       if ((Ey & 0B0001) == 0B0001)
      //       {
      //         G_AmsData.A1 = 1;
      //       }
      //       else
      //       {
      //         G_AmsData.A1 = 0;
      //       }
      //       if ((Ey & 0B0010) == 0B0010)
      //       {
      //         G_AmsData.A2 = 1;
      //       }
      //       else
      //       {
      //         G_AmsData.A2 = 0;
      //       }
      //       if ((Ey & 0B0100) == 0B0100)
      //       {
      //         G_AmsData.A3 = 1;
      //       }
      //       else
      //       {
      //         G_AmsData.A3 = 0;
      //       }
      //       if ((Ey & 0B1000) == 0B1000)
      //       {
      //         G_AmsData.A4 = 1;
      //       }
      //       else
      //       {
      //         G_AmsData.A4 = 0;
      //       }

      //       if (G_ams_ui_state == 1)
      //       {

      //         if (G_AmsData.A1 != 0)
      //         {
      //           pthread_mutex_lock(&G_UartMute);
      //           Utils_sendstring(G_Uartfd, "vis CA1,1", strlen("vis CA1,1"), 0, TRUE);
      //           pthread_mutex_unlock(&G_UartMute);
      //         }
      //         else
      //         {
      //           pthread_mutex_lock(&G_UartMute);
      //           Utils_sendstring(G_Uartfd, "vis CA1,0", strlen("vis CA1,0"), 0, TRUE);
      //           pthread_mutex_unlock(&G_UartMute);
      //         }

      //         if (G_AmsData.A2 != 0)
      //         {
      //           pthread_mutex_lock(&G_UartMute);
      //           Utils_sendstring(G_Uartfd, "vis CA2,1", strlen("vis CA3,1"), 0, TRUE);
      //           pthread_mutex_unlock(&G_UartMute);
      //         }
      //         else
      //         {
      //           pthread_mutex_lock(&G_UartMute);
      //           Utils_sendstring(G_Uartfd, "vis CA2,0", strlen("vis CA2,0"), 0, TRUE);
      //           pthread_mutex_unlock(&G_UartMute);
      //         }

      //         if (G_AmsData.A3 != 0)
      //         {
      //           pthread_mutex_lock(&G_UartMute);
      //           Utils_sendstring(G_Uartfd, "vis CA3,1", strlen("vis CA3,1"), 0, TRUE);
      //           pthread_mutex_unlock(&G_UartMute);
      //         }
      //         else
      //         {
      //           pthread_mutex_lock(&G_UartMute);
      //           Utils_sendstring(G_Uartfd, "vis CA3,0", strlen("vis CA3,0"), 0, TRUE);
      //           pthread_mutex_unlock(&G_UartMute);
      //         }

      //         if (G_AmsData.A4 != 0)
      //         {
      //           pthread_mutex_lock(&G_UartMute);
      //           Utils_sendstring(G_Uartfd, "vis CA4,1", strlen("vis CA4,1"), 0, TRUE);
      //           pthread_mutex_unlock(&G_UartMute);
      //         }
      //         else
      //         {
      //           pthread_mutex_lock(&G_UartMute);
      //           Utils_sendstring(G_Uartfd, "vis CA4,0", strlen("vis CA4,0"), 0, TRUE);
      //           pthread_mutex_unlock(&G_UartMute);
      //         }
      //       }
      //     }

      //     G_AmsData.com = 0;
      //   }
      // }
      // }
    }

    // 一直读取温度

    if (root)
    {
      // ///printf("root:%s\n", cJSON_Print(root));
      item = cJSON_GetObjectItem(root, "method");
      if (item != NULL && strcmp(item->valuestring, str_update) == 0)
      {
        // ///printf("item:%s\n", cJSON_Print(item));
        cJSON *params = cJSON_GetObjectItem(root, "params");
        if (params != NULL)
        {
          // ///printf("params:%s\n", cJSON_Print(params));
          cJSON *arr = cJSON_GetArrayItem(params, 0);
          if (arr != NULL)
          {
            // ///printf("arr:%s\n", cJSON_Print(arr));
            cJSON *heater_bed = cJSON_GetObjectItem(arr, "heater_bed");
            cJSON *extruder = cJSON_GetObjectItem(arr, "extruder");

            cJSON *fan = cJSON_GetObjectItem(arr, "fan_generic cooling_fan");

            cJSON *output_pin_fan_assist = cJSON_GetObjectItem(arr, "output_pin fan_assist");

            cJSON *temperature_sensor_Chamber_sensor = cJSON_GetObjectItem(arr, "temperature_sensor Chamber_sensor");

            if (temperature_sensor_Chamber_sensor != NULL)
            {

              cJSON *chamber_temperature = cJSON_GetObjectItem(temperature_sensor_Chamber_sensor, "temperature");

              if (chamber_temperature != NULL)
              {

                if ((G_printingdata.chamber_temp_data < ((int)chamber_temperature->valueint)) || (G_printingdata.chamber_temp_data > ((int)chamber_temperature->valueint)))
                {
                  G_printingdata.chamber_temp_data = chamber_temperature->valueint;
                  G_chamber_fan_data.temp_actual = G_printingdata.chamber_temp_data;
                  // printf("G_printingdata.chamber_temp_data:%d\n", G_printingdata.chamber_temp_data);
                }
              }
            }

            if (output_pin_fan_assist != NULL)
            {
              /// ///printf("output_pin fan_assist\n");
              cJSON *output_pin_fan_assist_value = cJSON_GetObjectItem(output_pin_fan_assist, "value");

              if (output_pin_fan_assist_value != NULL)
              {
                G_printingdata.assist_speed = (int)(output_pin_fan_assist_value->valuedouble * 100);
              }
            }

            if (fan != NULL)
            {
              cJSON *speed = cJSON_GetObjectItem(fan, "speed");

              if (speed != NULL)
              {
                /// ///printf("fan_generic cooling_fan\n");
                G_printingdata.speed = (int)(speed->valuedouble * 100);

                if (G_webreadfd == 3)
                {
                  // ///printf("111111111:%d\n", (int)(speed->valuedouble * 100));
                  pthread_mutex_lock(&G_UartMute);
                  memset(Lo_send, 0, 256);
                  sprintf(Lo_send, "printing.t4.txt=\"%d\"", (int)(speed->valuedouble * 100));
                  Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
                  usleep(50);
                  pthread_mutex_unlock(&G_UartMute);
                }
              }
            }

            if (heater_bed != NULL)
            {

              cJSON *heater_temperature = cJSON_GetObjectItem(heater_bed, "temperature");

              if (heater_temperature != NULL)
              {

                if ((G_printingdata.heater_data < ((int)heater_temperature->valueint)) || (G_printingdata.heater_data > ((int)heater_temperature->valueint)))
                {
                  G_printingdata.heater_data = heater_temperature->valueint;
                  G_printingdata.heater_FahData = (int)(G_printingdata.heater_data * 1.8 + 32);
                }
              }
            }

            if (extruder != NULL)
            {

              cJSON *extruder_temperature = cJSON_GetObjectItem(extruder, "temperature");

              if (extruder_temperature != NULL)
              {

                if ((G_printingdata.extruder_data < ((int)extruder_temperature->valueint)) || (G_printingdata.extruder_data > ((int)extruder_temperature->valueint)))
                {

                  G_printingdata.extruder_data = extruder_temperature->valueint;
                  G_printingdata.extruder_FahData = (int)(G_printingdata.extruder_data * 1.8 + 32);
                }
              }
            }
          }
        }
      }
    }

    cJSON_Delete(root);

    usleep(1000);
  }
}