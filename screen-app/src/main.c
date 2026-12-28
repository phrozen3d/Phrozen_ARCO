/*
*********************************************************************
作者: lcg
文件: main.c
功能: ARCO300 FDM 多色3D打印机 UI后端主程序
      本文件是 ARCO300 FDM 打印机 UI 后端程序的入口文件, 负责系统初始化
      和多线程任务的创建与调度:
        - 通过 Unix Domain Socket(UDS) 与 Klipper 固件通信
        - 通过 UART 串口(/dev/ttyS1, 115200) 与 HMI 触摸屏交互
        - 通过 WebSocket 与 Moonraker 通信
      实现打印机的完整控制和状态管理

      多线程架构(12+工作线程):
        - uart_pthread_init:       UART串口通信, 与HMI触摸屏交互
        - websocket_pthread_main_init:  WebSocket连接管理, 与Moonraker/Klipper通信
        - webreceive_pthread_main_init: WebSocket数据接收和JSON解析
        - wifi_manage_pthread_main: WiFi网络状态检测和管理
        - Usb_pthread:        USB设备热插拔检测和文件管理
        - picture_pthread_init:    图片处理(gcode缩略图提取和上传)
        - Popup_pthread:      弹窗消息处理和显示
        - Time_pthread:       定时任务(自动续打、超时关机等)
        - time_find_5s_task_pthread:   状态轮询(温度、进度等5秒周期查询)
        - tcpserver_pthread_main_init:    TCP服务(APP远程控制和OTA升级)(tcpserver_pthread_main_init)
        - Reprint_pthread:    断电续打数据恢复
        - log_states_pthread_main_init:        日志记录

      通信架构:
        HMI触摸屏 <--UART 115200--> main.c <--UDS/WebSocket--> Klipper/Moonraker
                                      ↕
                               TcpServer(APP远程)

      系统初始化流程:
        1) utils_check_klipper_mcu_usb_by_id() 检查串口配置
        2) main_file_abnormal_init() 全局数据初始化, 配置文件拷贝, 缓存清理
        3) UDS Socket 3通道连接建立 + 轮询线程
        4) UART 串口初始化 + 互斥锁
        5) USB 挂载检测 + 屏幕固件更新检查
        6) 创建12个工作线程
        7) 等待 WebSocket 就绪后执行 main_init() 完成界面初始化
        8) 启动 PhrozenGo 服务和 OTA 升级进程
        9) 进入主循环: 版本查询(5秒) + 温度实时更新(2秒)

      配置管理:
        - use_conf.txt: 用户配置(语言/温度单位/机器名/自动关机时间)
        - use_conf_update.txt: 固件更新状态配置
        - 支持 MKS 和 PRZ(Phrozen) 两种硬件平台的条件编译

      编译条件:
        - MKS_VERSION: MKS硬件平台, 路径 /home/mks/
        - PRZ_VERSION: Phrozen硬件平台, 路径 /home/prz/
*********************************************************************
*/

#include "Global.h"

#if MAIN_VERSION == MKS_VERSION
#else
#include "./usb/usb.h"
extern int usb_mount_init();
#endif

//lcg: UART串口通信互斥锁, 保护串口读写操作;
pthread_mutex_t g_uart_screen_lock;

//lcg: 状态轮询查询线程句柄;
pthread_t g_time_find_5s_task_id;
//lcg: WiFi网络管理线程句柄;
pthread_t g_wifi_manage_pthread_id;
//lcg: WebSocket数据接收解析线程句柄;
pthread_t g_webreceive_pthread_id;
//lcg: UART串口通信线程句柄;
pthread_t g_uart_pthread;
//lcg: WebSocket通信线程句柄;
pthread_t g_websocket_pthread_id;
//lcg: USB设备检测线程句柄;
pthread_t G_Usb_pthread;
//lcg: 图片处理线程句柄;
pthread_t g_picture_pthread;
//lcg: 弹窗消息处理线程句柄;
pthread_t G_Popup_pthread;
//lcg: 定时任务线程句柄;
pthread_t G_Time_pthread;

//lcg: 断电续打数据恢复线程句柄;
pthread_t G_Reprint_pthread;
//lcg: 日志记录线程句柄;
pthread_t g_log_states_pthread_id;
//lcg: TCP服务线程句柄(APP远程控制);
pthread_t g_tcpserver_pthread_id;

//lcg: 屏幕固件更新文件路径;
char G_Updatepath[200] = {0};
//lcg: WiFi名称列表;
Wifi_Name_Set G_wifinameset = {0};
//lcg: 命令数据缓存;
CMDData G_CmdData = {0};
//lcg: USB文件名称列表;
Usb_Name_Set G_usbnameset = {0};
//lcg: 打印状态数据(温度、进度等);
PrintingData g_in_printing_data_st = {0};

//lcg: 弹窗消息数据;
PopupData G_popupdata = {0};
//lcg: 定时任务数据;
Timedata G_timedata = {0};
//lcg: 本地文件名称列表;
Local_Name_Set G_localnameset = {0};
//lcg: AMS(自动换料系统)状态数据;
AMSData G_AmsData = {0};
//lcg: 历史文件名称列表;
His_Name_Set G_hisnameset = {0};
//lcg: 文件选择数据;
FileChooseDataST g_file_choose_data_st = {0};
//lcg: 步进电机使能状态;
StepperEnableST g_stepper_enable_st = {0};
//lcg: 版本信息汇总;
version_info G_version_info = {0};
//lcg: 版本更新状态;
version_update G_version_update = {0};
//lcg: 历史文件多选数据;
MultiFileChooseST g_file_choose_multi_history_file_st = {0};
//lcg: 本地文件多选数据;
MultiFileChooseST g_file_choose_multi_local_file_st = {0};
//lcg: USB文件多选数据;
MultiFileChooseST g_file_choose_multi_usb_file_st = {0}; //lcg: USB文件多选数据;
//lcg: 硬件状态数据;
Herdware_data G_herdware_data = {0};
//lcg: 颜色配置数据;
ColorSet colorSet = {0};
//lcg: USB拷贝到本地的数据;
USB_COPY_LOCAL_DATA G_usb_copy_local_data = {0};
//lcg: 仓室风扇数据;
CHAMBER_FAN_DATA G_chamber_fan_data = {0};
//lcg: APP远程控制数据;
APP_DATA G_app_data = {0};

//lcg: 首次打印标志;
int G_First_print = 0;
//lcg: 外部返回状态;
int G_extern_return = 0;
//lcg: AMS首次换料标志;
int G_filamen_ams_first = 0;
//lcg: USB拷贝到本地进行中标志;
int G_usb_copy_local = 0;
//lcg: 用户配置读取返回值;
int G_RET;
//lcg: 更新配置读取返回值;
int G_RET_UPDATE;
//lcg: 打印检查标志;
int G_check_print = 0;

//lcg: UART串口文件描述符;
int g_uart_screen_fd;
//lcg: 键盘输入状态;
int G_keyboard;
//lcg: WebSocket连接文件描述符;
int g_websocket_clientfd;
//lcg: WebSocket数据接收就绪标志;
int g_printer_status_readfd;
//lcg: 打印头移动数据;
int G_headmovedata;
//lcg: 挤出机选择(0-3);
int G_extruder = 0;
//lcg: WiFi连接状态(0:断开 1:已连接);
int G_wifistates = 0;
//lcg: USB设备状态(0:未插入 1:已插入);
int G_usbstates = 0;
//lcg: 热端传感器状态;
int G_HE_sensor = 0;

#if MAIN_VERSION == MKS_VERSION
//lcg: USB文件路径(MKS版本);
char G_UsbPath[128] = "/home/mks/printer_data/gcodes/USB/";
//lcg: 更新文件路径(MKS版本);
char G_ALLUpdatePath[128] = "/home/mks/printer_data/gcodes/USB";
//lcg: 本地文件路径(MKS版本);
char G_LocalPath[128] = "/home/mks/printer_data/gcodes";
#else
//lcg: USB文件路径(PRZ版本);
char G_UsbPath[128] = "/home/prz/printer_data/gcodes/USB/";
//lcg: 更新文件路径(PRZ版本);
char G_ALLUpdatePath[128] = "/home/prz/printer_data/gcodes/USB";
//lcg: 本地文件路径(PRZ版本);
char G_LocalPath[128] = "/home/prz/printer_data/gcodes";
#endif

//lcg: 当前打印文件来源路径;
char G_PrintPath[10] = "USB";
//lcg: 机器名称;
char G_MachineName[32] = " ";

