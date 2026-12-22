/***************************************************************/
// 项目名称：FDM voron 多色 UI后端程序
// 芯片类型:
// 研发人员：
// 开发时间: 2023-11-20
/**************************************************************/
#include "Global.h"

#if MAIN_VERSION == MKS_VERSION
#else
#include "./usb/usb.h"
extern int usb_mount_init();
#endif

pthread_mutex_t G_UartMute;

pthread_t G_TimeFind_pthread;
pthread_t G_WifiManage_pthread;
pthread_t G_Webreceive_pthread;
pthread_t G_Uart_pthread;
pthread_t G_Websocket_pthread;
pthread_t G_Usb_pthread;
pthread_t G_Picture_pthread;
pthread_t G_Popup_pthread;
pthread_t G_Time_pthread;

pthread_t G_Reprint_pthread;
pthread_t G_Log_pthread;
pthread_t G_TcpServer_pthread;

char G_Updatepath[200] = {0};
Wifi_Name_Set G_wifinameset = {0};
CMDData G_CmdData = {0};
Usb_Name_Set G_usbnameset = {0};
PrintingData G_printingdata = {0};

PopupData G_popupdata = {0};
Timedata G_timedata = {0};
Local_Name_Set G_localnameset = {0};
AMSData G_AmsData = {0};
His_Name_Set G_hisnameset = {0};
ChooseData G_choosedata = {0};
Stepper_Enable G_stepper = {0};
version_info G_version_info = {0};
version_update G_version_update = {0};
G_choosedata_multi G_choosedata_multi_his = {0};
G_choosedata_multi G_choosedata_multi_local = {0};
G_choosedata_multi G_choosedata_multi_usb = {0};
Herdware_data G_herdware_data = {0};
ColorSet colorSet = {0};
USB_COPY_LOCAL_DATA G_usb_copy_local_data = {0};
CHAMBER_FAN_DATA G_chamber_fan_data = {0};
APP_DATA G_app_data = {0};

int G_First_print = 0;

int G_extern_return = 0;
int G_filamen_ams_first = 0;

int G_usb_copy_local = 0;

int G_RET;
int G_RET_UPDATE;
int G_check_print = 0;
// 串口通信
int G_Uartfd;
int G_keyboard;
int G_Websocketfd; // websocketfd
int G_webreadfd;   // 接收websocker命令解析判断s
int G_headmovedata;
int G_extruder = 0;
int G_wifistates = 0;
int G_usbstates = 0;
int G_HE_sensor = 0;

#if MAIN_VERSION == MKS_VERSION
char G_UsbPath[128] = "/home/mks/printer_data/gcodes/USB/";
char G_ALLUpdatePath[128] = "/home/mks/printer_data/gcodes/USB";
char G_LocalPath[128] = "/home/mks/printer_data/gcodes";
#else
char G_UsbPath[128] = "/home/prz/printer_data/gcodes/USB/";
char G_ALLUpdatePath[128] = "/home/prz/printer_data/gcodes/USB";
char G_LocalPath[128] = "/home/prz/printer_data/gcodes";
#endif

char G_PrintPath[10] = "USB";
char G_MachineName[32] = " ";
int G_Printplan = 0;
int G_Firstextruder;
int G_Vibrate = 0;
int G_Picsend = 0;
int G_Passage = 0;
int G_Mode = 0;
int G_Bedmesh = 0;
int G_confirm = 0;
int G_Nozzle = 0;
int G_Picsates = 0;
int G_Choose = 0;
int G_WaitTime = 0;
int G_SetWaitTime = 120; // 120*5 = 600s = 10min
double G_z_offset = 0.01;
int G_calibration = 0;
int G_AMSstate_states = 0;
int G_filament_com = 0; // 单色filament的状态
int G_LED = 0;
int G_Language = 0; // 0英语
int G_First_calibrationNum = 0;
int G_Cutting_blade_position = 0;
double G_Discharge_box_position = 0;
int G_tempunit = 0; // 0摄氏度 1华氏度
int G_print_before_error = 0;
int G_first_teach = 0;
int G_printer_position_z = 100;      // 开机默认高度居中
int G_printer_position_z_data = 100; // 开机默认高度居中
int G_ams_ui_state = 0;
int G_Wifi_Refresh = 0;
char printer_gcode_macro_version[32] = ""; // 对应 printer_gcode_macro.cfg
char printer_version[32] = "";             // 对应 printer.cfg
int G_temp_real_time = 0;                  // 左上角温度实时是否开启
int G_set_temp = 0;                        // 温度页面跳转
int G_active_dev_id = 0;
int G_printplan_states = 0;

int G_ams_update_state = 0; // 更新状态以及超时等
int G_ams_update_time = 0;
int G_ams_update_value = 0;

int G_print_pause_states = 0;
int G_print_pause = 0;

int G_print_cancel = 0;
int G_print_cancel_states = 0;

double points[POINTS_SIZE] = {0};
double G_max_points_value = 0;
double G_min_points_value = 0;

