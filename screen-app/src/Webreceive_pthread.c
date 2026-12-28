/*
*********************************************************************
作者: lancaigang260324
文件: Webreceive_pthread.c
功能: ARCO300 主板 WebSocket 接收线程 - Klipper/Moonraker 实时通信核心
      基于 WebSocket 长连接接收 Moonraker 的 JSON-RPC 推送和响应,
      实现打印机全状态管理和串口屏 UI 实时更新:
        - WebSocket 客户端连接管理: 初始化连接、断线自动重连、数据收发
        - g_printer_status_readfd 状态机架构(9种模式):
          1 = 待命/主页模式: 温度/风扇/打印历史/磁盘/AMS/调平数据处理
          2 = 手动模式: 手动移动操作的状态监控
          3 = 打印中模式: 实时打印进度/温度/暂停恢复/GCode响应解析
          4/44 = 打印前准备: 喷头加热/清理喷嘴/调平(4与44区分只发送一次命令)
          5 = 打印过程特定阶段处理
          6 = 打印过程附加阶段处理(含暂停恢复逻辑)
          7 = 校准模式: SHAPER_CALIBRATE/BED_MESH_CALIBRATE 流程
          9 = AMS 自动进料系统: 槽位状态/进料检测/entry_state位操作
        - JSON-RPC 消息分发: notify_status_update/notify_gcode_response/特定ID响应
        - 暂停/恢复状态机: +PAUSE:x/+RESUME:x 多类型暂停和4次自动恢复机制
        - 温度数据双路径解析: JSON对象直接读取 + "B:xx /xx T0:xx /xx"字符串解析
        - 串口屏 UART 实时更新: 通过 utils_uart_send_string/uart_pthread_cmddata_send 刷新 UI
        - AMS 进料系统: entry_state/park_state 位操作判断 A1-A4 槽位状态
        - Klippy 异常处理: disconnect/shutdown/error 状态检测与 UI 提示
        - LED 控制: 灯光状态查询与设置
        - 打印历史: server.history.list 获取和 UI 展示
      本文件是 ARCO300 主板与 Klipper 固件交互的核心枢纽,
      所有打印状态变化均通过此线程接收并分发至串口屏显示
*********************************************************************
*/
#include "Global.h"
#include <math.h>

#define SERVER_ADDR "127.0.0.1"  //lancaigang260324: Moonraker 服务器地址(本地);
#define SERVER_PORT 7125  //lancaigang260324: Moonraker WebSocket 端口;

extern int g_websocket_clientfd;  //lancaigang260324: WebSocket 连接文件描述符;
extern int g_printer_status_readfd;  //lancaigang260324: 当前状态机模式: 1=待命,2=手动,3=打印中,4/44=打印前,5/6=打印阶段,7=校准,9=AMS;

// int G_Suspend = 0;
// int G_Resume = 0;

int G_PAUSE = 0;  //lancaigang260324: 暂停标志: 0=未暂停, 1=已暂停;
int G_PAUSE_order = 0;  //lancaigang260324: 暂停次数计数器: 达到4次后不再自动恢复;
int G_RESUME = 0;  //lancaigang260324: 恢复标志: 1=用户点击恢复按钮;
int G_RESUME_ing = 0;  //lancaigang260324: 恢复进行中标志: 1=正在执行恢复流程;
int G_RESUME_pause = 0;  //lancaigang260324: 恢复过程中再次暂停标志;
int G_notresume = 0;  //lancaigang260324: 不显示恢复弹窗标志: 1=自动恢复不显示UI;

int G_printfinish = 0;  //lancaigang260324: 打印完成标志: 用于Klippy重启后显示完成页面;

int G_printing_http = 0;  //lancaigang260324: HTTP打印标志;

int g_klipper_abnormal_state_code = 0;  //lancaigang260324: 系统状态: 0=正常, -1=Klippy错误, -2=需要固件重启;
int G_AMSstate = 0;  //lancaigang260324: AMS连接状态: 0=未连接, 1=已连接;
//\"bed_mesh\":null,\"configfile\":null,
// char g_moonraker_subscribe_printer_info[2048] = "{\"id\":97083,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"webhooks\":null,\"mcu\":null,\"mcu MKS_THR\":null,\"gcode_macro GET_TIMELAPSE_SETUP\":null,\"gcode_macro _SET_TIMELAPSE_SETUP\":null,\"gcode_macro TIMELAPSE_TAKE_FRAME\":null,\"gcode_macro _TIMELAPSE_NEW_FRAME\":null,\"gcode_macro HYPERLAPSE\":null,\"gcode_macro TIMEL APSE_RENDER\":null,\"gcode_macro TEST_STREAM_DELAY\":null,\"heaters\":null,\"heater_bed\":null,\"heater_fan Fan0\":null,\"heater_fan Fan1\":null,\"fan\":null,\"heater_fan Fan3\":null,\"idle_timeout\":null,\"gcode_move\":null,\"probe\":null,\"stepper_enable\":null,\"tmc2209 stepper_x\":null,\"tmc2209 stepper_y\":null,\"tmc2209 stepper_z\":null,\"tmc2209 extruder\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"pause_resume\":null,\"display_status\":null,\"gcode_macro G40\":null,\"gcode_macro SHAPER_CALIBRATE\":null,\"gcode_macro G28\":null,\"gcode_macro G28XY\":null,\"gcode_macro G28X\":null,\"gcode_macro G28Y\":null,\"gcode_macro PRZ_CZ\":null,\"gcode_macro PRZ_SPITTING\":null,\"gcode_macro PG103\":null,\"gcode_macro PG104\":null,\"gcode_macro PG105\":null,\"gcode_macro PG101\":null,\"gcode_macro PG102\":null,\"gcode_macro PG106\":null,\"gcode_macro PG107\":null,\"gcode_macro PG108\":null,\"gcode_macro PRINT_END\":null,\"gcode_macro CANCEL_PRINT\":null,\"gcode_macro PAUSE\":null,\"gcode_macro RESUME\":null,\"gcode_macro M84\":null,\"gcode_macro G30\":null,\"gcode_macro START_PRINT\":null,\"gcode_macro M303\":null,\"gcode_macro G29\":null,\"motion_report\":null,\"query_endstops\":null,\"system_stats\":null,\"manual_probe\":null,\"toolhead\":null,\"extruder\":null}}}";
// char g_moonraker_subscribe_printer_info[2048] = "{\"id\":73705,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"webhooks\":null,\"mcu\":null,\"mcu MKS_THR\":null,\"gcode_macro GET_TIMELAPSE_SETUP\":null,\"gcode_macro _SET_TIMELAPSE_SETUP\":null,\"gcode_macro TIMELAPSE_TAKE_FRAME\":null,\"gcode_macro _TIMELAPSE_NEW_FRAME\":null,\"gcode_macro HYPERLAPSE\":null,\"gcode_macro TIMELAPSE_RENDER\":null,\"gcode_macro TEST_STREAM_DELAY\":null,\"heaters\":null,\"fan_generic cooling_fan\":null,\"output_pin fan_assist\":null,\"heater_bed\":null,\"stepper_enable\":null,\"controller_fan board_fan\":null,\"fan\":null,\"idle_timeout\":null,\"gcode_move\":null,\"probe\":null,\"bed_mesh\":null,\"tmc2209 stepper_x\":null,\"tmc2209 stepper_y\":null,\"tmc2209 stepper_z\":null,\"tmc2209 extruder\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"pause_resume\":null,\"display_status\":null,\"motion_report\":null,\"query_endstops\":null,\"toolhead\":null,\"extruder\":null}}}";

// lancaigang260324: g_moonraker_subscribe_printer_info - Moonraker订阅请求JSON, 订阅所有打印机状态对象;
#if MAIN_VERSION == MKS_VERSION
char g_moonraker_subscribe_printer_info[2048] = "{\"id\":73705,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"webhooks\":null,\"mcu\":null,\"mcu MKS_THR\":null,\"gcode_macro GET_TIMELAPSE_SETUP\":null,\"gcode_macro _SET_TIMELAPSE_SETUP\":null,\"gcode_macro TIMELAPSE_TAKE_FRAME\":null,\"gcode_macro _TIMELAPSE_NEW_FRAME\":null,\"gcode_macro HYPERLAPSE\":null,\"gcode_macro TIMELAPSE_RENDER\":null,\"gcode_macro TEST_STREAM_DELAY\":null,\"heaters\":null,\"fan_generic cooling_fan\":null,\"output_pin fan_assist\":null,\"heater_bed\":null,\"temperature_sensor Chamber_sensor\":null,\"fan_generic Chamber_fan\":null,\"stepper_enable\":null,\"controller_fan board_fan\":null,\"fan\":null,\"idle_timeout\":null,\"gcode_move\":null,\"probe\":null,\"bed_mesh\":null,\"tmc2209 stepper_x\":null,\"tmc2209 stepper_y\":null,\"tmc2209 stepper_z\":null,\"tmc2209 extruder\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"pause_resume\":null,\"display_status\":null,\"motion_report\":null,\"query_endstops\":null,\"toolhead\":null,\"extruder\":null}}}";
#else
char g_moonraker_subscribe_printer_info[2048] = "{\"id\":73705,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"webhooks\":null,\"mcu\":null,\"mcu PRZ_THR\":null,\"gcode_macro GET_TIMELAPSE_SETUP\":null,\"gcode_macro _SET_TIMELAPSE_SETUP\":null,\"gcode_macro TIMELAPSE_TAKE_FRAME\":null,\"gcode_macro _TIMELAPSE_NEW_FRAME\":null,\"gcode_macro HYPERLAPSE\":null,\"gcode_macro TIMELAPSE_RENDER\":null,\"gcode_macro TEST_STREAM_DELAY\":null,\"heaters\":null,\"fan_generic cooling_fan\":null,\"output_pin fan_assist\":null,\"heater_bed\":null,\"temperature_sensor Chamber_sensor\":null,\"fan_generic Chamber_fan\":null,\"stepper_enable\":null,\"controller_fan board_fan\":null,\"fan\":null,\"idle_timeout\":null,\"gcode_move\":null,\"probe\":null,\"bed_mesh\":null,\"tmc2209 stepper_x\":null,\"tmc2209 stepper_y\":null,\"tmc2209 stepper_z\":null,\"tmc2209 extruder\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"pause_resume\":null,\"display_status\":null,\"motion_report\":null,\"query_endstops\":null,\"toolhead\":null,\"extruder\":null}}}";
#endif

// char g_moonraker_subscribe_printer_info[2048] = "{\"id\":73705,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"configfile\":{\"config\":{\"extruder\":null}}}}}";

char G_TemporaryPName[200];  //lancaigang260324: 临时存储打印文件名称;