//lcg: 打印计划状态;
int g_print_task_ok = 0;
//lcg: 首选挤出机编号;
int G_Firstextruder;
//lcg: 振动检测标志;
int G_Vibrate = 0;
//lcg: 图片发送中标志;
int g_thumb_picture_send_flag = 0;
//lcg: 通道选择;
int G_Passage = 0;
//lcg: 工作模式;
int G_Mode = 0;
//lcg: 热床网格校准状态;
int G_Bedmesh = 0;
//lcg: 确认标志(WebSocket连接就绪);
int g_websocket_ready = 0;
//lcg: 喷嘴选择;
int G_Nozzle = 0;
//lcg: 图片状态;
int G_Picsates = 0;
//lcg: 选择状态;
int g_filelist_type_choose = 0;
//lcg: 等待计时器;
int g_screensaver_wait_time_count = 0;
//lcg: 自动关机等待时间(120*5秒=10分钟);
int g_screensaver_set_wait_time = 120;
//lcg: Z轴偏移量;
double G_z_offset = 0.01;
//lcg: 校准状态;
int G_calibration = 0;
//lcg: AMS状态机状态;
int G_AMSstate_states = 0;
//lcg: 单色耗材状态;
int G_filament_com = 0;
//lcg: LED灯状态;
int g_dev_led_status = 0;
//lcg: 语言设置(0:英语 1:中文 2:日语 3:德语);
int G_Language = 0;
//lcg: 首次校准计数;
int G_First_calibrationNum = 0;
//lcg: 切刀位置;
int G_Cutting_blade_position = 0;
//lcg: 废料盒位置;
double G_Discharge_box_position = 0;
//lcg: 温度单位(0:摄氏度 1:华氏度);
int G_tempunit = 0;
//lcg: 打印前错误标志;
int G_print_before_error = 0;
//lcg: 首次教程标志;
int G_first_teach = 0;
//lcg: 打印机Z轴位置(开机默认100mm);
int G_printer_position_z = 100;
//lcg: 打印机Z轴位置数据缓存;
int G_printer_position_z_data = 100;
//lcg: AMS界面状态;
int G_ams_ui_state = 0;
//lcg: WiFi刷新标志;
int G_Wifi_Refresh = 0;
//lcg: printer_gcode_macro.cfg版本;
char printer_gcode_macro_version[32] = "";
//lcg: printer.cfg版本;
char printer_version[32] = "";
//lcg: 左上角温度实时显示开关;
int G_temp_real_time = 0;
//lcg: 温度页面跳转标志;
int G_set_temp = 0;
//lcg: 当前活动设备ID;
int G_active_dev_id = 0;
//lcg: 打印计划状态;
int G_printplan_states = 0;

//lcg: AMS更新状态(包括超时等);
int G_ams_update_state = 0;
//lcg: AMS更新计时器;
int G_ams_update_time = 0;
//lcg: AMS更新进度值;
int G_ams_update_value = 0;

//lcg: 打印暂停状态机;
int G_print_pause_states = 0;
//lcg: 打印暂停标志;
int G_print_pause = 0;
//lcg: 打印取消标志;
int G_print_cancel = 0;
//lcg: 打印取消状态机;
int G_print_cancel_states = 0;

//lcg: 热床网格测量点数据;
double points[POINTS_SIZE] = {0};
//lcg: 网格最大值;
double G_max_points_value = 0;
//lcg: 网格最小值;
double G_min_points_value = 0;

//lcg: UDS连接轮询线程句柄;
pthread_t unixSocketConnectPollid;
//lcg: 心跳计时线程句柄;
pthread_t g_main_timer_poll_id;
//lcg: UDS连接成功标志;
uint16 unixSocketConnectToServerFlag = 0;
//lcg: UDS连接重试计数;
int unixSocketClientConnectCount = 0;
//lcg: 心跳计数器;
uint16 unixsocketHeartbeatNum = 0;
//lcg: 心跳超时标志;
uint16 unixsocketHeartbeatFlag = 0;







/*
*********************************************************************
作者: lcg
文件: main.c
函数: main_timer_poll_thread
功能: UDS心跳计时线程, 监控Unix Domain Socket连接状态
参数:
  - arg : 线程参数(未使用)
返回值: 无返回值(无限循环)
说明:
  主逻辑:
  1) 每100ms递增心跳计数器
  2) 计数达到600(60*10=10秒)时检查心跳响应
  3) 心跳无响应则递增超时标志
  4) 连续3次心跳超时则触发UDS重连机制
*********************************************************************
*/
void *main_timer_poll_thread(void *arg)
{
    FILE *fp;
    while (1){
        //lcg: 心跳计数器递增;
        unixsocketHeartbeatNum++;
        if (unixsocketHeartbeatNum > 60 * 10){
            //lcg: 10秒心跳周期到达, 检查连接状态;
            unixsocketHeartbeatNum = 0;
            unixsocketHeartbeatFlag++;
            if (unixsocketHeartbeatFlag == 3){
                //lcg: 连续3次心跳超时, 触发重连;
                unixsocketHeartbeatFlag = 0;
            }
        }

        //lcg: 100ms轮询间隔;
        usleep(100 * 1000);
    }
}

/*
*********************************************************************
作者: lcg
文件: main.c
函数: main_file_abnormal_init
功能: 系统全局数据初始化, 开机时首先调用
参数: 无
返回值: 无
说明:
  主逻辑:
  1) 初始化打印数据结构体默认值(进度/RAM/温度等全部置零)
  2) 停止 moonraker-obico 服务(MKS版本)
  3) 检查并拷贝默认配置文件(printer.cfg/DriveCodeFile.dat等)
  4) 更新 virtual_sdcard.py、mcu.py 等系统文件
  5) 创建临时目录 .tmp
  6) 清理 moonraker-obico 相关目录以释放存储空间
  7) 同步文件系统(sync)
*********************************************************************
*/
void main_file_abnormal_init()
{
    //lcg: 初始化打印数据结构体默认值;
    g_in_printing_data_st.extrude_factor = 100;
    g_in_printing_data_st.LED_STATES_Standby = 0;
    g_in_printing_data_st.total_ram = 6.7;
    g_in_printing_data_st.used_ram = 5;
    g_in_printing_data_st.free_ram = 1.7;
    memset(points, 0, sizeof(points));
    G_max_points_value = 0;
    G_min_points_value = 0;
    G_Wifi_Refresh = 1;

    #if MAIN_VERSION == MKS_VERSION
    //lcg: 停止moonraker-obico服务;
    system("systemctl stop moonraker-obico.service");
    usleep(10);

    //lcg: 检查并拷贝printer.cfg配置文件;
    if (checkFile("/home/mks/printer_data/config/printer.cfg") != 1 
        && checkFile("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/printer.cfg") != 0){
        system("cp /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/printer.cfg /home/mks/printer_data/config/printer.cfg");
    }

    //lcg: 检查并拷贝DriveCodeFile.dat驱动配置文件;
    if (checkFile("/home/mks/hdlDat/DriveCodeFile.dat") != 1 
        && checkFile("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat") != 0){
        system("cp /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat /home/mks/hdlDat/DriveCodeFile.dat");
    }

    //lcg: 更新virtual_sdcard.py并删除源文件;
    if (checkFile("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/virtual_sdcard.py") != 0){
        system("cp /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/virtual_sdcard.py /home/mks/klipper/klippy/extras/");
        sleep(2);
        system("rm /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/virtual_sdcard.py");
    }

    //lcg: 执行fluidd更新脚本;
    if (checkFile("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/fluidd") != 0)
    {
        printf("fluidd\n");
        //lcg: 执行expect脚本更新端口;
        int result = system("expect  /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/update_port.exp");
        if (result == 0){
            printf("复制成功。\n");
        }
        else{
            printf("复制失败，错误码: %d\n", result);
        }
    }

    //lcg: 更新mcu.py并删除源文件;
    if (checkFile("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/mcu.py") != 0){
        system("cp /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/mcu.py /home/mks/klipper/klippy/");
        sleep(2);
        system("rm /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/mcu.py");
    }

    //lcg: 更新crowsnest.conf摄像头配置并删除源文件;
    if (checkFile("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/crowsnest.conf") != 0){
        system("cp /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/crowsnest.conf  /home/mks/printer_data/config/crowsnest.conf");
        sleep(2);
        system("rm /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/crowsnest.conf");
    }

    //lcg: 创建临时文件目录;
    create_directory_if_not_exists("/home/mks/printer_data/gcodes/.tmp");

    //lcg: 清理无用目录释放存储空间;
    system("rm -rf /home/mks/moonraker-obico");
    usleep(10);
    system("rm -rf /home/mks/moonraker-obico-env");
    usleep(10);

    //lcg: 同步文件系统;
    system("sync");
    #else
    //lcg: PRZ版本: 检查并拷贝DriveCodeFile.dat;
    if (checkFile("/home/prz/hdlDat/DriveCodeFile.dat") != 1 
        && checkFile("/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat") != 0){
        system("cp /home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat /home/prz/hdlDat/DriveCodeFile.dat");
    }
    usleep(10);
    //lcg: 创建临时文件目录;
    create_directory_if_not_exists("/home/prz/printer_data/gcodes/.tmp");
    usleep(10);
    //lcg: 同步文件系统;
    system("sync");
    #endif
}