// lancaigang240402:添加uds功能
pthread_t unixSocketConnectPollid;
pthread_t timerPollid;
uint16 unixSocketConnectToServerFlag = 0;
int unixSocketClientConnectCount = 0;
uint16 unixsocketHeartbeatNum = 0;
uint16 unixsocketHeartbeatFlag = 0;
/***************************************************
 *  函数名称：
 *  输入参数：
 *  返 回 值:
 *  功能描述：
 ***************************************************/
// lancaigang240402:添加uds功能
void *main_timerPollThread(void *arg) // 计时线程，可用time函数或定时器timer，轮询计数方便一些
{
    // printf("[main.c(main_timerPollThread)]");

    FILE *fp;
    while (1)
    {
        unixsocketHeartbeatNum++;
        if (unixsocketHeartbeatNum > 60 * 10)
        { /*10s unixSocket心跳包时间*/
            unixsocketHeartbeatNum = 0;
            unixsocketHeartbeatFlag++;
            if (unixsocketHeartbeatFlag == 3)
            {
                unixsocketHeartbeatFlag = 0;
                // uds重连
                // UDSClient_Reconnect();
            }
        }

        usleep(100 * 1000); /* 100ms */
    }
}
/***************************************************
函数名称：main()函数
输入参数：
返 回 值:
功能描述：
***************************************************/
int main(void)
{
    int temp_time = 0;
    int version_time = 0;
    char Lo_send[250];

    // 开机检查by-id并更新
    utils_by_id();
    // 默认值
    main_DATA_init();
    sleep(5);
    // lancaigang240402：添加uds功能
    // printf("[main.c(main)]UDSClient_Init\n");
    UDSClient_InitUDSSocket10();
    UDSClient_InitUDSSocket11();
    UDSClient_InitUDSSocket12();
    if (G_UDSClientFd10 > 0 && G_UDSClientFd11 > 0 && G_UDSClientFd12 > 0)
    {
        printf("[main.c(main)]G_UDSClientFd10;G_UDSClientFd11;G_UDSClientFd12;success\n");
        unixSocketConnectToServerFlag = 0;
        unixSocketClientConnectCount = DEF_UNIXSOCKETCONNECTCNT;
        pthread_create(&unixSocketConnectPollid, NULL, UDSClient_unixSocketConnectPollThread, NULL);
    }
    else
    {
        // printf("[main.c(main)]G_UDSClientFd10;G_UDSClientFd11;G_UDSClientFd12;failsure\n");
    }
    pthread_create(&timerPollid, NULL, main_timerPollThread, NULL);

    sleep(5); // 延迟防止kilpper没起来
              ////////////////查看版本
    uint8_t frameData_payload_dataJSON[512] = {0};
    sprintf(frameData_payload_dataJSON, "{\"Cluster_ID\":0,\"Command\":95}");
    UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON), frameData_payload_dataJSON);

    // 串口设置和连接
    main_uartinit();
    pthread_mutex_init(&G_UartMute, NULL);

    if (utils_get_usbsater() == 1)
    {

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

    // utils_uart_setup_115200(G_Uartfd);

    // 判断需要首次更新或者更新失败重新更新
    if (utils_FirstUpdate_fddir(G_UsbPath) == 1)
    {
        printf("G_Updatepath_update:%s\n", G_Updatepath);
        pthread_mutex_lock(&G_UartMute);
        main_ScreenUpdate(G_Updatepath);
        pthread_mutex_unlock(&G_UartMute);
    }

    // 线程
    pthread_create(&G_Uart_pthread, NULL, Uart_pthread, NULL);
    pthread_create(&G_TimeFind_pthread, NULL, TimeFind_pthread, NULL);
    pthread_create(&G_WifiManage_pthread, NULL, WifiManage_pthread, NULL);
    pthread_create(&G_Websocket_pthread, NULL, Websocket_pthread, NULL);
    pthread_create(&G_Usb_pthread, NULL, Usb_pthread, NULL);
    pthread_create(&G_Webreceive_pthread, NULL, Webreceive_pthread, NULL);
    pthread_create(&G_Picture_pthread, NULL, Picture_pthread, NULL);
    pthread_create(&G_Popup_pthread, NULL, Popup_pthread, NULL);
    pthread_create(&G_Time_pthread, NULL, Time_pthread, NULL);

    pthread_create(&G_Reprint_pthread, NULL, reprint_pthread, NULL);
    pthread_create(&G_Log_pthread, NULL, log_pthread, NULL);
    pthread_create(&G_TcpServer_pthread, NULL, TcpServer_pthread, NULL);

#if MAIN_VERSION == MKS_VERSION
#else
    usb_mount_init(); // 挂载usb
#endif

    while (1)
    {
        if (G_confirm == 1)
        {
            break;
        }
        sleep(1);
    }

    main_init();

#if MAIN_VERSION == MKS_VERSION
    clear_system_cache();
#else
    printf("NO clear_system_cache !\n");
#endif

    sleep(3);

    signal(SIGCHLD, sigchld_handler);
    usleep(100);
    system("/home/mks/klipper/klippy/extras/phrozen_dev/PhrozenGoStart.sh &"); // 启动PhrozenGo服务进程
    sleep(3);
    launch_single_instance(OTA_PROCESS); // 启动ota进程
    usleep(100);

    while (1)
    {
        if (G_webreadfd == 1 && version_time > 5)
        {
            UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON), frameData_payload_dataJSON);
            version_time = 0;
        }
        if (G_temp_real_time != 0 && temp_time > 2 && G_Picsend != 1)
        {
            printf("time : %d\n ", temp_time);
            printf("time : %d\n ", temp_time);
            printf("time : %d\n ", temp_time);
            printf("time : %d\n ", temp_time);
            printf("time : %d\n ", temp_time);
            pthread_mutex_lock(&G_UartMute);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "EXT_TXT.txt=\"%d\"", G_printingdata.extruder_data);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            usleep(10);
            memset(Lo_send, 0, 256);
            sprintf(Lo_send, "BED_TXT.txt=\"%d\"", G_printingdata.heater_data);
            Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            temp_time = 0;
        }

        if (version_time < 10)
        {
            version_time++;
        }
        if (temp_time < 10)
        {
            temp_time++;
        }

        sleep(2);
    }
    // 释放互斥锁
    pthread_mutex_destroy(&G_UartMute);

    return 0;
}