/*
*********************************************************************
作者: lancaigang260324
文件: Webreceive_pthread.c
函数: webreceive_pthread_main_init
功能: WebSocket 接收主线程, 持续接收 Moonraker JSON-RPC 消息并驱动状态机
参数:
  - arg : 线程参数指针(未使用)
返回值: void* - 线程返回值(不返回, 无限循环)
说明:
  主逻辑:
  1) 初始化 WebSocket 连接并发送订阅/历史/ADC 请求
  2) 主循环: ws_com_receive 接收 → cJSON 解析 → 按 g_printer_status_readfd 状态分发
  3) 全局错误拦截: Klippy disconnect/shutdown/JSON error 优先处理
  4) 状态1-待命: 温度/风扇/历史/磁盘/AMS/调平等数据更新至串口屏
  5) 状态3-打印中: 实时进度/速度/温度/暂停恢复/GCode响应处理
  6) 状态4/44-打印前: 喷头加热/调平/状态转换(standby/error/complete)
  7) 状态7-校准: SHAPER/BED_MESH 校准流程
  8) 状态9-AMS: 进料系统槽位状态和进料检测
  9) 每轮末尾 cJSON_Delete 释放内存, usleep(1000) 节流
*********************************************************************
*/
void * webreceive_pthread_main_init(void *arg)
{
  // lancaigang260324: ===== 局部变量声明区 =====;
  WebsocketDataTypeST type;  // lancaigang260324: WebSocket数据类型;
  char lo_websocket_rx_buffer[2056 * 100] = {0};  // lancaigang260324: WebSocket接收缓冲区;
  int lo_rx_rets;  // lancaigang260324: ws_com_receive返回值;
  int Lo_num;  // lancaigang260324: 调平进度百分比;
  char Lo_data[4];  // lancaigang260324: 温度解析临时缓冲区;
  char Lo_compare[200] = "// probe at";  // lancaigang260324: 调平响应比较字符串;
  int Lo_int = 0;  // lancaigang260324: 加热进度百分比计算结果;
  int i;
  int j;
  int Lo_min;  // lancaigang260324: 分钟数;
  int Lo_hour;  // lancaigang260324: 小时数;
  int Lo_len;
  cJSON *lo_root_cjson;  // lancaigang260324: JSON解析根节点;
  cJSON *item = NULL;  // lancaigang260324: JSON子项指针;
  char *v_str = NULL;
  double v_double = 0.0;
  bool v_bool = false;  // lancaigang260324: 布尔临时变量;
  // lancaigang260324: ===== 方法名定义和缓冲区初始化 =====;
  char *lo_notify_status_update_str = "notify_status_update";  // lancaigang260324: Moonraker状态更新方法名;
  char *lo_notify_gcode_response_str = "notify_gcode_response";  // lancaigang260324: GCode响应方法名;
  char lo_tx_buffer[512];  // lancaigang260324: UART发送缓冲区;
  char Lo_name[200];  // lancaigang260324: 文件名缓冲区;
  memset(lo_tx_buffer, 0, 256);
  char Lo_pause[200];  // lancaigang260324: 暂停消息缓冲区;
  char lo_klipper_error_buffer[256];  // lancaigang260324: 错误消息缓冲区;
  char Lo_png[128];
  char Lo_jpeg[128];
  int Lo_receiveNO = 0;  // lancaigang260324: 连续空接收计数器;
  int L_levelling_bed_temperature = 0;  // lancaigang260324: 调平时热床目标温度;
  // lancaigang260324: ===== 初始化阶段 =====;
  websocket_pthread_client_init();  // lancaigang260324: 初始化WebSocket客户端连接;
  // char send1[1024] = "{\"id\":66063,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}";
  // websocket_pthread_client_send(send1);
  // char send2[1024] = "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}";
  // websocket_pthread_client_send(send2);
  websocket_pthread_client_send(g_moonraker_subscribe_printer_info);  // lancaigang260324: 发送订阅请求注册Moonraker状态更新;
  // char send3[200] = "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p28\"}}";
  // websocket_pthread_client_send(send3);
  // lancaigang260324: 请求打印历史记录(id=11111);
  char lo_get_server_history_list[200] = "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}";
  websocket_pthread_client_send(lo_get_server_history_list);
  // lancaigang260324: 发送PRZ_ADC命令读取ADC数据(id=55489);
  char lo_get_prz_toolhead_adc[200] = "{\"id\":55489,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_ADC\"}}";
  websocket_pthread_client_send(lo_get_prz_toolhead_adc);
  g_printer_status_readfd = 1;  // lancaigang260324: 初始化完成,设置状态机为待命模式;
  sleep(5);  // lancaigang260324: 等待5秒让Klipper完全启动;





  // lancaigang260324: ===== 主循环开始 =====;
  while (1){
    //lancaigang260324: 升级过程中线程不允许websocket收发数据;
    if (g_updating_process_flag == 1){
      usleep(1000);
      continue;
    }
    // lancaigang260324: 清空接收缓冲区并调用ws_com_receive接收数据;
    memset(lo_websocket_rx_buffer, 0, 2056 * 100);
    lo_rx_rets = ws_com_receive(g_websocket_clientfd, lo_websocket_rx_buffer, sizeof(lo_websocket_rx_buffer), &type);
    // lancaigang260324: WebSocket断开检测与自动重连;
    if (lo_rx_rets == WDT_DISCONN){
      if (g_websocket_clientfd != -1){
        close(g_websocket_clientfd);
        g_websocket_clientfd = -1;
      }
      printf("websocket error\n");
      PRZ_LOG_ERROR("websocket error\n");
      sleep(2);
      websocket_pthread_client_init();  // lancaigang260324: 重新连接WebSocket;
      sleep(5);
    }



    // lancaigang260324: ===== JSON解析入口 =====;
    //PRZ_LOG_WARN("WEBSOCKET RX DATA : %s\n", lo_websocket_rx_buffer);
    lo_root_cjson = cJSON_Parse(lo_websocket_rx_buffer);

    if (lo_root_cjson != NULL){
      // lancaigang260324: 首次确认处理 - 只执行一次的初始化操作;P28;M83;
      if (g_websocket_ready == 0){
        // lancaigang260324: 确认处理 - 只执行一次的初始化操作;P28;M83;
        g_websocket_ready = 1;
        // lancaigang260324: 发送p28命令和M83设置相对挤出模式;
        memset(lo_tx_buffer, 0, 256);
        sprintf(lo_tx_buffer, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p28\"}}");
        websocket_pthread_client_send(lo_tx_buffer);
        memset(lo_tx_buffer, 0, 256);
        // lancaigang260324: 发送M83命令设置相对挤出模式;
        sprintf(lo_tx_buffer, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\"}}");
        websocket_pthread_client_send(lo_tx_buffer);
      }
      
      // lancaigang260324: ===== 状态更新处理 =====;
      // lancaigang260324: LED灯光控制处理;
      if (strstr(lo_websocket_rx_buffer, "P0 LED_GetState") != NULL){
        PRZ_LOG_WARN("P0 LED_GetState\n");
        utils_get_led_status();  // lancaigang260324: 查询LED状态;
      }

      // lancaigang260324: 
      // lancaigang260324: LED开启处理 - 更新串口屏UI图标;
      if (strstr(lo_websocket_rx_buffer, "P0 LED_SetState=1") != NULL){
        PRZ_LOG_WARN("P0 LED_SetState=1\n");
        utils_on_device_led();
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "led.pic=69", strlen("led.pic=69"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "led.pic2=69", strlen("led.pic2=69"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "printing.b1.pic=53", strlen("printing.b1.pic=53"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "printing.b1.pic2=53", strlen("printing.b1.pic2=53"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "standby.b1.pic=53", strlen("standby.b1.pic=53"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "standby.b1.pic2=53", strlen("standby.b1.pic2=53"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
      }

      // lancaigang260324: LED关闭处理 - 更新串口屏UI图标;
      if (strstr(lo_websocket_rx_buffer, "P0 LED_SetState=0") != NULL){
        PRZ_LOG_WARN("P0 LED_SetState=0\n");
        utils_off_device_led();
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "led.pic=70", strlen("led.pic=70"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "led.pic2=70", strlen("led.pic2=70"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "printing.b1.pic=52", strlen("printing.b1.pic=52"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "printing.b1.pic2=52", strlen("printing.b1.pic2=52"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "standby.b1.pic=52", strlen("standby.b1.pic=52"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "standby.b1.pic2=52", strlen("standby.b1.pic2=52"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
      }

      // memset(lo_tx_buffer, 0, 256);
      // strcat(lo_tx_buffer, "{\"id\":65645,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
      // websocket_pthread_client_send(lo_tx_buffer);
      // lancaigang260324: ===== 特定JSON-RPC ID响应处理 =====;
      cJSON *lo_id_object = cJSON_GetObjectItem(lo_root_cjson, "id");
      if (lo_id_object != NULL){
        // lancaigang260324: id=84848 - 获取Klippy错误信息并显示到串口屏;
        if (lo_id_object->valueint == 84848){
          printf("lo_websocket_rx_buffer :%s\n", lo_websocket_rx_buffer);
          PRZ_LOG_ERROR("lo_websocket_rx_buffer(前200字节) : %.200s", lo_websocket_rx_buffer);
          cJSON *lo_result_object = cJSON_GetObjectItem(lo_root_cjson, "result");
          if (lo_result_object != NULL){
            cJSON *lo_state_message_object = cJSON_GetObjectItem(lo_result_object, "state_message");
            if (lo_state_message_object != NULL){
              // lancaigang260324: 缩略图不在发送中；
              if (g_thumb_picture_send_flag != 1){
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_klipper_error_buffer, 0, 256);
                snprintf(lo_klipper_error_buffer, 200, "%s", lo_state_message_object->valuestring);
                printf("lo_tx_buffer error:%s\n", lo_klipper_error_buffer);
                //lancaigang260401: 移除换行符并转义双引号;
                utils_remove_newlines(lo_klipper_error_buffer, sizeof(lo_klipper_error_buffer));
                printf("lo_tx_buffer error:%s\n", lo_klipper_error_buffer);
                memset(lo_tx_buffer, 0, 256);
                snprintf(lo_tx_buffer, sizeof(lo_tx_buffer), "states.edata.txt=\"%s\"", lo_klipper_error_buffer);
                printf("lo_tx_buffer error:%s\n", lo_tx_buffer);
                // lancaigang260324: 发送错误信息到串口屏;
                utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
              }
            }
          }
        }
        // lancaigang260324: id=65645 - server.info响应,检查klippy_state并恢复待命模式;
        if (lo_id_object->valueint == 65645){
          // ///printf("----------%d\n", lo_id_object->valueint);
          cJSON *lo_result_object = cJSON_GetObjectItem(lo_root_cjson, "result");
          if (lo_result_object != NULL){
            cJSON *lo_klippy_state_object = cJSON_GetObjectItem(lo_result_object, "klippy_state");
            //{"jsonrpc": "2.0", "result": {"klippy_connected": true, "klippy_state": "ready",
            if (lo_klippy_state_object != NULL){
              // lancaigang260324: klippy_state为ready时执行;
              if (strcmp(lo_klippy_state_object->valuestring, "ready") == 0){
                utils_common_log("[WS-RX] id=65645 klippy_state=ready, 恢复待命模式"); //lcg260408: 记录klippy就绪;
                // websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
                memset(lo_tx_buffer, 0, 256);
                // lancaigang260324: 发送p28命令;
                sprintf(lo_tx_buffer, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p28\"}}");
                websocket_pthread_client_send(lo_tx_buffer);
                pthread_mutex_lock(&g_uart_screen_lock);
                // lancaigang260324: 发送page home命令;
                utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                // char lo_tx_buffer[1024] = "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}";
                // websocket_pthread_client_send(lo_tx_buffer);
                // lancaigang260324: 发送printer.objects.subscribe命令;重新订阅打印机信息；获取打印机状态信息；
                websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
                // lancaigang260324: 设置打印机状态读取标志;
                g_printer_status_readfd = 1;
                // lancaigang260324: 重置 Klipper 异常状态码;0 - 正常;1 - 异常;2 - 打印中;3 - 待命;4 - 打印完成;5 - 打印取消;6 - 打印停止;7 - 打印错误;
                g_klipper_abnormal_state_code = 0;
              }
              // else
              // {
              //   // memset(lo_tx_buffer, 0, 256);
              //   // strcat(lo_tx_buffer, "{\"id\":65645,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
              //   // websocket_pthread_client_send(lo_tx_buffer);
              // }
            }
          }
        }
        // lancaigang260324: id=28888 - 打印任务确认响应;
        //{“jsonrpc”: “2.0”, “result”: “ok”, “id”: 28888}
        if (lo_id_object->valueint == 28888){
          cJSON *lo_result_object = cJSON_GetObjectItem(lo_root_cjson, "result");
          if (lo_result_object != NULL){
            if (strstr(lo_result_object->valuestring, "ok") != NULL){
              // lancaigang260324: 打印任务确认响应, 设置打印任务完成标志;
              g_print_task_ok = 1;
            }
          }
        }
        // lancaigang260324: id=51973 - 手动移动错误响应,更新串口屏提示;
        if (lo_id_object->valueint == 51973){
          cJSON *lo_manual_move_error_object = cJSON_GetObjectItem(lo_root_cjson, "error");
          if (lo_manual_move_error_object != NULL){
            pthread_mutex_lock(&g_uart_screen_lock);
            // lancaigang260324: 手动移动错误响应, 更新串口屏提示;
            utils_uart_send_string(g_uart_screen_fd, "manual_num.val=1", strlen("manual_num.val=1"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
          }
        }
      }

      // lancaigang260324: ===== stepper_enable 步进电机使能状态解析 =====;
      if (strstr(lo_websocket_rx_buffer, "stepper_enable") != NULL){
        cJSON *lo_method_object = cJSON_GetObjectItem(lo_root_cjson, "method");
        if (lo_method_object != NULL && strcmp(lo_method_object->valuestring, lo_notify_status_update_str) == 0){
          // ///printf("notify_status_update\n");
          // notify_status_update
          // ///printf("--method-- : %s\n", lo_method_object->valuestring);
          cJSON *lo_params_object = cJSON_GetObjectItem(lo_root_cjson, "params");
          if (lo_params_object != NULL){
            cJSON *lo_params_arr = cJSON_GetArrayItem(lo_params_object, 0);
            if (lo_params_arr != NULL){
              cJSON *lo_stepper_enable_object = cJSON_GetObjectItem(lo_params_arr, "stepper_enable");
              if (lo_stepper_enable_object != NULL){
                // ///printf("--lo_stepper_enable_object-- : %s\n", lo_stepper_enable_object->valuestring);
                cJSON *lo_steppers_object = cJSON_GetObjectItem(lo_stepper_enable_object, "steppers");
                if (lo_steppers_object != NULL){
                  // ///printf("--lo_steppers_object-- : %s\n", ->valuestring);
                  cJSON *lo_stepper_x_object = cJSON_GetObjectItem(lo_steppers_object, "stepper_x");
                  cJSON *lo_stepper_y_object = cJSON_GetObjectItem(lo_steppers_object, "stepper_y");
                  cJSON *lo_stepper_z_object = cJSON_GetObjectItem(lo_steppers_object, "stepper_z");
                  // ///printf("--lo_stepper_x_object-- : %d\n", lo_stepper_x_object->valueint);
                  // ///printf("--lo_stepper_y_object-- : %d\n", lo_stepper_y_object->valueint);
                  // ///printf("--lo_stepper_z_object-- : %d\n", lo_stepper_z_object->valueint);
                  if (lo_stepper_x_object != NULL){
                    // lancaigang260324: stepper_x 使能状态更新;
                    g_stepper_enable_st.x = lo_stepper_x_object->valueint;
                  }
                  if (lo_stepper_y_object != NULL){
                    // lancaigang260324: stepper_y 使能状态更新;
                    g_stepper_enable_st.y = lo_stepper_y_object->valueint;
                  }
                  if (lo_stepper_z_object != NULL){
                    // lancaigang260324: stepper_z 使能状态更新;
                    g_stepper_enable_st.z = lo_stepper_z_object->valueint;
                  }
                }
              }
            }
          }
        }
      }
    }





    // lancaigang260324: ===== 打印前错误计数检测(状态4/5/6/44) =====;
    if (((g_printer_status_readfd == 4 && g_klipper_abnormal_state_code != -1) 
        || (g_printer_status_readfd == 5 && g_klipper_abnormal_state_code != -1) 
        || (g_printer_status_readfd == 6 && g_klipper_abnormal_state_code != -1) 
        || (g_printer_status_readfd == 44 && g_klipper_abnormal_state_code != -1))){
      if (lo_root_cjson != NULL){
        //{"jsonrpc": "2.0", "method": "notify_status_update", "params": [{"temperature_fan Chamber_fan": {"temperature": -39.32}, "toolhead": {"estimated_print_time": 198.24097601190476}, "extruder": {"temperature": -62.69}}, 193.582944175]}
        cJSON *lo_method_object = cJSON_GetObjectItem(lo_root_cjson, "method");
        if (lo_method_object != NULL){
          // lancaigang260324: 收到notify_status_update则清零,否则累加错误计数;
          if (strstr(lo_websocket_rx_buffer, "notify_status_update") != NULL){
            G_print_before_error = 0;
          }
          else{
            G_print_before_error++;
          }
          // lancaigang260324: 错误计数超过500次则弹出错误提示;
          if (G_print_before_error > 500){
            /// ///printf("G_print_before_error : %d\n", G_print_before_error);
            G_print_before_error = 0;
            pthread_mutex_lock(&g_uart_screen_lock);
            // lancaigang260324: 显示弹出提示页面;
            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
            usleep(10);
            // lancaigang260324: 设置弹出提示页面参数;
            utils_uart_send_string(g_uart_screen_fd, "pop_num.val=10", strlen("pop_num.val=10"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
          }
        }
      }
    }






    // lancaigang260324: ===== Klippy错误检测(排除状态2/7/8/9/0xa和错误状态-1/-3/-5/-6/-7) =====;
    if (lo_root_cjson != NULL 
        && g_printer_status_readfd != 2 
        && g_printer_status_readfd != 7 
        && g_printer_status_readfd != 8 
        && g_printer_status_readfd != 9 
        && g_klipper_abnormal_state_code != -1 
        && g_klipper_abnormal_state_code != -3 
        && g_klipper_abnormal_state_code != -5 
        && g_printer_status_readfd != 0xa 
        && g_klipper_abnormal_state_code != -6 
        && g_klipper_abnormal_state_code != -7){
      // if (strstr(lo_websocket_rx_buffer, "!! Shutdown due to webhooks request") != NULL)
      // {
      //   Popup_pthread_setdata(1000, 0, "notify_klippy_disconnected,Please shut down and restart");
      //   uart_pthread_cmddata_send(POPUP, 0X01, 0XFF, 1);
      //   g_klipper_abnormal_state_code = -1;
      // }
      cJSON *Lo_disconnect = cJSON_GetObjectItem(lo_root_cjson, "method");
      if (Lo_disconnect != NULL){
        // ///printf("Lo_disconnect:%s \n", Lo_disconnect->valuestring);
        // lancaigang260324: Klippy断开连接检测;
        if (strcmp(Lo_disconnect->valuestring, "notify_klippy_disconnected") == 0){
          printf("notify_klippy_disconnected\n");
          printf("notify_klippy_disconnected\n");
          printf("notify_klippy_disconnected\n");
          printf("notify_klippy_disconnected\n");
          printf("notify_klippy_disconnected\n");
          utils_common_log("[WS-RX] method=notify_klippy_disconnected G_printfinish=%d", G_printfinish); //lcg260408: 记录Klippy断开;
          if (G_printfinish != 1){
            Popup_pthread_setdata(1000, 0, "notify_klippy_disconnected,Please shut down and restart");
            uart_pthread_cmddata_send(POPUP, 0X01, 0XFF, 1);
            g_klipper_abnormal_state_code = -1;
          }
          // lancaigang260324: 打印完成后Klippy重启,显示打印完成页面;
          if (G_printfinish == 1){
            sleep(2);
            utils_clear_system_cache();
            sleep(2);
            g_printer_status_readfd = 1;
            printf("printer.restart end g_printer_status_readfd = 1;\n");
            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_tx_buffer, 0, 256);
            strcat(lo_tx_buffer, "page printfinish");
            utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
            usleep(10);
            if (G_Picsates == 1){
              memset(lo_tx_buffer, 0, 256);
              strcat(lo_tx_buffer, "vis exp0,1");
              utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
              usleep(10);
            }
            if (g_in_printing_data_st.filament_used > 1000){
              memset(lo_tx_buffer, 0, 256);
              sprintf(lo_tx_buffer, "printfinish.t2.txt=\"%d.%dm\"", (g_in_printing_data_st.filament_used / 1000), (g_in_printing_data_st.filament_used % 1000));
              utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
            }
            else{
              memset(lo_tx_buffer, 0, 256);
              sprintf(lo_tx_buffer, "printfinish.t2.txt=\"%d.%dcm\"", (g_in_printing_data_st.filament_used / 10), (g_in_printing_data_st.filament_used % 10));
              utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
            }
            usleep(10);
            memset(lo_tx_buffer, 0, 256);
            sprintf(lo_tx_buffer, "printfinish.t1.txt=\"%d H %d M\"", (g_in_printing_data_st.print_duration / 3600), ((g_in_printing_data_st.print_duration % 3600) / 60));
            utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
            g_printer_status_readfd = 1;
            pthread_mutex_unlock(&g_uart_screen_lock);
            //}
            // memset(lo_tx_buffer, 0, 256);
            // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // websocket_pthread_client_send(lo_tx_buffer);
            websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
            G_printfinish = 0;
          }
        }
        // lancaigang260324: Klippy关闭检测;
        if (strcmp(Lo_disconnect->valuestring, "notify_klippy_shutdown") == 0){
          printf("notify_klippy_shutdown\n");
          printf("notify_klippy_shutdown\n");
          printf("notify_klippy_shutdown\n");
          printf("notify_klippy_shutdown\n");
          utils_common_log("[WS-RX] method=notify_klippy_shutdown G_printfinish=%d", G_printfinish); //lcg260408: 记录Klippy关闭;
          if (G_printfinish != 1){
            Popup_pthread_setdata(1001, 0, "notify_klippy_shutdown,Please shut down and restart");
            uart_pthread_cmddata_send(POPUP, 0X01, 0XFF, 1);
            g_klipper_abnormal_state_code = -1;
            memset(lo_tx_buffer, 0, 256);
            strcat(lo_tx_buffer, "{\"id\":84848,\"method\":\"printer.info\",\"jsonrpc\":\"2.0\"}");
            websocket_pthread_client_send(lo_tx_buffer);
          }
          if (G_printfinish == 1){
            sleep(2);
            utils_clear_system_cache();
            sleep(2);
            g_printer_status_readfd = 1;
            printf("printer.restart end g_printer_status_readfd = 1;\n");
            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_tx_buffer, 0, 256);
            strcat(lo_tx_buffer, "page printfinish");
            utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
            usleep(10);
            if (G_Picsates == 1){
              memset(lo_tx_buffer, 0, 256);
              strcat(lo_tx_buffer, "vis exp0,1");
              utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
              usleep(10);
            }
            if (g_in_printing_data_st.filament_used > 1000){
              memset(lo_tx_buffer, 0, 256);
              sprintf(lo_tx_buffer, "printfinish.t2.txt=\"%d.%dm\"", (g_in_printing_data_st.filament_used / 1000), (g_in_printing_data_st.filament_used % 1000));
              utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
            }
            else{
              memset(lo_tx_buffer, 0, 256);
              sprintf(lo_tx_buffer, "printfinish.t2.txt=\"%d.%dcm\"", (g_in_printing_data_st.filament_used / 10), (g_in_printing_data_st.filament_used % 10));
              utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
            }
            usleep(10);
            memset(lo_tx_buffer, 0, 256);
            sprintf(lo_tx_buffer, "printfinish.t1.txt=\"%d H %d M\"", (g_in_printing_data_st.print_duration / 3600), ((g_in_printing_data_st.print_duration % 3600) / 60));
            utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
            g_printer_status_readfd = 1;
            pthread_mutex_unlock(&g_uart_screen_lock);
            //}
            // memset(lo_tx_buffer, 0, 256);
            // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // websocket_pthread_client_send(lo_tx_buffer);
            websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
            G_printfinish = 0;
          }
        }
      }
      // lancaigang260324: JSON错误响应检测(错误码+消息);
      //{"jsonrpc": "2.0", "error": {"code": 503, "message": "Klippy Host not connected"}, "id": 94919}
      cJSON *Lo_error = cJSON_GetObjectItem(lo_root_cjson, "error");
      if (Lo_error != NULL){
        int code400 = 0;  // lancaigang260324: 暂时屏蔽400错误码;
        cJSON *code = cJSON_GetObjectItem(Lo_error, "code");
        cJSON *message = cJSON_GetObjectItem(Lo_error, "message");
        memset(lo_tx_buffer, 0, 256);
        if (code != NULL){
          sprintf(lo_tx_buffer, "code: %d ", code->valueint);
          code400 = code->valueint;
        }
        if (code400 != 400){
          if (message != NULL){
            strcat(lo_tx_buffer, "message: ");
            strcat(lo_tx_buffer, message->valuestring);
          }
          strcat(lo_tx_buffer, ",Please shut down and restart!");
          Popup_pthread_setdata(code->valueint, 0, lo_tx_buffer);
          uart_pthread_cmddata_send(POPUP, 0X01, 0X04, 1);
        }
      }
    }
    // if(G_printfinish == 1)
    // {
    //   G_printfinish = 0;
    // }
    // printf("--g_printer_status_readfd-- : %d\n", g_printer_status_readfd);

    // lancaigang260324: ===== g_printer_status_readfd==1 待命/主页模式 =====;
    if (g_printer_status_readfd == 1 && g_klipper_abnormal_state_code != -1){
      // ///printf("--g_printer_status_readfd-- : %d\n", g_printer_status_readfd);
      if (lo_root_cjson){
        cJSON *id = cJSON_GetObjectItem(lo_root_cjson, "id");
        // lancaigang260324: 处理特定id响应;
        if (id != NULL){
          // lancaigang260324: id=35356 - klippy_state检查,非ready则发送固件重启;
          if (id->valueint == 35356){
            // ///printf("----------%d\n", id->valueint);
            cJSON *result = cJSON_GetObjectItem(lo_root_cjson, "result");
            if (result != NULL){
              cJSON *klippy_state = cJSON_GetObjectItem(result, "klippy_state");
              //{"jsonrpc": "2.0", "result": {"klippy_connected": true, "klippy_state": "ready",
              if (klippy_state != NULL){
                if (strcmp(klippy_state->valuestring, "ready") == 0){
                }
                else{
                  memset(lo_tx_buffer, 0, 256);
                  strcat(lo_tx_buffer, "{\"id\":62527,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
                  websocket_pthread_client_send(lo_tx_buffer);
                }
              }
            }
          }

          // lancaigang260324: id=81164 - 磁盘空间查询响应,更新串口屏显示;
          if (id->valueint == 81164){
            // ///printf("----------%d\n", id->valueint);
            cJSON *result = cJSON_GetObjectItem(lo_root_cjson, "result");
            if (result != NULL){
              cJSON *disk_usage = cJSON_GetObjectItem(result, "disk_usage");
              //     "disk_usage":{
              // "total":6883446784,
              // "used":5402013696,
              // "free":1389559808}
              if (disk_usage != NULL){
                cJSON *total = cJSON_GetObjectItem(disk_usage, "total");
                cJSON *used = cJSON_GetObjectItem(disk_usage, "used");
                cJSON *free = cJSON_GetObjectItem(disk_usage, "free"); //lcg260407: 修复BUG: 此处应读取"free"字段(剩余空间),原来错误地读取了"used"字段,导致free_ram实际存储已用空间,free_ram<0.3判断误判内存不足,引发U盘升级文件复制失败;
                if (total != NULL && used != NULL && free != NULL){
                  g_in_printing_data_st.total_ram = (total->valuedouble / 1024 / 1024 / 1024);
                  g_in_printing_data_st.used_ram = (used->valuedouble / 1024 / 1024 / 1024);
                  g_in_printing_data_st.free_ram = (free->valuedouble / 1024 / 1024 / 1024);
                  printf("g_in_printing_data_st.total_ram :%lf  %lf  %lf\n", g_in_printing_data_st.total_ram, g_in_printing_data_st.used_ram, g_in_printing_data_st.free_ram);
                  g_in_printing_data_st.free_ram = (g_in_printing_data_st.total_ram - 5) - (((g_in_printing_data_st.used_ram - 5) > 0) ? (g_in_printing_data_st.used_ram - 5) : 0);
                  pthread_mutex_lock(&g_uart_screen_lock);
                  memset(lo_tx_buffer, 0, 256);
                  // sprintf(lo_tx_buffer, "print.t0.txt=\"%0.1fG / %0.1fG\"", (used->valuedouble / 1024 / 1024 / 1024), (total->valuedouble / 1024 / 1024 / 1024));   //减去已有的5内存
                  sprintf(lo_tx_buffer, "print.t0.txt=\"%0.1fG / %0.1fG\"", (((g_in_printing_data_st.used_ram - 5) > 0) ? (g_in_printing_data_st.used_ram - 5) : 0), (g_in_printing_data_st.total_ram - 5));
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "print.j0.val=%d", (int)(((((g_in_printing_data_st.used_ram - 5) > 0) ? (g_in_printing_data_st.used_ram - 5) : 0) / (g_in_printing_data_st.total_ram - 5)) * 100));
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);
                }
              }
            }
          }

          // lancaigang260330: 文件复制响应,按完成文件数更新进度条;
          if (g_file_choose_data_st.stats == 1 
              && g_file_choose_data_st.total > 0
              && id->valueint > (89052 - g_file_choose_data_st.total) 
              && id->valueint <= 89052){
            //lcg260407: 暂时屏蔽进度条;
            // // lancaigang260330: 计算并更新进度百分比;
            // int Lo_progress = (id->valueint - (89052 - g_file_choose_data_st.total)) * 100 / g_file_choose_data_st.total;
            // char Lo_progress_cmd[64] = {0};
            // snprintf(Lo_progress_cmd, sizeof(Lo_progress_cmd), "update_j.val=%d", Lo_progress);
            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, Lo_progress_cmd, strlen(Lo_progress_cmd), 0, TRUE);
            // pthread_mutex_unlock(&g_uart_screen_lock);
            
            // lancaigang260330: 最后一个文件(id=89052)完成,刷新文件列表并关闭弹窗;
            if (id->valueint == 89052){
              cJSON *result = cJSON_GetObjectItem(lo_root_cjson, "result");
              if (result != NULL){
                g_file_choose_multi_local_file_st.sum = 0;
                memset(g_file_choose_multi_local_file_st.multi_fille_choosed, 0, 200);
                g_file_choose_multi_usb_file_st.sum = 0;
                memset(g_file_choose_multi_usb_file_st.multi_fille_choosed, 0, 200);
                if (g_filelist_type_choose == 1){
                  utils_usb_fddir(G_UsbPath);
                  pthread_mutex_lock(&g_uart_screen_lock);
                  utils_uart_send_string(g_uart_screen_fd, "page choose", strlen("page choose"), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);
                  //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                  utis_pusbams_state();
                  usb_pthread_usbfile_choose_send("choose");
                }
                if (g_filelist_type_choose == 2){
                  utils_local_fddir(G_LocalPath);
                  pthread_mutex_lock(&g_uart_screen_lock);
                  utils_uart_send_string(g_uart_screen_fd, "page choose", strlen("page choose"), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);
                  //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                  utis_pusbams_state();
                  Usb_pthread_localchooseSend("choose");
                }
                g_file_choose_data_st.stats = 0;
                g_file_choose_data_st.total = 0;
              }
            }
          }
          // lancaigang260324: id=11111 - 打印历史查询响应(server.history.list);
          if (id->valueint == 11111){
            int Lo_count = 0;
            int Lo_count_sum = 0;
            // ///printf("----------%d\n", id->valueint);
            cJSON *result = cJSON_GetObjectItem(lo_root_cjson, "result");
            if (result != NULL){
              cJSON *count = cJSON_GetObjectItem(result, "count");
              if (count != NULL){
                if (count->valueint > 50){
                  Lo_count = 50;
                }
                if (count->valueint < 50){
                  Lo_count = count->valueint;
                }
              }
              // ///printf("时间----------------------------\n");
              cJSON *jobs = cJSON_GetObjectItem(result, "jobs");
              cJSON *arr = NULL;
              if (jobs != NULL){
                G_hisnameset.sum = 0;
                // ///printf("时间jods----------------------------\n");
                for (Lo_count_sum = 0; Lo_count_sum < Lo_count; Lo_count_sum++){
                  arr = cJSON_GetArrayItem(jobs, Lo_count_sum);
                  if (arr != NULL){
                    cJSON *start_time = cJSON_GetObjectItem(arr, "start_time");
                    cJSON *filename = cJSON_GetObjectItem(arr, "filename");
                    cJSON *exists = cJSON_GetObjectItem(arr, "exists");
                    cJSON *status = cJSON_GetObjectItem(arr, "status");
                    cJSON *his_total_duration = cJSON_GetObjectItem(arr, "total_duration");
                    cJSON *job_id = cJSON_GetObjectItem(arr, "job_id");
                    if (job_id != NULL){
                      // ///printf("job_id： %s\n", job_id->valuestring);
                      memset(G_hisnameset.his_info[G_hisnameset.sum].job_id, 0, 20);
                      strcat(G_hisnameset.his_info[G_hisnameset.sum].job_id, job_id->valuestring);
                    }
                    // total_duration
                    if (start_time != NULL){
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
                    if (his_total_duration != NULL){
                      G_hisnameset.his_info[G_hisnameset.sum].Hour = his_total_duration->valueint / 3600;
                      G_hisnameset.his_info[G_hisnameset.sum].Min = (his_total_duration->valueint / 60) % 60;
                      G_hisnameset.his_info[G_hisnameset.sum].Second = his_total_duration->valueint % 60;
                    }
                     // lancaigang260324: 判断文件打印情况(256完成/258取消/257异常);
                    if (status != NULL){
                      if (strstr(status->valuestring, "cancelled") != NULL){
                        G_hisnameset.his_info[G_hisnameset.sum].status_pic = 258;
                        G_hisnameset.his_info[G_hisnameset.sum].status_char = 255;
                      }
                      else if (strstr(status->valuestring, "completed") != NULL){
                        G_hisnameset.his_info[G_hisnameset.sum].status_pic = 256;
                        G_hisnameset.his_info[G_hisnameset.sum].status_char = 253;
                      }
                      else{
                        G_hisnameset.his_info[G_hisnameset.sum].status_pic = 257;
                        G_hisnameset.his_info[G_hisnameset.sum].status_char = 254;
                      }
                    }
                    if (filename != NULL){
                      ////////////////
                      memset(G_hisnameset.his_info[G_hisnameset.sum].name, 0, 64);
                      memset(G_hisnameset.his_info[G_hisnameset.sum].printname, 0, 64);
                      memset(lo_tx_buffer, 0, 256);
                      strcat(lo_tx_buffer, filename->valuestring);
                      strcat(G_hisnameset.his_info[G_hisnameset.sum].printname, filename->valuestring);
                      memset(Lo_name, 0, 200);
                      if (strrchr(lo_tx_buffer, '/') != NULL){
                        // ///printf("lo_tx_buffer%s  \n", lo_tx_buffer);
                        char *Lo_pname = strrchr(lo_tx_buffer, '/');
                        Lo_pname++;
                        // utils_u2g(Lo_pname, strlen(Lo_pname), Lo_name, sizeof(Lo_name));
                        strcat(Lo_name, Lo_pname);
                        // ///printf("Lo_name%s %d \n", Lo_name, strlen(Lo_name));
                        for (i = 0; i < strlen(Lo_name); i++){
                          // ///printf("i%d  \n", i);
                          if (Lo_name[i + 1] == '.' && Lo_name[i + 2] == 'g' 
                              && Lo_name[i + 3] == 'c' && Lo_name[i + 4] == 'o' && Lo_name[i + 5] == 'd'){
                            // ///printf("i%d  \n", i);
                            G_hisnameset.his_info[G_hisnameset.sum].name[i] = Lo_name[i];
                            strcat(G_hisnameset.his_info[G_hisnameset.sum].name, ".gcode");
                            break;
                          }
                          else{
                            // ///printf("i%d  \n", i);
                            G_hisnameset.his_info[G_hisnameset.sum].name[i] = Lo_name[i];
                          }
                        }
                      }
                      else{
                        // ///printf("lo_tx_buffer%s  \n", lo_tx_buffer);
                        // lancaigang260324: 中文转GBK编码;
                        // utils_u2g(lo_tx_buffer, strlen(lo_tx_buffer), Lo_name, sizeof(Lo_name));
                        strcat(Lo_name, lo_tx_buffer);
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
                        for (i = 0; i < strlen(Lo_name); i++){
                          // // ///printf("i%d  \n", i);
                          if (Lo_name[i + 1] == '.' && Lo_name[i + 2] == 'g' && Lo_name[i + 3] == 'c' 
                              && Lo_name[i + 4] == 'o' && Lo_name[i + 5] == 'd'){
                            // // ///printf("i%d  \n", i);
                            G_hisnameset.his_info[G_hisnameset.sum].name[i] = Lo_name[i];
                            strcat(G_hisnameset.his_info[G_hisnameset.sum].name, ".gcode");
                            break;
                          }
                          else{
                            // // ///printf("i%d  \n", i);
                            G_hisnameset.his_info[G_hisnameset.sum].name[i] = Lo_name[i];
                            j++;
                          }
                        }
                      }
                      // ///printf("G_hisnameset.his_info[G_hisnameset.sum].name : %s\n", G_hisnameset.his_info[G_hisnameset.sum].name);
                    }
                    // lancaigang260324: 判断文件是否存在,是否可再次打印;
                    if (exists != NULL) {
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

        item = cJSON_GetObjectItem(lo_root_cjson, "method");
        // ///printf("11_dat\n");

        if (item != NULL && strcmp(item->valuestring, lo_notify_status_update_str) == 0)
        {
          // ///printf("notify_status_update\n");
          // notify_status_update
          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");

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
              //     g_in_printing_data_st.assist_speed = (int)(output_pin_fan_assist_value->valuedouble * 100);
              //   }
              // }

              if (gcode_move != NULL)
              {

                cJSON *speed_factor = cJSON_GetObjectItem(gcode_move, "speed_factor");

                cJSON *extrude_factor = cJSON_GetObjectItem(gcode_move, "extrude_factor");

                cJSON *homing_origin = cJSON_GetObjectItem(gcode_move, "homing_origin");

                if (extrude_factor != NULL)
                {

                  pthread_mutex_lock(&g_uart_screen_lock);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "flow.flowdata.txt=\"%d%%\"", (int)(extrude_factor->valuedouble * 100));
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(100);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "flow.sp.val=%d", (int)(extrude_factor->valuedouble * 100));
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);

                  g_in_printing_data_st.extrude_factor = (int)(extrude_factor->valuedouble * 100);
                }

                if (speed_factor != NULL)
                {
                  // ///printf("speed_factor\n");
                  // heater_temperature->valueint;

                  // pthread_mutex_lock(&g_uart_screen_lock);
                  // memset(lo_tx_buffer, 0, 256);
                  // sprintf(lo_tx_buffer, "speed.pr.txt=\"%d\"", (int)(speed_factor->valuedouble * 100));
                  // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  // pthread_mutex_unlock(&g_uart_screen_lock);

                  g_in_printing_data_st.max_velocity = (int)(speed_factor->valuedouble * 100);
                }
              }

              // if (fan != NULL)
              // {
              //   cJSON *speed = cJSON_GetObjectItem(fan, "speed");

              //   if (speed != NULL)
              //   {
              //     // heater_temperature->valueint;

              //     // pthread_mutex_lock(&g_uart_screen_lock);

              //     // memset(lo_tx_buffer, 0, 256);
              //     // sprintf(lo_tx_buffer, "speed.fan.txt=\"%d\"", (int)(speed->valuedouble * 100));
              //     // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

              //     // pthread_mutex_unlock(&g_uart_screen_lock);

              //     g_in_printing_data_st.speed = (int)(speed->valuedouble * 100);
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
                  if ((g_in_printing_data_st.heater_data < ((int)heater_temperature->valueint)) || (g_in_printing_data_st.heater_data > ((int)heater_temperature->valueint)))
                  {
                    g_in_printing_data_st.heater_data = heater_temperature->valueint;
                    if (G_tempunit == 0)
                    {
                      pthread_mutex_lock(&g_uart_screen_lock);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "home.t1.txt=\"%d\"", heater_temperature->valueint);
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "temperature.he1.txt=\"%d\"", heater_temperature->valueint);
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else
                    {
                      pthread_mutex_lock(&g_uart_screen_lock);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "home.t1.txt=\"%d\"", (int)(g_in_printing_data_st.heater_data * 1.8 + 32));
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "temperature.he1.txt=\"%d\"", (int)(g_in_printing_data_st.heater_data * 1.8 + 32));
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    /// ///printf("g_in_printing_data_st.extruder_data %d %d \n", (int)(g_in_printing_data_st.extruder_data * 1.8 + 32), (int)(g_in_printing_data_st.heater_data * 1.8 + 32));
                  }
                }

                if (heater_target != NULL)
                {
                  g_in_printing_data_st.heater_target = heater_target->valueint;
                  if (G_tempunit == 0)
                  {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "temperature.he.txt=\"%d\"", heater_target->valueint);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                  }
                  else
                  {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "temperature.he.txt=\"%d\"", (int)(g_in_printing_data_st.heater_target * 1.8 + 32));
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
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
                  if ((g_in_printing_data_st.extruder_data < ((int)extruder_temperature->valueint)) || (g_in_printing_data_st.extruder_data > ((int)extruder_temperature->valueint)))
                  {
                    g_in_printing_data_st.extruder_data = extruder_temperature->valueint;

                    if (G_tempunit == 0)
                    {
                      // ///printf("2222222\n");
                      pthread_mutex_lock(&g_uart_screen_lock);

                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "home.t0.txt=\"%d\"", extruder_temperature->valueint);
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "extruder.ex.val=%d", extruder_temperature->valueint);
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "monochrome.ex.val=%d", extruder_temperature->valueint);
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "filament.ex.val=%d", extruder_temperature->valueint);
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "temperature.no1.txt=\"%d\"", extruder_temperature->valueint);
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "temperature.nozz.val=%d", g_in_printing_data_st.extruder_data);
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "demo.temp.txt=\"%d\"", g_in_printing_data_st.extruder_data);
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else
                    {
                      // ///printf("2222222\n");
                      pthread_mutex_lock(&g_uart_screen_lock);

                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "home.t0.txt=\"%d\"", (int)(g_in_printing_data_st.extruder_data * 1.8 + 32));
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "extruder.ex.val=%d", (int)(g_in_printing_data_st.extruder_data * 1.8 + 32));
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "monochrome.ex.val=%d", (int)(g_in_printing_data_st.extruder_data * 1.8 + 32));
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "filament.ex.val=%d", (int)(g_in_printing_data_st.extruder_data * 1.8 + 32));
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "temperature.no1.txt=\"%d\"", (int)(g_in_printing_data_st.extruder_data * 1.8 + 32));
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "temperature.nozz.val=%d", g_in_printing_data_st.extruder_data);
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "demo.temp.txt=\"%d\"", (int)(g_in_printing_data_st.extruder_data * 1.8 + 32));
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }

                    if (G_Firstextruder == 1)
                    {

                      pthread_mutex_lock(&g_uart_screen_lock);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "check.p2.pic=%d", g_in_printing_data_st.extruder_data % 10 + 300);
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "check.p1.pic=%d", ((g_in_printing_data_st.extruder_data % 100) / 10 + 300));
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      usleep(10);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "check.p0.pic=%d", (g_in_printing_data_st.extruder_data / 100 + 300));
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      usleep(10);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                  }
                }

                if (extruder_target != NULL)
                {
                  g_in_printing_data_st.extruder_target = extruder_target->valueint;
                  if (G_tempunit == 0)
                  {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "extruder.bex.txt=\"%d\"", extruder_target->valueint);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "temperature.no.txt=\"%d\"", extruder_target->valueint);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                  }
                  else
                  {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "extruder.bex.txt=\"%d\"", (int)(g_in_printing_data_st.extruder_target * 1.8 + 32));
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "temperature.no.txt=\"%d\"", (int)(g_in_printing_data_st.extruder_target * 1.8 + 32));
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                  }
                }
              }

              // lancaigang260324: print_stats解析 - 检测是否有网页端启动的打印任务;
              cJSON *print_stats = cJSON_GetObjectItem(arr, "print_stats");
              if (print_stats != NULL)
              {
                printf("print_stats\n");

                // lancaigang260324: 打印任务检测到后点亮屏幕;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "dim=100", strlen("dim=100"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);

                cJSON *total_duration = cJSON_GetObjectItem(print_stats, "total_duration");

                if (total_duration != NULL)
                {
                  // ///printf("total_duration\n");
                  // total_duration->valueint;
                  if (total_duration->valueint > 0 & total_duration->valueint < 100)
                  {
                    if (plr_data.if_need_reprint == true && plr_data.states == 1)
                    {
                      g_printer_status_readfd = 3; // lancaigang260324: 准备打印;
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

                      // g_thumb_picture_send_flag = 1;
                      //  sleep(5);
                      // utils_uart_send_string(g_uart_screen_fd, "error", strlen("error"), 0, TRUE);

                      memset(g_in_printing_data_st.Print_name, 0, 128);
                      utils_Filename(G_TemporaryPName, g_in_printing_data_st.Print_name, 128);
                      printf("g_in_printing_data_st.Print_name:%s", g_in_printing_data_st.Print_name);

                      memset(g_in_printing_data_st.print_file_path, 0, 200);
                      utils_extractFilename(G_TemporaryPName, g_in_printing_data_st.print_file_path, 200);
                      printf("g_in_printing_data_st.print_file_path:%s\n", g_in_printing_data_st.print_file_path);

                      G_Picsates = 0;
                      printf("g_in_printing_data_st.print_file_path:%s\n", g_in_printing_data_st.print_file_path);

                      print_time_estimated_start(10);

                      sleep(5);

                      // usleep(10);
                      // char num[8] = {0x65, 0x23, 0x07, 0x07, 0xFF, 0xFF, 0xFF};
                      // Uart_pthread_cmd(num); // 通过串口发送图片
                      Usb_pthread_pic(g_in_printing_data_st.print_file_path);

                      // sleep(2);

                      // sleep(5);
                      //  g_thumb_picture_send_flag = 1;
                      //  sleep(1);
                      //  utils_uart_send_string(g_uart_screen_fd, "error", strlen("error"), 0, TRUE);
                      //  usleep(10);
                      //  memset(Lo_png, 0, 128);
                      //  sprintf(Lo_png, "/home/mks/printer_data/gcodes/%s", g_in_printing_data_st.print_file_path);

                      // memset(Lo_jpeg, 0, 128);
                      // sprintf(Lo_jpeg, "./output.jpg");

                      // pthread_mutex_lock(&g_uart_screen_lock);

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

                      // pthread_mutex_unlock(&g_uart_screen_lock);
                      // g_thumb_picture_send_flag = 0;
                      //////////////////////////////
                      // G_Bedmesh = 0; // 不调平

                      // g_in_printing_data_st.win_usb = 0;

                      // pthread_mutex_lock(&g_uart_screen_lock);

                      // utils_uart_send_string(g_uart_screen_fd, "getready.get_num.val=5", strlen("getready.get_num.val=5"), 0, TRUE);

                      // usleep(10);
                      // memset(lo_tx_buffer, 0, 256);
                      // strcat(lo_tx_buffer, "page getready"); // printing
                      // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      // usleep(10);

                      // if (G_Picsates == 1)
                      // {
                      //   // memset(lo_tx_buffer, 0, 256);
                      //   // strcat(lo_tx_buffer, "vis exp0,1");
                      //   // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      //   usleep(10);
                      // }
                      // else
                      // {
                      //   G_Picsates = 0;
                      //   // memset(lo_tx_buffer, 0, 256);
                      //   // strcat(lo_tx_buffer, "vis exp0,0");
                      //   // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      //   usleep(10);
                      // }

                      // memset(lo_tx_buffer, 0, 256);
                      // sprintf(lo_tx_buffer, "t0.txt=\"%d%%\"", 0);
                      // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                      // G_temp_real_time = 1;

                      // pthread_mutex_unlock(&g_uart_screen_lock);

                      // g_printer_status_readfd = 4; // 准备打印
                      sleep(3);
                      g_printer_status_readfd = 4;  // lancaigang260324: 切换到状态4-打印前准备;
                    }
                  }
                }
              }
            }
          }
        }

        // lancaigang260324: notify_gcode_response处理 - GCode响应消息解析;
        // {"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["// +AMSCONNECT:0"]}
        if (item != NULL && strcmp(item->valuestring, lo_notify_gcode_response_str) == 0)
        {
          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");

          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {

              // lancaigang260324: CANCEL:1 - 打印取消响应,返回主页;
              if (strstr(arr->valuestring, "CANCEL:1,") != NULL)
              {
                if (G_print_cancel_states == 1 && G_print_cancel < 15)
                {
                  G_print_cancel_states = 0;
                  G_print_cancel = 16;
                  pthread_mutex_lock(&g_uart_screen_lock);
                  utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);
                  //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                  utis_pusbams_state();
                }
              }

              // lancaigang260324: AMSCONNECT - AMS连接响应,发送p114查询状态;
              if (strstr(arr->valuestring, "AMSCONNECT") != NULL)
              {
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "{\"id\":52219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
                websocket_pthread_client_send(lo_tx_buffer);
              }

              // lancaigang260324: +P1END - 打印结束响应,设置地址0x01;
              if (strstr(arr->valuestring, "+P1END:") != NULL)
              {
                // G_timedata.sec = 3;

                G_CmdData.Addr = 0x01;
              }

              // lancaigang260324: +AMSERROR:2 - AMS未连接错误;
              if (strstr(arr->valuestring, "+AMSERROR:2") != NULL) // lancaigang260324: 未连接多色;
              {
                G_AMSstate = 0;
                utis_pusbams_state();
              }

              // lancaigang260324: dev_mode - AMS设备状态JSON解析(entry_state/park_state位操作);
              if (strstr(arr->valuestring, "dev_mode") != NULL){
                // ///printf("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n");
                // G_AMSstate = 1;
                // utis_pusbams_state();
                memset(lo_tx_buffer, 0, 256);
                strcat(lo_tx_buffer, arr->valuestring);
                memmove(lo_tx_buffer, lo_tx_buffer + 2, strlen(lo_tx_buffer) - 1);
                // ///printf("lo_tx_buffer: %s\n", lo_tx_buffer);
                cJSON *lo_ams_status_cjson = cJSON_Parse(lo_tx_buffer);
                if (lo_ams_status_cjson != NULL){
                  cJSON *active_dev_id = cJSON_GetObjectItem(lo_ams_status_cjson, "active_dev_id");
                  if (active_dev_id != NULL){
                    G_active_dev_id = active_dev_id->valueint;
                    /// ///printf("G_active_dev_id %d\n", G_active_dev_id);
                  }
                  cJSON *entry_state = cJSON_GetObjectItem(lo_ams_status_cjson, "entry_state");
                  if (entry_state != NULL && entry_state->valueint == -1){
                    G_AMSstate = 0;
                    utis_pusbams_state();
                  }
                  if (entry_state != NULL && entry_state->valueint != -1){
                    G_AMSstate = 1;
                    utis_pusbams_state();
                  }
                  if (entry_state != NULL && entry_state->valueint < 16 && entry_state->valueint >= 0){
                    G_AmsData.entry_state = entry_state->valueint;
                    // ///printf("entry_state->valueint: %d\n", G_AmsData.entry_state);
                    if ((G_AmsData.entry_state & 0B0001) == 0B0001){
                      G_AmsData.A1 = 1;
                    }
                    else{
                      G_AmsData.A1 = 0;
                    }
                    if ((G_AmsData.entry_state & 0B0010) == 0B0010){
                      G_AmsData.A2 = 1;
                    }
                    else{
                      G_AmsData.A2 = 0;
                    }
                    if ((G_AmsData.entry_state & 0B0100) == 0B0100){
                      G_AmsData.A3 = 1;
                    }
                    else{
                      G_AmsData.A3 = 0;
                    }
                    if ((G_AmsData.entry_state & 0B1000) == 0B1000){
                      G_AmsData.A4 = 1;
                    }
                    else{
                      G_AmsData.A4 = 0;
                    }
                  }
                  cJSON *park_state = cJSON_GetObjectItem(lo_ams_status_cjson, "park_state");
                  if (park_state != NULL && park_state->valueint < 16 && park_state->valueint >= 0){
                    G_AmsData.park_state = park_state->valueint;
                    if ((G_AmsData.park_state & 0B0001) == 0B0001){
                      G_AmsData.A1 = 1;
                    }
                    if ((G_AmsData.park_state & 0B0010) == 0B0010){
                      G_AmsData.A2 = 1;
                    }
                    if ((G_AmsData.park_state & 0B0100) == 0B0100){
                      G_AmsData.A3 = 1;
                    }
                    if ((G_AmsData.park_state & 0B1000) == 0B1000){
                      G_AmsData.A4 = 1;
                    }
                  }
                  if (G_AMSstate == 1){
                    if (G_AmsData.A1 == 0 && G_AmsData.A2 == 0 && G_AmsData.A3 == 0 && G_AmsData.A4 == 0){
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "filament.fil_num.val=-2", strlen("filament.fil_num.val=-2"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else{
                      if (G_AmsData.adc == 1){
                        if (G_AmsData.adc_val == 1){
                          pthread_mutex_lock(&g_uart_screen_lock);
                          utils_uart_send_string(g_uart_screen_fd, "filament.fil_num.val=1", strlen("filament.fil_num.val=1"), 0, TRUE);
                          pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                        else if (G_AmsData.adc_val == 2){
                          pthread_mutex_lock(&g_uart_screen_lock);
                          utils_uart_send_string(g_uart_screen_fd, "filament.fil_num.val=2", strlen("filament.fil_num.val=2"), 0, TRUE);
                          pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                        else if (G_AmsData.adc_val == 3){
                          pthread_mutex_lock(&g_uart_screen_lock);
                          utils_uart_send_string(g_uart_screen_fd, "filament.fil_num.val=3", strlen("filament.fil_num.val=3"), 0, TRUE);
                          pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                        else if (G_AmsData.adc_val == 4){
                          pthread_mutex_lock(&g_uart_screen_lock);
                          utils_uart_send_string(g_uart_screen_fd, "filament.fil_num.val=4", strlen("filament.fil_num.val=4"), 0, TRUE);
                          pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                        else{
                          pthread_mutex_lock(&g_uart_screen_lock);
                          utils_uart_send_string(g_uart_screen_fd, "filament.fil_num.val=0", strlen("filament.fil_num.val=0"), 0, TRUE);
                          pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                      }
                      else{
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "filament.fil_num.val=-1", strlen("filament.fil_num.val=-1"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                      }
                    }
                    if (G_AmsData.A1 != 0){
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "filament.ams1.val=1", strlen("filament.ams1.val=1"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else{
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "filament.ams1.val=0", strlen("filament.ams1.val=0"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    if (G_AmsData.A2 != 0){
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "filament.ams2.val=1", strlen("filament.ams2.val=1"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else{
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "filament.ams2.val=0", strlen("filament.ams2.val=0"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    if (G_AmsData.A3 != 0){
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "filament.ams3.val=1", strlen("filament.ams3.val=1"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else{
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "filament.ams3.val=0", strlen("filament.ams3.val=0"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    if (G_AmsData.A4 != 0){
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "filament.ams4.val=1", strlen("filament.ams4.val=1"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else{
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "filament.ams4.val=0", strlen("filament.ams4.val=0"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                  }
                  if (G_ams_ui_state == 1){
                    if (G_AmsData.A1 != 0){
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "vis CA1,1", strlen("vis CA1,1"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else{
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "vis CA1,0", strlen("vis CA1,0"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    if (G_AmsData.A2 != 0){
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "vis CA2,1", strlen("vis CA3,1"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else{
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "vis CA2,0", strlen("vis CA2,0"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    if (G_AmsData.A3 != 0){
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "vis CA3,1", strlen("vis CA3,1"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else{
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "vis CA3,0", strlen("vis CA3,0"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    if (G_AmsData.A4 != 0){
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "vis CA4,1", strlen("vis CA4,1"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else{
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "vis CA4,0", strlen("vis CA4,0"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                  }
                }
                cJSON_Delete(lo_ams_status_cjson);
              }
              // fila_exist:
              if (strstr(arr->valuestring, "fila_exist:") != NULL){
                if (strstr(arr->valuestring, "fila_exist:False") != NULL){
                  G_AmsData.adc = 0;
                }
                if (strstr(arr->valuestring, "fila_exist:True") != NULL){
                  G_AmsData.adc = 1;
                }
                if (G_HE_sensor == 1)
                {
                  G_HE_sensor = 0;
                  printf("G_HE_sensor = %d\n", G_HE_sensor);
                  if (strstr(arr->valuestring, "0.999") != NULL || strstr(arr->valuestring, "0.00") != NULL || strstr(arr->valuestring, "1.00") != NULL)
                  {
                    //main_system_reset_update_user_config(1);
                    main_reset_factory_default_config_file(1);
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=30", strlen("popup1.pop_num.val=30"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                  }
                  else
                  {
                    if (G_AmsData.adc == 0)
                    {
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                      usleep(10);
                      utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=32", strlen("popup1.pop_num.val=32"), 0, TRUE);
                      usleep(10);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else
                    {
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                      usleep(10);
                      utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=31", strlen("popup1.pop_num.val=31"), 0, TRUE);
                      usleep(10);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                  }
                }
              }

              if (strstr(arr->valuestring, "B:") != NULL && strstr(arr->valuestring, "T0:") != NULL)
              {
                memset(lo_tx_buffer, 0, 256);
                strcat(lo_tx_buffer, arr->valuestring);  // lancaigang260324: 复制温度字符串进行解析;
                //{"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["B:60.0 /60.0 T0:163.3 /200.0"]}
                for (i = 0; i < strlen(lo_tx_buffer); i++)
                {
                  // // ///printf("11111111%d  %d\n", strlen(lo_tx_buffer), i);
                  if (lo_tx_buffer[i] == '/' && i < (strlen(lo_tx_buffer) / 2))
                  {
                    Lo_data[0] = lo_tx_buffer[i + 1];
                    Lo_data[1] = lo_tx_buffer[i + 2];
                    if (lo_tx_buffer[i + 3] != '.')
                    {
                      Lo_data[2] = lo_tx_buffer[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data  heater :%s\n", Lo_data);
                    g_in_printing_data_st.heater = atoi(Lo_data);
                  }

                  memset(Lo_data, 0, 4);

                  if (lo_tx_buffer[i] == '/' && i > (strlen(lo_tx_buffer) / 2))
                  {
                    Lo_data[0] = lo_tx_buffer[i + 1];
                    Lo_data[1] = lo_tx_buffer[i + 2];
                    if (lo_tx_buffer[i + 3] != '.')
                    {
                      Lo_data[2] = lo_tx_buffer[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data extruder :%s\n", Lo_data);

                    g_in_printing_data_st.extruder = atoi(Lo_data);
                  }
                }

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "temperature.he.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater : (int)(g_in_printing_data_st.heater * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "temperature.no.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder : (int)(g_in_printing_data_st.extruder * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
              }
            }
          }
        }
      }
    }

    // lancaigang260324: ===== g_printer_status_readfd==2 手动模式 =====;
    if (g_printer_status_readfd == 2 && g_klipper_abnormal_state_code != -1)
    {

      if (lo_root_cjson)
      {
        cJSON *id = cJSON_GetObjectItem(lo_root_cjson, "id");
        // lancaigang260324: 处理id=65667/65668 - klippy状态检查响应;
        if (id != NULL)
        {
          // lancaigang260324: klippy ready则返回手动页,否则发送固件重启;
          if (id->valueint == 65667 || id->valueint == 65668)
          {
            // ///printf("----------%d\n", id->valueint);
            cJSON *result = cJSON_GetObjectItem(lo_root_cjson, "result");
            if (result != NULL)
            {
              cJSON *klippy_state = cJSON_GetObjectItem(result, "klippy_state");
              //{"jsonrpc": "2.0", "result": {"klippy_connected": true, "klippy_state": "ready",
              if (klippy_state != NULL)
              {
                if (strcmp(klippy_state->valuestring, "ready") == 0)
                {
                  websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

                  pthread_mutex_lock(&g_uart_screen_lock);
                  utils_uart_send_string(g_uart_screen_fd, "page manual", strlen("page manual"), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);
                  //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                  utis_pusbams_state();

                  g_klipper_abnormal_state_code = 0;
                  g_printer_status_readfd = 1;
                }
                else
                {
                  memset(lo_tx_buffer, 0, 256);
                  strcat(lo_tx_buffer, "{\"id\":62527,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
                  websocket_pthread_client_send(lo_tx_buffer);
                  sleep(15);

                  g_klipper_abnormal_state_code = -2;
                }
              }
            }
          }
        }
      }
    }

    // lancaigang260324: ===== g_printer_status_readfd==3 打印中模式 =====;
    if (g_printer_status_readfd == 3 && g_klipper_abnormal_state_code != -1)
    {
      if (lo_root_cjson)
      {

        item = cJSON_GetObjectItem(lo_root_cjson, "method");
        // ///printf("11_dat\n");
        // // /printf("--method-- : %s\n",item->valuestring);

        // lancaigang260324: notify_status_update处理 - 打印进度/温度/速度数据;
        if (item != NULL && strcmp(item->valuestring, lo_notify_status_update_str) == 0)
        {

          cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");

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
                  g_in_printing_data_st.Lo_speed = Lo_speed->valueint;
                }

                if (homing_origin != NULL)
                {
                  cJSON *z_offset = cJSON_GetArrayItem(homing_origin, 2);
                  if (z_offset != NULL && g_in_printing_data_st.z_offset != z_offset->valuedouble)
                  {
                    // pthread_mutex_lock(&g_uart_screen_lock);
                    // memset(lo_tx_buffer, 0, 256);
                    // sprintf(lo_tx_buffer, "offdet.z_offset.txt=\"%0.3f\"", z_offset->valuedouble);
                    // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    // pthread_mutex_unlock(&g_uart_screen_lock);
                    // usleep(50);

                    g_in_printing_data_st.z_offset = z_offset->valuedouble;

                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "offdet.z_offset.txt=\"%0.3f\"", g_in_printing_data_st.z_offset);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                  }
                }

                if (extrude_factor != NULL)
                {
                  // ///printf("extrude_factor\n");

                  pthread_mutex_lock(&g_uart_screen_lock);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "flow.flowdata.txt=\"%d%%\"", (int)(extrude_factor->valuedouble * 100));
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(100);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "flow.sp.val=%d", (int)(extrude_factor->valuedouble * 100));
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);
                  usleep(50);

                  g_in_printing_data_st.extrude_factor = (int)(extrude_factor->valuedouble * 100);
                }

                if (speed_factor != NULL)
                {
                  /// ///printf("speed_factor\n");
                  // heater_temperature->valueint;

                  g_in_printing_data_st.max_velocity = (int)round(speed_factor->valuedouble * 100);
                  g_in_printing_data_st.Lo_speed_factor = speed_factor->valuedouble;

                  pthread_mutex_lock(&g_uart_screen_lock);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.t3.txt=\"%d\"", g_in_printing_data_st.max_velocity);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(100);
                  // memset(lo_tx_buffer, 0, 256);
                  // sprintf(lo_tx_buffer, "speed.pr.txt=\"%d\"", (int)(speed_factor->valuedouble * 100));
                  // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);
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

                  g_in_printing_data_st.requestedSpeed = (g_in_printing_data_st.Lo_speed * (g_in_printing_data_st.Lo_speed_factor <= 0 ? 1 : g_in_printing_data_st.Lo_speed_factor)) / 60;

                  pthread_mutex_lock(&g_uart_screen_lock);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.mm.txt=\"(%d\"", g_in_printing_data_st.requestedSpeed);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(50);
                  pthread_mutex_unlock(&g_uart_screen_lock);
                }

                cJSON *absolute_extrude = cJSON_GetObjectItem(gcode_move, "absolute_extrude");
                if (absolute_extrude != NULL)
                {
                  g_in_printing_data_st.absolute_e = (bool)absolute_extrude->valueint;
                }

                cJSON *gcode_position = cJSON_GetObjectItem(gcode_move, "gcode_position");
                if (gcode_position != NULL)
                {
                  cJSON *x_position = cJSON_GetArrayItem(gcode_position, 0);
                  if (x_position != NULL)
                  {
                    g_in_printing_data_st.x_position = x_position->valuedouble;
                  }

                  cJSON *y_position = cJSON_GetArrayItem(gcode_position, 1);
                  if (y_position != NULL)
                  {
                    g_in_printing_data_st.y_position = y_position->valuedouble;
                  }

                  cJSON *z_position = cJSON_GetArrayItem(gcode_position, 2);
                  if (z_position != NULL)
                  {
                    g_in_printing_data_st.z_position = z_position->valuedouble;
                  }

                  cJSON *e_position = cJSON_GetArrayItem(gcode_position, 3);
                  if (e_position != NULL)
                  {
                    g_in_printing_data_st.e_position = e_position->valuedouble;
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
              //     pthread_mutex_lock(&g_uart_screen_lock);
              //     memset(lo_tx_buffer, 0, 256);
              //     sprintf(lo_tx_buffer, "printing.t4.txt=\"%d\"", (int)(speed->valuedouble * 100));
              //     utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

              //     usleep(50);

              //     // memset(lo_tx_buffer, 0, 256);
              //     // sprintf(lo_tx_buffer, "speed.fan.txt=\"%d\"", (int)(speed->valuedouble * 100));
              //     // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
              //     pthread_mutex_unlock(&g_uart_screen_lock);

              //     g_in_printing_data_st.speed = (int)(speed->valuedouble * 100);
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
                  if ((g_in_printing_data_st.heater_data < ((int)heater_temperature->valueint)) || (g_in_printing_data_st.heater_data > ((int)heater_temperature->valueint)))
                  {

                    g_in_printing_data_st.heater_data = heater_temperature->valueint;
                    // ///printf("111111111\n");
                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.t2.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater_data : g_in_printing_data_st.heater_FahData);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "temperature.he1.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater_data : g_in_printing_data_st.heater_FahData);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(50);

                    pthread_mutex_unlock(&g_uart_screen_lock);
                  }
                }

                if (heater_target != NULL)
                {

                  pthread_mutex_lock(&g_uart_screen_lock);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "temperature.he.txt=\"%d\"", heater_target->valueint);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(50);

                  pthread_mutex_unlock(&g_uart_screen_lock);

                  g_in_printing_data_st.heater_target = heater_target->valueint;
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

                  if ((g_in_printing_data_st.extruder_data < ((int)extruder_temperature->valueint)) || (g_in_printing_data_st.extruder_data > ((int)extruder_temperature->valueint)))
                  {
                    g_in_printing_data_st.extruder_data = extruder_temperature->valueint;
                    pthread_mutex_lock(&g_uart_screen_lock);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.t1.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_data : g_in_printing_data_st.extruder_FahData);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "temperature.no1.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_data : g_in_printing_data_st.extruder_FahData);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "temperature.nozz.val=%d", g_in_printing_data_st.extruder_data);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    pthread_mutex_unlock(&g_uart_screen_lock);
                  }
                }

                if (extruder_target != NULL)
                {
                  g_in_printing_data_st.extruder_target = extruder_target->valueint;
                  pthread_mutex_lock(&g_uart_screen_lock);

                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "extruder.bex.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_target : (int)(g_in_printing_data_st.extruder_target * 1.8 + 32));
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "temperature.no.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_target : (int)(g_in_printing_data_st.extruder_target * 1.8 + 32));
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                  pthread_mutex_unlock(&g_uart_screen_lock);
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
                  g_in_printing_data_st.filament_used = filament_used->valueint;
                }

                cJSON *total_duration = cJSON_GetObjectItem(print_stats, "total_duration");

                if (total_duration != NULL)
                {
                  // ///printf("total_duration\n");
                  // total_duration->valueint;
                  g_in_printing_data_st.total_duration = total_duration->valueint;
                }

                cJSON *print_duration = cJSON_GetObjectItem(print_stats, "print_duration");

                if (print_duration != NULL)
                {
                  // ///printf("print_duration\n");
                  // print_duration->valueint;
                  g_in_printing_data_st.print_duration = print_duration->valueint;
                  g_in_printing_data_st.time = print_duration->valuedouble;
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

                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_tx_buffer, 0, 256);
                    strcat(lo_tx_buffer, "page home");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    pthread_mutex_unlock(&g_uart_screen_lock);
                    //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                    utis_pusbams_state();

                    g_printer_status_readfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }

                  // cancelled取消
                  if (strcmp(state->valuestring, "cancelled") == 0)
                  {
                    clean_plr_data();

                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_tx_buffer, 0, 256);
                    strcat(lo_tx_buffer, "page home");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    pthread_mutex_unlock(&g_uart_screen_lock);
                    //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                    utis_pusbams_state();

                    websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    websocket_pthread_client_send(lo_tx_buffer);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    websocket_pthread_client_send(lo_tx_buffer);

                    g_printer_status_readfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }

                  if (strcmp(state->valuestring, "complete") == 0)
                  {
                    // run_a_gcode("SET_GCODE_OFFSET z=0");

                    G_printfinish = 0; // 1
                    Lo_countertime = 0;

                    // memset(lo_tx_buffer, 0, 256);
                    // //{\"id\":31055,\"method\":\"machine.services.restart\",\"jsonrpc\":\"2.0\",\"params\":{\"service\":\"klipper\"}}
                    // sprintf(lo_tx_buffer, "{\"id\":31055,\"method\":\"machine.services.restart\",\"jsonrpc\":\"2.0\",\"params\":{\"service\":\"klipper\"}}");
                    // websocket_pthread_client_send(lo_tx_buffer);

                    // system("systemctl restart klipper.service");

                    // sleep(1);

                    // memset(lo_tx_buffer, 0, 256);
                    // sprintf(lo_tx_buffer, "{\"id\":89918,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
                    // websocket_pthread_client_send(lo_tx_buffer);

                    printf("printer.restart g_printer_status_readfd = ;\n");

                    // sleep(15);

                    // printf("sleep 15\n");

                    clean_plr_data();

                    sleep(3);

                    // utils_clear_system_cache();

                    printf("sleep 15\n");
                    g_printer_status_readfd = 1;
                    printf("printer.restart end g_printer_status_readfd = 1;\n");

                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_tx_buffer, 0, 256);
                    strcat(lo_tx_buffer, "page printfinish");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);

                    if (G_Picsates == 1)
                    {
                      memset(lo_tx_buffer, 0, 256);
                      strcat(lo_tx_buffer, "vis exp0,1");
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      usleep(10);
                    }

                    if (g_in_printing_data_st.filament_used > 1000)
                    {
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "printfinish.t2.txt=\"%d.%dm\"", (g_in_printing_data_st.filament_used / 1000), (g_in_printing_data_st.filament_used % 1000));
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    }
                    else
                    {
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "printfinish.t2.txt=\"%d.%dcm\"", (g_in_printing_data_st.filament_used / 10), (g_in_printing_data_st.filament_used % 10));
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    }

                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printfinish.t1.txt=\"%d H %d M\"", (g_in_printing_data_st.print_duration / 3600), ((g_in_printing_data_st.print_duration % 3600) / 60));
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    g_printer_status_readfd = 1;
                    sleep(1);
                    clean_plr_data();

                    pthread_mutex_unlock(&g_uart_screen_lock);
                    //}
                    // memset(lo_tx_buffer, 0, 256);
                    // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // websocket_pthread_client_send(lo_tx_buffer);
                    websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

                    // sleep(5);

                    // utils_clear_system_cache();
                  }

                  if (strcmp(state->valuestring, "error") == 0)
                  {
                    clean_plr_data();

                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);
                    // usleep(10);
                    // utils_uart_send_string(g_uart_screen_fd, "con.y=348", strlen("con.y=348"), 0, TRUE);
                    // usleep(10);
                    // utils_uart_send_string(g_uart_screen_fd, "but.y=326", strlen("but.y=326"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);

                    // pthread_mutex_lock(&g_uart_screen_lock);
                    // memset(lo_tx_buffer, 0, 256);
                    // strcat(lo_tx_buffer, "page home");
                    // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    // pthread_mutex_unlock(&g_uart_screen_lock);

                    // memset(lo_tx_buffer, 0, 256);
                    // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // websocket_pthread_client_send(lo_tx_buffer);
                    websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    websocket_pthread_client_send(lo_tx_buffer);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    websocket_pthread_client_send(lo_tx_buffer);

                    g_printer_status_readfd = 1;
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
                  g_in_printing_data_st.file_position = file_position->valueint;
                }

                cJSON *progress = cJSON_GetObjectItem(virtual_sdcard, "progress");

                if (progress != NULL)
                {
                  // heater_temperature->valueint;

                  pthread_mutex_lock(&g_uart_screen_lock);
                  // memset(lo_tx_buffer, 0, 256);
                  // sprintf(lo_tx_buffer, "printing.t0.txt=\"%d\"", (int)(progress->valuedouble * 100));
                  // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.j0.val=%d", (int)(progress->valuedouble * 100));
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                  g_in_printing_data_st.schedule = (int)(progress->valuedouble * 100);

                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.num1.pic=%d", g_in_printing_data_st.schedule / 10 + 300);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.num2.pic=%d", (g_in_printing_data_st.schedule % 10 + 300));
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);

                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "standby.n0.pic=%d", (g_in_printing_data_st.schedule / 10) + 172);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "standby.n1.pic=%d", (g_in_printing_data_st.schedule % 10) + 172);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);

                  pthread_mutex_unlock(&g_uart_screen_lock);

                  g_in_printing_data_st.estimated_time = (int)(g_in_printing_data_st.time / progress->valuedouble);
                  // g_in_printing_data_st.remaining_time = (int)((g_in_printing_data_st.estimated_time - g_in_printing_data_st.print_duration) / (g_in_printing_data_st.max_velocity / 100));
                  // lancaigang260324: 去除速率算剩余时间;
                  g_in_printing_data_st.remaining_time = (int)((g_in_printing_data_st.estimated_time - g_in_printing_data_st.print_duration));

                  // ///printf("progress->valuedouble : %lf\n", progress->valuedouble);
                  // ///printf("g_in_printing_data_st.time : %lf\n", g_in_printing_data_st.time);
                  // ///printf("g_in_printing_data_st.max_velocity: %d\n", g_in_printing_data_st.max_velocity);

                  // ///printf("estimated_time : %d\n", g_in_printing_data_st.estimated_time);
                  // ///printf("remaining_time : %d\n", g_in_printing_data_st.remaining_time);

                  pthread_mutex_lock(&g_uart_screen_lock);

                  Lo_hour = g_in_printing_data_st.print_duration / 3600; // lancaigang260324: 打印的时间;
                  Lo_min = (g_in_printing_data_st.print_duration / 60) - (Lo_hour * 60);

                  // ///printf("Lo_hour : %d\n", Lo_hour);
                  // ///printf("Lo_min : %d\n", Lo_min);

                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.t5.txt=\"%d\"", Lo_hour);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.t6.txt=\"%d\"", Lo_min);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                  Lo_hour = g_in_printing_data_st.remaining_time / 3600;
                  Lo_min = (g_in_printing_data_st.remaining_time / 60) - (Lo_hour * 60);

                  // ///printf("Lo_hour : %d\n", Lo_hour);
                  // ///printf("Lo_min : %d\n", Lo_min);

                  if (g_in_printing_data_st.print_time_estimated_states == 1 && (g_in_printing_data_st.print_time_total > g_in_printing_data_st.print_duration))
                  {
                    g_in_printing_data_st.print_Lo_time = (g_in_printing_data_st.print_time_total - g_in_printing_data_st.print_duration); /// ((int)g_in_printing_data_st.max_velocity / 100)
                    Lo_hour = g_in_printing_data_st.print_Lo_time / 3600;
                    Lo_min = (g_in_printing_data_st.print_Lo_time / 60) - (Lo_hour * 60);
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

                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.t15.txt=\"%d\"", Lo_hour);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.t16.txt=\"%d\"", Lo_min);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                  pthread_mutex_unlock(&g_uart_screen_lock);
                }
              }
            }
          }
        }

        // {"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["// Unknown command:\"P\""]}
        if (item != NULL && strcmp(item->valuestring, lo_notify_gcode_response_str) == 0)
        {
          // printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");
          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {
              // lancaigang260324: Cmds_CmdT - 恢复完成响应,重置恢复状态;
              if (strstr(arr->valuestring, "Cmds_CmdT") != NULL)
              {
                G_RESUME_ing = 0;
                G_PAUSE_order = 0;
              }
              // lancaigang260324: ===== 暂停/恢复状态机 =====;
              // lancaigang260324: +PAUSE:x - 暂停响应(10=手动,2-9/a-g=各类自动暂停);
              if (strstr(arr->valuestring, "// +PAUSE:") != NULL)
              {
                G_RESUME = 0;
                printf("触发暂停G_RESUME = 0\n");
                // lancaigang260324: +PAUSE:10 - 手动暂停,设置暂停次数=4不再自动恢复;
                if (strstr(arr->valuestring, "// +PAUSE:10") != NULL)
                {
                  printf("手动暂停\n");  // lancaigang260324: 手动暂停日志;
                  G_PAUSE_order = 4;
                  // pthread_mutex_lock(&g_uart_screen_lock);
                  // utils_uart_send_string(g_uart_screen_fd, "b2.pic=102", strlen("b2.pic=102"), 0, TRUE);
                  // pthread_mutex_unlock(&g_uart_screen_lock);

                  if (G_print_pause_states == 1 && 2 < 15)
                  {
                    G_print_pause_states = 0;
                    G_print_pause = 16;

                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);
                    if (G_Picsates == 1)
                    {
                      memset(lo_tx_buffer, 0, 256);
                      strcat(lo_tx_buffer, "vis exp0,1");
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      usleep(10);
                    }
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "printing.b2.pic=102", strlen("printing.b2.pic=102"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                  }
                }
                else
                {
                  memset(Lo_pause, 0, 200);
                  snprintf(Lo_pause, 200, "%s", arr->valuestring);
                  printf("Lo_pause : %s\n", Lo_pause);
                  printf("非手动暂停\n");  // lancaigang260324: 自动暂停日志;
                  // lancaigang260324: 自动暂停处理 - 尝试自动恢复(4次内);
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
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);

                        G_PAUSE_order++;
                        if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL))
                        {
                          G_PAUSE_order = 3;
                        }

                        memset(lo_tx_buffer, 0, 256);
                        strcat(lo_tx_buffer, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                        websocket_pthread_client_send(lo_tx_buffer);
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
                      uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
                    }
                  }
                  // else if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL))
                  // {
                  //   printf("非恢复中暂停\n");
                  //   pthread_mutex_lock(&g_uart_screen_lock);
                  //   utils_uart_send_string(g_uart_screen_fd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                  //   pthread_mutex_unlock(&g_uart_screen_lock);

                  //   G_PAUSE_order = 4;

                  //   memset(lo_tx_buffer, 0, 256);
                  //   strcat(lo_tx_buffer, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                  //   websocket_pthread_client_send(lo_tx_buffer);
                  //   G_notresume = 1;
                  //   G_RESUME_ing = 1;
                  // }
                  else
                  {
                    printf("不需要恢复的暂停\n");
                    G_PAUSE_order = 4;
                    Popup_pthread_setdata(1003, 2, arr->valuestring);
                    uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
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
                if (G_PAUSE_order == 4 && G_notresume != 1) // lancaigang260324: 不显示恢复弹窗;
                {
                  printf("第四次恢复开始\n");
                  // G_PAUSE_order = 1;
                  pthread_mutex_lock(&g_uart_screen_lock);
                  utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);
                }
                G_notresume = 0;
              }
              if (strncmp(arr->valuestring, "// +RESUME:0,", 12) == 0) // lancaigang260324: 恢复不成功;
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
                //     pthread_mutex_lock(&g_uart_screen_lock);
                //     utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);
                //     if (G_Picsates == 1)
                //     {
                //       memset(lo_tx_buffer, 0, 256);
                //       strcat(lo_tx_buffer, "vis exp0,1");
                //       utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                //       usleep(10);
                //     }
                //     usleep(10);
                //     utils_uart_send_string(g_uart_screen_fd, "printing.b2.pic=103", strlen("printing.b2.pic=103"), 0, TRUE);
                //     pthread_mutex_unlock(&g_uart_screen_lock);
                //   }
                //   G_PAUSE_order = 0;
                //   G_RESUME = 0;
                // }
                if (G_PAUSE_order < 4) // G_RESUME_pause == 1 &&
                {
                  printf("恢复中暂停且次数小于4\n");

                  pthread_mutex_lock(&g_uart_screen_lock);
                  utils_uart_send_string(g_uart_screen_fd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);

                  G_PAUSE_order++;

                  memset(lo_tx_buffer, 0, 256);
                  strcat(lo_tx_buffer, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                  websocket_pthread_client_send(lo_tx_buffer);
                  G_RESUME_ing = 1;
                  G_notresume = 1;
                }
                else
                {
                  printf("不需要恢复的暂停\n");
                  G_PAUSE_order = 4;
                  Popup_pthread_setdata(1003, 2, Lo_pause);
                  uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
                }
                G_RESUME_pause = 0;
                // else
                // {
                //   G_RESUME_pause = 0;
                //   printf("不需要恢复的暂停\n");
                //   G_PAUSE_order = 4;
                //   Popup_pthread_setdata(1003, 2, arr->valuestring);
                //   uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
                // }
              }
              if (strncmp(arr->valuestring, "// +RESUME:2,", 12) == 0) // lancaigang260324: 恢复成功;
              {
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                // G_PAUSE = 0;
                G_RESUME_ing = 0;
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);

                if (G_RESUME == 1) //&& G_RESUME_pause != 1
                {
                  printf("第四次恢复结束\n");
                  pthread_mutex_lock(&g_uart_screen_lock);
                  utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);
                  if (G_Picsates == 1)
                  {
                    memset(lo_tx_buffer, 0, 256);
                    strcat(lo_tx_buffer, "vis exp0,1");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                  }
                  usleep(10);
                  utils_uart_send_string(g_uart_screen_fd, "printing.b2.pic=103", strlen("printing.b2.pic=103"), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);

                  G_PAUSE_order = 0;
                  G_RESUME = 0;
                }
                // else
                // {
                //   printf("不需要恢复的暂停\n");
                //   G_PAUSE_order = 4;
                //   Popup_pthread_setdata(1003, 2, arr->valuestring);
                //   uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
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
              //     pthread_mutex_lock(&g_uart_screen_lock);
              //     utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);
              //     if (G_Picsates == 1)
              //     {
              //       memset(lo_tx_buffer, 0, 256);
              //       strcat(lo_tx_buffer, "vis exp0,1");
              //       utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
              //       usleep(10);
              //     }
              //     usleep(10);
              //     utils_uart_send_string(g_uart_screen_fd, "printing.b2.pic=103", strlen("printing.b2.pic=103"), 0, TRUE);
              //     pthread_mutex_unlock(&g_uart_screen_lock);

              //     G_PAUSE_order = 0;
              //     G_RESUME = 0;
              //   }
              // }

              if (strstr(arr->valuestring, "B:") != NULL && strstr(arr->valuestring, "T0:") != NULL)
              {
                memset(lo_tx_buffer, 0, 256);
                strcat(lo_tx_buffer, arr->valuestring);  // lancaigang260324: 复制温度字符串进行解析;
                //{"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["B:60.0 /60.0 T0:163.3 /200.0"]}
                for (i = 0; i < strlen(lo_tx_buffer); i++)
                {
                  // // ///printf("11111111%d  %d\n", strlen(lo_tx_buffer), i);
                  if (lo_tx_buffer[i] == '/' && i < (strlen(lo_tx_buffer) / 2))
                  {
                    Lo_data[0] = lo_tx_buffer[i + 1];
                    Lo_data[1] = lo_tx_buffer[i + 2];
                    if (lo_tx_buffer[i + 3] != '.')
                    {
                      Lo_data[2] = lo_tx_buffer[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data  heater :%s\n", Lo_data);
                    g_in_printing_data_st.heater = atoi(Lo_data);
                  }

                  memset(Lo_data, 0, 4);

                  if (lo_tx_buffer[i] == '/' && i > (strlen(lo_tx_buffer) / 2))
                  {
                    Lo_data[0] = lo_tx_buffer[i + 1];
                    Lo_data[1] = lo_tx_buffer[i + 2];
                    if (lo_tx_buffer[i + 3] != '.')
                    {
                      Lo_data[2] = lo_tx_buffer[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data extruder :%s\n", Lo_data);

                    g_in_printing_data_st.extruder = atoi(Lo_data);
                  }
                }

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "temperature.he.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater : (int)(g_in_printing_data_st.heater * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "temperature.no.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder : (int)(g_in_printing_data_st.extruder * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
              }
            }
          }
        }
      }
    }

    // lancaigang260324: ===== g_printer_status_readfd==4/44 打印前准备(喷头加热/清理喷嘴/调平) =====;
    // lancaigang260324: 4与44区分: 4=首次进入发送命令, 44=命令已发送等待结果;
    if ((g_printer_status_readfd == 4 && g_klipper_abnormal_state_code != -1) || (g_printer_status_readfd == 44 && g_klipper_abnormal_state_code != -1))
    {
      // printf("--g_printer_status_readfd-- : %d\n", g_printer_status_readfd);
      if (lo_root_cjson)
      {

        item = cJSON_GetObjectItem(lo_root_cjson, "method");

        if (item != NULL && strcmp(item->valuestring, lo_notify_status_update_str) == 0)
        {
          cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");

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
                  pthread_mutex_lock(&g_uart_screen_lock);

                  // utils_uart_send_string(g_uart_screen_fd, "vis t2,0", strlen("vis t2,0"), 0, TRUE);
                  // usleep(10);
                  // utils_uart_send_string(g_uart_screen_fd, "getready.p0.pic=90", strlen("getready.p0.pic=90"), 0, TRUE);
                  // usleep(10);

                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.cname.txt=\"%s\"", g_in_printing_data_st.Print_name);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printfinish.fname.txt=\"%s\"", g_in_printing_data_st.Print_name);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "standby.sname.txt=\"%s\"", g_in_printing_data_st.Print_name);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.t1.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_data : g_in_printing_data_st.extruder_FahData);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.t2.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater_data : g_in_printing_data_st.heater_FahData);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  if (g_in_printing_data_st.max_velocity == 0)
                  {
                    g_in_printing_data_st.max_velocity = 100;
                  } // lancaigang260324: 未定义打印速度就是正常100;
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.t3.txt=\"%d\"", g_in_printing_data_st.max_velocity);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  // memset(lo_tx_buffer, 0, 256);
                  // sprintf(lo_tx_buffer, "speed.pr.txt=\"%d\"", g_in_printing_data_st.max_velocity);
                  // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  // usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.t4.txt=\"0\"");
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  // memset(lo_tx_buffer, 0, 256);
                  // sprintf(lo_tx_buffer, "speed.fan.txt=\"0\"");
                  // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  // usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.b2.pic=103");
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                  // usleep(10);
                  // utils_uart_send_string(g_uart_screen_fd, "printing.t0.txt=\"0\"", strlen("printing.t0.txt=\"0\""), 0, TRUE);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.num1.pic=%d", 300);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.num2.pic=%d", 300);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);

                  usleep(10);
                  utils_uart_send_string(g_uart_screen_fd, "printing.j0.val=0", strlen("printing.j0.val=0"), 0, TRUE);

                  usleep(10);
                  utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);

                  usleep(10);
                  utils_uart_send_string(g_uart_screen_fd, "offdet.z_offset.txt=\"0.000\"", strlen("offdet.z_offset.txt=\"0.000\""), 0, TRUE);
                  g_in_printing_data_st.z_offset = 0.000;

                  if (G_Picsates == 1)
                  {
                    memset(lo_tx_buffer, 0, 256);
                    strcat(lo_tx_buffer, "vis exp0,1");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                  }

                  pthread_mutex_unlock(&g_uart_screen_lock);

                  g_printer_status_readfd = 3;
                }

                cJSON *state = cJSON_GetObjectItem(print_stats, "state");
                cJSON *message = cJSON_GetObjectItem(print_stats, "message");

                // "state": "error",
                if (state != NULL)
                {

                  if (strcmp(state->valuestring, "standby") == 0)
                  {
                    clean_plr_data();

                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_tx_buffer, 0, 256);
                    strcat(lo_tx_buffer, "page home");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    pthread_mutex_unlock(&g_uart_screen_lock);

                    g_printer_status_readfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }

                  if (strcmp(state->valuestring, "cancelled") == 0)
                  {
                    clean_plr_data();
                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_tx_buffer, 0, 256);
                    strcat(lo_tx_buffer, "page home");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    // memset(lo_tx_buffer, 0, 256);
                    // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // websocket_pthread_client_send(lo_tx_buffer);
                    websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

                    pthread_mutex_unlock(&g_uart_screen_lock);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    websocket_pthread_client_send(lo_tx_buffer);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    websocket_pthread_client_send(lo_tx_buffer);

                    g_printer_status_readfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }
                  if (strcmp(state->valuestring, "complete") == 0)
                  {
                    clean_plr_data();
                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_tx_buffer, 0, 256);
                    strcat(lo_tx_buffer, "page home");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    // memset(lo_tx_buffer, 0, 256);
                    // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // websocket_pthread_client_send(lo_tx_buffer);
                    websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

                    pthread_mutex_unlock(&g_uart_screen_lock);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    websocket_pthread_client_send(lo_tx_buffer);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    websocket_pthread_client_send(lo_tx_buffer);

                    g_printer_status_readfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }
                  if (strcmp(state->valuestring, "error") == 0)
                  {
                    clean_plr_data();
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);
                    // usleep(10);
                    // utils_uart_send_string(g_uart_screen_fd, "con.y=348", strlen("con.y=348"), 0, TRUE);
                    // usleep(10);
                    // utils_uart_send_string(g_uart_screen_fd, "but.y=326", strlen("but.y=326"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);

                    // pthread_mutex_lock(&g_uart_screen_lock);
                    // memset(lo_tx_buffer, 0, 256);
                    // strcat(lo_tx_buffer, "page home");
                    // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    // pthread_mutex_unlock(&g_uart_screen_lock);

                    // memset(lo_tx_buffer, 0, 256);
                    // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // websocket_pthread_client_send(lo_tx_buffer);
                    websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    websocket_pthread_client_send(lo_tx_buffer);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    websocket_pthread_client_send(lo_tx_buffer);

                    g_printer_status_readfd = 1;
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
                  g_in_printing_data_st.heater_target = heater_target->valueint;
                }
                if (extruder_target != NULL)
                {
                  g_in_printing_data_st.extruder_target = extruder_target->valueint;
                }

                cJSON *heater_temperature = cJSON_GetObjectItem(heater_bed, "temperature");
                cJSON *extruder_temperature = cJSON_GetObjectItem(extruder, "temperature");

                if (heater_temperature != NULL)
                {
                  g_in_printing_data_st.heater_data = heater_temperature->valueint;
                }
                if (extruder_temperature != NULL)
                {
                  g_in_printing_data_st.extruder_data = extruder_temperature->valueint;
                }
                Lo_int = (int)((200 - (abs((140 - g_in_printing_data_st.extruder_data)) + abs((60 - g_in_printing_data_st.heater_data)))) * 0.47);
                if (g_in_printing_data_st.levelling_bed_temperature != 0)
                {
                  Lo_int = (int)((200 - (abs((140 - g_in_printing_data_st.extruder_data)) + abs((g_in_printing_data_st.levelling_bed_temperature - g_in_printing_data_st.heater_data)))) * 0.47);
                }

                if (Lo_int < 95) // lancaigang260324: 防止百分比回退;
                {
                  pthread_mutex_lock(&g_uart_screen_lock);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "t0.txt=\"%d%%\"", (Lo_int < 0) ? 0 : Lo_int);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);
                }
              }
            }
          }
        }

        if (item != NULL && strcmp(item->valuestring, lo_notify_gcode_response_str) == 0)
        {

          cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");

          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {

              if (strstr(arr->valuestring, "Unable to open file") != NULL || strstr(arr->valuestring, "No trigger on probe after full movement") != NULL || strstr(arr->valuestring, "No trigger on x after full movement") != NULL || strstr(arr->valuestring, "No trigger on y after full movement") != NULL || strstr(arr->valuestring, "No trigger on z after full movement") != NULL || strstr(arr->valuestring, "Probe samples exceed samples_tolerance") != NULL)
              {
                clean_plr_data();
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);

                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                websocket_pthread_client_send(lo_tx_buffer);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                websocket_pthread_client_send(lo_tx_buffer);

                g_printer_status_readfd = 1;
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
                //   pthread_mutex_lock(&g_uart_screen_lock);
                //   memset(lo_tx_buffer, 0, 256);
                //   sprintf(lo_tx_buffer, "t0.txt=\"%d%%\"", 98);
                //   utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                //   usleep(10);
                //   utils_uart_send_string(g_uart_screen_fd, "vis t0,0", strlen("vis t0,0"), 0, TRUE);
                //   usleep(10);
                //   utils_uart_send_string(g_uart_screen_fd, "getready.get_num.val=7", strlen("getready.get_num.val=7"), 0, TRUE);
                //   usleep(10);
                //   utils_uart_send_string(g_uart_screen_fd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                //   usleep(10);
                //   memset(lo_tx_buffer, 0, 256);
                //   sprintf(lo_tx_buffer, "t1.txt=\"%d%%\"", 0);
                //   utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                //   pthread_mutex_unlock(&g_uart_screen_lock);

                //   g_printer_status_readfd = 6;
                //   Lo_num = 0; // lancaigang260324: 调平百分比归零;
                // }
              }
              if (strstr(arr->valuestring, "Cmds_CmdT") != NULL)
              {
                G_RESUME_ing = 0;
                G_PAUSE_order = 0;
              }
              // lancaigang260324: 暂停判断 - 进线超时先恢复一次;
              //  lancaigang260324: 暂停判断备用;
              if (strstr(arr->valuestring, "// +PAUSE:") != NULL)
              {
                G_RESUME = 0;
                printf("触发暂停G_RESUME = 0\n");
                if (strstr(arr->valuestring, "// +PAUSE:10") != NULL)
                {
                  printf("手动暂停\n");  // lancaigang260324: 手动暂停日志;
                  G_PAUSE_order = 4;
                  // pthread_mutex_lock(&g_uart_screen_lock);
                  // utils_uart_send_string(g_uart_screen_fd, "b2.pic=102", strlen("b2.pic=102"), 0, TRUE);
                  // pthread_mutex_unlock(&g_uart_screen_lock);

                  if (G_print_pause_states == 1 && G_print_pause < 15)
                  {
                    G_print_pause_states = 0;
                    G_print_pause = 16;

                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);
                    if (G_Picsates == 1)
                    {
                      memset(lo_tx_buffer, 0, 256);
                      strcat(lo_tx_buffer, "vis exp0,1");
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      usleep(10);
                    }
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "printing.b2.pic=102", strlen("printing.b2.pic=102"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                  }
                }
                else
                {
                  memset(Lo_pause, 0, 200);
                  snprintf(Lo_pause, 200, "%s", arr->valuestring);
                  printf("Lo_pause : %s\n", Lo_pause);
                  printf("非手动暂停\n");  // lancaigang260324: 自动暂停日志;
                  // lancaigang260324: 自动暂停处理 - 尝试自动恢复(4次内);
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
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);

                        G_PAUSE_order++;
                        if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL))
                        {
                          G_PAUSE_order = 3;
                        }

                        memset(lo_tx_buffer, 0, 256);
                        strcat(lo_tx_buffer, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                        websocket_pthread_client_send(lo_tx_buffer);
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
                      uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
                    }
                  }
                  // else if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL))
                  // {
                  //   printf("非恢复中暂停\n");
                  //   pthread_mutex_lock(&g_uart_screen_lock);
                  //   utils_uart_send_string(g_uart_screen_fd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                  //   pthread_mutex_unlock(&g_uart_screen_lock);

                  //   G_PAUSE_order = 4;

                  //   memset(lo_tx_buffer, 0, 256);
                  //   strcat(lo_tx_buffer, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                  //   websocket_pthread_client_send(lo_tx_buffer);
                  //   G_notresume = 1;
                  //   G_RESUME_ing = 1;
                  // }
                  else
                  {
                    printf("不需要恢复的暂停\n");
                    G_PAUSE_order = 4;
                    Popup_pthread_setdata(1003, 2, arr->valuestring);
                    uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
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
                if (G_PAUSE_order == 4 && G_notresume != 1) // lancaigang260324: 不显示恢复弹窗;
                {
                  printf("第四次恢复开始\n");
                  // G_PAUSE_order = 1;
                  pthread_mutex_lock(&g_uart_screen_lock);
                  utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);
                }
                G_notresume = 0;
              }
              if (strncmp(arr->valuestring, "// +RESUME:0,", 12) == 0) // lancaigang260324: 恢复不成功;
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
                //     pthread_mutex_lock(&g_uart_screen_lock);
                //     utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);
                //     if (G_Picsates == 1)
                //     {
                //       memset(lo_tx_buffer, 0, 256);
                //       strcat(lo_tx_buffer, "vis exp0,1");
                //       utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                //       usleep(10);
                //     }
                //     usleep(10);
                //     utils_uart_send_string(g_uart_screen_fd, "printing.b2.pic=103", strlen("printing.b2.pic=103"), 0, TRUE);
                //     pthread_mutex_unlock(&g_uart_screen_lock);
                //   }
                //   G_PAUSE_order = 0;
                //   G_RESUME = 0;
                // }
                if (G_PAUSE_order < 4) // G_RESUME_pause == 1 &&
                {
                  printf("恢复中暂停且次数小于4\n");

                  pthread_mutex_lock(&g_uart_screen_lock);
                  utils_uart_send_string(g_uart_screen_fd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);

                  G_PAUSE_order++;

                  memset(lo_tx_buffer, 0, 256);
                  strcat(lo_tx_buffer, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                  websocket_pthread_client_send(lo_tx_buffer);
                  G_RESUME_ing = 1;
                  G_notresume = 1;
                }
                else
                {
                  printf("不需要恢复的暂停\n");
                  G_PAUSE_order = 4;
                  Popup_pthread_setdata(1003, 2, Lo_pause);
                  uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
                }
                G_RESUME_pause = 0;
                // else
                // {
                //   G_RESUME_pause = 0;
                //   printf("不需要恢复的暂停\n");
                //   G_PAUSE_order = 4;
                //   Popup_pthread_setdata(1003, 2, arr->valuestring);
                //   uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
                // }
              }
              if (strncmp(arr->valuestring, "// +RESUME:2,", 12) == 0) // lancaigang260324: 恢复成功;
              {
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                // G_PAUSE = 0;
                G_RESUME_ing = 0;
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);

                if (G_RESUME == 1) //&& G_RESUME_pause != 1
                {
                  printf("第四次恢复结束\n");
                  pthread_mutex_lock(&g_uart_screen_lock);
                  utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);
                  if (G_Picsates == 1)
                  {
                    memset(lo_tx_buffer, 0, 256);
                    strcat(lo_tx_buffer, "vis exp0,1");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                  }
                  usleep(10);
                  utils_uart_send_string(g_uart_screen_fd, "printing.b2.pic=103", strlen("printing.b2.pic=103"), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);

                  G_PAUSE_order = 0;
                  G_RESUME = 0;
                }
                // else
                // {
                //   printf("不需要恢复的暂停\n");
                //   G_PAUSE_order = 4;
                //   Popup_pthread_setdata(1003, 2, arr->valuestring);
                //   uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
                // }
              }

              if (strstr(arr->valuestring, "B:") != NULL && strstr(arr->valuestring, "T0:") != NULL)
              {
                memset(lo_tx_buffer, 0, 256);
                strcat(lo_tx_buffer, arr->valuestring);  // lancaigang260324: 复制温度字符串进行解析;
                //{"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["B:60.0 /60.0 T0:163.3 /200.0"]}
                for (i = 0; i < strlen(lo_tx_buffer); i++)
                {
                  // // ///printf("11111111%d  %d\n", strlen(lo_tx_buffer), i);
                  if (lo_tx_buffer[i] == '/' && i < (strlen(lo_tx_buffer) / 2))
                  {
                    Lo_data[0] = lo_tx_buffer[i + 1];
                    Lo_data[1] = lo_tx_buffer[i + 2];
                    if (lo_tx_buffer[i + 3] != '.')
                    {
                      Lo_data[2] = lo_tx_buffer[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data  heater :%s\n", Lo_data);
                    g_in_printing_data_st.heater = atoi(Lo_data);
                  }

                  memset(Lo_data, 0, 4);

                  if (lo_tx_buffer[i] == '/' && i > (strlen(lo_tx_buffer) / 2))
                  {
                    Lo_data[0] = lo_tx_buffer[i + 1];
                    Lo_data[1] = lo_tx_buffer[i + 2];
                    if (lo_tx_buffer[i + 3] != '.')
                    {
                      Lo_data[2] = lo_tx_buffer[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data extruder :%s\n", Lo_data);

                    g_in_printing_data_st.extruder = atoi(Lo_data);
                  }
                }

                // pthread_mutex_lock(&g_uart_screen_lock);
                // memset(lo_tx_buffer, 0, 256);
                // sprintf(lo_tx_buffer, "temperature.he.txt=\"%d\"", g_in_printing_data_st.heater);
                // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                // pthread_mutex_unlock(&g_uart_screen_lock);
                // pthread_mutex_lock(&g_uart_screen_lock);
                // memset(lo_tx_buffer, 0, 256);
                // sprintf(lo_tx_buffer, "temperature.no.txt=\"%d\"", g_in_printing_data_st.extruder);
                // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                // pthread_mutex_unlock(&g_uart_screen_lock);

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "temperature.he.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater : (int)(g_in_printing_data_st.heater * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "temperature.no.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder : (int)(g_in_printing_data_st.extruder * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
              }

              if ((strstr(arr->valuestring, "HOMEING_State=1") != NULL)) //(strstr(arr->valuestring, "homing_override_end") != NULL) ||
              {

                if (G_Bedmesh == 1)
                {
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "{\"id\":51207,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"TP_PUT\"}}");
                  websocket_pthread_client_send(lo_tx_buffer);
                  sleep(5);

                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "{\"id\":51507,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G30\"}}");
                  websocket_pthread_client_send(lo_tx_buffer);

                  sleep(5);

                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "{\"id\":51512,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"TP_OUT\"}}");
                  websocket_pthread_client_send(lo_tx_buffer);

                  pthread_mutex_lock(&g_uart_screen_lock);

                  // utils_uart_send_string(g_uart_screen_fd, "vis t0,0", strlen("vis t0,0"), 0, TRUE);
                  // usleep(10);
                  utils_uart_send_string(g_uart_screen_fd, "getready.get_num.val=3", strlen("getready.get_num.val=3"), 0, TRUE);
                  usleep(10);
                  // utils_uart_send_string(g_uart_screen_fd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                  // usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "t1.txt=\"%d%%\"", 0);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                  pthread_mutex_unlock(&g_uart_screen_lock);
                  g_printer_status_readfd = 5;
                  Lo_num = 0; // lancaigang260324: 调平百分比归零;
                }
                else
                {

                  pthread_mutex_lock(&g_uart_screen_lock);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "t0.txt=\"%d%%\"", 98);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  // utils_uart_send_string(g_uart_screen_fd, "vis t0,0", strlen("vis t0,0"), 0, TRUE);
                  // usleep(10);
                  utils_uart_send_string(g_uart_screen_fd, "getready.get_num.val=7", strlen("getready.get_num.val=7"), 0, TRUE);
                  usleep(10);
                  // utils_uart_send_string(g_uart_screen_fd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                  // usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "t1.txt=\"%d%%\"", 0);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                  pthread_mutex_unlock(&g_uart_screen_lock);

                  // 123123
                  if (g_in_printing_data_st.win_usb != 0)
                  {
                    uart_pthread_cmddata_send(WEBSOCKET, 0X00, 0X01, 1);
                  }
                  g_printer_status_readfd = 6;
                  Lo_num = 0; // lancaigang260324: 调平百分比归零;
                }
              }
            }
          }
        }
      }

      L_levelling_bed_temperature = 60;
      if (g_in_printing_data_st.levelling_bed_temperature != 0)
      {
        L_levelling_bed_temperature = g_in_printing_data_st.levelling_bed_temperature;
      }
      printf(" L_levelling_bed_temperature = %d\n", L_levelling_bed_temperature);
      printf(" g_in_printing_data_st.levelling_bed_temperature = %d\n", g_in_printing_data_st.levelling_bed_temperature);
      printf(" g_in_printing_data_st.heater_data = %d\n", g_in_printing_data_st.heater_data);
      printf(" L_levelling_bed_temperature = %d\n", L_levelling_bed_temperature);
      printf(" g_in_printing_data_st.extruder_data = %d\n", g_in_printing_data_st.extruder_data);

      if (g_in_printing_data_st.extruder_data >= 138 && g_in_printing_data_st.extruder_data <= 142 && g_in_printing_data_st.heater_data >= (L_levelling_bed_temperature - 2) && g_in_printing_data_st.heater_data <= (L_levelling_bed_temperature + 2))
      {
        if (g_in_printing_data_st.motor_cooling_wait_time_flag == 0)
        {
          g_in_printing_data_st.motor_cooling_wait_time_flag = 1;
          g_in_printing_data_st.motor_cooling_wait_time_count = 0;
        }
        if (g_printer_status_readfd == 4) // lancaigang260324: 延时60秒后关闭;
        {
          g_printer_status_readfd = 44;

          if (G_Bedmesh == 1)
          {
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "getready.get_num.val=2", strlen("getready.get_num.val=2"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
          }
          else
          {
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "getready.get_num.val=6", strlen("getready.get_num.val=6"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
          }
          sleep(2);
          memset(lo_tx_buffer, 0, 256);
          sprintf(lo_tx_buffer, "{\"id\":23107,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
          websocket_pthread_client_send(lo_tx_buffer);

          // memset(lo_tx_buffer, 0, 256);
          // sprintf(lo_tx_buffer, "{\"id\":11504,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_WIPEMOUTH\"}}");
          // websocket_pthread_client_send(lo_tx_buffer);

          sleep(11);
          memset(lo_tx_buffer, 0, 256);
          strcat(lo_tx_buffer, "{\"id\":86254,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P0 HOMEING_State=1\"}}");
          websocket_pthread_client_send(lo_tx_buffer);
        }
      }
    }

    // lancaigang260324: ===== g_printer_status_readfd==5 调平阶段 =====;
    if (g_printer_status_readfd == 5 && g_klipper_abnormal_state_code != -1)
    {
      // printf("--g_printer_status_readfd-- : %d\n", g_printer_status_readfd);
      if (lo_root_cjson)
      {

        item = cJSON_GetObjectItem(lo_root_cjson, "method");

        if (item != NULL && strcmp(item->valuestring, lo_notify_gcode_response_str) == 0)
        {
          // ///printf("notify_gcode_response\n");

          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");
          cJSON *arr = cJSON_GetArrayItem(params, 0);

          // ///printf("--arr-- : %s\n", arr->valuestring);
          if (strstr(arr->valuestring, "probe at") != NULL)
          {

            if (strncmp(arr->valuestring, Lo_compare, 22) != 0)
            {
              memset(Lo_compare, 0, 200);
              strcat(Lo_compare, arr->valuestring); // lancaigang260324: 拼接调平数据;
              if (Lo_num + 3 < 100)
              {
                Lo_num = Lo_num + 3;
              }
              pthread_mutex_lock(&g_uart_screen_lock);
              memset(lo_tx_buffer, 0, 256);
              sprintf(lo_tx_buffer, "t1.txt=\"%d%%\"", Lo_num);
              utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
              pthread_mutex_unlock(&g_uart_screen_lock);
            }
          }

          // ///printf("--arr-- : %s\n", arr->valuestring);
          if (strncmp(arr->valuestring, "// Mesh Bed Leveling Complete", 24) == 0)
          {
            memset(Lo_compare, 0, 200);
            strcat(Lo_compare, "// probe at"); // lancaigang260324: 拼接调平比较字符串;
            pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "vis t1,0", strlen("vis t1,0"), 0, TRUE);
            // usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "getready.get_num.val=4", strlen("getready.get_num.val=4"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis t2,1", strlen("vis t2,1"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            g_printer_status_readfd = 6;

            if (g_in_printing_data_st.win_usb != 0)
            {
              // 123123
              uart_pthread_cmddata_send(WEBSOCKET, 0X00, 0X01, 1);
            }
          }

          if (strstr(arr->valuestring, "Unable to open file") != NULL || strstr(arr->valuestring, "No trigger on probe after full movement") != NULL || strstr(arr->valuestring, "No trigger on x after full movement") != NULL || strstr(arr->valuestring, "No trigger on y after full movement") != NULL || strstr(arr->valuestring, "No trigger on z after full movement") != NULL || strstr(arr->valuestring, "Probe samples exceed samples_tolerance") != NULL)
          {
            clean_plr_data();
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            memset(lo_tx_buffer, 0, 256);
            sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
            websocket_pthread_client_send(lo_tx_buffer);
            memset(lo_tx_buffer, 0, 256);
            sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
            websocket_pthread_client_send(lo_tx_buffer);

            g_printer_status_readfd = 1;
            sleep(1);
            clean_plr_data();
          }
        }

        if (item != NULL && strcmp(item->valuestring, lo_notify_status_update_str) == 0)
        {

          // ///printf("notify_status_update\n");
          // ///printf("11111111111111111\n");

          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");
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
              g_in_printing_data_st.heater_data = heater_temperature->valueint;
            }
            if (extruder_temperature != NULL)
            {
              g_in_printing_data_st.extruder_data = extruder_temperature->valueint;
            }

            if (heater_target != NULL)
            {
              g_in_printing_data_st.heater_target = heater_target->valueint;
            }
            if (extruder_target != NULL)
            {
              g_in_printing_data_st.extruder_target = extruder_target->valueint;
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

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_tx_buffer, 0, 256);
                strcat(lo_tx_buffer, "page home");
                utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);

                // memset(lo_tx_buffer, 0, 256);
                // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                // websocket_pthread_client_send(lo_tx_buffer);

                // memset(lo_tx_buffer, 0, 256);
                // sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                // websocket_pthread_client_send(lo_tx_buffer);
                // memset(lo_tx_buffer, 0, 256);
                // sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                // websocket_pthread_client_send(lo_tx_buffer);

                g_printer_status_readfd = 1;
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

                uart_pthread_cmddata_send(POPUP, 0X01, 0X02, 1);

                g_printer_status_readfd = 1;
                // memset(lo_tx_buffer, 0, 256);
                // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                // websocket_pthread_client_send(lo_tx_buffer);
                websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
                sleep(1);
                clean_plr_data();
              }

              if (strcmp(state->valuestring, "cancelled") == 0)
              {
                clean_plr_data();

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_tx_buffer, 0, 256);
                strcat(lo_tx_buffer, "page home");
                utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                // memset(lo_tx_buffer, 0, 256);
                // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                // websocket_pthread_client_send(lo_tx_buffer);
                websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

                pthread_mutex_unlock(&g_uart_screen_lock);

                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                websocket_pthread_client_send(lo_tx_buffer);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                websocket_pthread_client_send(lo_tx_buffer);

                g_printer_status_readfd = 1;
                sleep(1);
                clean_plr_data();
              }

              if (strcmp(state->valuestring, "complete") == 0)
              {
                clean_plr_data();

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_tx_buffer, 0, 256);
                strcat(lo_tx_buffer, "page home");
                utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                // memset(lo_tx_buffer, 0, 256);
                // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                // websocket_pthread_client_send(lo_tx_buffer);
                websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

                pthread_mutex_unlock(&g_uart_screen_lock);

                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                websocket_pthread_client_send(lo_tx_buffer);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                websocket_pthread_client_send(lo_tx_buffer);

                g_printer_status_readfd = 1;
                sleep(1);
                clean_plr_data();
              }
            }
          }
        }
      }
    }

    // lancaigang260324: ===== g_printer_status_readfd==6 打印前加热阶段(含暂停恢复逻辑) =====;
    if (g_printer_status_readfd == 6 && g_klipper_abnormal_state_code != -1)
    {
      // printf("--g_printer_status_readfd-- : %d\n", g_printer_status_readfd);
      if (lo_root_cjson)
      {
        item = cJSON_GetObjectItem(lo_root_cjson, "method");

        if (item != NULL && strcmp(item->valuestring, lo_notify_status_update_str) == 0)
        {
          // ///printf("notify_status_update\n");
          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");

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
                  if (Lo_int < 92) // lancaigang260324: 防止百分比回退;
                  {

                    if (G_Bedmesh == 0)
                    {

                      pthread_mutex_lock(&g_uart_screen_lock);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "t1.txt=\"%d%%\"", (Lo_int < 0) ? 0 : Lo_int);
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else if (G_Bedmesh == 1)
                    {

                      pthread_mutex_lock(&g_uart_screen_lock);
                      memset(lo_tx_buffer, 0, 256);
                      sprintf(lo_tx_buffer, "t2.txt=\"%d%%\"", (Lo_int < 0) ? 0 : Lo_int);
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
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
                  pthread_mutex_lock(&g_uart_screen_lock);

                  // utils_uart_send_string(g_uart_screen_fd, "vis t2,0", strlen("vis t2,0"), 0, TRUE);
                  // usleep(10);
                  // utils_uart_send_string(g_uart_screen_fd, "getready.p0.pic=90", strlen("getready.p0.pic=90"), 0, TRUE);
                  // usleep(10);

                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.cname.txt=\"%s\"", g_in_printing_data_st.Print_name);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printfinish.fname.txt=\"%s\"", g_in_printing_data_st.Print_name);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "standby.sname.txt=\"%s\"", g_in_printing_data_st.Print_name);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.t1.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_data : g_in_printing_data_st.extruder_FahData);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.t2.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater_data : g_in_printing_data_st.heater_FahData);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  if (g_in_printing_data_st.max_velocity == 0)
                  {
                    g_in_printing_data_st.max_velocity = 100;
                  } // lancaigang260324: 未定义打印速度就是正常100;
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.t3.txt=\"%d\"", g_in_printing_data_st.max_velocity);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  // memset(lo_tx_buffer, 0, 256);
                  // sprintf(lo_tx_buffer, "speed.pr.txt=\"%d\"", g_in_printing_data_st.max_velocity);
                  // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  // usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.t4.txt=\"0\"");
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  // memset(lo_tx_buffer, 0, 256);
                  // sprintf(lo_tx_buffer, "speed.fan.txt=\"0\"");
                  // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  // usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.b2.pic=103");
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                  // usleep(10);
                  // utils_uart_send_string(g_uart_screen_fd, "printing.t0.txt=\"0\"", strlen("printing.t0.txt=\"0\""), 0, TRUE);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.num1.pic=%d", 300);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.num2.pic=%d", 300);
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(10);

                  usleep(10);
                  utils_uart_send_string(g_uart_screen_fd, "printing.j0.val=0", strlen("printing.j0.val=0"), 0, TRUE);

                  usleep(10);
                  utils_uart_send_string(g_uart_screen_fd, "offdet.z_offset.txt=\"0.000\"", strlen("offdet.z_offset.txt=\"0.000\""), 0, TRUE);
                  g_in_printing_data_st.z_offset = 0.000;

                  usleep(10);
                  utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);

                  if (G_Picsates == 1)
                  {
                    memset(lo_tx_buffer, 0, 256);
                    strcat(lo_tx_buffer, "vis exp0,1");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                  }

                  pthread_mutex_unlock(&g_uart_screen_lock);

                  g_printer_status_readfd = 3;
                }

                cJSON *state = cJSON_GetObjectItem(print_stats, "state");

                if (state != NULL)
                {

                  if (strcmp(state->valuestring, "standby") == 0)
                  {
                    clean_plr_data();

                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_tx_buffer, 0, 256);
                    strcat(lo_tx_buffer, "page home");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    pthread_mutex_unlock(&g_uart_screen_lock);

                    // memset(lo_tx_buffer, 0, 256);
                    // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // websocket_pthread_client_send(lo_tx_buffer);

                    // memset(lo_tx_buffer, 0, 256);
                    // sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    // websocket_pthread_client_send(lo_tx_buffer);
                    // memset(lo_tx_buffer, 0, 256);
                    // sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    // websocket_pthread_client_send(lo_tx_buffer);

                    g_printer_status_readfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }

                  if (strcmp(state->valuestring, "cancelled") == 0)
                  {
                    clean_plr_data();
                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_tx_buffer, 0, 256);
                    strcat(lo_tx_buffer, "page home");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);

                    // memset(lo_tx_buffer, 0, 256);
                    // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // websocket_pthread_client_send(lo_tx_buffer);
                    websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    websocket_pthread_client_send(lo_tx_buffer);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    websocket_pthread_client_send(lo_tx_buffer);

                    g_printer_status_readfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }
                  if (strcmp(state->valuestring, "complete") == 0)
                  {
                    clean_plr_data();
                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_tx_buffer, 0, 256);
                    strcat(lo_tx_buffer, "page home");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    // memset(lo_tx_buffer, 0, 256);
                    // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // websocket_pthread_client_send(lo_tx_buffer);
                    websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

                    pthread_mutex_unlock(&g_uart_screen_lock);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    websocket_pthread_client_send(lo_tx_buffer);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    websocket_pthread_client_send(lo_tx_buffer);

                    g_printer_status_readfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }

                  if (strcmp(state->valuestring, "error") == 0)
                  {
                    clean_plr_data();
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);
                    // usleep(10);
                    // utils_uart_send_string(g_uart_screen_fd, "con.y=348", strlen("con.y=348"), 0, TRUE);
                    // usleep(10);
                    // utils_uart_send_string(g_uart_screen_fd, "but.y=326", strlen("but.y=326"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);

                    // pthread_mutex_lock(&g_uart_screen_lock);
                    // memset(lo_tx_buffer, 0, 256);
                    // strcat(lo_tx_buffer, "page home");
                    // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    // pthread_mutex_unlock(&g_uart_screen_lock);

                    // memset(lo_tx_buffer, 0, 256);
                    // sprintf(lo_tx_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                    // websocket_pthread_client_send(lo_tx_buffer);
                    websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                    websocket_pthread_client_send(lo_tx_buffer);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                    websocket_pthread_client_send(lo_tx_buffer);

                    g_printer_status_readfd = 1;
                    sleep(1);
                    clean_plr_data();
                  }
                }
              }
            }
          }
        }

        // {"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["// Unknown command:\"P\""]}
        if (item != NULL && strcmp(item->valuestring, lo_notify_gcode_response_str) == 0)
        {
          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");

          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {
              if (strstr(arr->valuestring, "Unable to open file") != NULL || strstr(arr->valuestring, "No trigger on probe after full movement") != NULL || strstr(arr->valuestring, "No trigger on x after full movement") != NULL || strstr(arr->valuestring, "No trigger on y after full movement") != NULL || strstr(arr->valuestring, "No trigger on z after full movement") != NULL || strstr(arr->valuestring, "Probe samples exceed samples_tolerance") != NULL)
              {
                clean_plr_data();
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);

                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
                websocket_pthread_client_send(lo_tx_buffer);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
                websocket_pthread_client_send(lo_tx_buffer);

                g_printer_status_readfd = 1;
                sleep(1);
                clean_plr_data();
              }

              if (strstr(arr->valuestring, "Cmds_CmdT") != NULL)
              {
                G_RESUME_ing = 0;
                G_PAUSE_order = 0;
              }

              // lancaigang260324: 暂停判断 - 进线超时先恢复一次;
              //  lancaigang260324: 暂停判断备用;
              if (strstr(arr->valuestring, "// +PAUSE:") != NULL)
              {
                G_RESUME = 0;
                printf("触发暂停G_RESUME = 0\n");
                if (strstr(arr->valuestring, "// +PAUSE:10") != NULL)
                {
                  printf("手动暂停\n");  // lancaigang260324: 手动暂停日志;
                  G_PAUSE_order = 4;
                  // pthread_mutex_lock(&g_uart_screen_lock);
                  // utils_uart_send_string(g_uart_screen_fd, "b2.pic=102", strlen("b2.pic=102"), 0, TRUE);
                  // pthread_mutex_unlock(&g_uart_screen_lock);

                  if (G_print_pause_states == 1 && G_print_pause < 15)
                  {
                    G_print_pause_states = 0;
                    G_print_pause = 16;

                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);
                    if (G_Picsates == 1)
                    {
                      memset(lo_tx_buffer, 0, 256);
                      strcat(lo_tx_buffer, "vis exp0,1");
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      usleep(10);
                    }
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "printing.b2.pic=102", strlen("printing.b2.pic=102"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                  }
                }
                else
                {
                  memset(Lo_pause, 0, 200);
                  snprintf(Lo_pause, 200, "%s", arr->valuestring);
                  printf("Lo_pause : %s\n", Lo_pause);
                  printf("非手动暂停\n");  // lancaigang260324: 自动暂停日志;
                  // lancaigang260324: 自动暂停处理 - 尝试自动恢复(4次内);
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
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);

                        G_PAUSE_order++;
                        if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL))
                        {
                          G_PAUSE_order = 3;
                        }

                        memset(lo_tx_buffer, 0, 256);
                        strcat(lo_tx_buffer, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                        websocket_pthread_client_send(lo_tx_buffer);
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
                      uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
                    }
                  }
                  // else if ((strstr(arr->valuestring, "// +PAUSE:8") != NULL))
                  // {
                  //   printf("非恢复中暂停\n");
                  //   pthread_mutex_lock(&g_uart_screen_lock);
                  //   utils_uart_send_string(g_uart_screen_fd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                  //   pthread_mutex_unlock(&g_uart_screen_lock);

                  //   G_PAUSE_order = 4;

                  //   memset(lo_tx_buffer, 0, 256);
                  //   strcat(lo_tx_buffer, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                  //   websocket_pthread_client_send(lo_tx_buffer);
                  //   G_notresume = 1;
                  //   G_RESUME_ing = 1;
                  // }
                  else
                  {
                    printf("不需要恢复的暂停\n");
                    G_PAUSE_order = 4;
                    Popup_pthread_setdata(1003, 2, arr->valuestring);
                    uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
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
                if (G_PAUSE_order == 4 && G_notresume != 1) // lancaigang260324: 不显示恢复弹窗;
                {
                  printf("第四次恢复开始\n");
                  // G_PAUSE_order = 1;
                  pthread_mutex_lock(&g_uart_screen_lock);
                  utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);
                }
                G_notresume = 0;
              }
              if (strncmp(arr->valuestring, "// +RESUME:0,", 12) == 0) // lancaigang260324: 恢复不成功;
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
                //     pthread_mutex_lock(&g_uart_screen_lock);
                //     utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);
                //     if (G_Picsates == 1)
                //     {
                //       memset(lo_tx_buffer, 0, 256);
                //       strcat(lo_tx_buffer, "vis exp0,1");
                //       utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                //       usleep(10);
                //     }
                //     usleep(10);
                //     utils_uart_send_string(g_uart_screen_fd, "printing.b2.pic=103", strlen("printing.b2.pic=103"), 0, TRUE);
                //     pthread_mutex_unlock(&g_uart_screen_lock);
                //   }
                //   G_PAUSE_order = 0;
                //   G_RESUME = 0;
                // }
                if (G_PAUSE_order < 4) // G_RESUME_pause == 1 &&
                {
                  printf("恢复中暂停且次数小于4\n");

                  pthread_mutex_lock(&g_uart_screen_lock);
                  utils_uart_send_string(g_uart_screen_fd, "standby.n2.val++", strlen("standby.n2.val++"), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);

                  G_PAUSE_order++;

                  memset(lo_tx_buffer, 0, 256);
                  strcat(lo_tx_buffer, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
                  websocket_pthread_client_send(lo_tx_buffer);
                  G_RESUME_ing = 1;
                  G_notresume = 1;
                }
                else
                {
                  printf("不需要恢复的暂停\n");
                  G_PAUSE_order = 4;
                  Popup_pthread_setdata(1003, 2, Lo_pause);
                  uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
                }
                G_RESUME_pause = 0;
                // else
                // {
                //   G_RESUME_pause = 0;
                //   printf("不需要恢复的暂停\n");
                //   G_PAUSE_order = 4;
                //   Popup_pthread_setdata(1003, 2, arr->valuestring);
                //   uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
                // }
              }
              if (strncmp(arr->valuestring, "// +RESUME:2,", 12) == 0) // lancaigang260324: 恢复成功;
              {
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);
                // G_PAUSE = 0;
                G_RESUME_ing = 0;
                printf("pause G_resum%d,G_pause_order%d,G_RESUME_ing:%d,G_RESUME_pause%d\n", G_RESUME, G_PAUSE_order, G_RESUME_ing, G_RESUME_pause);

                if (G_RESUME == 1) //&& G_RESUME_pause != 1
                {
                  printf("第四次恢复结束\n");
                  pthread_mutex_lock(&g_uart_screen_lock);
                  utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);
                  if (G_Picsates == 1)
                  {
                    memset(lo_tx_buffer, 0, 256);
                    strcat(lo_tx_buffer, "vis exp0,1");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                  }
                  usleep(10);
                  utils_uart_send_string(g_uart_screen_fd, "printing.b2.pic=103", strlen("printing.b2.pic=103"), 0, TRUE);
                  pthread_mutex_unlock(&g_uart_screen_lock);

                  G_PAUSE_order = 0;
                  G_RESUME = 0;
                }
                // else
                // {
                //   printf("不需要恢复的暂停\n");
                //   G_PAUSE_order = 4;
                //   Popup_pthread_setdata(1003, 2, arr->valuestring);
                //   uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
                // }
              }

              if (strstr(arr->valuestring, "B:") != NULL && strstr(arr->valuestring, "T0:") != NULL)
              {
                memset(lo_tx_buffer, 0, 256);
                strcat(lo_tx_buffer, arr->valuestring);  // lancaigang260324: 复制温度字符串进行解析;
                //{"jsonrpc": "2.0", "method": "notify_gcode_response", "params": ["B:60.0 /60.0 T0:163.3 /200.0"]}
                for (i = 0; i < strlen(lo_tx_buffer); i++)
                {
                  // // ///printf("11111111%d  %d\n", strlen(lo_tx_buffer), i);
                  if (lo_tx_buffer[i] == '/' && i < (strlen(lo_tx_buffer) / 2))
                  {
                    Lo_data[0] = lo_tx_buffer[i + 1];
                    Lo_data[1] = lo_tx_buffer[i + 2];
                    if (lo_tx_buffer[i + 3] != '.')
                    {
                      Lo_data[2] = lo_tx_buffer[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data  heater :%s\n", Lo_data);
                    g_in_printing_data_st.heater = atoi(Lo_data);
                  }

                  memset(Lo_data, 0, 4);

                  if (lo_tx_buffer[i] == '/' && i > (strlen(lo_tx_buffer) / 2))
                  {
                    Lo_data[0] = lo_tx_buffer[i + 1];
                    Lo_data[1] = lo_tx_buffer[i + 2];
                    if (lo_tx_buffer[i + 3] != '.')
                    {
                      Lo_data[2] = lo_tx_buffer[i + 3];
                      Lo_data[3] = '\0';
                    }
                    else
                    {
                      Lo_data[2] = '\0';
                    }
                    // ///printf("Lo_data extruder :%s\n", Lo_data);

                    g_in_printing_data_st.extruder = atoi(Lo_data);
                  }
                }

                // pthread_mutex_lock(&g_uart_screen_lock);
                // memset(lo_tx_buffer, 0, 256);
                // sprintf(lo_tx_buffer, "temperature.he.txt=\"%d\"", g_in_printing_data_st.heater);
                // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                // pthread_mutex_unlock(&g_uart_screen_lock);
                // pthread_mutex_lock(&g_uart_screen_lock);
                // memset(lo_tx_buffer, 0, 256);
                // sprintf(lo_tx_buffer, "temperature.no.txt=\"%d\"", g_in_printing_data_st.extruder);
                // utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                // pthread_mutex_unlock(&g_uart_screen_lock);

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "temperature.he.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater : (int)(g_in_printing_data_st.heater * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "temperature.no.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder : (int)(g_in_printing_data_st.extruder * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
              }
            }
          }
        }
      }
    }

    // lancaigang260324: ===== g_printer_status_readfd==7 校准模式(SHAPER/BED_MESH) =====;
    if (g_printer_status_readfd == 7)
    {
      if (lo_root_cjson)
      {

        item = cJSON_GetObjectItem(lo_root_cjson, "method");

        if (g_in_printing_data_st.extruder_data >= 140 && g_in_printing_data_st.heater_data > 50 && G_First_calibrationNum == 2) //&& g_in_printing_data_st.extruder_data <= 142&& g_in_printing_data_st.extruder_data_sta == 1
        {

          sleep(2);
          G_First_calibrationNum = 3;
          pthread_mutex_lock(&g_uart_screen_lock);
          utils_uart_send_string(g_uart_screen_fd, "NO_num.val=3", strlen("NO_num.val=3"), 0, TRUE);
          pthread_mutex_unlock(&g_uart_screen_lock);
          usleep(1000);

          memset(lo_tx_buffer, 0, 256);
          strcat(lo_tx_buffer, "{\"id\":87245,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SHAPER_CALIBRATE\"}}");
          websocket_pthread_client_send(lo_tx_buffer);

          sleep(12);

          memset(lo_tx_buffer, 0, 256);
          strcat(lo_tx_buffer, "{\"id\":57854,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SHAPER_END\"}}");
          websocket_pthread_client_send(lo_tx_buffer);
        }

        if (g_in_printing_data_st.extruder_data >= 140 && g_in_printing_data_st.extruder_data <= 160 && G_First_calibrationNum == 4)
        {
          G_First_calibrationNum = 5;
          pthread_mutex_lock(&g_uart_screen_lock);
          utils_uart_send_string(g_uart_screen_fd, "NO_num.val=4", strlen("NO_num.val=4"), 0, TRUE);
          pthread_mutex_unlock(&g_uart_screen_lock);
          memset(lo_tx_buffer, 0, 256);
          strcat(lo_tx_buffer, "{\"id\":81413,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
          websocket_pthread_client_send(lo_tx_buffer);
          sleep(10);
          usleep(10);
          memset(lo_tx_buffer, 0, 256);
          strcat(lo_tx_buffer, "{\"id\":82213,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S0\"}}");
          websocket_pthread_client_send(lo_tx_buffer);
          usleep(1000);
          memset(lo_tx_buffer, 0, 256);
          strcat(lo_tx_buffer, "{\"id\":54564,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_WIPEMOUTH\"}}");
          websocket_pthread_client_send(lo_tx_buffer);
          usleep(1000);
          memset(lo_tx_buffer, 0, 256);
          strcat(lo_tx_buffer, "{\"id\":15434,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR\"}}");
          websocket_pthread_client_send(lo_tx_buffer);
          usleep(1000);
          memset(lo_tx_buffer, 0, 256);
          strcat(lo_tx_buffer, "{\"id\":76675,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CALIBRATE PROFILE=phrozen\"}}");
          websocket_pthread_client_send(lo_tx_buffer);
          sleep(5);
          memset(lo_tx_buffer, 0, 256);
          strcat(lo_tx_buffer, "{\"id\":50862,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_PROBE_END\"}}");
          websocket_pthread_client_send(lo_tx_buffer);
        }

        if (item != NULL && strcmp(item->valuestring, lo_notify_status_update_str) == 0)
        {

          cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");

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
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "NO_num.val=2", strlen("NO_num.val=2"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                  }
                }
              }
            }
          }
        }

        if (item != NULL && strcmp(item->valuestring, lo_notify_gcode_response_str) == 0)
        {
          // ///printf("notify_gcode_response\n");

          // ///printf("--method-- : %s\n", item->valuestring);
          cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");
          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {
              if (strstr(arr->valuestring, "B:") != NULL && strstr(arr->valuestring, "T0:") != NULL && G_First_calibrationNum == 1) //
              {
                /// ///printf("--G_First_calibrationNum-- : %d\n", G_First_calibrationNum);
                G_First_calibrationNum = 2;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "NO_num.val=2", strlen("NO_num.val=2"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
              }
              // PID parameters: pid_Kp=30.183 pid_Ki=3.658 pid_Kd=62.253
              // lancaigang260324: 第一次开机做完热敏校准后执行;
              if (strstr(arr->valuestring, "SHAPER_END") != NULL && G_First_calibrationNum == 3)
              {
                G_First_calibrationNum = 4;

                usleep(1000);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "{\"id\":53221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
                websocket_pthread_client_send(lo_tx_buffer);
                usleep(1000);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "{\"id\":12254,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
                websocket_pthread_client_send(lo_tx_buffer);
              }
              // Probe samples exceed samples_tolerance调频报错
              if (strstr(arr->valuestring, "Probe samples exceed samples_tolerance") != NULL)
              {
                Popup_pthread_setdata(1002, 1, "Probe samples exceed samples_tolerance!");

                uart_pthread_cmddata_send(POPUP, 0X01, 0X05, 1);
              }

              if (strstr(arr->valuestring, "BED_PROBE_END") != NULL)
              {
                memset(lo_tx_buffer, 0, 256);
                strcat(lo_tx_buffer, "{\"id\":86373,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SAVE_CONFIG\"}}");
                websocket_pthread_client_send(lo_tx_buffer);

                sleep(10);
                G_First_calibrationNum = 5;
                sleep(8); // 5
                g_klipper_abnormal_state_code = -2;

                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "NO_num.val=5", strlen("NO_num.val=5"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);

                // memset(lo_tx_buffer, 0, 256);
                // strcat(lo_tx_buffer, "{\"id\":65646,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
                // websocket_pthread_client_send(lo_tx_buffer);
              }
            }
          }
        }

        cJSON *id = cJSON_GetObjectItem(lo_root_cjson, "id");
        // lancaigang260324: 处理特定id响应;
        if (id != NULL)
        {
          if ((id->valueint == 65667) && G_First_calibrationNum == 5)
          {
            // ///printf("----------%d\n", id->valueint);
            cJSON *result = cJSON_GetObjectItem(lo_root_cjson, "result");
            if (result != NULL)
            {
              cJSON *klippy_state = cJSON_GetObjectItem(result, "klippy_state");
              //{"jsonrpc": "2.0", "result": {"klippy_connected": true, "klippy_state": "ready",
              if (klippy_state != NULL)
              {
                if (strcmp(klippy_state->valuestring, "ready") == 0)
                {

                  websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

                  sleep(5);

                  if (g_in_printing_data_st.print_test == 0)
                  {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    g_klipper_abnormal_state_code = 0;
                    g_printer_status_readfd = 1;
                  }
                  if (g_in_printing_data_st.print_test == 1)
                  {
                    g_in_printing_data_st.print_test = 0;

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":60415,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_PROFILE LOAD=\\\"phrozen\\\"\"}}");
                    websocket_pthread_client_send(lo_tx_buffer);

                    sleep(3);
                    G_First_print = 1;

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":72626,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"FDM_TEST.gcode\"}}");
                    websocket_pthread_client_send(lo_tx_buffer);

                    memset(g_in_printing_data_st.Print_name, 0, 128);
                    sprintf(g_in_printing_data_st.Print_name, "%s", "FDM_TEST.gcode");

                    sleep(1);

                    pthread_mutex_lock(&g_uart_screen_lock);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.cname.txt=\"%s\"", g_in_printing_data_st.Print_name);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printfinish.fname.txt=\"%s\"", g_in_printing_data_st.Print_name);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.t1.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_data : g_in_printing_data_st.extruder_FahData);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.t2.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater_data : g_in_printing_data_st.heater_FahData);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                    if (g_in_printing_data_st.max_velocity == 0)
                    {
                      g_in_printing_data_st.max_velocity = 100;
                    }
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.t3.txt=\"%d\"", g_in_printing_data_st.max_velocity);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.t4.txt=\"0\"");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.b2.pic=103");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.num1.pic=%d", 300);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.num2.pic=%d", 300);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);

                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "printing.j0.val=0", strlen("printing.j0.val=0"), 0, TRUE);

                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);

                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "offdet.z_offset.txt=\"0.000\"", strlen("offdet.z_offset.txt=\"0.000\""), 0, TRUE);
                    g_in_printing_data_st.z_offset = 0.000;

                    // // 图片
                    g_thumb_picture_send_flag = 1;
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

                    g_thumb_picture_send_flag = 0;
                    if (G_Picsates == 1)
                    {
                      memset(lo_tx_buffer, 0, 256);
                      strcat(lo_tx_buffer, "vis exp0,1");
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      usleep(10);
                    }

                    pthread_mutex_unlock(&g_uart_screen_lock);

                    g_klipper_abnormal_state_code = 0;
                    g_printer_status_readfd = 3;
                  }
                  if (g_in_printing_data_st.print_test == 2)
                  {
                    g_in_printing_data_st.print_test = 0;

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":60415,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_PROFILE LOAD=\\\"phrozen\\\"\"}}");
                    websocket_pthread_client_send(lo_tx_buffer);

                    // // 图片
                    // g_thumb_picture_send_flag = 1;
                    // sleep(2);
                    // if (Utils_pic_send("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.jpg") == 1)
                    // {
                    //   G_Picsates = 1;
                    // }
                    // else
                    // {
                    //   G_Picsates = 0;
                    // }

                    // g_thumb_picture_send_flag = 0;

                    sleep(3);
                    G_First_print = 1;

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "{\"id\":72626,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"FDM_TEST.gcode\"}}");
                    websocket_pthread_client_send(lo_tx_buffer);

                    memset(g_in_printing_data_st.Print_name, 0, 128);
                    sprintf(g_in_printing_data_st.Print_name, "%s", "FDM_TEST.gcode");

                    sleep(1);

                    pthread_mutex_lock(&g_uart_screen_lock);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.cname.txt=\"%s\"", g_in_printing_data_st.Print_name);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printfinish.fname.txt=\"%s\"", g_in_printing_data_st.Print_name);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.t1.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_data : g_in_printing_data_st.extruder_FahData);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.t2.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater_data : g_in_printing_data_st.heater_FahData);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                    if (g_in_printing_data_st.max_velocity == 0)
                    {
                      g_in_printing_data_st.max_velocity = 100;
                    }
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.t3.txt=\"%d\"", g_in_printing_data_st.max_velocity);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.t4.txt=\"0\"");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.b2.pic=103");
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.num1.pic=%d", 300);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);
                    memset(lo_tx_buffer, 0, 256);
                    sprintf(lo_tx_buffer, "printing.num2.pic=%d", 300);
                    utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                    usleep(10);

                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "printing.j0.val=0", strlen("printing.j0.val=0"), 0, TRUE);

                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);

                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "offdet.z_offset.txt=\"0.000\"", strlen("offdet.z_offset.txt=\"0.000\""), 0, TRUE);
                    g_in_printing_data_st.z_offset = 0.000;

                    g_thumb_picture_send_flag = 1;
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

                    g_thumb_picture_send_flag = 0;

                    if (G_Picsates == 1)
                    {
                      memset(lo_tx_buffer, 0, 256);
                      strcat(lo_tx_buffer, "vis exp0,1");
                      utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                      usleep(10);
                    }

                    pthread_mutex_unlock(&g_uart_screen_lock);

                    g_klipper_abnormal_state_code = 0;
                    g_printer_status_readfd = 3;
                  }
                }
                else
                {

                  // memset(lo_tx_buffer, 0, 256);
                  // strcat(lo_tx_buffer, "{\"id\":65645,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
                  // websocket_pthread_client_send(lo_tx_buffer);
                  // memset(lo_tx_buffer, 0, 256);
                  // strcat(lo_tx_buffer, "{\"id\":65646,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
                  // websocket_pthread_client_send(lo_tx_buffer);
                  memset(lo_tx_buffer, 0, 256);
                  strcat(lo_tx_buffer, "{\"id\":62127,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
                  websocket_pthread_client_send(lo_tx_buffer);
                  sleep(15);
                  // usleep(10);
                  // memset(lo_tx_buffer, 0, 256);
                  // strcat(lo_tx_buffer, "{\"id\":23571,\"method\":\"printer.restart\",\"jsonrpc\":\"2.0\"}");
                  // websocket_pthread_client_send(lo_tx_buffer);
                  // usleep(10);
                  // memset(lo_tx_buffer, 0, 256);
                  // strcat(lo_tx_buffer, "{\"id\":65777,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
                  // websocket_pthread_client_send(lo_tx_buffer);
                  // usleep(10);
                  // memset(lo_tx_buffer, 0, 256);
                  // strcat(lo_tx_buffer, "{\"id\":65888,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
                  // websocket_pthread_client_send(lo_tx_buffer);
                  g_klipper_abnormal_state_code = -2;
                }
              }
            }
          }
        }
      }
    }

    // lancaigang260324: ===== g_printer_status_readfd==9 AMS自动进料系统模式 =====;
    if (g_printer_status_readfd == 9)
    {
      // ///printf("--g_printer_status_readfd-- : %d\n", g_printer_status_readfd);

      if (lo_root_cjson)
      {

        item = cJSON_GetObjectItem(lo_root_cjson, "method");

        // lancaigang260324: G_calibration==3 - 显示喷头温度;
        if (G_calibration == 3)
        {
          pthread_mutex_lock(&g_uart_screen_lock);
          memset(lo_tx_buffer, 0, 256);
          sprintf(lo_tx_buffer, "auto.temp_data.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_data : (int)(g_in_printing_data_st.extruder_data * 1.8 + 32));
          utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
          pthread_mutex_unlock(&g_uart_screen_lock);
        }

        // lancaigang260324: G_calibration==5 - 显示热床温度;
        if (G_calibration == 5)
        {
          pthread_mutex_lock(&g_uart_screen_lock);
          memset(lo_tx_buffer, 0, 256);
          sprintf(lo_tx_buffer, "auto.temp_data.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater_data : (int)(g_in_printing_data_st.heater_data * 1.8 + 32));
          utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
          pthread_mutex_unlock(&g_uart_screen_lock);
        }

        // lancaigang260324: G_calibration==4 - 同时显示热床和喷头温度;
        if (G_calibration == 4)
        {
          pthread_mutex_lock(&g_uart_screen_lock);
          memset(lo_tx_buffer, 0, 256);
          sprintf(lo_tx_buffer, "auto.t1.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater_data : (int)(g_in_printing_data_st.heater_data * 1.8 + 32));
          utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);

          memset(lo_tx_buffer, 0, 256);
          sprintf(lo_tx_buffer, "auto.t0.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_data : (int)(g_in_printing_data_st.extruder_data * 1.8 + 32));
          utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
          usleep(10);

          pthread_mutex_unlock(&g_uart_screen_lock);

        }

        if (item != NULL && strcmp(item->valuestring, lo_notify_gcode_response_str) == 0)
        {
          cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");
          if (params != NULL)
          {
            cJSON *arr = cJSON_GetArrayItem(params, 0);
            if (arr != NULL)
            {
              // Probe samples exceed samples_tolerance调频报错
              if (strstr(arr->valuestring, "Probe samples exceed samples_tolerance") != NULL)
              {
                Popup_pthread_setdata(1002, 1, "Probe samples exceed samples_tolerance!");
                uart_pthread_cmddata_send(POPUP, 0X01, 0X05, 1);
              }

              if (strncmp(arr->valuestring, "// Klipper state: Disconnect", 24) == 0)
              {
                sleep(15);
                g_klipper_abnormal_state_code = -2;
              }
            }
          }
        }

        cJSON *id = cJSON_GetObjectItem(lo_root_cjson, "id");
        // ///printf("1111111111111111111\n");
        // lancaigang260324: 处理特定id响应;
        if (id != NULL)
        {
          // ///printf("1111111111111111111%d\n", id->valueint);
          if (id->valueint == 65667 || id->valueint == 65668)
          {
            // ///printf("----------%d\n", id->valueint);
            cJSON *result = cJSON_GetObjectItem(lo_root_cjson, "result");
            if (result != NULL)
            {
              cJSON *klippy_state = cJSON_GetObjectItem(result, "klippy_state");
              //{"jsonrpc": "2.0", "result": {"klippy_connected": true, "klippy_state": "ready",
              if (klippy_state != NULL)
              {
                if (strcmp(klippy_state->valuestring, "ready") == 0)
                {
                  websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

                  if (G_calibration == 5)
                  {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "her_data.val=1", strlen("her_data.val=1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "page herdware", strlen("page herdware"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    if (G_herdware_data.state == 0)
                    {
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "vis bed_pic,1", strlen("vis bed_pic,1"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    G_herdware_data.state = 0;
                  }
                  else
                  {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "her_data.val=0", strlen("her_data.val=0"), 0, TRUE);
                    usleep(50);
                    utils_uart_send_string(g_uart_screen_fd, "page herdware", strlen("page herdware"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    if (G_herdware_data.state == 0)
                    {

                      if (G_calibration == 1 || G_calibration == 4)
                      {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "vis auto_pic,1", strlen("vis auto_pic,1"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                      }
                      if (G_calibration == 2)
                      {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "vis res_pic,1", strlen("vis res_pic,1"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                      }
                      if (G_calibration == 3)
                      {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "vis tem_pic,1", strlen("vis tem_pic,1"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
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
                    //   utils_uart_send_string(g_uart_screen_fd, "vis auto_pic,1", strlen("vis auto_pic,1"), 0, TRUE);
                    // }
                    // if (G_herdware_data.Reson == 1)
                    // {
                    //   utils_uart_send_string(g_uart_screen_fd, "vis res_pic,1", strlen("vis res_pic,1"), 0, TRUE);
                    // }
                    // if (G_herdware_data.Temp == 1)
                    // {
                    //   utils_uart_send_string(g_uart_screen_fd, "vis tem_pic,1", strlen("vis tem_pic,1"), 0, TRUE);
                    // }
                  }

                  g_klipper_abnormal_state_code = 0;
                  g_printer_status_readfd = 1;
                  // G_Vibrate = 0;
                }
                else
                {
                  memset(lo_tx_buffer, 0, 256);
                  strcat(lo_tx_buffer, "{\"id\":62527,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
                  websocket_pthread_client_send(lo_tx_buffer);
                  sleep(15); // 15

                  g_klipper_abnormal_state_code = -2;
                }
              }
            }
          }
        }
      }
    }

    if (lo_root_cjson)
    {

      item = cJSON_GetObjectItem(lo_root_cjson, "method");
      if (item != NULL && strcmp(item->valuestring, lo_notify_status_update_str) == 0)
      {
        cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");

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
                g_in_printing_data_st.absolute_e = (bool)absolute_extrude->valueint;
              }

              cJSON *gcode_position = cJSON_GetObjectItem(gcode_move, "gcode_position");
              if (gcode_position != NULL)
              {
                cJSON *x_position = cJSON_GetArrayItem(gcode_position, 0);
                if (x_position != NULL)
                {
                  g_in_printing_data_st.x_position = x_position->valuedouble;
                }

                cJSON *y_position = cJSON_GetArrayItem(gcode_position, 1);
                if (y_position != NULL)
                {
                  g_in_printing_data_st.y_position = y_position->valuedouble;
                }

                cJSON *z_position = cJSON_GetArrayItem(gcode_position, 2);
                if (z_position != NULL)
                {
                  g_in_printing_data_st.z_position = z_position->valuedouble;
                  G_printer_position_z = g_in_printing_data_st.z_position;
                }

                cJSON *e_position = cJSON_GetArrayItem(gcode_position, 3);
                if (e_position != NULL)
                {
                  g_in_printing_data_st.e_position = e_position->valuedouble;
                }
              }
            }
          }
        }
      }

      if (item != NULL && strcmp(item->valuestring, lo_notify_gcode_response_str) == 0)
      {
        // ///printf("--method-- : %s\n", item->valuestring);
        cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");

        if (params != NULL)
        {
          // lancaigang260324: 记录终端日志;
          // log_states_logger_log(lo_websocket_rx_buffer);

          cJSON *arr = cJSON_GetArrayItem(params, 0);
          if (arr != NULL)
          {
            if (G_calibration == 6)
            {
              if (strstr(arr->valuestring, "// +PAUSE:8,") != NULL)
              {
                G_calibration = 0;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=24", strlen("popup1.pop_num.val=24"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "{\"id\":35007,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
                websocket_pthread_client_send(lo_tx_buffer);
                memset(lo_tx_buffer, 0, 256);
                strcat(lo_tx_buffer, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=0\"}}");
                websocket_pthread_client_send(lo_tx_buffer);
              }

              if (strstr(arr->valuestring, "// +P11:1,1") != NULL)
              {
                G_calibration = 0;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "her_data.val=2", strlen("her_data.val=2"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "page herdware", strlen("page herdware"), 0, TRUE);
                usleep(10);

                utils_uart_send_string(g_uart_screen_fd, "vis cut2_pic,1", strlen("vis cut2_pic,1"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
                memset(lo_tx_buffer, 0, 256);
                sprintf(lo_tx_buffer, "{\"id\":35007,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
                websocket_pthread_client_send(lo_tx_buffer);
                memset(lo_tx_buffer, 0, 256);
                strcat(lo_tx_buffer, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=0\"}}");
                websocket_pthread_client_send(lo_tx_buffer);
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
              memset(lo_tx_buffer, 0, 256);
              sprintf(lo_tx_buffer, "{\"id\":54139,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_KINEMATIC_POSITION Z=%d\"}}", G_printer_position_z);
              websocket_pthread_client_send(lo_tx_buffer);
            }

            // if (strstr(arr->valuestring, "PAUSE:") != NULL)
            // {
            //   Popup_pthread_setdata(1003, 2, arr->valuestring);
            //   uart_pthread_cmddata_send(POPUP, 0X01, 0X03, 1);
            // }
          }
        }
      }

    }

    // lancaigang260324: 持续读取温度数据;
    if (lo_root_cjson){
      // ///printf("lo_root_cjson:%s\n", cJSON_Print(lo_root_cjson));
      item = cJSON_GetObjectItem(lo_root_cjson, "method");
      if (item != NULL && strcmp(item->valuestring, lo_notify_status_update_str) == 0){
        // ///printf("item:%s\n", cJSON_Print(item));
        cJSON *params = cJSON_GetObjectItem(lo_root_cjson, "params");
        if (params != NULL){
          // ///printf("params:%s\n", cJSON_Print(params));
          cJSON *arr = cJSON_GetArrayItem(params, 0);
          if (arr != NULL){
            // ///printf("arr:%s\n", cJSON_Print(arr));
            cJSON *heater_bed = cJSON_GetObjectItem(arr, "heater_bed");
            cJSON *extruder = cJSON_GetObjectItem(arr, "extruder");
            cJSON *fan = cJSON_GetObjectItem(arr, "fan_generic cooling_fan");
            cJSON *output_pin_fan_assist = cJSON_GetObjectItem(arr, "output_pin fan_assist");
            cJSON *temperature_sensor_Chamber_sensor = cJSON_GetObjectItem(arr, "temperature_sensor Chamber_sensor");
            if (temperature_sensor_Chamber_sensor != NULL){
              cJSON *chamber_temperature = cJSON_GetObjectItem(temperature_sensor_Chamber_sensor, "temperature");
              if (chamber_temperature != NULL){
                if ((g_in_printing_data_st.chamber_temp_data < ((int)chamber_temperature->valueint)) 
                  || (g_in_printing_data_st.chamber_temp_data > ((int)chamber_temperature->valueint))){
                  g_in_printing_data_st.chamber_temp_data = chamber_temperature->valueint;
                  G_chamber_fan_data.temp_actual = g_in_printing_data_st.chamber_temp_data;
                  // printf("g_in_printing_data_st.chamber_temp_data:%d\n", g_in_printing_data_st.chamber_temp_data);
                }
              }
            }
            if (output_pin_fan_assist != NULL){
              /// ///printf("output_pin fan_assist\n");
              cJSON *output_pin_fan_assist_value = cJSON_GetObjectItem(output_pin_fan_assist, "value");
              if (output_pin_fan_assist_value != NULL){
                g_in_printing_data_st.assist_speed = (int)(output_pin_fan_assist_value->valuedouble * 100);
              }
            }
            if (fan != NULL){
              cJSON *speed = cJSON_GetObjectItem(fan, "speed");
              if (speed != NULL){
                /// ///printf("fan_generic cooling_fan\n");
                g_in_printing_data_st.speed = (int)(speed->valuedouble * 100);
                if (g_printer_status_readfd == 3){
                  // ///printf("111111111:%d\n", (int)(speed->valuedouble * 100));
                  pthread_mutex_lock(&g_uart_screen_lock);
                  memset(lo_tx_buffer, 0, 256);
                  sprintf(lo_tx_buffer, "printing.t4.txt=\"%d\"", (int)(speed->valuedouble * 100));
                  utils_uart_send_string(g_uart_screen_fd, lo_tx_buffer, strlen(lo_tx_buffer), 0, TRUE);
                  usleep(50);
                  pthread_mutex_unlock(&g_uart_screen_lock);
                }
              }
            }
            if (heater_bed != NULL){
              cJSON *heater_temperature = cJSON_GetObjectItem(heater_bed, "temperature");
              if (heater_temperature != NULL){
                if ((g_in_printing_data_st.heater_data < ((int)heater_temperature->valueint)) 
                    || (g_in_printing_data_st.heater_data > ((int)heater_temperature->valueint))){
                  g_in_printing_data_st.heater_data = heater_temperature->valueint;
                  g_in_printing_data_st.heater_FahData = (int)(g_in_printing_data_st.heater_data * 1.8 + 32);
                }
              }
            }
            if (extruder != NULL){
              cJSON *extruder_temperature = cJSON_GetObjectItem(extruder, "temperature");
              if (extruder_temperature != NULL){
                if ((g_in_printing_data_st.extruder_data < ((int)extruder_temperature->valueint)) 
                    || (g_in_printing_data_st.extruder_data > ((int)extruder_temperature->valueint))){
                  g_in_printing_data_st.extruder_data = extruder_temperature->valueint;
                  g_in_printing_data_st.extruder_FahData = (int)(g_in_printing_data_st.extruder_data * 1.8 + 32);
                }
              }
            }
          }
        }
      }
    }
    // lancaigang260324: 释放cJSON内存,节流循环1ms延迟;
    cJSON_Delete(lo_root_cjson);
    usleep(1000);
  }
}