/*
*********************************************************************
作者: lcg
文件: main.c
函数: main_init
功能: 开机准备工作, 在WebSocket连接就绪后调用
参数: 无
返回值: 无
说明:
  主逻辑:
  1) 初始化USB接口
  2) 设置HMI屏幕亮度为100%
  3) 读取用户配置(语言/温度单位等)
  4) 发送语言和温度单位设置到HMI屏幕
  5) 根据配置状态决定显示界面:
     - G_RET=99: 固件更新后显示更新完成提示
     - G_RET_UPDATE=88: 显示首次设置向导
     - G_RET=0: 正常启动显示主界面
     - 其他: 显示首次设置页面
  6) 更新WiFi和USB状态图标
  7) 扫描USB和本地文件列表
  8) 检查断电续打数据并显示确认页面
*********************************************************************
*/
void main_init()
{
    //lcg: 初始化USB接口3;
    Utils_on_usb_3();
    char Lo_send[256];
    //lcg: 标记WebSocket数据接收就绪;
    g_printer_status_readfd = 1;
    //lcg: 设置HMI屏幕亮度为100%;
    pthread_mutex_lock(&g_uart_screen_lock);
    utils_uart_send_string(g_uart_screen_fd, "dim=100", strlen("dim=100"), 0, TRUE);
    pthread_mutex_unlock(&g_uart_screen_lock);
    //lcg: 读取用户配置;
    G_RET = main_judeg_first_user_config();
    printf("LO_RET: %d\n", G_RET);
    //lcg: 读取更新配置;
    G_RET_UPDATE = main_judeg_first_update_user_config();
    printf("LO_RET: %d\n", G_RET);
    //lcg: 发送语言设置到HMI屏幕;
    if (G_Language == 0){
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "G_language=0", strlen("G_language=0"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
    }
    else if (G_Language == 1){
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "G_language=1", strlen("G_language=1"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
    }
    else if (G_Language == 2){
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "G_language=2", strlen("G_language=2"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
    }
    else if (G_Language == 3){
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "G_language=3", strlen("G_language=3"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
    }

    //lcg: 发送温度单位设置到HMI屏幕;
    if (G_tempunit == 0){
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "G_tempunit=0", strlen("G_tempunit=0"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
    }
    else{
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "G_tempunit=1", strlen("G_tempunit=1"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
    }

    //lcg: 根据配置状态决定显示界面;
    if (G_RET == 99){
        //lcg: 固件更新后首次启动, 复制测试文件并显示更新完成提示;
        #if MAIN_VERSION == MKS_VERSION
        //lcg: 删除旧的测试文件;
        system("rm /home/mks/printer_data/gcodes/FDM_TEST.gcode");
        usleep(500);
        system("rm /home/mks/printer_data/gcodes/Chroma_Kit_TEST.gcode");
        system("sync");
        usleep(500);
        //lcg: 复制新的测试文件;
        system("cp -f /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.gcode /home/mks/printer_data/gcodes/");
        usleep(500);
        system("cp -f /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/Chroma_Kit_TEST.gcode /home/mks/printer_data/gcodes/");
        usleep(500);
        system("sync");
        #else
        //lcg: PRZ版本: 删除旧的测试文件;
        system("rm /home/prz/printer_data/gcodes/FDM_TEST.gcode");
        usleep(500);
        system("rm /home/prz/printer_data/gcodes/Chroma_Kit_TEST.gcode");
        system("sync");
        usleep(500);
        //lcg: PRZ版本: 复制新的测试文件;
        system("cp -f /home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.gcode /home/prz/printer_data/gcodes/");
        usleep(500);
        system("cp -f /home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/Chroma_Kit_TEST.gcode /home/prz/printer_data/gcodes/");
        usleep(500);
        system("sync");
        #endif
        //lcg: 重置更新配置, 显示更新完成弹窗;
        main_reset_firmware_update_config_file(1);
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=1", strlen("popup1.pop_num.val=1"), 0, TRUE);
        usleep(10);
        pthread_mutex_unlock(&g_uart_screen_lock);
        G_version_update.states = 0;
        main_system_save_user_config();
    }
    else if (G_RET_UPDATE == 88){
        //lcg: 需要显示首次设置向导;
        pthread_mutex_lock(&g_uart_screen_lock);
        utils_uart_send_string(g_uart_screen_fd, "lifting.firstnum.val=3", strlen("lifting.firstnum.val=3"), 0, TRUE);
        usleep(10);
        utils_uart_send_string(g_uart_screen_fd, "page first", strlen("page first"), 0, TRUE);
        pthread_mutex_unlock(&g_uart_screen_lock);
        //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
        utis_pusbams_state();
        G_first_teach = 1;
        main_reset_firmware_update_config_file(0);
        G_version_update.states = 0;
        main_system_save_user_config();
        system("sync");
    }
    else{
        //lcg: 正常启动流程;
        if (G_RET == 0){
            //lcg: 已完成首次设置, 显示主界面;
            printf("homeing_start\n");
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            usleep(100);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            printf("homeing_end\n");
        }
        else{
            //lcg: 未完成首次设置, 显示首次设置页面;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page first", strlen("page first"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
        }

        //lcg: 获取本机IP地址并更新WiFi状态图标;
        char *local_ip = utils_get_local_ip();
        if (local_ip == NULL){
            //lcg: WiFi未连接;
            utils_Global_Control("0", 0, 2, 0);
            G_wifistates = 0;
        }
        else{
            //lcg: WiFi已连接, 显示IP地址;
            utils_Global_Control("0", 0, 2, 1);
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
            G_wifistates = 1;
        }

        //lcg: 检查USB状态并更新图标;
        if (utils_get_usbsater() == 1){
            //lcg: USB已插入;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "print.usb.pic=71", strlen("print.usb.pic=71"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "print.usb.pic2=134", strlen("print.usb.pic2=134"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            utils_Global_Control("0", 0, 1, 2);
            #if MAIN_VERSION == MKS_VERSION
            utils_get_usbmount("/home/mks/printer_data/gcodes/USB_2");
            utils_get_usbmount("/home/mks/printer_data/gcodes/USB_1");
            utils_get_usbmount("/home/mks/printer_data/gcodes/USB");
            #else
            utils_get_usbmount("/home/prz/printer_data/gcodes/USB_2");
            utils_get_usbmount("/home/prz/printer_data/gcodes/USB_1");
            utils_get_usbmount("/home/prz/printer_data/gcodes/USB");
            #endif
            G_usbstates = 1;
        }
        else{
            //lcg: USB未插入;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "print.usb.pic=72", strlen("print.usb.pic=72"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "print.usb.pic2=72", strlen("print.usb.pic2=72"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            utils_Global_Control("0", 0, 0, 2);
            G_usbstates = 0;
        }
        //lcg: 扫描USB和本地文件列表;
        utils_usb_fddir(G_UsbPath);
        utils_local_fddir(G_LocalPath);
        //lcg: 检查断电续打数据;
        load_plr_data();
        printf("if_need_reprint: %d\n", plr_data.if_need_reprint);
        if (plr_data.if_need_reprint){
            //lcg: 需要断电续打, 显示确认页面;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page if_reprint", strlen("page if_reprint"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
        }
        else{
            //lcg: 不需要续打, 清理续打数据;
            clean_plr_data();
        }
        //lcg: 构建更新目录路径;
        char Lo_update[256] = {0};
        snprintf(Lo_update, sizeof(Lo_update), "%s/phrozen_dev", G_UsbPath);
        printf("\n%s\n", Lo_update);
        usleep(100);
    }
}

/*
*********************************************************************
作者: lcg
文件: main.c
函数: main_uartinit
功能: UART串口初始化, 打开并配置与HMI触摸屏通信的串口
参数: 无
返回值: 0:成功 -1:失败
说明:
  主逻辑:
  1) 以非阻塞方式打开串口设备/dev/ttyS1
  2) 设置文件描述符为阻塞模式
  3) 调用utils_uart_setup配置串口参数(波特率115200, 8N1)
*********************************************************************
*/
int main_uartinit()
{
    int Lo_ret;
    //lcg: 打开串口设备;
    g_uart_screen_fd = open("/dev/ttyS1", O_RDWR | O_NOCTTY | O_NDELAY);
    if (g_uart_screen_fd < 0){
        return -1;
    }
    else{
        //lcg: 设置为阻塞模式;
        fcntl(g_uart_screen_fd, F_SETFL, 0);
    }
    //lcg: 配置串口参数;
    Lo_ret = utils_uart_setup(g_uart_screen_fd);
    if (Lo_ret < 0){
        close(g_uart_screen_fd);
        return -1;
    }
    return 0;
}

/*
*********************************************************************
作者: lcg
文件: main.c
函数: main_screen_fw_update
功能: HMI屏幕固件更新, 将.tft固件文件通过串口传输到HMI触摸屏
参数:
  - path : 固件文件完整路径
返回值: 0:成功 -1:文件打开失败
说明:
  主逻辑:
  1) 打开固件文件并获取文件大小
  2) 发送退出主动解析模式命令(DRAKJHSUYDGBNCJHGJKSHBDN)
  3) 发送联机命令(connect)等待屏幕响应
  4) 解析联机响应获取屏幕地址
  5) 发送延迟命令(delay=2500)防止数据干扰
  6) 切换到921600波特率高速传输
  7) 分块传输固件数据(每块4KB)
  8) 每2%上报升级进度到UDS
  9) 恢复原始波特率
*********************************************************************
*/
int main_screen_fw_update(char path[])
{
    FILE *fd;
    struct stat file_stat;
    char tft[] = {0};
    int Lo_ret;
    //lcg260409: HMI TFT升级开始;
    utils_upgrade_log("HMI TFT update begin: file=%s", path);
    //lcg: 打开固件文件;
    fd = fopen(path, "r");
    if (fd == NULL){
        printf("Open file failed : %s\n", strerror(errno));
        utils_upgrade_log("[ERROR] HMI TFT file open failed: %s", strerror(errno));
        return -1;
    }
    //lcg: 获取文件大小;
    fseek(fd, 0, SEEK_END);
    long int file_size = ftell(fd);
    printf("file_size : %ld \n", file_size);
    //lcg260409: 记录文件大小;
    utils_upgrade_log("HMI TFT file opened: size=%ld bytes", file_size);
    fseek(fd, 0, SEEK_SET);
    char Lo_chstr[4096 * 1024];
    int dtime;
    dtime = 1000000 / 9600 + 50;
    //lcg: 首次烧写使用9600波特率;
    if (strstr(path, "FIRST_FDM.tft") != NULL){
        Lo_ret = utils_uart_setup_9600(g_uart_screen_fd);
    }
    //lcg260409: connect命令重试机制, 最多3次, 避免串口乱码导致联机失败;
    int connect_retry = 0;
    int connect_ok = 0;
    int i, j;
    for (connect_retry = 0; connect_retry < 3; connect_retry++) {
        //lcg260409: 清空接收缓冲区;
        tcflush(g_uart_screen_fd, TCIOFLUSH);
        //lcg: 发送空字符清除可能的非法数据;
        write(g_uart_screen_fd, "\0", 1);
        //lcg: 退出主动解析模式;
        utils_uart_send_string(g_uart_screen_fd, "DRAKJHSUYDGBNCJHGJKSHBDN", strlen("DRAKJHSUYDGBNCJHGJKSHBDN"), 65535, TRUE);
        usleep(10000);
        //lcg: 发送联机命令(无地址, 兼容老产品);
        utils_uart_send_string(g_uart_screen_fd, "connect", strlen("connect"), 0, TRUE);
        usleep(dtime * 1000);
        //lcg: 发送联机命令(广播地址);
        utils_uart_send_string(g_uart_screen_fd, "connect", strlen("connect"), 65535, TRUE);
        usleep(dtime * 1000);
        //lcg: 读取联机响应;
        memset(Lo_chstr, 0, sizeof(Lo_chstr));
        read(g_uart_screen_fd, Lo_chstr, 2048);
        //lcg: 查找联机响应标识;
        i = utils_findbt(Lo_chstr, "comok ");
        if (i > -1) {
            connect_ok = 1;
            utils_upgrade_log("HMI TFT connect ok (retry=%d)", connect_retry);
            break;
        }
        utils_upgrade_log("HMI TFT connect failed (retry=%d), retrying...", connect_retry);
        sleep(1);
    }
    if (!connect_ok) {
        utils_upgrade_log("[ERROR] HMI TFT connect failed after 3 retries");
        fclose(fd);
        return -1;
    }
    for (j = i + 1; j < strlen(Lo_chstr); j++){
    }
    //lcg: 联机成功, 开始传输;
    {
        char senddata[200];
        char secvdata[200];
        memset(senddata, 0, 200);
        memset(secvdata, 0, 200);
        //lcg: 屏幕地址(从响应中获取, 目前默认为0);
        int lcd_addr = 0;
        //lcg: 发送延迟命令, 防止现有工程数据干扰下载;
        utils_uart_send_string(g_uart_screen_fd, "delay=2500", strlen("delay=2500"), 0, TRUE);
        usleep(1500 * 1000);
        //lcg: 发送下载命令;
        utils_uart_send_string(g_uart_screen_fd, "\0", 1, 0, TRUE);
        sprintf(senddata, "whmi-wri %ld,921600,0", file_size);
        utils_uart_send_string(g_uart_screen_fd, senddata, strlen(senddata), 0, TRUE);
        usleep(80 * 1000);
        //lcg: 切换到921600高速波特率;
        Lo_ret = utils_uart_setup_921600(g_uart_screen_fd);
        //lcg260409: 等待串口屏下载应答, 带重试机制;
        int read_retry = 0;
        memset(secvdata, 0, sizeof(secvdata));
        for (read_retry = 0; read_retry < 3; read_retry++) {
            tcflush(g_uart_screen_fd, TCIFLUSH);
            int n = read(g_uart_screen_fd, secvdata, 10);
            utils_upgrade_log("HMI TFT download response: byte0=0x%02x, read_bytes=%d (retry=%d)",
                secvdata[0], n, read_retry);
            if (secvdata[0] == 0x05) {
                break;
            }
            utils_upgrade_log("HMI TFT unexpected response, retrying...");
            sleep(1);
        }
        int rsize;
        int fdownsize = 0;
        char buffer[4096] = {0};
        memset(buffer, 0, 4096);
        fseek(fd, 0, SEEK_SET);
        //lcg: 分块传输固件数据;
        while (fdownsize < file_size && secvdata[0] == 5){
            //lcg: 计算本次传输大小(最大4KB);
            rsize = file_size - fdownsize;
            if (rsize > 4096)
                rsize = 4096;
            //lcg: 读取文件数据并发送;
            fread(buffer, rsize, 1, fd);
            write(g_uart_screen_fd, buffer, rsize);
            memset(buffer, 0, 4096);
            //lcg: 等待屏幕应答;
            read(g_uart_screen_fd, secvdata, 10);
            fdownsize += rsize;
            //lcg260409: 块应答异常时记录日志;
            if (secvdata[0] != 0x05) {
                int err_pct = (float)(fdownsize) / file_size * 100;
                utils_upgrade_log("[ERROR] HMI TFT block ack failed: byte0=0x%02x, progress=%d%%", secvdata[0], err_pct);
            }
            //lcg: 计算并上报升级进度;
            int Percent = 0;
            static int SendNum = 1;
            Percent = (float)(fdownsize) / file_size * 100;
            if ((Percent % 2) == 0 && SendNum != Percent){
                //lcg: 每2%上报一次进度;
                SendNum = Percent;
                UDSClient_HMIScreenTftUpdatePercent(G_UDSClientFdUpdateChannel, Percent);
            }
            //lcg260409: 每10%记录一次进度日志;
            if (Percent % 10 == 0 && SendNum == Percent) {
                utils_upgrade_log("HMI TFT progress: %d%%", Percent);
            }
        }
        //lcg260409: 传输完成日志;
        utils_upgrade_log("HMI TFT update complete: transferred=%ld bytes", (long)fdownsize);
        //lcg: 恢复原始波特率;
        Lo_ret = utils_uart_setup(g_uart_screen_fd);
        //lcg260409: 波特率恢复日志;
        utils_upgrade_log("HMI TFT baudrate restored to default");
        if (fdownsize != file_size){
            utils_upgrade_log("[ERROR] HMI TFT size mismatch: expected=%ld, transferred=%ld", file_size, (long)fdownsize);
        }
        else{
        }
    }
    fclose(fd);
    return 0;
}

/*
*********************************************************************
作者: lcg
文件: main.c
函数: main_judeg_first_user_config
功能: 读取用户配置文件use_conf.txt, 判断启动类型
参数: 无
返回值:
  - 0:  正常启动, 已完成首次设置
  - 88: 需要显示首次设置向导
  - 99: 固件更新后需要执行初始化
  - -2: 配置文件不存在
  - -3: JSON解析失败
  - -4: number字段为0
说明:
  主逻辑:
  1) 打开配置文件use_conf.txt
  2) 解析JSON配置, 读取number和Update_states字段
  3) 根据Update_states判断是否更新后启动
  4) 根据number判断是否首次设置
  5) 正常启动时读取各项配置(机器名/语言/温度单位/Z轴位置等)
  6) 发送Z轴位置到Klipper
*********************************************************************
*/
int main_judeg_first_user_config()
{
    FILE *fd;
    char data[256];
    char Lo_send[256];

    #if MAIN_VERSION == MKS_VERSION
    char Lo_path[128] = "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf.txt";
    #else
    char Lo_path[128] = "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf.txt";
    #endif

    //lcg: 打开配置文件;
    fd = fopen(Lo_path, "r+");
    if (fd == NULL){
        return -2;
    }

    //lcg: 读取文件内容;
    fread(data, 256, 1, fd);

    //lcg: 解析JSON配置;
    cJSON *root = cJSON_Parse(data);
    if (!root){
        return -3;
    }

    cJSON *item = NULL;
    cJSON *update = NULL;
    int num = 0;
    int update_states = 0;

    //lcg: 读取number字段(首次启动标志);
    item = cJSON_GetObjectItem(root, "number");
    if (item != NULL){
        num = item->valueint;
    }

    //lcg: 读取Update_states字段(更新状态);
    update = cJSON_GetObjectItem(root, "Update_states");
    if (update != NULL && update->valueint != 0){
        update_states = update->valueint;
    }
    fclose(fd);

    //lcg: 根据更新状态判断启动类型;
    if (update_states == 0){
        if (num == 0){
            //lcg: 配置无效;
            printf("num == %d\n\n\n\n", num);
            return -4;
        }
        else if (num == 88){
            //lcg: 需要显示首次设置向导;
            printf("num == %d\n\n\n\n", num);
            return 88;
        }
        else{
            //lcg: 正常启动, 读取各项配置;
            //lcg: 读取机器名称;
            cJSON *name = cJSON_GetObjectItem(root, "name");
            if (name != NULL){
                memset(G_MachineName, 0, 32);
                strcat(G_MachineName, name->valuestring);
                //lcg: 更新所有页面的机器名称;
                utils_Global_Control(G_MachineName, strlen(G_MachineName), 2, 2);
            }
            //lcg: 读取自动关机等待时间;
            cJSON *SetWaitTime = cJSON_GetObjectItem(root, "SetWaitTime");
            if (SetWaitTime != NULL){
                g_screensaver_set_wait_time = SetWaitTime->valueint * 12;
            }
            //lcg: 读取语言设置;
            cJSON *Language = cJSON_GetObjectItem(root, "Language");
            if (Language != NULL){
                G_Language = Language->valueint;
            }
            //lcg: 读取温度单位;
            cJSON *Tempunit = cJSON_GetObjectItem(root, "Tempunit");
            if (Tempunit != NULL){
                G_tempunit = Tempunit->valueint;
            }
            //lcg: 读取Z轴位置并发送到Klipper;
            cJSON *position_z = cJSON_GetObjectItem(root, "G_printer_position_z");
            if (position_z != NULL){
                if (position_z->valueint > 0 && position_z->valueint < 302){
                    G_printer_position_z = position_z->valueint;
                    G_printer_position_z_data = G_printer_position_z;
                    sleep(1);
                    //lcg: 发送Z轴位置到Klipper;
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":54239,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_KINEMATIC_POSITION Z=%d\"}}", G_printer_position_z);
                    websocket_pthread_client_send(Lo_send);
                }
                //lcg: 位置越界时重置为默认值;
                if (G_printer_position_z_data > 302){
                    G_printer_position_z_data = 150;
                }
            }
            //lcg: 读取切刀位置(仅存储, 更新时重新获取);
            cJSON *Cutting_blade_position = cJSON_GetObjectItem(root, "G_Cutting_blade_position");
            if (Cutting_blade_position != NULL){
                G_Cutting_blade_position = Cutting_blade_position->valueint;
                printf("G_Cutting_blade_position:%d\n", G_Cutting_blade_position);
            }
            return 0;
        }
    }
    else{
        //lcg: 固件更新后需要执行初始化;
        return 99;
    }
    return 0;
}

/*
*********************************************************************
作者: lcg
文件: main.c
函数: main_judeg_first_update_user_config
功能: 读取固件更新配置文件use_conf_update.txt
参数: 无
返回值:
  - 0:  正常状态
  - 88: 需要执行更新后初始化
  - -2: 配置文件不存在
  - -3: JSON解析失败
说明:
  主逻辑:
  1) 打开更新配置文件use_conf_update.txt
  2) 解析JSON配置, 读取number字段
  3) 判断是否需要执行更新后初始化
*********************************************************************
*/
int main_judeg_first_update_user_config()
{
    FILE *fd;
    char data[256];
    char Lo_send[256];
    #if MAIN_VERSION == MKS_VERSION
    char Lo_path[128] = "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf_update.txt";
    #else
    char Lo_path[128] = "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf_update.txt";
    #endif
    //lcg: 打开更新配置文件;
    fd = fopen(Lo_path, "r+");
    if (fd == NULL){
        return -2;
    }
    //lcg: 读取文件内容;
    fread(data, 256, 1, fd);
    //lcg: 解析JSON配置;
    cJSON *root = cJSON_Parse(data);
    if (!root){
        return -3;
    }
    cJSON *item = NULL;
    cJSON *update = NULL;
    int num = 0;
    int update_states = 0;
    //lcg: 读取number字段;
    item = cJSON_GetObjectItem(root, "number");
    if (item != NULL){
        num = item->valueint;
    }
    //lcg: 读取Update_states字段;
    update = cJSON_GetObjectItem(root, "Update_states");
    if (update != NULL && update->valueint != 0){
        update_states = update->valueint;
    }
    fclose(fd);
    //lcg: 判断是否需要执行更新后初始化;
    if (num == 88){
        printf("num == %d\n\n\n\n", num);
        return 88;
    }
    return 0;
}

/*
*********************************************************************
作者: lcg
文件: main.c
函数: main_system_save_user_config
功能: 保存系统配置到use_conf.txt文件
参数: 无
返回值: 0:成功
说明:
  主逻辑:
  1) 打开配置文件(覆盖写入模式)
  2) 组装JSON配置字符串, 包含:
     - number: 启动标志(固定为1)
     - name: 机器名称
     - SetWaitTime: 自动关机等待时间(分钟)
     - Update_states: 更新状态
     - Language: 语言设置
     - Tempunit: 温度单位
     - G_printer_position_z: Z轴位置
     - G_Cutting_blade_position: 切刀位置
  3) 写入文件并关闭
*********************************************************************
*/
int main_system_save_user_config()
{
    FILE *fd;
    char data[256];
    #if MAIN_VERSION == MKS_VERSION
    char Lo_path[128] = "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf.txt";
    #else
    char Lo_path[128] = "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf.txt";
    #endif
    //lcg: 打开配置文件(覆盖写入);
    fd = fopen(Lo_path, "w+");
    if (fd != NULL){
        //lcg: 组装JSON配置字符串;
        memset(data, 0, 256);
        sprintf(data, "{\"number\":1,\"name\":\"%s\",\"SetWaitTime\":%d,\"Update_states\":%d,\"Language\":%d,\"Tempunit\":%d,\"G_printer_position_z\":%d,\"G_Cutting_blade_position\":%d}", 
                G_MachineName, 
                (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 1, 
                G_version_update.states, 
                G_Language, 
                G_tempunit, 
                G_printer_position_z, 
                G_Cutting_blade_position);
        fwrite(data, strlen(data) + 1, 1, fd);
        fclose(fd);
    }
    printf("123\n");
    return 0;
}

/*
*********************************************************************
作者: lcg
文件: main.c
函数: main_reset_factory_default_config_file
功能: 恢复出厂设置, 重置所有配置为默认值
参数: 无
返回值: 0:成功
说明:
  主逻辑:
  1) 打开配置文件(覆盖写入模式)
  2) 组装默认配置JSON:
     - number: 0(需要重新设置)
     - name: "ARCO"
     - SetWaitTime: 30分钟
     - Update_states: 0
     - Language: 0(英语)
     - Tempunit: 0(摄氏度)
     - G_printer_position_z: 100mm
     - G_Cutting_blade_position: 保持当前值
  3) 写入文件并关闭
*********************************************************************
*/
int main_reset_factory_default_config_file()
{
    utils_system_log("[FACTORY-RESET] 开始执行恢复出厂设置, 重置所有配置为默认值"); //lcg260408: 记录恢复出厂执行;
    FILE *fd;
    char data[256];
    #if MAIN_VERSION == MKS_VERSION
    char Lo_path[256] = "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf.txt";
    #else
    char Lo_path[256] = "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf.txt";
    #endif
    //lcg: 打开配置文件(覆盖写入);
    fd = fopen(Lo_path, "w+");
    if (fd != NULL){
        //lcg: 组装默认配置JSON;
        memset(data, 0, 256);
        sprintf(data, "{\"number\":0,\"name\":\"ARCO\",\"SetWaitTime\":30,\"Update_states\":0,\"Language\":0,\"Tempunit\":0,\"G_printer_position_z\":100,\"G_Cutting_blade_position\":%d}", G_Cutting_blade_position);
        //lcg260408: 增加fwrite错误检查;
        if (fwrite(data, strlen(data) + 1, 1, fd) != 1) {
            utils_system_log("[FACTORY-RESET] ERROR: use_conf.txt写入失败");
        }
        fclose(fd);
        //lcg260408: 同步文件系统确保数据落盘;
        sync();
    }
    return 0;
}

/*
*********************************************************************
作者: lcg
文件: main.c
函数: main_reset_firmware_update_config_file
功能: 重置固件更新配置文件use_conf_update.txt
参数:
  - num : 重置类型(0:正常状态 1:更新后初始化)
返回值: 0:成功
说明:
  主逻辑:
  1) 打开更新配置文件(覆盖写入模式)
  2) 根据参数设定不同的number值:
     - num=0: number设为1(正常状态)
     - num=1: number设为88(需要执行更新后初始化)
  3) 写入文件并关闭
  4) 同步文件系统确保写入
*********************************************************************
*/
int main_reset_firmware_update_config_file(int num)
{
    FILE *fd;
    char data[256];
    #if MAIN_VERSION == MKS_VERSION
    char Lo_path[256] = "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf_update.txt";
    #else
    char Lo_path[256] = "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf_update.txt";
    #endif
    //lcg: 打开更新配置文件(覆盖写入);
    fd = fopen(Lo_path, "w+");
    if (fd != NULL){
        memset(data, 0, 256);
        if (num == 0){
            //lcg: 正常状态配置;
            sprintf(data, "{\"number\":1,\"name\":\"ARCO\",\"SetWaitTime\":30,\"Update_states\":0,\"Language\":0,\"Tempunit\":0,\"G_printer_position_z\":100,\"G_Cutting_blade_position\":%d}", G_Cutting_blade_position);
        }
        else{
            //lcg: 更新后初始化配置;
            sprintf(data, "{\"number\":88,\"name\":\"ARCO\",\"SetWaitTime\":30,\"Update_states\":0,\"Language\":0,\"Tempunit\":0,\"G_printer_position_z\":100,\"G_Cutting_blade_position\":%d}", G_Cutting_blade_position);
        }
        fwrite(data, strlen(data) + 1, 1, fd);
        fclose(fd);
    }
    //lcg: 同步文件系统确保写入;
    system("sync");
    return 0;
}

/*
*********************************************************************
作者: lcg
文件: main.c
函数: main_version
功能: 组装并显示固件版本信息, 发送到HMI屏幕
参数: 无
返回值: 无
说明:
  主逻辑:
  1) 设置WebSocket客户端版本
  2) 发送各模块版本到HMI屏幕:
     - vv_1: Klipper固件版本(phrozen/5/15)
     - vv_2: WebSocket客户端版本
     - vv_3: UI界面版本
     - vv_4: printer.cfg和gcode_macro版本
     - vv_5: AMS模块版本(4个通道)
     - ams_sum: AMS汇总版本
  3) 版本号转换: 5位数字转vX.X.X格式
     - 24年为0, 25年为1, 依此类推
     - 例如: 25098 -> v1.9.8
  4) 发送综合版本号vv_sum到HMI屏幕
*********************************************************************
*/
void main_version()
{
    //lcg: 设置WebSocket客户端版本;
    G_version_info.v_websocket_client.fwVersion = FW_VERSION;
    char Lo_send[256];
    pthread_mutex_lock(&g_uart_screen_lock);
    //lcg: 发送Klipper固件版本;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printerinfo.vv_1.txt=\"%d/%d/%d\"", G_version_info.v_klipper_phrozen.fwVersion, G_version_info.v_klipper_5.fwVersion, G_version_info.v_klipper_15.fwVersion);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    //lcg: 发送WebSocket客户端版本;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printerinfo.vv_2.txt=\"%d\"", G_version_info.v_websocket_client.fwVersion);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    //lcg: 发送UI界面版本;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printerinfo.vv_3.txt=\"%d\"", G_version_info.v_ui.fwVersion);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    //lcg: 发送配置文件版本;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printerinfo.vv_4.txt=\"%s / %s\"", printer_version, printer_gcode_macro_version);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    //lcg260407: 发送AMS模块版本(始终显示版本栏, AMS离线时显示00000);
    if (G_version_info.v_AMS_SN1.fwVersion != 0){
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "printerinfo.vv_5.txt=\"%d / %d / %d / %d\"", G_version_info.v_AMS_SN1.fwVersion, G_version_info.v_AMS_SN2.fwVersion, G_version_info.v_AMS_SN3.fwVersion, G_version_info.v_AMS_SN4.fwVersion);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(10);
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "printerinfo.ams_sum.txt=\"%d\"", G_version_info.v_AMS_SN1.fwVersion);
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(10);
    }
    else {
        //lcg260407: AMS未连接时套件版本显示00000;
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "printerinfo.vv_5.txt=\"00000\"");
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(10);
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "printerinfo.ams_sum.txt=\"00000\"");
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(10);
    }
    int Lo_v = 0;
    printf("G_version_info.v_klipper_phrozen.fwVersion:%d \n", G_version_info.v_klipper_phrozen.fwVersion);
    //lcg: 使用WebSocket客户端版本作为综合版本;
    Lo_v = G_version_info.v_websocket_client.fwVersion;
    printf("G_version_info.Lo_v:%d \n", Lo_v);
    //lcg: 组装综合版本字符串(24年为0, 25年为1, 26年为2等);
    memset(G_version_info.V_Sum, 0, 20);
    sprintf(G_version_info.V_Sum, "v%d.%d.%d", ((Lo_v / 1000) - 25 + 1), (((Lo_v % 1000) - (Lo_v % 10)) / 10), (Lo_v % 10));
    //lcg: 发送综合版本到HMI屏幕;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printerinfo.vv_sum.txt=\"v%d.%d.%d\"", ((Lo_v / 1000) - 25 + 1), (((Lo_v % 1000) - (Lo_v % 10)) / 10), (Lo_v % 10));
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    pthread_mutex_unlock(&g_uart_screen_lock);
}


/*
*********************************************************************
作者: lcg
文件: main.c
函数: main
功能: 程序主入口, 负责完整的系统初始化流程和主循环
参数: 无
返回值: 0:正常退出
说明:
  主逻辑:
  1) 调用utils_check_klipper_mcu_usb_by_id()检查并更新设备串口by-id配置
  2) 调用main_file_abnormal_init()初始化全局数据和默认值
  3) 初始化UDS Socket连接(3个通道: 10/11/12)
  4) 创建UDS连接状态轮询线程和心跳计时线程
  5) 向Klipper发送版本查询命令
  6) 调用main_uartinit()初始化UART串口
  7) 检查USB状态并挂载USB设备
  8) 检查USB中是否有屏幕固件更新文件, 有则执行更新
  9) 创建12个工作线程:
     - uart_pthread_init/time_find_5s_task_pthread/wifi_manage_pthread_main
     - websocket_pthread_main_init/Usb_pthread/webreceive_pthread_main_init
     - picture_pthread_init/Popup_pthread/Time_pthread
     - Reprint_pthread/log_states_pthread_main_init/tcpserver_pthread_main_init
  10) 等待WebSocket连接就绪(g_websocket_ready==1)
  11) 调用main_init()执行开机初始化
  12) 启动PhrozenGo服务和OTA升级进程
  13) 进入主循环: 版本查询(每5秒) + 温度实时更新(每2秒)
*********************************************************************
*/
extern void fw_provenance_record(void);

int main(void)
{
    int lo_temperature_refresh_count = 0;
    int lo_get_version_count = 0;
    char lo_uart_screen_send_buffer[250];
    //lcg: 开机检查串口by-id配置并更新;
    utils_check_klipper_mcu_usb_by_id();
    //lancaigang260402：文件异常处理；初始化全局数据和默认值;
    main_file_abnormal_init();
    // Firmware provenance record (see fw_provenance.c)
    fw_provenance_record();
    cfg_archive_start();
    sleep(1);
    //lcg: 初始化UDS Socket连接(3个通道);
    UDSClient_InitUDSSocket10();
    sleep(1);
    UDSClient_InitUDSSocket11();
    sleep(1);
    UDSClient_InitUDSSocket12();
    sleep(3);
    if (G_UDSClientFd10 > 0 && G_UDSClientFd11 > 0 && G_UDSClientFd12 > 0){
        //lcg: 三个UDS通道均连接成功;
        printf("[main.c(main)]G_UDSClientFd10;G_UDSClientFd11;G_UDSClientFd12;success\n");
        unixSocketConnectToServerFlag = 0;
        unixSocketClientConnectCount = DEF_UNIXSOCKETCONNECTCNT;
        //lcg: 创建UDS连接状态轮询线程;
        pthread_create(&unixSocketConnectPollid, NULL, UDSClient_unixSocketConnectPollThread, NULL);
    }
    else{
    }
    sleep(1);
    //lcg: 创建心跳计时线程;
    pthread_create(&g_main_timer_poll_id, NULL, main_timer_poll_thread, NULL);
    //lcg: 延迟等待Klipper服务启动;
    sleep(6);
    //lcg: 向Klipper发送版本查询命令;
    uint8_t lo_udsclient_send_json_buffer[512] = {0};
    sprintf(lo_udsclient_send_json_buffer, "{\"Cluster_ID\":0,\"Command\":95}");
    UDSClient_VirtualAppSendJson(strlen(lo_udsclient_send_json_buffer), lo_udsclient_send_json_buffer);
    //lcg: 初始化 UART 串口并创建互斥锁;
    main_uartinit();
    pthread_mutex_init(&g_uart_screen_lock, NULL);
        
    //lcg: 【重要】先创建所有必要的工作线程，确保系统功能正常;
    int thread_create_ret = 0;
    // lancaigang260402: 创建关键线程并检查创建结果;
    //lancaigang260402: 创建UART线程并检查创建结果;
    thread_create_ret = pthread_create(&g_uart_pthread, NULL, uart_pthread_init, NULL);
    if (thread_create_ret != 0) {
        PRZ_LOG_FATAL("Failed to create UART thread: %d", thread_create_ret);
        // 发送串口屏弹窗提示 - 错误码 100
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=100", strlen("popup1.pop_num.val=100"), 0, TRUE);
        usleep(500000); // 等待弹窗显示
        return -1;  // 关键线程创建失败，退出程序
    }
    PRZ_LOG_INFO("UART thread created successfully");
    //lancaigang260402: 创建5秒周期任务线程并检查创建结果;
    thread_create_ret = pthread_create(&g_time_find_5s_task_id, NULL, time_find_5s_task_pthread, NULL);
    if (thread_create_ret != 0) {
        PRZ_LOG_FATAL("Failed to create TimeFind thread: %d", thread_create_ret);
        // 发送串口屏弹窗提示 - 错误码 101
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=101", strlen("popup1.pop_num.val=101"), 0, TRUE);
        usleep(500000);
        return -1;
    }
    PRZ_LOG_INFO("TimeFind thread created successfully");
    //lancaigang260402: 创建WiFi管理线程并检查创建结果;
    thread_create_ret = pthread_create(&g_wifi_manage_pthread_id, NULL, wifi_manage_pthread_main, NULL);
    if (thread_create_ret != 0) {
        PRZ_LOG_FATAL("Failed to create WiFiManage thread: %d", thread_create_ret);
        // 发送串口屏弹窗提示 - 错误码 102
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=102", strlen("popup1.pop_num.val=102"), 0, TRUE);
        usleep(500000);
        return -1;
    }
    PRZ_LOG_INFO("WiFiManage thread created successfully");
    thread_create_ret = pthread_create(&G_Usb_pthread, NULL, Usb_pthread, NULL);
    if (thread_create_ret != 0) {
        PRZ_LOG_FATAL("Failed to create Usb_pthread: %d", thread_create_ret);
        // 发送串口屏弹窗提示 - 错误码 103
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=103", strlen("popup1.pop_num.val=103"), 0, TRUE);
        usleep(500000);
        return -1;
    }
    PRZ_LOG_INFO("Usb_pthread created successfully");
    thread_create_ret = pthread_create(&g_websocket_pthread_id, NULL, websocket_pthread_main_init, NULL);
    if (thread_create_ret != 0) {
        PRZ_LOG_FATAL("Failed to create WebSocket thread: %d", thread_create_ret);
        // 发送串口屏弹窗提示 - 错误码 104
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=104", strlen("popup1.pop_num.val=104"), 0, TRUE);
        usleep(500000);
        return -1;
    }
    PRZ_LOG_INFO("WebSocket thread created successfully");
    thread_create_ret = pthread_create(&g_webreceive_pthread_id, NULL, webreceive_pthread_main_init, NULL);
    if (thread_create_ret != 0) {
        PRZ_LOG_FATAL("Failed to create WebReceive thread: %d", thread_create_ret);
        // 发送串口屏弹窗提示 - 错误码 105
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=105", strlen("popup1.pop_num.val=105"), 0, TRUE);
        usleep(500000);
        return -1;
    }
    PRZ_LOG_INFO("WebReceive thread created successfully");
    thread_create_ret = pthread_create(&g_picture_pthread, NULL, picture_pthread_init, NULL);
    if (thread_create_ret != 0) {
        PRZ_LOG_FATAL("Failed to create Picture thread: %d", thread_create_ret);
        // 发送串口屏弹窗提示 - 错误码 106
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=106", strlen("popup1.pop_num.val=106"), 0, TRUE);
        usleep(500000);
        return -1;
    }
    PRZ_LOG_INFO("Picture thread created successfully");
    thread_create_ret = pthread_create(&G_Popup_pthread, NULL, Popup_pthread, NULL);
    if (thread_create_ret != 0) {
        PRZ_LOG_FATAL("Failed to create Popup thread: %d", thread_create_ret);
        // 发送串口屏弹窗提示 - 错误码 107
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=107", strlen("popup1.pop_num.val=107"), 0, TRUE);
        usleep(500000);
        return -1;
    }
    PRZ_LOG_INFO("Popup thread created successfully");
    thread_create_ret = pthread_create(&G_Time_pthread, NULL, Time_pthread, NULL);
    if (thread_create_ret != 0) {
        PRZ_LOG_FATAL("Failed to create Time thread: %d", thread_create_ret);
        // 发送串口屏弹窗提示 - 错误码 108
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=108", strlen("popup1.pop_num.val=108"), 0, TRUE);
        usleep(500000);
        return -1;
    }
    PRZ_LOG_INFO("Time thread created successfully");
    thread_create_ret = pthread_create(&G_Reprint_pthread, NULL, reprint_pthread, NULL);
    if (thread_create_ret != 0) {
        PRZ_LOG_FATAL("Failed to create Reprint thread: %d", thread_create_ret);
        // 发送串口屏弹窗提示 - 错误码 109
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=109", strlen("popup1.pop_num.val=109"), 0, TRUE);
        usleep(500000);
        return -1;
    }
    PRZ_LOG_INFO("Reprint thread created successfully");
    thread_create_ret = pthread_create(&g_log_states_pthread_id, NULL, log_states_pthread_main_init, NULL);
    if (thread_create_ret != 0) {
        PRZ_LOG_FATAL("Failed to create LogStates thread: %d", thread_create_ret);
        // 发送串口屏弹窗提示 - 错误码 110
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=110", strlen("popup1.pop_num.val=110"), 0, TRUE);
        usleep(500000);
        return -1;
    }
    PRZ_LOG_INFO("LogStates thread created successfully");
    thread_create_ret = pthread_create(&g_tcpserver_pthread_id, NULL, tcpserver_pthread_main_init, NULL);
    if (thread_create_ret != 0) {
        PRZ_LOG_FATAL("Failed to create TCPServer thread: %d", thread_create_ret);
        // 发送串口屏弹窗提示 - 错误码 111
        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=111", strlen("popup1.pop_num.val=111"), 0, TRUE);
        usleep(500000);
        return -1;
    }
    PRZ_LOG_INFO("TCPServer thread created successfully");
    PRZ_LOG_SUCCESS("All critical threads created successfully!");
    //lcg: 短暂延迟等待线程初始化;
    usleep(100000); // 100ms
    //lcg: 检查 USB 状态并挂载 USB 设备;
    if (utils_get_usbsater() == 1){
        #if MAIN_VERSION == MKS_VERSION
        utils_get_usbmount("/home/mks/printer_data/gcodes/USB_2");
        utils_get_usbmount("/home/mks/printer_data/gcodes/USB_1");
        utils_get_usbmount("/home/mks/printer_data/gcodes/USB");
        #else
        utils_get_usbmount("/home/prz/printer_data/gcodes/USB_2");
        utils_get_usbmount("/home/prz/printer_data/gcodes/USB_1");
        utils_get_usbmount("/home/prz/printer_data/gcodes/USB");
        #endif
    }
    //lcg: 检查 USB 中是否有屏幕固件更新文件，有则执行更新;
    if (utils_FirstUpdate_fddir(G_UsbPath) == 1){
        printf("G_Updatepath_update:%s\n", G_Updatepath);
        pthread_mutex_lock(&g_uart_screen_lock);
        main_screen_fw_update(G_Updatepath);
        pthread_mutex_unlock(&g_uart_screen_lock);
    }
    //lcg: PRZ 版本需要手动初始化 USB 挂载;
    #if MAIN_VERSION == MKS_VERSION
    #else
    usb_mount_init();
    #endif
    //lcg: 等待WebSocket连接就绪;
    while (1){
        // lancaigang260331: 等待WebSocket连接就绪;
        if (g_websocket_ready == 1){
            break;
        }
        //lancaigang260331: 等待1秒后继续检查；如果没有就绪，是不是串口屏就没反应了？
        sleep(1);
    }
    //lcg260407: 等待UDSClient连接成功, 保证串口屏显示前klipper通信就绪;
    int uds_wait_count = 0;
    while (uds_wait_count < 30) {  //lcg260407: 最多等待30秒;
        if (unixSocketConnectToServerFlag == 1) {
            printf("UDS连接成功, 继续启动 (等待%d秒)\n", uds_wait_count);
            break;
        }
        sleep(1);
        uds_wait_count++;
    }
    if (uds_wait_count >= 30) {
        printf("警告: UDS连接超时(30秒), 强制继续启动\n");
    }
    //lcg: 执行开机初始化(加载配置、显示界面);
    main_init();
    #if MAIN_VERSION == MKS_VERSION
    //lcg: MKS版本清理系统缓存;
    utils_clear_system_cache();
    //lcg: 复制 soft_shutdown.sh 到 /root/ 目录(需root权限);
    system("echo makerbase | sudo -S cp -f /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/soft_shutdown.sh /root/ 2>/dev/null && echo makerbase | sudo -S chmod +x /root/soft_shutdown.sh 2>/dev/null");
    PRZ_LOG_INFO("soft_shutdown.sh copied to /root/");
    #else
    printf("NO utils_clear_system_cache !\n");
    #endif
    sleep(3);
    //lcg: 设置子进程信号处理器;
    signal(SIGCHLD, tcpserver_sigchld_handler);
    usleep(100);
    // lancaigang260325: 启动前先强制清理旧进程实例, 确保启动状态干净;
    // lancaigang260325: 清除 PhrozenGoStart.sh 及其子进程;
    system("pkill -9 -f PhrozenGoStart.sh 2>/dev/null; sleep 0.5");
    // lancaigang260325: 清除 phrozen-go-dev 进程;
    system("pkill -9 -f phrozen-go-dev 2>/dev/null; sleep 0.5");
    // lancaigang260325: 清除 ota_control 进程;
    system("pkill -9 -f ota_control 2>/dev/null; sleep 0.5");
    // lancaigang260325: 清除 flock 锁文件, 避免上次未正常退出残留锁导致 PhrozenGoStart.sh 误判已运行;
    system("rm -f /tmp/PhrozenGoStart.lock 2>/dev/null");
    PRZ_LOGI("Cleaned up stale PhrozenGoStart/phrozen-go-dev/ota_control processes.");
    // lancaigang260325: 启动PhrozenGo服务进程, 脚本自身通过 flock 文件锁保证单例运行;
    system("/home/mks/klipper/klippy/extras/phrozen_dev/PhrozenGoStart.sh &");
    PRZ_LOGI("PhrozenGoStart.sh launched.");
    sleep(3);
    //lcg: 启动OTA升级进程;
    tcpserver_launch_single_instance(OTA_PROCESS);
    usleep(100);
    //lcg: 主循环: 温度实时更新和版本查询;
    while (1){
        //lcg260407: 每约5秒查询版本信息(仅更新内存, 不刷新串口屏);
        if (g_printer_status_readfd == 1 && lo_get_version_count > 2){
            UDSClient_VirtualAppSendJson(strlen(lo_udsclient_send_json_buffer), lo_udsclient_send_json_buffer);
            lo_get_version_count = 0;
            //lcg260408: 每约5秒打印各组件版本信息, 用于调试监控;
            printf("[VERSION] Klipper=%d/%d/%d, WS=%d, UI=%d, AMS_Hub=%d, AMS_SN=%d/%d/%d/%d, USB=%d, AMS=%d, APP=%d, WiFi=%d\n",
                G_version_info.v_klipper_phrozen.fwVersion,
                G_version_info.v_klipper_5.fwVersion,
                G_version_info.v_klipper_15.fwVersion,
                G_version_info.v_websocket_client.fwVersion,
                G_version_info.v_ui.fwVersion,
                G_version_info.V_AMs_hub.fwVersion,
                G_version_info.v_AMS_SN1.fwVersion,
                G_version_info.v_AMS_SN2.fwVersion,
                G_version_info.v_AMS_SN3.fwVersion,
                G_version_info.v_AMS_SN4.fwVersion,
                G_usbstates, G_AMSstate, G_app_data.state, G_wifistates);
        }
        //lcg260408: 获取版本失败(UDS未连接)时触发重连;
        else if (g_printer_status_readfd != 1 && lo_get_version_count > 2){
            lo_get_version_count = 0;
            utils_uds_log("[VERSION] 获取版本失败, UDS未连接(readfd=%d), 触发重连", g_printer_status_readfd);
            if (unixSocketConnectToServerFlag == 0) {
                UDSClient_ReconnectAfterUpgrade();
            }
        }
        //lcg: 温度实时更新(非图片发送期间, 每2秒);
        if (G_temp_real_time != 0 && lo_temperature_refresh_count > 2 && g_thumb_picture_send_flag != 1){
            printf("time : %d\n ", lo_temperature_refresh_count);
            printf("time : %d\n ", lo_temperature_refresh_count);
            printf("time : %d\n ", lo_temperature_refresh_count);
            printf("time : %d\n ", lo_temperature_refresh_count);
            printf("time : %d\n ", lo_temperature_refresh_count);
            pthread_mutex_lock(&g_uart_screen_lock);
            //lcg: 发送挤出机温度到HMI屏幕;
            memset(lo_uart_screen_send_buffer, 0, 256);
            sprintf(lo_uart_screen_send_buffer, "EXT_TXT.txt=\"%d\"", g_in_printing_data_st.extruder_data);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_screen_send_buffer, strlen(lo_uart_screen_send_buffer), 0, TRUE);
            usleep(10);
            //lcg: 发送热床温度到HMI屏幕;
            memset(lo_uart_screen_send_buffer, 0, 256);
            sprintf(lo_uart_screen_send_buffer, "BED_TXT.txt=\"%d\"", g_in_printing_data_st.heater_data);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_screen_send_buffer, strlen(lo_uart_screen_send_buffer), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            lo_temperature_refresh_count = 0;
        }
        //lcg: 计时器递增(防溢出);
        if (lo_get_version_count < 10){
            lo_get_version_count++;
        }
        if (lo_temperature_refresh_count < 10){
            lo_temperature_refresh_count++;
        }
        sleep(2);
    }
    //lcg: 释放互斥锁资源;
    pthread_mutex_destroy(&g_uart_screen_lock);
    return 0;
}