/***************************************************
函数名称：int main_DATA_init
输入参数：
返 回 值:
功能描述：开机默认值
***************************************************/
void main_DATA_init()
{
    G_printingdata.extrude_factor = 100;
    G_printingdata.LED_STATES_Standby = 0;
    G_printingdata.total_ram = 6.7;
    G_printingdata.used_ram = 5;
    G_printingdata.free_ram = 1.7;
    memset(points, 0, sizeof(points));
    G_max_points_value = 0;
    G_min_points_value = 0;
    G_Wifi_Refresh = 1;

#if MAIN_VERSION == MKS_VERSION
    system("systemctl stop moonraker-obico.service");
    usleep(10);

    if (checkFile("/home/mks/printer_data/config/printer.cfg") != 1 && checkFile("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/printer.cfg") != 0)
    {
        system("cp /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/printer.cfg /home/mks/printer_data/config/printer.cfg");
    }

    

    if (checkFile("/home/mks/hdlDat/DriveCodeFile.dat") != 1 && checkFile("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat") != 0)
    {
        system("cp /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat /home/mks/hdlDat/DriveCodeFile.dat");
    }

    if (checkFile("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/virtual_sdcard.py") != 0)
    {
        system("cp /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/virtual_sdcard.py /home/mks/klipper/klippy/extras/");
        sleep(2);
        system("rm /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/virtual_sdcard.py");
    }
    if (checkFile("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/fluidd") != 0)
    {
        printf("fluidd\n");
        // 脚本
        int result = system("expect  /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/update_port.exp");

        if (result == 0)
        {
            printf("复制成功。\n");
        }
        else
        {
            printf("复制失败，错误码: %d\n", result);
        }
    }
    if (checkFile("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/mcu.py") != 0)
    {
        system("cp /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/mcu.py /home/mks/klipper/klippy/");
        sleep(2);
        system("rm /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/mcu.py");
    }
    if (checkFile("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/crowsnest.conf") != 0)
    {
        system("cp /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/crowsnest.conf  /home/mks/printer_data/config/crowsnest.conf");
        sleep(2);
        system("rm /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/crowsnest.conf");
    }

    create_directory_if_not_exists("/home/mks/printer_data/gcodes/.tmp"); // 创建目录放文件

    system("rm -rf /home/mks/moonraker-obico");
    usleep(10);
    system("rm -rf /home/mks/moonraker-obico-env");
    usleep(10);
    system("sync");
#else

    if (checkFile("/home/prz/hdlDat/DriveCodeFile.dat") != 1 && checkFile("/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat") != 0)
    {
        system("cp /home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat /home/prz/hdlDat/DriveCodeFile.dat");
    }
    usleep(10);
    create_directory_if_not_exists("/home/prz/printer_data/gcodes/.tmp"); // 创建目录放文件

    usleep(10);
    system("sync");

#endif
}

/***************************************************
函数名称：int main_init
输入参数：
返 回 值:
功能描述：开机后的准备
***************************************************/
void main_init()
{

    Utils_on_usb_3();

    char Lo_send[256];

    G_webreadfd = 1;

    pthread_mutex_lock(&G_UartMute);
    Utils_sendstring(G_Uartfd, "dim=100", strlen("dim=100"), 0, TRUE);
    pthread_mutex_unlock(&G_UartMute);

    // 判断登陆
    G_RET = main_JudegFirst();
    printf("LO_RET: %d\n", G_RET);

    G_RET_UPDATE = main_JudegFirst_update();
    printf("LO_RET: %d\n", G_RET);

    if (G_Language == 0)
    {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "G_language=0", strlen("G_language=0"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
    }
    else if (G_Language == 1)
    {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "G_language=1", strlen("G_language=1"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
    }
    else if (G_Language == 2)
    {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "G_language=2", strlen("G_language=2"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
    }
    else if (G_Language == 3)
    {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "G_language=3", strlen("G_language=3"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
    }
    if (G_tempunit == 0)
    {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "G_tempunit=0", strlen("G_tempunit=0"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
    }
    else
    {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "G_tempunit=1", strlen("G_tempunit=1"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
    }

    if (G_RET == 99)
    {

#if MAIN_VERSION == MKS_VERSION

        // 定义要执行的shell命令

        // 执行shell命令
        system("rm /home/mks/printer_data/gcodes/FDM_TEST.gcode");
        usleep(500);
        system("rm /home/mks/printer_data/gcodes/Chroma_Kit_TEST.gcode");
        system("sync");
        usleep(500);

        // 执行shell命令
        system("cp -f /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.gcode /home/mks/printer_data/gcodes/");
        usleep(500);
        system("cp -f /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/Chroma_Kit_TEST.gcode /home/mks/printer_data/gcodes/");
        usleep(500);
        system("sync");
#else

        // 定义要执行的shell命令

        // 执行shell命令
        system("rm /home/prz/printer_data/gcodes/FDM_TEST.gcode");
        usleep(500);
        system("rm /home/prz/printer_data/gcodes/Chroma_Kit_TEST.gcode");
        system("sync");
        usleep(500);

        // 执行shell命令
        system("cp -f /home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.gcode /home/prz/printer_data/gcodes/");
        usleep(500);
        system("cp -f /home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/Chroma_Kit_TEST.gcode /home/prz/printer_data/gcodes/");
        usleep(500);
        system("sync");
#endif

        main_SystemReset_update(1);
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "page popup1", strlen("page popup1"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "popup1.pop_num.val=1", strlen("popup1.pop_num.val=1"), 0, TRUE);
        usleep(10);
        pthread_mutex_unlock(&G_UartMute);
        G_version_update.states = 0;
        main_Systemsave();
    }
    // 1.7.7屏蔽
    else if (G_RET_UPDATE == 88)
    {
        pthread_mutex_lock(&G_UartMute);
        Utils_sendstring(G_Uartfd, "lifting.firstnum.val=3", strlen("lifting.firstnum.val=3"), 0, TRUE);
        usleep(10);
        Utils_sendstring(G_Uartfd, "page first", strlen("page first"), 0, TRUE);
        pthread_mutex_unlock(&G_UartMute);
        G_first_teach = 1;
        main_SystemReset_update(0);
        G_version_update.states = 0;
        main_Systemsave();
        system("sync");
    }
    else
    {

        if (G_RET == 0)
        {
            printf("homeing_start\n");
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            usleep(100);
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page home", strlen("page home"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            printf("homeing_end\n");
        }
        else
        {
            // printf("\n%s\n", first);
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page first", strlen("page first"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
        }

        char *local_ip = utils_get_local_ip();
        if (local_ip == NULL)
        {
            utils_Global_Control("0", 0, 2, 0); // 更新所有wifi图标
            G_wifistates = 0;
        }
        else
        {
            // printf("mainEBUG:local_ip:%s\n", local_ip);
            utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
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
            G_wifistates = 1;
        }

        if (utils_get_usbsater() == 1)
        {
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "print.usb.pic=71", strlen("print.usb.pic=71"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "print.usb.pic2=134", strlen("print.usb.pic2=134"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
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
        else
        {
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "print.usb.pic=72", strlen("print.usb.pic=72"), 0, TRUE);
            usleep(10);
            Utils_sendstring(G_Uartfd, "print.usb.pic2=72", strlen("print.usb.pic2=72"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
            utils_Global_Control("0", 0, 0, 2);
            G_usbstates = 0;
        }

        //////////////////////////////////
        utils_usb_fddir(G_UsbPath);
        utils_local_fddir(G_LocalPath);

        load_plr_data();
        printf("if_need_reprint: %d\n", plr_data.if_need_reprint);
        if (plr_data.if_need_reprint)
        {
            pthread_mutex_lock(&G_UartMute);
            Utils_sendstring(G_Uartfd, "page if_reprint", strlen("page if_reprint"), 0, TRUE);
            pthread_mutex_unlock(&G_UartMute);
        }
        else
        {
            clean_plr_data();
        }

        // // 判断是否需要更新
        // if (utils_Update_fddir(G_UsbPath) == 1)
        // {
        //     pthread_mutex_lock(&G_UartMute);
        //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
        //     Utils_sendstring(G_Uartfd, "p0.pic=63", strlen("p0.pic=63"), 0, TRUE);
        //     pthread_mutex_unlock(&G_UartMute);
        // }
        // demo判断是否更新
        char Lo_update[128] = {0};
        sprintf(Lo_update, "%s/phrozen_dev", G_UsbPath);
        printf("\n%s\n", Lo_update);

        // // 更新配置文件
        // printf("\n%s\n", Lo_update);
        // utils_UsbUpdateCFG(Lo_update);
        usleep(100);
        // 暂不开启重启更新
        // if (utils_FindVersionUpdate(Lo_update) == 1)
        // {
        //     pthread_mutex_lock(&G_UartMute);
        //     Utils_sendstring(G_Uartfd, "page popup2", strlen("page popup2"), 0, TRUE);
        //     // Utils_sendstring(G_Uartfd, "p0.pic=63", strlen("p0.pic=63"), 0, TRUE);
        //     Utils_sendstring(G_Uartfd, "pop2_num.val=1", strlen("pop2_num.val=1"), 0, TRUE);
        //     pthread_mutex_unlock(&G_UartMute);
        // }

        //    pthread_mutex_lock(&G_UartMute);
        //   Utils_sendstring(G_Uartfd, "page polychrome", strlen("page polychrome"), 0, TRUE);
        //   pthread_mutex_unlock(&G_UartMute);
    }
}

/***************************************************
函数名称：int main_uartinit(int fd)
输入参数：
返 回 值:
功能描述：初始化连接串口
***************************************************/
int main_uartinit()
{

    int Lo_ret;
    /* 打开串口 */
    G_Uartfd = open("/dev/ttyS1", O_RDWR | O_NOCTTY | O_NDELAY);
    if (G_Uartfd < 0)
    {
        // printf("open dev fail!\n");
        return -1;
    }
    else
    {
        fcntl(G_Uartfd, F_SETFL, 0);
    }

    /* 设置串口 */
    Lo_ret = utils_uart_setup(G_Uartfd);
    if (Lo_ret < 0)
    {
        // printf("uart setup fail!\n");
        close(G_Uartfd);
        return -1;
    }

    // printf("uart setup Success!\n");
    return 0;
}

/***************************************************
函数名称：int main_ScreenUpdate()
输入参数：
返 回 值:
功能描述：串口屏更新
***************************************************/
int main_ScreenUpdate(char path[])
{

    FILE *fd;
    struct stat file_stat;
    char tft[] = {0};
    int Lo_ret;

    fd = fopen(path, "r"); // 打开文件
                           /// home/mks/printer_data/gcodes/USB
    // fd = fopen("/home/mks/printer_data/gcodes/USB/FDM.tft", "r");	// 打开文件
    if (fd == NULL)
    {
        printf("Open file failed : %s\n", strerror(errno));
        return -1;
    }

    fseek(fd, 0, SEEK_END);
    long int file_size = ftell(fd);
    printf("file_size : %d \n", file_size);
    fseek(fd, 0, SEEK_SET);

    char Lo_chstr[4096 * 1024];
    int dtime;
    dtime = 1000000 / 9600 + 50;

    if (strstr(path, "FIRST_FDM.tft") != NULL)
    {

        Lo_ret = utils_uart_setup_9600(G_Uartfd);
        // printf("ret %d\n", Lo_ret);
    }

    // 避免屏幕已经收到一些非法数据，所以先发一个空指令
    write(G_Uartfd, "\0", 1);

    Utils_sendstring(G_Uartfd, "DRAKJHSUYDGBNCJHGJKSHBDN", strlen("DRAKJHSUYDGBNCJHGJKSHBDN"), 65535, TRUE); // 如果在主动解析模式，先退出
    usleep(10000);                                                                                           // 等待退出主动解析

    Utils_sendstring(G_Uartfd, "connect", strlen("connect"), 0, TRUE); // 无地址联机，为了兼容老产品
    usleep(dtime * 1000);

    Utils_sendstring(G_Uartfd, "connect", strlen("connect"), 65535, TRUE); // 广播地址联机
    usleep(dtime * 1000);

    read(G_Uartfd, Lo_chstr, 2048);

    int i, j;

    // printf("chstr:%02x\n", Lo_chstr[0]);
    // printf("chstr:%02x\n", Lo_chstr[1]);
    // printf("chstr:%02x\n", Lo_chstr[2]);
    // printf("chstr:%02x\n", Lo_chstr[3]);
    // printf("chstr:%02x\n", Lo_chstr[4]);
    // printf("chstr:%02x\n", Lo_chstr[5]);
    i = utils_findbt(Lo_chstr, "comok ");
    // printf("i: %d \n", i);

    for (j = i + 1; j < strlen(Lo_chstr); j++)
    {
        // printf("%lX", Lo_chstr[j]);
    }
    // printf("\n");

    if (i > -1)
    {
        // printf("开始传输 :\n");

        char senddata[200];
        char secvdata[200];
        memset(senddata, 0, 200);
        memset(secvdata, 0, 200);

        // 目前两块串口屏地址开始都是0可从上面放回信息拿
        int lcd_addr = 0;
        // 让屏幕进入卡顿2.5秒,防止现有工程不断发送数据干扰下载
        Utils_sendstring(G_Uartfd, "delay=2500", strlen("delay=2500"), 0, TRUE);
        usleep(1500 * 1000);
        //; // 1.5秒后发下载指令
        Utils_sendstring(G_Uartfd, "\0", 1, 0, TRUE);
        sprintf(senddata, "whmi-wri %d,921600,0", file_size);
        // printf("senddata : %s -%d \n", senddata, strlen(senddata));
        Utils_sendstring(G_Uartfd, senddata, strlen(senddata), 0, TRUE);
        usleep(80 * 1000); // 等待串口发完数据

        Lo_ret = utils_uart_setup_921600(G_Uartfd);

        read(G_Uartfd, secvdata, 10);
        // // printf("0:%d\n",secvdata[0]);
        int rsize;
        int fdownsize = 0;
        char buffer[4096] = {0};
        memset(buffer, 0, 4096);

        fseek(fd, 0, SEEK_SET);

        while (fdownsize < file_size && secvdata[0] == 5)
        {
            // printf("Download ...\n");
            rsize = file_size - fdownsize;
            if (rsize > 4096)
                rsize = 4096;
            // printf("rsize :%d\n", rsize);
            fread(buffer, rsize, 1, fd);
            // printf("buffer:%s\n", buffer);
            write(G_Uartfd, buffer, rsize);
            memset(buffer, 0, 4096);
            read(G_Uartfd, secvdata, 10);
            // printf("0:%d\n", secvdata[0]);
            fdownsize += rsize;

            // int a,b;
            // float r;
            // scanf("%d%d",&a,&b);//输入a和b。
            // r = (float)a/b*100;//转为浮点数并计算百分比。
            // // printf("a占b的百分比为%.2f%%\n", r);//输出结果，保留两位小数。需要注意的是，要输出%需要写成%%的形式。
            int Percent = 0;
            static int SendNum = 1;
            Percent = (float)(fdownsize) / file_size * 100;
            if ((Percent % 2) == 0 && SendNum != Percent)
            {
                // 百分比
                SendNum = Percent;
                // lancaigang240417：上报升级百分比
                UDSClient_HMIScreenTftUpdatePercent(G_UDSClientFdUpdateChannel, Percent);
            }
            // lancaigang240419：上报镜像版本
            // if (Percent == 100)
            // {
            //     UDSClient_HMIScreenVersionInfo(G_UDSClientFd11, 11, 11, 24047);
            // }
        }

        Lo_ret = utils_uart_setup(G_Uartfd);

        if (fdownsize != file_size)
        {
            // printf("Download failed\r\n");
        }
        else
        {
            // printf("Download finish\r\n");
        }
    }

    fclose(fd);

    return 0;
}

/***************************************************
函数名称：int main_JudegFirst()
输入参数：
返 回 值: -
功能描述：判断登陆
***************************************************/
int main_JudegFirst()
{

    FILE *fd;
    char data[256];
    char Lo_send[256];

#if MAIN_VERSION == MKS_VERSION

    char Lo_path[128] = "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf.txt";

#else
    char Lo_path[128] = "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf.txt";

#endif

    fd = fopen(Lo_path, "r+"); // 打开文件
    if (fd == NULL)
    {

        // fd = fopen(Lo_path, "w+"); // 创建文件文件
        // if (fd == NULL)
        // {
        //     return -1;
        // }

        // fwrite("{\"number\": 1}", strlen("{\"number\":1}") + 1, 1, fd);
        // fclose(fd);
        return -2;
    }

    fread(data, 256, 1, fd);

    // 将读取到的json字符串转换成json变量指针
    cJSON *root = cJSON_Parse(data);
    if (!root)
    {
        // fd = fopen(Lo_path, "w+"); // 打开文件
        // fwrite("{\"number\": 1}", strlen("{\"number\":1}") + 1, 1, fd);
        // fclose(fd);
        // // printf("asd");
        return -3;
    }
    cJSON *item = NULL;
    cJSON *update = NULL;
    int num = 0;
    int update_states = 0;
    item = cJSON_GetObjectItem(root, "number");
    if (item != NULL)
    {
        num = item->valueint; // 此赋值是浅拷贝，不需要现在释放内存
    }
    update = cJSON_GetObjectItem(root, "Update_states");
    if (update != NULL && update->valueint != 0)
    {
        update_states = update->valueint; // 此赋值是浅拷贝，不需要现在释放内存
    }
    fclose(fd);

    if (update_states == 0)
    {
        if (num == 0)
        {
            printf("num == %d\n\n\n\n", num);
            // fd = fopen(Lo_path, "w+"); // 打开文件
            // fwrite("{\"number\": 1}", strlen("{\"number\":1}") + 1, 1, fd);
            // fclose(fd);
            return -4;
        }
        else if (num == 88)
        {
            printf("num == %d\n\n\n\n", num);
            // fd = fopen(Lo_path, "w+"); // 打开文件
            // fwrite("{\"number\": 1}", strlen("{\"number\":1}") + 1, 1, fd);
            // fclose(fd);
            return 88;
        }
        else
        {

            cJSON *name = cJSON_GetObjectItem(root, "name");
            if (name != NULL)
            {
                memset(G_MachineName, 0, 32);
                strcat(G_MachineName, name->valuestring);

                utils_Global_Control(G_MachineName, strlen(G_MachineName), 2, 2); // 更新所有页面的机台名字
            }
            cJSON *SetWaitTime = cJSON_GetObjectItem(root, "SetWaitTime");
            if (SetWaitTime != NULL)
            {
                G_SetWaitTime = SetWaitTime->valueint * 12;
            }
            cJSON *Language = cJSON_GetObjectItem(root, "Language");
            if (Language != NULL)
            {
                G_Language = Language->valueint;
            }
            cJSON *Tempunit = cJSON_GetObjectItem(root, "Tempunit");
            if (Tempunit != NULL)
            {
                G_tempunit = Tempunit->valueint;
            }
            cJSON *position_z = cJSON_GetObjectItem(root, "G_printer_position_z");
            if (position_z != NULL)
            {
                if (position_z->valueint > 0 && position_z->valueint < 302)
                {
                    G_printer_position_z = position_z->valueint;
                    G_printer_position_z_data = G_printer_position_z;
                    sleep(1);
                    memset(Lo_send, 0, 256);
                    sprintf(Lo_send, "{\"id\":54239,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_KINEMATIC_POSITION Z=%d\"}}", G_printer_position_z);
                    Websocket_pthread_client_send(Lo_send);
                }
                if (G_printer_position_z_data > 302)
                {
                    G_printer_position_z_data = 150;
                }
            }
            cJSON *Cutting_blade_position = cJSON_GetObjectItem(root, "G_Cutting_blade_position"); // 暂时不用只是存储，更新重新获取旧的放到新的里面
            if (Cutting_blade_position != NULL)
            {
                G_Cutting_blade_position = Cutting_blade_position->valueint;
                printf("G_Cutting_blade_position:%d\n", G_Cutting_blade_position);
            }

            return 0;
        }
    }
    else
    {
        return 99;
    }

    return 0;
}

int main_JudegFirst_update()
{

    FILE *fd;
    char data[256];
    char Lo_send[256];

#if MAIN_VERSION == MKS_VERSION

    char Lo_path[128] = "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf_update.txt";

#else
    char Lo_path[128] = "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf_update.txt";

#endif

    fd = fopen(Lo_path, "r+"); // 打开文件
    if (fd == NULL)
    {

        // fd = fopen(Lo_path, "w+"); // 创建文件文件
        // if (fd == NULL)
        // {
        //     return -1;
        // }

        // fwrite("{\"number\": 1}", strlen("{\"number\":1}") + 1, 1, fd);
        // fclose(fd);
        return -2;
    }

    fread(data, 256, 1, fd);

    // 将读取到的json字符串转换成json变量指针
    cJSON *root = cJSON_Parse(data);
    if (!root)
    {
        // fd = fopen(Lo_path, "w+"); // 打开文件
        // fwrite("{\"number\": 1}", strlen("{\"number\":1}") + 1, 1, fd);
        // fclose(fd);
        // // printf("asd");
        return -3;
    }
    cJSON *item = NULL;
    cJSON *update = NULL;
    int num = 0;
    int update_states = 0;
    item = cJSON_GetObjectItem(root, "number");
    if (item != NULL)
    {
        num = item->valueint; // 此赋值是浅拷贝，不需要现在释放内存
    }
    update = cJSON_GetObjectItem(root, "Update_states");
    if (update != NULL && update->valueint != 0)
    {
        update_states = update->valueint; // 此赋值是浅拷贝，不需要现在释放内存
    }
    fclose(fd);

    if (num == 88)
    {
        printf("num == %d\n\n\n\n", num);

        return 88;
    }

    return 0;
}
int main_Systemsave()
{

    FILE *fd;
    char data[256];

#if MAIN_VERSION == MKS_VERSION

    char Lo_path[128] = "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf.txt";

#else
    char Lo_path[128] = "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf.txt";

#endif

    fd = fopen(Lo_path, "w+"); // 打开文件
    if (fd != NULL)
    {
        memset(data, 0, 256);
        sprintf(data, "{\"number\":1,\"name\":\"%s\",\"SetWaitTime\":%d,\"Update_states\":%d,\"Language\":%d,\"Tempunit\":%d,\"G_printer_position_z\":%d,\"G_Cutting_blade_position\":%d}", G_MachineName, (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 1, G_version_update.states, G_Language, G_tempunit, G_printer_position_z, G_Cutting_blade_position);
        fwrite(data, strlen(data) + 1, 1, fd);
        fclose(fd);
    }
    printf("123\n");
    // utils_Global_Control(Name, strlen(Name), 2, 2); // 更新所有页面的机台名字

    return 0;
}

int main_SystemReset()
{

    FILE *fd;
    char data[256];

#if MAIN_VERSION == MKS_VERSION

    char Lo_path[256] = "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf.txt";
#else
    char Lo_path[256] = "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf.txt";
#endif

    fd = fopen(Lo_path, "w+"); // 打开文件
    if (fd != NULL)
    {
        memset(data, 0, 256);
        // sprintf(data, "{\"number\":1,\"name\":\"%s\",\"SetWaitTime\":%d,\"Update_states\":%d,\"Language\":%d}", G_MachineName, (G_SetWaitTime / 12) > 0 ? G_SetWaitTime / 12 : 1, G_version_update.states, G_Language);
        sprintf(data, "{\"number\":0,\"name\":\"ARCO\",\"SetWaitTime\":30,\"Update_states\":0,\"Language\":0,\"Tempunit\":0,\"G_printer_position_z\":100,\"G_Cutting_blade_position\":%d}", G_Cutting_blade_position);
        fwrite(data, strlen(data) + 1, 1, fd);
        fclose(fd);
    }

    // utils_Global_Control(Name, strlen(Name), 2, 2); // 更新所有页面的机台名字

    return 0;
}

int main_SystemReset_update(int num)
{

    FILE *fd;
    char data[256];

#if MAIN_VERSION == MKS_VERSION

    char Lo_path[256] = "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf_update.txt";
#else
    char Lo_path[256] = "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/use_conf_update.txt";
#endif

    fd = fopen(Lo_path, "w+"); // 打开文件
    if (fd != NULL)
    {
        memset(data, 0, 256);
        if (num == 0)
        {
            sprintf(data, "{\"number\":1,\"name\":\"ARCO\",\"SetWaitTime\":30,\"Update_states\":0,\"Language\":0,\"Tempunit\":0,\"G_printer_position_z\":100,\"G_Cutting_blade_position\":%d}", G_Cutting_blade_position);
        }
        else
        {
            sprintf(data, "{\"number\":88,\"name\":\"ARCO\",\"SetWaitTime\":30,\"Update_states\":0,\"Language\":0,\"Tempunit\":0,\"G_printer_position_z\":100,\"G_Cutting_blade_position\":%d}", G_Cutting_blade_position);
        }
        fwrite(data, strlen(data) + 1, 1, fd);
        fclose(fd);
    }

    // utils_Global_Control(Name, strlen(Name), 2, 2); // 更新所有页面的机台名字
    system("sync");
    return 0;
}

void main_version()
{

    // memset(G_version_info.v_websocket_client, 0, 32);
    // sprintf(G_version_info.v_websocket_client, "24051");
    G_version_info.v_websocket_client.fwVersion = FW_VERSION;

    char Lo_send[256];

    pthread_mutex_lock(&G_UartMute);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printerinfo.vv_1.txt=\"%d/%d/%d\"", G_version_info.v_klipper_phrozen.fwVersion, G_version_info.v_klipper_5.fwVersion, G_version_info.v_klipper_15.fwVersion);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printerinfo.vv_2.txt=\"%d\"", G_version_info.v_websocket_client.fwVersion);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printerinfo.vv_3.txt=\"%d\"", G_version_info.v_ui.fwVersion);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printerinfo.vv_4.txt=\"%s / %s\"", printer_version, printer_gcode_macro_version); // G_version_info.V_AMs_hub.fwVersion
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    if (G_version_info.v_AMS_SN1.fwVersion != 0)
    {
        memset(Lo_send, 0, 256);
        sprintf(Lo_send, "printerinfo.vv_5.txt=\"%d / %d / %d / %d\"", G_version_info.v_AMS_SN1.fwVersion, G_version_info.v_AMS_SN2.fwVersion, G_version_info.v_AMS_SN3.fwVersion, G_version_info.v_AMS_SN4.fwVersion);
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    }

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printerinfo.ams_sum.txt=\"%d\"", G_version_info.v_AMS_SN1.fwVersion); // G_version_info.V_AMs_hub.fwVersion
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    // G_version_info.v_klipper_phrozen

    int Lo_v = 0;
    // G_version_info.v_klipper_phrozen.fwVersion
    // G_version_info.v_AMS_SN2.fwVersion
    // G_version_info.v_AMS_SN3.fwVersion
    // G_version_info.v_AMS_SN4.fwVersion

    // printf("G_version_info.v_klipper_phrozen.fwVersion:%d \n", G_version_info.v_klipper_phrozen.fwVersion);
    // printf("G_version_info.v_ui.fwVersion:%d \n", G_version_info.v_ui.fwVersion);
    // printf("G_version_info.V_AMs_hub.fwVersion:%d \n", G_version_info.V_AMs_hub.fwVersion);
    // printf("G_version_info.v_AMS_SN1.fwVersion:%d \n", G_version_info.v_AMS_SN1.fwVersion);

    Lo_v = G_version_info.v_websocket_client.fwVersion;
    // Lo_v = (G_version_info.v_ui.fwVersion > Lo_v) ? G_version_info.v_ui.fwVersion : Lo_v;
    // Lo_v = (G_version_info.V_AMs_hub.fwVersion > Lo_v) ? G_version_info.V_AMs_hub.fwVersion : Lo_v;
    // Lo_v = (G_version_info.v_AMS_SN1.fwVersion > Lo_v) ? G_version_info.v_AMS_SN1.fwVersion : Lo_v;

    printf("G_version_info.Lo_v:%d \n", Lo_v);

    // memset(Lo_send, 0, 256);
    // sprintf(Lo_send, "printerinfo.vv_sum.txt=\"%d\"", Lo_v);
    // Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    // usleep(10);

    // 24年  25年为 1  26年为 2 27年为 3 28年为 4 29年为 5 30年为 6 31年为 7 32年为 8 33年为 9 34年为 10 35年为 11 36年为 12

    memset(G_version_info.V_Sum, 0, 20);
    sprintf(G_version_info.V_Sum, "v%d.%d.%d", ((Lo_v / 1000) - 25 + 1), (((Lo_v % 1000) - (Lo_v % 10)) / 10), (Lo_v % 10));

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printerinfo.vv_sum.txt=\"v%d.%d.%d\"", ((Lo_v / 1000) - 25 + 1), (((Lo_v % 1000) - (Lo_v % 10)) / 10), (Lo_v % 10));
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);

    pthread_mutex_unlock(&G_UartMute);
}