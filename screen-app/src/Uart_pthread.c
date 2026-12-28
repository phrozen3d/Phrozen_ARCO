/*
*********************************************************************
作者: lancaigang260324
文件: Uart_pthread.c
功能: ARCO300 主板串口屏通信核心模块
       本文件实现了主机与陶晶驰串口屏 (Nextion HMI) 的全部通信逻辑,
       是打印机人机交互界面的核心处理模块.

       主要功能:
         1. 串口数据收发线程: 循环读取串口屏发送的命令数据;
         2. 命令解析处理: 根据命令字节分发到各功能处理分支;
         3. 页面导航控制: 控制串口屏的页面跳转和 UI 更新;
         4. 温度数据实时显示: 挤出头/热床温度的实时刷新;
         5. WiFi 网络管理: WiFi 列表扫描、连接、密码输入;
         6. 文件管理: USB/本地文件浏览、多选删除、历史记录;
         7. 打印控制: 打印启动、暂停、继续、取消;
         8. 固件升级: AMS 主板/主机固件/UI/Klipper 固件 OTA 升级;
         9. 首次校准向导: 挤出校准、AMS 检测、调平打印;
        10. 系统设置: 语言切换、屏保时间、APP 绑定;
        11. 手动控制: XYZ 轴移动、耗材进退、风扇控制;
        12. 断电续打: 断电恢复打印数据处理.

       通信协议:
         - 串口波特率: 由 Global.h 配置;
         - 数据格式: 陶晶驰协议, 以 0xFF 0xFF 0xFF 结尾;
         - 命令结构: [起始字节][命令字节][地址高][地址低][数据...].

       命令字节定义:
         0x00 - 开机初始化/UI 版本检测;
         0x01 - 温度实时显示开关控制;
         0x02 - WiFi 状态/系统配置保存;
         0x03 - 键盘输入处理 (机台名/WiFi 密码);
         0x04 - WiFi 密码键盘/翻页控制;
         0x06 - WiFi 页面切换 (首次/设置);
         0x07 - 版本升级流程控制;
         0x08 - 首次校准流程 (挤出/AMS/调平);
         0x09 - 系统重启/固件重启/调平;
         0x0A - 文件管理 (USB/本地/历史/多选);
         0x0B - 历史记录/打印启动;
         0x0F - 设置页面 (WiFi/语言/系统/APP).

       包含函数:
         - uart_pthread_init            : 串口通信主线程函数;
         - uart_pthread_dispatch_cmd        : 串口命令解析分发函数;
         - uart_pthread_cmddata_send: 线程间数据传递函数.
*********************************************************************
*/
#include "Global.h"

extern char G_MachineName[32];   //lancaigang260324: 机器名称字符串, 最大32字节;
extern int G_RET;                //lancaigang260324: 首次开机标志, 0=非首次, 1=首次开机;
extern int g_uart_screen_fd;             //lancaigang260324: 串口文件描述符;
extern int G_keyboard;           //lancaigang260324: 键盘输入类型标志, 0x01=机台名, 0x02=WiFi密码;
extern int G_wifistates;         //lancaigang260324: WiFi连接状态;
extern CMDData G_CmdData;        //lancaigang260324: 线程间命令数据传递结构体;
extern int G_app_client_fd;      //lancaigang260324: APP客户端 socket 文件描述符;








/*
*********************************************************************
作者: lancaigang260324
文件: Uart_pthread.c
函数: uart_pthread_cmddata_send
功能: 线程间命令数据传递函数, 将指定命令写入全局结构体供其他线程判断
参数:
  - pthread : 目标线程 ID
  - addr    : 接收的地址
  - data    : 接收的数据
  - states  : 处理状态 (1=需要处理, 0=不需要)
返回値: 无
说明:
  向全局结构体 G_CmdData 写入所有字段;
  其他线程通过检查 G_CmdData.states 判断是否有新命令;
  CMDData 结构体定义在 Global.h 中.
*********************************************************************
*/
void uart_pthread_cmddata_send(int pthread, int addr, int data, int states)
{
    G_CmdData.PthreadID = pthread;  //lancaigang260324: 设置目标线程 ID;
    G_CmdData.Addr = addr;          //lancaigang260324: 设置命令地址;
    G_CmdData.Data = data;          //lancaigang260324: 设置命令数据;
    G_CmdData.states = states;      //lancaigang260324: 设置处理状态标志;
}


/*
*********************************************************************
作者: lancaigang260324
文件: Uart_pthread.c
函数: uart_pthread_dispatch_cmd
功能: 串口命令解析分发函数, 根据命令字节分发到对应的处理分支
参数:
  - cmd : 串口接收到的原始命令数据指针
返回値: 无
说明:
  命令格式: [起始字节][命令字节][地址高][地址低][数据...];
  支持命令: 0x00开机, 0x01温度, 0x02 WiFi,0x03键盘, 0x04翻页, 0x06页面,0x07升级, 0x08校准, 0x09重启,0x0A文件, 0x0B历史, 0x0F设置等;
  每个分支通过 lo_cmd_addres (地址高低字节组合) 进一步分层处理.
*********************************************************************
*/
void uart_pthread_dispatch_cmd(char *cmd)
{
    char lo_uart_send_buffer[256];              //lancaigang260324: 发送缓冲区;
    char data[16];                  //lancaigang260324: 数据临时缓冲区;
    int lo_i;                       //lancaigang260324: 循环索引变量;
    int lo_num;                     //lancaigang260324: 数量计数变量;
    unsigned short lo_cmd_addres;     //lancaigang260324: 命令地址(高字节<<8|低字节);
    unsigned short lo_cmd_data;//lancaigang260324: 命令数据;
    //lancaigang260324: 跳过起始字节,指向命令字节;
    cmd = &cmd[1];




    
    //lancaigang260324: =============== 命令0x00: 开机初始化/UI版本检测 ===============;
    //lancaigang260324: 数据格式: 00 00 00 FF FF FF 88 FF FF FF;
    if (*cmd == 0X00){
        PRZ_LOG_PINK("=====UART RX DATA: 0x00");
        cmd++;
        if (*cmd == 0X00){
            cmd++;
            cmd++;
            cmd++;
            cmd++;                      //lancaigang260324: 跳过填充字节;
            //lancaigang260324: 0x88=开机完成标志;
            if (*cmd == 0X88){
                //lancaigang260324: 检查是否有待继续的升级任务;
                if (G_version_update.states == 1){
                    //lancaigang260324: 跳转到升级页面继续升级流程;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
                    utils_common_log("[UART-TX] 页面跳转: page update (待续升级)"); //lcg260408: 记录待续升级页跳;
                    memset(lo_uart_send_buffer, 0, 256);
                    sprintf(lo_uart_send_buffer, "update.L_update.txt=\"%d / %d\"", G_version_update.num, G_version_update.count);
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                    utils_uart_send_string(g_uart_screen_fd, "update.j0.val=98", strlen("update.j0.val=98"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                else{
                    //lancaigang260324: 正常开机流程;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "dim=100", strlen("dim=100"), 0, TRUE);  //lancaigang260324: 设置屏幕亮度100%;
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    //lancaigang260324: 根据首次开机标志决定跳转页面;
                    if (G_RET == 0){
                        //lancaigang260324: 非首次开机,跳转到主页;
                        if (G_tempunit == 0){
                            //lancaigang260324: 摄氏度显示模式;
                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                            utils_common_log("[UART-TX] 页面跳转: page home (非首次开机-摄氏度)"); //lcg260408: 记录页跳;
                            usleep(10);
                            memset(lo_uart_send_buffer, 0, 256);
                            sprintf(lo_uart_send_buffer, "home.t1.txt=\"%d\"", g_in_printing_data_st.heater_data);   //lancaigang260324: 发送热床温度;
                            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                            usleep(10);
                            memset(lo_uart_send_buffer, 0, 256);
                            sprintf(lo_uart_send_buffer, "home.t0.txt=\"%d\"", g_in_printing_data_st.extruder_data); //lancaigang260324: 发送挤出头温度;
                            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                        else{
                            //lancaigang260324: 华氏度显示模式,需要转换温度单位;
                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                            utils_common_log("[UART-TX] 页面跳转: page home (非首次开机-华氏度)"); //lcg260408: 记录页跳;
                            usleep(10);
                            memset(lo_uart_send_buffer, 0, 256);
                            sprintf(lo_uart_send_buffer, "home.t1.txt=\"%d\"", (int)(g_in_printing_data_st.heater_data * 1.8 + 32));
                            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                            usleep(10);
                            memset(lo_uart_send_buffer, 0, 256);
                            sprintf(lo_uart_send_buffer, "home.t0.txt=\"%d\"", (int)(g_in_printing_data_st.extruder_data * 1.8 + 32));
                            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                    }
                    else{
                        //lancaigang260324: 首次开机,跳转到引导页面;
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page first", strlen("page first"), 0, TRUE);
                        utils_common_log("[UART-TX] 页面跳转: page first (首次开机)"); //lcg260408: 记录页跳;
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    //lancaigang260324: 订阅Klipper打印机状态数据;
                    websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
                    //lancaigang260324: 初始化温度数据;
                    g_in_printing_data_st.extruder_data = 0;
                    g_in_printing_data_st.heater_data = 0;
                    g_printer_status_readfd = 1;                //lancaigang260324: 设置Websocket读取标志;
                    main_init();                    //lancaigang260324: 执行主初始化;
                }
            }
            //lancaigang260324: 0x99=UI版本信息标志;
            if (*cmd == 0X99){
                //lancaigang260324: 解析UI版本号并存储,同时发送到UDS模块;
                int UI_version = 0;
                cmd++;
                UI_version = (UI_version | *cmd) << 8;  //lancaigang260324: 版本号高字节;
                cmd++;
                UI_version = UI_version | *cmd;         //lancaigang260324: 版本号低字节;
                printf("UI_version:%d\n", UI_version);
                printf("UI_version:%d\n", UI_version);
                printf("UI_version:%d\n", UI_version);
                printf("UI_version:%d\n", UI_version);
                printf("UI_version:%d\n", UI_version);
                printf("UI_version:%d\n", UI_version);
                printf("UI_version:%d\n", UI_version);
                //lancaigang260324: 存储UI版本信息到全局结构体;
                G_version_info.v_ui.imageId = 11;
                G_version_info.v_ui.fwVersion = UI_version;
                G_version_info.v_ui.hwVersion = 11;
                utils_common_log("[UART-RX] 带屏上报UI版本: UI_version=%d", UI_version); //lcg260408: 记录串口屏上报UI版本;
                //lancaigang260324: 发送UI版本信息到AMS主板;
                UDSClient_HMIScreenVersionInfo(G_UDSClientFd11, 11, 11, G_version_info.v_ui.fwVersion);
            }
        }
    }
    




    //lancaigang260324: =============== 命令0x01: 温度实时显示开关 ===============;
    if (*cmd == 0X01){
        PRZ_LOG_PINK(" 0x01");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));              //lancaigang260324: 获取地址高字节;
        lo_cmd_addres |= *cmd++;                      //lancaigang260324: 获取地址低字节;
        switch (lo_cmd_addres){
            case 0x0101:                                //lancaigang260324: 开启温度实时显示;
                G_temp_real_time = 1;
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "EXT_TXT.txt=\"%d\"", g_in_printing_data_st.extruder_data);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "BED_TXT.txt=\"%d\"", g_in_printing_data_st.heater_data);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                break;
            case 0x0102:                                //lancaigang260324: 关闭温度实时显示;
                G_temp_real_time = 0;
                break;
            default:
                break;
        }
    }




    
    //lancaigang260324: =============== 命令0x02: WiFi状态/系统配置保存 ===============;
    if (*cmd == 0X02){
        PRZ_LOG_PINK("=====UART RX DATA: 0x02");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        switch (lo_cmd_addres){
            case 0x0301:                                //lancaigang260324: 设置键盘输入类型为机台名称;
                G_keyboard = 0x01;
                break;
            case 0x0201:                                //lancaigang260324: 保存系统配置;
                uart_pthread_cmddata_send(WIFIPHREAD, 0X00, 0X01, 1);
                main_system_save_user_config();         //lancaigang260324: 保存用户配置到文件;
                break;
            default:
                break;
        }
    }
    




    //lancaigang260324: =============== 命令0x03: 键盘输入处理 ===============;
    //lancaigang260324: 数据格式: 65 03 04 00 FF FF FF 01 ...;
    if (*cmd == 0X03){
        PRZ_LOG_PINK("=====UART RX DATA: 0x03");
        memset(lo_uart_send_buffer, 0, 256);
        int i;
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        switch (lo_cmd_addres){
            case 0x0400:                                //lancaigang260324: 键盘输入数据处理;
                utils_wifi_log("[WiFi-DBG] case 0x0400: keyboard data received, G_keyboard=0x%02X", G_keyboard); //lcg260403: debug;
                cmd++;
                cmd++;
                cmd++;                                  //lancaigang260324: 跳过0xAA分隔符;
                if (G_keyboard == 0x01){//lancaigang260324: 键盘输入机台名字;
                    cmd++;
                    //lancaigang260324: 读取机台名称,最大32字节;
                    for (i = 0; i < 32; i++){
                        G_MachineName[i] = *cmd;
                        cmd++;
                    }
                    //lancaigang260324: 更新UI显示机台名称;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page firstname", strlen("page firstname"), 0, TRUE);
                    strcat(lo_uart_send_buffer, "firstname.NAME.txt=\"");
                    strcat(lo_uart_send_buffer, G_MachineName);
                    strcat(lo_uart_send_buffer, "\"");
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                    memset(lo_uart_send_buffer, 0, 256);
                    strcat(lo_uart_send_buffer, "firstname.t0.txt=\"");
                    strcat(lo_uart_send_buffer, G_MachineName);
                    strcat(lo_uart_send_buffer, "\"");
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    main_system_save_user_config();     //lancaigang260324: 保存配置到文件;
                    utils_Global_Control(G_MachineName, strlen(G_MachineName), 2, 2); //lancaigang260324: 更新所有页面的机台名字;
                    G_keyboard = 0x00;                  //lancaigang260324: 清除键盘输入标志;
                }
                if (G_keyboard == 0x02)                 {//lancaigang260324: 首次设置WiFi密码输入;
                    utils_wifi_log("[WiFi-DBG] G_keyboard=0x02, paga=%d, index=%d, SSID=[%s]", G_wifinameset.paga, G_wifinameset.paga * 3, G_wifinameset.wifi_info[G_wifinameset.paga * 3].name); //lcg260403: debug;
                    cmd++;
                    //lancaigang260324: 读取WiFi密码数据;
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3].passlength = 0;
                    for (i = 0; i < 32; i++){
                        G_wifinameset.wifi_info[G_wifinameset.paga * 3].password[i] = *cmd;
                        G_wifinameset.wifi_info[G_wifinameset.paga * 3].passlength++;
                        cmd++;
                    }
                    //lancaigang260324: 跳转到WiFi连接中页面;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page firstwificon", strlen("page firstwificon"), 0, TRUE);
                    memset(lo_uart_send_buffer, 0, 256);
                    strcat(lo_uart_send_buffer, "firstwificon.t1.txt=\"");
                    strcat(lo_uart_send_buffer, G_wifinameset.wifi_info[G_wifinameset.paga * 3].name);
                    strcat(lo_uart_send_buffer, "\"");
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    //lancaigang260324: 尝试连接WiFi;
                    if (wifi_manage_pthread_connect_encrypted_wifi(G_wifinameset.paga * 3) != 0){
                        //lancaigang260324: 连接失败,弹出错误提示;
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=4", strlen("popup1.pop_num.val=4"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else{
                        //lancaigang260324: 等待获取IP地址;
                        sleep(1);
                        lo_num = 0;
                        while (utils_get_local_ip() == NULL){
                            sleep(2);                   //lancaigang260324: 每2秒检查一次IP;
                            lo_num++;
                            if (lo_num == 15){//lancaigang260324: 最多等待30秒;
                                break;
                            }
                        }
                        if (lo_num < 15){
                            //lancaigang260324: 连接成功,将此WiFi移动到列表顶部;
                            wifi_manage_pthread_move_exchange_wifi(G_wifinameset.paga * 3);
                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page firstwifi", strlen("page firstwifi"), 0, TRUE);
                            utils_uart_send_string(g_uart_screen_fd, "firstwifi.pwifi.pic=11", strlen("firstwifi.pwifi.pic=11"), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);
                            utils_Global_Control("0", 0, 2, 1); //lancaigang260324: 更新所有WiFi图标;
                            G_wifinameset.paga = 0;
                            wifi_manage_pthread_wifilist_page_send("firstwifi");
                        }
                        else{
                            //lancaigang260324: 获取IP超时,弹出错误提示;
                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                            utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=4", strlen("popup1.pop_num.val=4"), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                    }
                    G_keyboard = 0x00;
                }
                if (G_keyboard == 0x03)                 {//lancaigang260324: WiFi密码输入(第二个WiFi项);
                    utils_wifi_log("[WiFi-DBG] G_keyboard=0x03, paga=%d, index=%d, SSID=[%s]", G_wifinameset.paga, G_wifinameset.paga * 3 + 1, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].name); //lcg260403: debug;
                    cmd++;
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].passlength = 0;
                    for (i = 0; i < 32; i++)
                    {
                        G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].password[i] = *cmd;
                        G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].passlength++;
                        cmd++;
                    }

                    /////////////////////
                    pthread_mutex_lock(&g_uart_screen_lock);

                    utils_uart_send_string(g_uart_screen_fd, "page firstwificon", strlen("page firstwificon"), 0, TRUE);
                    memset(lo_uart_send_buffer, 0, 256);
                    strcat(lo_uart_send_buffer, "firstwificon.t1.txt=\"");
                    strcat(lo_uart_send_buffer, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].name);
                    strcat(lo_uart_send_buffer, "\"");
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                    pthread_mutex_unlock(&g_uart_screen_lock);

                    if (wifi_manage_pthread_connect_encrypted_wifi(G_wifinameset.paga * 3 + 1) != 0)
                    {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=4", strlen("popup1.pop_num.val=4"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else
                    {

                        lo_num = 0;
                        while (utils_get_local_ip() == NULL)
                        {
                            sleep(2); // 获取ip
                            lo_num++;
                            if (lo_num == 15)
                            {
                                break;
                            }
                        }

                        if (lo_num < 15)
                        {

                            wifi_manage_pthread_move_exchange_wifi(G_wifinameset.paga * 3 + 1);

                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page firstwifi", strlen("page firstwifi"), 0, TRUE);
                            utils_uart_send_string(g_uart_screen_fd, "firstwifi.pwifi.pic=11", strlen("firstwifi.pwifi.pic=11"), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);

                            utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                            G_wifinameset.paga = 0;

                            wifi_manage_pthread_wifilist_page_send("firstwifi");
                        }
                        else
                        {
                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                            utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=4", strlen("popup1.pop_num.val=4"), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                    }

                    G_keyboard = 0x00;
                }
                if (G_keyboard == 0x04) // 键盘wifi密码
                {
                    utils_wifi_log("[WiFi-DBG] G_keyboard=0x04, paga=%d, index=%d, SSID=[%s]", G_wifinameset.paga, G_wifinameset.paga * 3 + 2, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].name); //lcg260403: debug;
                    cmd++;

                    G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].passlength = 0;
                    for (i = 0; i < 32; i++)
                    {
                        G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].password[i] = *cmd;
                        G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].passlength++;
                        cmd++;
                    }

                    /////////////////////
                    pthread_mutex_lock(&g_uart_screen_lock);

                    utils_uart_send_string(g_uart_screen_fd, "page firstwificon", strlen("page firstwificon"), 0, TRUE);
                    memset(lo_uart_send_buffer, 0, 256);
                    strcat(lo_uart_send_buffer, "firstwificon.t1.txt=\"");
                    strcat(lo_uart_send_buffer, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].name);
                    strcat(lo_uart_send_buffer, "\"");
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                    pthread_mutex_unlock(&g_uart_screen_lock);

                    if (wifi_manage_pthread_connect_encrypted_wifi(G_wifinameset.paga * 3 + 2) != 0)
                    {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=4", strlen("popup1.pop_num.val=4"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else
                    {

                        lo_num = 0;
                        while (utils_get_local_ip() == NULL)
                        {
                            sleep(2); // 获取ip
                            lo_num++;
                            if (lo_num == 15)
                            {
                                break;
                            }
                        }

                        if (lo_num < 15)
                        {

                            wifi_manage_pthread_move_exchange_wifi(G_wifinameset.paga * 3 + 2);

                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page firstwifi", strlen("page firstwifi"), 0, TRUE);
                            utils_uart_send_string(g_uart_screen_fd, "firstwifi.pwifi.pic=11", strlen("firstwifi.pwifi.pic=11"), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);

                            utils_Global_Control("0", 0, 2, 1); //lancaigang260324: 更新所有WiFi图标;
                            G_wifinameset.paga = 0;

                            wifi_manage_pthread_wifilist_page_send("firstwifi");
                        }
                        else
                        {
                            //lancaigang260324: 获取IP超时,弹出错误提示;
                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                            utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=4", strlen("popup1.pop_num.val=4"), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                    }

                    G_keyboard = 0x00;
                }

                break;
            case 0x4300:                                //lancaigang260324: 取消键盘输入;
                if (G_keyboard == 0x01)
                {
                    //lancaigang260324: 返回机台名称设置页面;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page firstname", strlen("page firstname"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                else
                {
                    //lancaigang260324: 返回WiFi列表页面;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page firstwifi", strlen("page firstwifi"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);

                    wifi_manage_pthread_wifilist_page_send("firstwifi");
                }
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            default:
                break;
        }
    }
    




    //lancaigang260324: =============== 命令0x04: WiFi密码键盘/翻页控制 ===============;
    if (*cmd == 0X04)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x04");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        switch (lo_cmd_addres)
        {
        case 0x0301:                                //lcg260407: 首次开机WiFi密码处理, 与case 0x0501逻辑一致;
            G_keyboard = 0x02;
            utils_wifi_log("[WiFi-DBG] cmd=0x04 addr=0x0301 → G_keyboard=0x02, paga=%d, WiFi1=[%s]", G_wifinameset.paga, G_wifinameset.wifi_info[G_wifinameset.paga * 3].name); //lcg260403: debug;
            //lcg260407: 将WiFi1 SSID写入串口屏keyboard页面t1控件;
            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, sizeof(lo_uart_send_buffer));
            sprintf(lo_uart_send_buffer, "keyboard.t1.txt=\"%s\"", G_wifinameset.wifi_info[G_wifinameset.paga * 3].name);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;

        case 0x0401:                                //lcg260407: WiFi栏2点击;
            G_keyboard = 0x03;
            utils_wifi_log("[WiFi-DBG] cmd=0x04 addr=0x0401 → G_keyboard=0x03, paga=%d, WiFi2=[%s]", G_wifinameset.paga, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].name); //lcg260407: debug;
            //lcg260407: 将WiFi2 SSID写入串口屏keyboard页面t1控件;
            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, sizeof(lo_uart_send_buffer));
            sprintf(lo_uart_send_buffer, "keyboard.t1.txt=\"%s\"", G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].name);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x0501:                                //lcg260407: WiFi栏3点击(实测addr=0x0501); 原0x0601/0x0701为错误假设已废弃;
            G_keyboard = 0x04;
            utils_wifi_log("[WiFi-DBG] cmd=0x04 addr=0x0501 → G_keyboard=0x04, paga=%d, WiFi3=[%s]", G_wifinameset.paga, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].name); //lcg260407: debug;
            //lcg260407: 将WiFi3 SSID写入串口屏keyboard页面t1控件;
            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, sizeof(lo_uart_send_buffer));
            sprintf(lo_uart_send_buffer, "keyboard.t1.txt=\"%s\"", G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].name);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        //lcg260407: case 0x0601/0x0701 实测HMI不发送这些地址，已废弃，下行保留注释供追溯;
        //case 0x0601: G_keyboard=0x03 (旧WiFi2映射，已废弃);
        //case 0x0701: G_keyboard=0x04 (旧WiFi3映射，已废弃);
        case 0x0E01:                                //lancaigang260324: WiFi列表上一页;
            if (G_wifinameset.paga > 0)
            {
                G_wifinameset.paga--;
                wifi_manage_pthread_wifilist_page_send("firstwifi");
            }
            break;
        case 0x0F01:                                //lancaigang260324: WiFi列表下一页;
            if (G_wifinameset.paga < (G_wifinameset.sum - 1) / 3)
            {
                G_wifinameset.paga++;
                wifi_manage_pthread_wifilist_page_send("firstwifi");
            }
            break;
        default:
            utils_wifi_log("[WiFi-DBG] cmd=0x04 UNHANDLED addr=0x%04X, G_keyboard=0x%02X", lo_cmd_addres, G_keyboard); //lcg260403: debug未处理的firstwifi触摸事件;
            break;
        }
    }





    //lancaigang260324: =============== 命令0x06: WiFi页面切换 ===============;
    if (*cmd == 0X06)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x06");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        switch (lo_cmd_addres)
        {
        case 0xAA00:                                //lancaigang260324: 预留;
            break;
        case 0xAA01:                                //lancaigang260324: 跳转到首次设置WiFi页面;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page firstwifi", strlen("page firstwifi"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            wifi_manage_pthread_wifilist_page_send("firstwifi");
            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;
        case 0xAA02:                                //lancaigang260324: 跳转到设置页WiFi页面;
            G_Wifi_Refresh = 1;                     //lancaigang260324: 标记需要刷新WiFi列表;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page setwifi", strlen("page setwifi"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            wifi_manage_pthread_wifilist_page_send("setwifi");
            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;
        default:
            break;
        }
    }





    //lancaigang260324: =============== 命令0x07: 版本升级流程控制 ===============;
    if (*cmd == 0X07){
        PRZ_LOG_PINK("=====UART RX DATA: 0x07");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        switch (lo_cmd_addres){
            //lancaigang260324: 取消升级,返回主页/引导页;
            case 0xAA00:                               
                utils_common_log("[UART-RX] cmd=0x07 addr=0xAA00 取消升级");
                if (G_RET == 0){
                    //lancaigang260324: 非首次开机,返回主页;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                else{
                    //lancaigang260324: 首次开机,返回引导页;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page first", strlen("page first"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            //lancaigang260324: 开始升级流程;
            case 0xAA01:
                utils_common_log("[UART-RX] cmd=0x07 addr=0xAA01 开始升级, count=%d update[0]=%d update[1]=%d update[2]=%d update[3]=%d",G_version_update.count, G_version_update.update[0], G_version_update.update[1],G_version_update.update[2], G_version_update.update[3]); //lcg260408: 记录升级触发;
                //lancaigang260324: 调试输出升级信息;
                printf("G_version_update.count:%d\n", G_version_update.count);
                printf("G_version_update.update[0]:%d\n", G_version_update.update[0]);
                printf("G_version_update.update[1]:%d\n", G_version_update.update[1]);
                printf("G_version_update.update[2]:%d\n", G_version_update.update[2]);
                printf("G_version_update.update[3]:%d\n", G_version_update.update[3]);
                printf("G_UsbPath\n");
                //lancaigang260324: 拼接升级文件路径;
                memset(G_ALLUpdatePath, 0, 128);
                strcat(G_ALLUpdatePath, G_UsbPath);
                strcat(G_ALLUpdatePath, "/phrozen_dev/");
                printf("1\n");
                G_version_update.num = 0;               //lancaigang260324: 升级序号初始化;
                //lcg260408: 先跳转串口屏进度条页面, 给用户即时反馈;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                //lcg260408: 升级前实时检测UDS连接状态, 不依赖后台健康检查;
                {
                    struct sockaddr_un peer_addr;
                    socklen_t peer_len = sizeof(peer_addr);
                    int uds_alive = 1;
                    // 对三个通道做实时检测
                    if (G_UDSClientFd10 <= 0 || getpeername(G_UDSClientFd10, (struct sockaddr *)&peer_addr, &peer_len) != 0) {
                        uds_alive = 0;
                    }
                    peer_len = sizeof(peer_addr);
                    if (G_UDSClientFd11 <= 0 || getpeername(G_UDSClientFd11, (struct sockaddr *)&peer_addr, &peer_len) != 0) {
                        uds_alive = 0;
                    }
                    peer_len = sizeof(peer_addr);
                    if (G_UDSClientFd12 <= 0 || getpeername(G_UDSClientFd12, (struct sockaddr *)&peer_addr, &peer_len) != 0) {
                        uds_alive = 0;
                    }
                    if (!uds_alive) {
                        utils_uds_log("[USB-UPG] 实时检测UDS已断连, 立即触发重连");
                        printf("[USB-UPG] 实时检测UDS已断连, 立即触发重连\n");
                        unixSocketConnectToServerFlag = 0;
                        UDSClient_ReconnectAfterUpgrade();
                    }
                }
                //lcg260408: USB升级前检查UDS连接, 未连接则主动触发重连(最长60秒);
                if (unixSocketConnectToServerFlag != 1) {
                    utils_uds_log("[USB-UPG] UDS未连接, 主动触发重连...");
                    printf("[USB-UPG] UDS未连接, 主动触发重连...\n");
                    UDSClient_ReconnectAfterUpgrade();
                    if (unixSocketConnectToServerFlag != 1) {
                        utils_uds_log("[USB-UPG] UDS重连失败, 终止升级");
                        printf("[USB-UPG ERROR] UDS重连失败, 终止升级\n");
                        //lcg260408: 返回首页;
                        pthread_mutex_lock(&g_uart_screen_lock);
                        memset(lo_uart_send_buffer, 0, 256);
                        sprintf(lo_uart_send_buffer, "page home");
                        utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                        g_updating_process_flag = 0;  //lcg260408: 重置升级标志;
                        break;
                    }
                }
                if (G_version_update.count > 0){
                    //lancaigang260324: 升级类型1: AMS主板固件升级;
                    if (G_version_update.update[G_version_update.num] == 1){
                        uint8_t frameData_payload_dataJSON1[512] = {0};
                        //lancaigang260324: 跳转到升级页面并显示进度;
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
                        memset(lo_uart_send_buffer, 0, 256);
                        sprintf(lo_uart_send_buffer, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
                        utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                        G_version_update.num++;
                        g_printer_status_readfd = 0xa;
                        G_version_update.DriveCode = 7; //lancaigang260324: DriveCode=7表示AMS主板;
                        G_version_update.states = 1;
                        g_updating_process_flag = 1;          //lcg260407: HUB升级期间禁止其他线程发送UART数据;
                        g_upgrade_last_progress = -1;         //lcg260407: 重置升级进度监控;
                        g_upgrade_stalled_count = 0;          //lcg260407: 重置停滞计数;
                        printf("升级第一个----------------\n");
                        //lancaigang260324: 发送AMS主板固件升级命令到UDS模块;
                        sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":7}}", G_version_update.V_AMs_hub, G_ALLUpdatePath);
                        UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
                    }
                    //lancaigang260324: 升级类型2: 主机固件升级;
                    else if (G_version_update.update[G_version_update.num] == 2){
                        g_updating_process_flag = 1;      //lancaigang260324: 设置升级中标志;
                        G_ams_update_state = 1;
                        G_ams_update_time = 0;
                        G_ams_update_value = 0;
                        g_upgrade_last_progress = -1;         //lcg260407: 重置升级进度监控;
                        g_upgrade_stalled_count = 0;          //lcg260407: 重置停滞计数;
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
                        memset(lo_uart_send_buffer, 0, 256);
                        sprintf(lo_uart_send_buffer, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
                        utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                        uint8_t frameData_payload_dataJSON1[512] = {0};
                        G_version_update.num++;
                        g_printer_status_readfd = 0xa;
                        G_version_update.DriveCode = 1; //lancaigang260324: DriveCode=1表示主机固件;
                        G_version_update.states = 1;
                        printf("升级第2个----------------\n");
                        sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":1}}", G_version_update.v_AMS_SN1, G_ALLUpdatePath);
                        UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
                    }
                    //lancaigang260324: 升级类型3: UI固件升级;
                    else if (G_version_update.update[G_version_update.num] == 3){
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
                        memset(lo_uart_send_buffer, 0, 256);
                        sprintf(lo_uart_send_buffer, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
                        utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                        uint8_t frameData_payload_dataJSON1[512] = {0};
                        G_version_update.num++;
                        g_printer_status_readfd = 0xa;
                        G_version_update.DriveCode = 11; //lancaigang260324: DriveCode=11表示UI固件;
                        G_version_update.states = 1;
                        g_updating_process_flag = 1;          //lcg260407: HMI升级期间禁止其他线程发送UART数据;
                        g_upgrade_last_progress = -1;         //lcg260407: 重置升级进度监控;
                        g_upgrade_stalled_count = 0;          //lcg260407: 重置停滞计数;
                        printf("升级第3个----------------\n");
                        sleep(2);                       //lancaigang260324: 等待2秒确保UI准备就绪;
                        sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":11}}", G_version_update.v_ui, G_ALLUpdatePath);
                        UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
                    }
                    //lancaigang260324: 升级类型4: Klipper固件升级;
                    else if (G_version_update.update[G_version_update.num] == 4){
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
                        memset(lo_uart_send_buffer, 0, 256);
                        sprintf(lo_uart_send_buffer, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
                        utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                        //lancaigang260324: 复制Klipper升级包到/tmp目录;
                        char L_path[512] = {0};
                        snprintf(L_path, sizeof(L_path), "cp %s%s  /tmp/", G_ALLUpdatePath, G_version_update.v_klipper_phrozen);
                        const char *command = L_path;
                        printf("command:%s\n", command);
                        //lancaigang260324: 执行复制命令;
                        int result = system(command);
                        system("sync");                 //lancaigang260324: 同步文件系统;
                        sleep(1);
                        //lancaigang260324: 检查复制结果;
                        if (result == -1){
                            perror("Error executing command");
                        }
                        else if (WIFEXITED(result) && WEXITSTATUS(result) != 0){
                            printf("Command did not execute successfully. Exit status: %d\n", WEXITSTATUS(result));
                        }
                        else{
                            printf("Command executed successfully.\n");
                        }
                        uint8_t frameData_payload_dataJSON1[512] = {0};
                        G_version_update.num++;
                        g_printer_status_readfd = 0xa;
                        G_version_update.DriveCode = 16; //lancaigang260324: DriveCode=16表示Klipper固件;
                        G_version_update.states = 1;
                        g_updating_process_flag = 1;          //lcg260407: Klipper升级期间禁止其他线程发送UART数据;
                        g_upgrade_last_progress = -1;         //lcg260407: 重置升级进度监控;
                        g_upgrade_stalled_count = 0;          //lcg260407: 重置停滞计数;
                        printf("升级v_klipper_phrozen----------------\n");
                        //lancaigang260324: 更新UI升级状态指示;
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "update.dev.val=1", strlen("update.dev.val=1"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                        usleep(500);
                        //lancaigang260324: 发送Klipper固件升级命令;
                        sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":507,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"/tmp/\"}}", G_version_update.v_klipper_phrozen);
                        UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
                    }
                    else{
                        //lancaigang260324: 无升级任务,返回主页;
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                        g_updating_process_flag = 0;  //lcg260407: USB升级完成后重置标志, 恢复websocket正常处理;
                        g_printer_status_readfd = 1;
                    }
                }
                break;

            default:
                break;
        }
    }




    
    //lancaigang260324: =============== 命令0x08: 首次校准流程 ===============;
    if (*cmd == 0X08)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x08");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x08 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0401:                                //lancaigang260324: 挤出校准弹窗;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "popup2.pop2_num.val=5", strlen("popup2.pop2_num.val=5"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;

        case 0x0601:                                //lancaigang260324: 预留;
            break;

        case 0x0801:                                //lancaigang260324: 挤出校准流程开始;
            //lancaigang260324: 设置挤出头目标温度220度;
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=220\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            usleep(500000);
            //lancaigang260324: 执行归零和定位动作;
            run_a_gcode("G28 Y");                    //lancaigang260324: Y轴归零;
            sleep(1);
            run_a_gcode("G28 X");                    //lancaigang260324: X轴归零;
            sleep(1);
            run_a_gcode("G90");                      //lancaigang260324: 切换到绝对坐标模式;
            sleep(1);
            run_a_gcode("G1 X149 Y290 F4000");       //lancaigang260324: 移动到校准位置;
            sleep(1);
            run_a_gcode("G1 X149 Y321 F4000");
            sleep(1);
            run_a_gcode("G1 X124 Y321 F4000");       //lancaigang260324: 到达挤出校准位置;
            sleep(1);

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "tm0.en=1", strlen("tm0.en=1"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            G_Firstextruder = 1;

            break;

        case 0x0B01:

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":26098,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E50 F300\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        case 0x0901:

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "popup2.pop2_num.val=4", strlen("popup2.pop2_num.val=4"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            break;
        case 0x0A01:

            if (G_AMSstate == 1)
            {
                utils_uart_send_string(g_uart_screen_fd, "tm1.en=1", strlen("tm1.en=1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "check_num.val=4", strlen("check_num.val=4"), 0, TRUE);

                // utils_uart_send_string(g_uart_screen_fd, "check.pic=43", strlen("check.pic=43"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b5,0", strlen("vis b5,0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b6,0", strlen("vis b6,0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b0,1", strlen("vis b0,1"), 0, TRUE);

                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b1,1", strlen("vis b1,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b2,1", strlen("vis b2,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b3,0", strlen("vis b3,0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b4,0", strlen("vis b4,0"), 0, TRUE);
                // usleep(10);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            if (G_AMSstate == 0)
            {
                if (G_first_teach == 0)
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "tm1.en=1", strlen("tm1.en=1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "check_num.val=12", strlen("check_num.val=12"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    //lcg260408: 记录恢复出厂路径的check_num值和G_first_teach状态
                    utils_system_log("[PAGE-FIRST] 按钮事件: G_first_teach=%d, check_num=12 (恢复出厂路径)", G_first_teach);
                }
                else
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "tm1.en=1", strlen("tm1.en=1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "check_num.val=14", strlen("check_num.val=14"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    //lcg260408: 记录首次教程路径的check_num值和G_first_teach状态
                    utils_system_log("[PAGE-FIRST] 按钮事件: G_first_teach=%d, check_num=14 (首次教程路径)", G_first_teach);
                }
            }
            if (G_AMSstate == -1 || G_AMSstate == -2)
            {
                // 错误
            }

            break;

        case 0x0C01:
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=220\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;

        case 0x0C02:

            G_check_print = 1;
            G_Discharge_box_position = 124;
            if (G_printer_position_z < 50)
            {
                run_a_gcode("G91");
                run_a_gcode("G1 Z10");
                run_a_gcode("G90");
                usleep(500);
            }

            run_a_gcode("G28 Y");
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "c_cail.c_cail_num.val=1", strlen("c_cail.c_cail_num.val=1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page c_cail", strlen("page c_cail"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);
            run_a_gcode("G90");
            sleep(1);
            run_a_gcode("G1 X149 Y290 F4000");
            sleep(1);
            run_a_gcode("G1 X149 Y321 F4000");
            sleep(1);
            run_a_gcode("G1 X124 Y321 F4000");
            sleep(1);

            /*
            // 第一次打印
            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E20 F300\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
            usleep(10);
            G_First_calibrationNum = 1;
            utils_uart_send_string(g_uart_screen_fd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":59211,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);

            // sleep(1);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E-10 F300\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(1);
            run_a_gcode("M106 S255");
            sleep(3);
            run_a_gcode("G1 X149 Y321 F8000");
            sleep(1);
            run_a_gcode("M106 S0");
            sleep(1);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            sleep(1);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            g_in_printing_data_st.extruder_data_sta = 1;
            g_in_printing_data_st.print_test = 1;
            g_printer_status_readfd = 7;
            */

            break;

        case 0x0C03:

            G_check_print = 2;
            G_Discharge_box_position = 124;
            if (G_printer_position_z < 50)
            {
                run_a_gcode("G91");
                run_a_gcode("G1 Z10");
                run_a_gcode("G90");
                usleep(500);
            }
            run_a_gcode("G28 Y");
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "c_cail.c_cail_num.val=1", strlen("c_cail.c_cail_num.val=1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page c_cail", strlen("page c_cail"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);
            run_a_gcode("G90");
            sleep(1);
            run_a_gcode("G1 X149 Y290 F4000");
            sleep(1);
            run_a_gcode("G1 X149 Y321 F4000");
            sleep(1);
            run_a_gcode("G1 X124 Y321 F4000");
            sleep(1);
            /*
            // 第一次打印
            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E20 F300\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
            usleep(10);
            G_First_calibrationNum = 1;
            utils_uart_send_string(g_uart_screen_fd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":59118,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);

            // sleep(1);

            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E-10 F300\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            // sleep(1);
            // run_a_gcode("M106 S255");
            // sleep(5);
            // run_a_gcode("G1 X149 Y321 F8000");
            // sleep(1);
            // run_a_gcode("M106 S0");
            // sleep(1);

            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E-10 F300\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);

            // sleep(1);
            // run_a_gcode("G1 X149 Y321 F8000");
            // sleep(1);

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            sleep(1);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            g_in_printing_data_st.extruder_data_sta = 1;
            g_in_printing_data_st.print_test = 2;
            g_printer_status_readfd = 7;
            */

            break;

        case 0x0E01:
            G_Firstextruder = 0;
            pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "check.pic=209", strlen("check.pic=209"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis b5,1", strlen("vis b5,1"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis b6,1", strlen("vis b6,1"), 0, TRUE);
            // usleep(10);

            utils_uart_send_string(g_uart_screen_fd, "tm1.en=1", strlen("tm1.en=1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "check_num.val=7", strlen("check_num.val=7"), 0, TRUE);

            pthread_mutex_unlock(&g_uart_screen_lock);

            break;

        case 0x2801:
            // 抬升
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 z10 F600\\n      G90\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;

        case 0x2901:
            // 挤出
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":61214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E8 F300\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;

        default:
            break;
        }
    }





    if (*cmd == 0X09)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x09");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x09 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0401:

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "popup2.pop2_num.val=6", strlen("popup2.pop2_num.val=6"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            break;

        case 0x9901:

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":62127,\"method\":\"printer.restart\",\"jsonrpc\":\"2.0\"}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(8);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":62337,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(15); //
            g_klipper_abnormal_state_code = -2;

            break;

        case 0x9902:

            // memset(lo_uart_send_buffer, 0, 256);
            // strcat(lo_uart_send_buffer, "{\"id\":62127,\"method\":\"printer.restart\",\"jsonrpc\":\"2.0\"}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            // sleep(8);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":62127,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(10);
            // memset(lo_uart_send_buffer, 0, 256);
            // strcat(lo_uart_send_buffer, "{\"id\":57854,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SHAPER_END\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(3);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":81413,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            usleep(10);
            sleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":82213,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S0\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(1);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":54564,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_WIPEMOUTH\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            usleep(1);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":15434,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            usleep(1);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":76675,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CALIBRATE PROFILE=phrozen\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":50862,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_PROBE_END\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            G_First_calibrationNum = 5;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "NO_num.val=4", strlen("NO_num.val=4"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            break;

        case 0x9903:

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":62127,\"method\":\"printer.restart\",\"jsonrpc\":\"2.0\"}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(8);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":61227,\"method\":\"printer.firmware_restart\",\"jsonrpc\":\"2.0\"}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(15);
            // memset(lo_uart_send_buffer, 0, 256);
            // strcat(lo_uart_send_buffer, "{\"id\":65667,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
            // websocket_pthread_client_send(lo_uart_send_buffer);

            g_klipper_abnormal_state_code = -2;

            break;

        default:
            break;
        }
    }





    //lancaigang260324: =============== 命令0x0A:===============;
    if (*cmd == 0X0A){
        PRZ_LOG_PINK("=====UART RX DATA: 0x0A");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x0A %04X", lo_cmd_addres);
        switch (lo_cmd_addres){
            case 0x0102:
                g_file_choose_multi_local_file_st.sum = 0;
                memset(g_file_choose_multi_local_file_st.multi_fille_choosed, 0, 200);
                g_file_choose_multi_usb_file_st.sum = 0;
                memset(g_file_choose_multi_usb_file_st.multi_fille_choosed, 0, 200);
                break;
                //lancaigang260327：0x0400，跳转到本地文件列表；
                // mks@mkspi:~$ =====lo_rx_count : 7
                // =====lo_rx_buffer_str:
                // 65 0A 04 00 FF FF FF
                // [PINK][2026-03-27 03:25:49][Uart_pthread.c][uart_pthread_init] =====UART RX DATA : 7
                // [PINK][2026-03-27 03:25:49][Uart_pthread.c][uart_pthread_dispatch_cmd] =====UART RX DATA: 0x0A
                // [PINK][2026-03-27 03:25:49][Uart_pthread.c][uart_pthread_dispatch_cmd] =====UART RX DATA: 0x0A 0400
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:page local,10
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:local.lolpath.txt="",20
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:vis pl0,1,9
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:vis lol1,1,10
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:local.lt1.txt=".tmp",20
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:local.tl0.txt="folder",22
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:pl0.pic=109,11
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:vis pl1,1,9
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:vis lol2,1,10
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:local.lt2.txt="FDM-多国语言250616.HMI",42
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:local.tl1.txt="word",20
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:pl1.pic=110,11
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:vis pl2,1,9
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:vis lol3,1,10
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:local.lt3.txt="貓頭鷹多色.gcode",37
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:local.tl2.txt="gcode",21
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:pl2.pic=111,11
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:local.b2.pic=29,15
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:local.b2.pic2=29,16
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:local.b3.pic=27,15
                // [PINK][2026-03-27 03:25:49][utils.c][utils_uart_send_string] =====UART TX DATA:local.b3.pic2=320,17
                // =====lo_rx_count : 7
                // =====lo_rx_buffer_str:
                // 65 01 01 02 FF FF FF
            case 0x0400:
                utils_local_fddir(G_LocalPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page local", strlen("page local"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                G_localnameset.paga = 0;
                Usb_pthread_localSend("local");
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            case 0x0500:
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page history", strlen("page history"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                G_hisnameset.paga = 0;
                Usb_pthread_hisSend("history");
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            case 0x0600:
                utils_usb_fddir(G_UsbPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page print", strlen("page print"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            case 0x0700:
                utils_usb_fddir(G_UsbPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page usb", strlen("page usb"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                Usb_pthread_usbSend("usb");
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            case 0x0900:
                if (g_filelist_type_choose == 1){
                    utils_usb_fddir(G_UsbPath);
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page usb", strlen("page usb"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    Usb_pthread_usbSend("usb");
                }
                if (g_filelist_type_choose == 2){
                    utils_local_fddir(G_LocalPath);
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page local", strlen("page local"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    Usb_pthread_localSend("local");
                }
                g_file_choose_multi_local_file_st.sum = 0;
                memset(g_file_choose_multi_local_file_st.multi_fille_choosed, 0, 200);
                g_file_choose_multi_usb_file_st.sum = 0;
                memset(g_file_choose_multi_usb_file_st.multi_fille_choosed, 0, 200);
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            case 0x0A00:
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=11", strlen("pop2_num.val=11"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                break;
            //lancaigang260324: =============== 命令0x0B:USB复制文件到本地；===============;
            case 0x0B00:
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                usleep(10);
                if (g_filelist_type_choose == 1){
                    utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=12", strlen("pop2_num.val=12"), 0, TRUE);
                }
                if (g_filelist_type_choose == 2){
                    utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=13", strlen("pop2_num.val=13"), 0, TRUE);
                }
                pthread_mutex_unlock(&g_uart_screen_lock);
                break;
            case 0x1B01:
                if (g_filelist_type_choose == 1){
                    if (G_usbnameset.paga > 0){
                        G_usbnameset.paga--;
                        usb_pthread_usbfile_choose_send("choose");
                    }
                }
                if (g_filelist_type_choose == 2){
                    if (G_localnameset.paga > 0){
                        G_localnameset.paga--;
                        Usb_pthread_localchooseSend("choose");
                    }
                }
                break;
            case 0x1C01:
                if (g_filelist_type_choose == 1){
                    if (G_usbnameset.paga < (G_usbnameset.sum - 1) / 3){
                        G_usbnameset.paga++;
                        usb_pthread_usbfile_choose_send("choose");
                    }
                }
                if (g_filelist_type_choose == 2){
                    if (G_localnameset.paga < (G_localnameset.sum - 1) / 3){
                        G_localnameset.paga++;
                        Usb_pthread_localchooseSend("choose");
                    }
                }
                break;
            case 0x2301:
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=14", strlen("pop2_num.val=14"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                break;
            case 0xFF01:
                // printf("0xFF01\n");
                utils_usb_fddir(G_UsbPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page usb", strlen("page usb"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                G_usbnameset.paga = 0;
                Usb_pthread_usbSend("usb");
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            case 0xFE01:
                // printf("0x0e01\n");
                utils_local_fddir(G_LocalPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page local", strlen("page local"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                G_localnameset.paga = 0;
                Usb_pthread_localSend("local");
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            case 0xFC01:
                // printf("0xFC01\n");
                // char send4[200] = "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}";
                // websocket_pthread_client_send(send4);
                // usleep(1000);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page history", strlen("page history"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                G_hisnameset.paga = 0;
                Usb_pthread_hisSend("history");
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            case 0x1D00:
                // g_file_choose_data_st.num = 0;
                if (g_filelist_type_choose == 1){
                    if (g_file_choose_multi_usb_file_st.multi_fille_choosed[G_usbnameset.paga * 3 + 0] == 1){
                        g_file_choose_multi_usb_file_st.sum--;
                        g_file_choose_multi_usb_file_st.multi_fille_choosed[G_usbnameset.paga * 3 + 0] = 0;
                    }
                    else{
                        g_file_choose_multi_usb_file_st.sum++;
                        g_file_choose_multi_usb_file_st.multi_fille_choosed[G_usbnameset.paga * 3 + 0] = 1;
                    }
                    usb_pthread_usbfile_choose_send("choose");
                }
                if (g_filelist_type_choose == 2){
                    if (g_file_choose_multi_local_file_st.multi_fille_choosed[G_localnameset.paga * 3 + 0] == 1){
                        g_file_choose_multi_local_file_st.sum--;
                        g_file_choose_multi_local_file_st.multi_fille_choosed[G_localnameset.paga * 3 + 0] = 0;
                    }
                    else{
                        g_file_choose_multi_local_file_st.sum++;
                        g_file_choose_multi_local_file_st.multi_fille_choosed[G_localnameset.paga * 3 + 0] = 1;
                    }
                    Usb_pthread_localchooseSend("choose");
                }
                break;
            case 0x1E00:
                // g_file_choose_data_st.num = 1;
                if (g_filelist_type_choose == 1){
                    if (g_file_choose_multi_usb_file_st.multi_fille_choosed[G_usbnameset.paga * 3 + 1] == 1){
                        g_file_choose_multi_usb_file_st.sum--;
                        g_file_choose_multi_usb_file_st.multi_fille_choosed[G_usbnameset.paga * 3 + 1] = 0;
                    }
                    else{
                        g_file_choose_multi_usb_file_st.sum++;
                        g_file_choose_multi_usb_file_st.multi_fille_choosed[G_usbnameset.paga * 3 + 1] = 1;
                    }
                    usb_pthread_usbfile_choose_send("choose");
                }
                if (g_filelist_type_choose == 2){
                    if (g_file_choose_multi_local_file_st.multi_fille_choosed[G_localnameset.paga * 3 + 1] == 1){
                        g_file_choose_multi_local_file_st.sum--;
                        g_file_choose_multi_local_file_st.multi_fille_choosed[G_localnameset.paga * 3 + 1] = 0;
                    }
                    else{
                        g_file_choose_multi_local_file_st.sum++;
                        g_file_choose_multi_local_file_st.multi_fille_choosed[G_localnameset.paga * 3 + 1] = 1;
                    }
                    Usb_pthread_localchooseSend("choose");
                }
                break;
            case 0x1F00:
                // g_file_choose_data_st.num = 2;
                if (g_filelist_type_choose == 1){
                    if (g_file_choose_multi_usb_file_st.multi_fille_choosed[G_usbnameset.paga * 3 + 2] == 1){
                        g_file_choose_multi_usb_file_st.sum--;
                        g_file_choose_multi_usb_file_st.multi_fille_choosed[G_usbnameset.paga * 3 + 2] = 0;
                    }
                    else{
                        g_file_choose_multi_usb_file_st.sum++;
                        g_file_choose_multi_usb_file_st.multi_fille_choosed[G_usbnameset.paga * 3 + 2] = 1;
                    }
                    usb_pthread_usbfile_choose_send("choose");
                }
                if (g_filelist_type_choose == 2){
                    if (g_file_choose_multi_local_file_st.multi_fille_choosed[G_localnameset.paga * 3 + 2] == 1){
                        g_file_choose_multi_local_file_st.sum--;
                        g_file_choose_multi_local_file_st.multi_fille_choosed[G_localnameset.paga * 3 + 2] = 0;
                    }
                    else{
                        g_file_choose_multi_local_file_st.sum++;
                        g_file_choose_multi_local_file_st.multi_fille_choosed[G_localnameset.paga * 3 + 2] = 1;
                    }
                    Usb_pthread_localchooseSend("choose");
                }
                break;
            case 0x2000:
                // printf("0xFF01\n");
                utils_usb_fddir(G_UsbPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page usb", strlen("page usb"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                G_usbnameset.paga = 0;
                Usb_pthread_usbSend("usb");
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            default:
                break;
        }
    }




    //lancaigang260324: =============== 命令0x0B:===============;
    if (*cmd == 0X0B)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x0B");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x0B %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0500:
            if (G_usbstates == 0)
            {

                pthread_mutex_lock(&g_uart_screen_lock);

                utils_uart_send_string(g_uart_screen_fd, "page usb", strlen("page usb"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis usbno,1", strlen("vis usbno,1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "usb.usbno.pic=151", strlen("usb.usbno.pic=151"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "usb.path.txt=\"\"", strlen("usb.path.txt=\"\""), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {

                utils_usb_fddir(G_UsbPath);

                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page usb", strlen("page usb"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                G_usbnameset.paga = 0;
                Usb_pthread_usbSend("usb");
            }

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;
        case 0x0600:
            // printf("0x0e01\n");
            utils_local_fddir(G_LocalPath);

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page local", strlen("page local"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            G_localnameset.paga = 0;
            Usb_pthread_localSend("local");

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;
        case 0x0700:

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page print", strlen("page print"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;
        case 0x1F01:
            if (G_hisnameset.paga > 0)
            {
                G_hisnameset.paga--;
                Usb_pthread_hisSend("history");
            }

            break;
        case 0x2001:
            if (G_hisnameset.paga < (G_hisnameset.sum - 1) / 3)
            {
                G_hisnameset.paga++;
                Usb_pthread_hisSend("history");
            }
            break;
        case 0x2100:
            print_time_estimated_start(7);
            g_thumb_picture_send_flag = 1;
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            usleep(100);
            uart_pthread_cmddata_send(USBPHREAD, 0X00, 0X07, 1);
            break;
        case 0x2200:
            print_time_estimated_start(8);
            g_thumb_picture_send_flag = 1;
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            usleep(100);
            uart_pthread_cmddata_send(USBPHREAD, 0X00, 0X08, 1);
            break;
        case 0x2300:
            print_time_estimated_start(9);
            g_thumb_picture_send_flag = 1;
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            usleep(100);
            uart_pthread_cmddata_send(USBPHREAD, 0X00, 0X09, 1);
            break;
        case 0x2400:
            // g_file_choose_data_st.num = 0;
            if (g_file_choose_multi_history_file_st.multi_fille_choosed[G_hisnameset.paga * 3 + 0] == 1)
            {
                g_file_choose_multi_history_file_st.sum--;
                g_file_choose_multi_history_file_st.multi_fille_choosed[G_hisnameset.paga * 3 + 0] = 0;
            }
            else
            {
                g_file_choose_multi_history_file_st.sum++;
                g_file_choose_multi_history_file_st.multi_fille_choosed[G_hisnameset.paga * 3 + 0] = 1;
            }
            Usb_pthread_hischooseSend("history");
            break;
        case 0x2500:
            // g_file_choose_data_st.num = 1;
            if (g_file_choose_multi_history_file_st.multi_fille_choosed[G_hisnameset.paga * 3 + 1] == 1)
            {
                g_file_choose_multi_history_file_st.sum--;
                g_file_choose_multi_history_file_st.multi_fille_choosed[G_hisnameset.paga * 3 + 1] = 0;
            }
            else
            {
                g_file_choose_multi_history_file_st.sum++;
                g_file_choose_multi_history_file_st.multi_fille_choosed[G_hisnameset.paga * 3 + 1] = 1;
            }
            Usb_pthread_hischooseSend("history");
            break;
        case 0x2600:
            // g_file_choose_data_st.num = 2;
            if (g_file_choose_multi_history_file_st.multi_fille_choosed[G_hisnameset.paga * 3 + 2] == 1)
            {
                g_file_choose_multi_history_file_st.sum--;
                g_file_choose_multi_history_file_st.multi_fille_choosed[G_hisnameset.paga * 3 + 2] = 0;
            }
            else
            {
                g_file_choose_multi_history_file_st.sum++;
                g_file_choose_multi_history_file_st.multi_fille_choosed[G_hisnameset.paga * 3 + 2] = 1;
            }
            Usb_pthread_hischooseSend("history");
            break;
        case 0x2700:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=17", strlen("pop2_num.val=17"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x2800:
            g_file_choose_multi_history_file_st.sum = 0;
            memset(g_file_choose_multi_history_file_st.multi_fille_choosed, 0, 200);
            Usb_pthread_hisSend("history");
            break;
        case 0x2900:
            g_file_choose_multi_history_file_st.sum = 0;
            memset(g_file_choose_multi_history_file_st.multi_fille_choosed, 0, 200);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "h1.pic=250", strlen("h1.pic=250"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "h2.pic=250", strlen("h2.pic=250"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "h3.pic=250", strlen("h3.pic=250"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            Usb_pthread_hischooseSend("history");
            break;

        case 0x3101:
            if (G_hisnameset.paga > 0)
            {
                G_hisnameset.paga--;
                Usb_pthread_hischooseSend("history");
            }

            break;
        case 0x3201:
            if (G_hisnameset.paga < (G_hisnameset.sum - 1) / 3)
            {
                G_hisnameset.paga++;
                Usb_pthread_hischooseSend("history");
            }
            break;

        default:
            break;
        }
    }




    //lancaigang260324: =============== 命令0x0C:===============;
    if (*cmd == 0x0C){
        PRZ_LOG_PINK("=====UART RX DATA: 0x0C");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x0C %04X", lo_cmd_addres);
        switch (lo_cmd_addres){
            case 0x0C01:
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "{\"id\":35356,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                break;
            case 0x0101:
                g_printer_status_readfd = 1;
                break;
            case 0x0201:
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, " {\"id\":81164,\"method\":\"server.files.get_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"root\":\"gcodes\",\"path\":\"gcodes\",\"extended\":true}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                break;
            case 0x0301:
                G_set_temp = 1;
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "settem.t0.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder : (int)(g_in_printing_data_st.extruder * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "page settem", strlen("page settem"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "settem.pic=142", strlen("settem.pic=142"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            case 0x0401:
                G_set_temp = 1;
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "settem.t0.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater : (int)(g_in_printing_data_st.heater * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "page settem", strlen("page settem"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "settem.pic=141", strlen("settem.pic=141"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            //lancaigang260324: =============== 命令0x0801:关灯===============;
            case 0x0801:
                // // test
                // pthread_mutex_lock(&g_uart_screen_lock);
                // utils_uart_send_string(g_uart_screen_fd, "page polychrome", strlen("page polychrome"), 0, TRUE);
                // pthread_mutex_unlock(&g_uart_screen_lock);
                // memset(lo_uart_send_buffer, 0, 256);
                // strcat(lo_uart_send_buffer, "{\"id\":85322,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=LED VALUE=0\"}}");
                // websocket_pthread_client_send(lo_uart_send_buffer);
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
                break;
            //lancaigang260324: =============== 命令0x0901:开灯===============;
            case 0x0901:
                // memset(lo_uart_send_buffer, 0, 256);
                // strcat(lo_uart_send_buffer, "{\"id\":85322,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=LED VALUE=1\"}}");
                // websocket_pthread_client_send(lo_uart_send_buffer);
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
                break;
            case 0x0E01:
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "{\"id\":72116,\"method\":\"printer.print.start\",\"jsonrpc\":\"2.0\",\"params\":{\"filename\":\"FDM_TEST_ams.gcode\"}}");
                // websocket_pthread_client_send(lo_uart_send_buffer);
                break;
            case 0x1B01:
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=38", strlen("pop_num.val=38"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                break;
            case 0x1B02:
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            default:
                break;
        }
    }




    // lancaigang260324: =============== 命令0x0D:===============;
    if (*cmd == 0x0D)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x0D");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x0D %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0101:
            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);

            websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

            g_printer_status_readfd = 1;
            break;

        case 0x0201:

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, " {\"id\":81164,\"method\":\"server.files.get_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"root\":\"gcodes\",\"path\":\"gcodes\",\"extended\":true}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        default:
            break;
        }
    }




    // lancaigang260324: =============== 命令0x0E:===============;
    if (*cmd == 0x0E)
    {   
        PRZ_LOG_PINK("=====UART RX DATA: 0x0E");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x0E %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0101:
            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);

            websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
            g_printer_status_readfd = 1;
            break;

        case 0x0201:

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":81164,\"method\":\"server.files.get_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"root\":\"gcodes\",\"path\":\"gcodes\",\"extended\":true}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;

        case 0x0901:
            G_headmovedata = 1;

            // printf("xyz:%d,%d,%d\n", g_stepper_enable_st.x, g_stepper_enable_st.y, g_stepper_enable_st.z);

            // if (g_stepper_enable_st.x == 1 && g_stepper_enable_st.y == 1)
            // {
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "manual.xy.pic=100", strlen("manual.xy.pic=100"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            // else
            // {
            //     pthread_mutex_lock(&g_uart_screen_lock);
            //     utils_uart_send_string(g_uart_screen_fd, "manual.xy.pic=101", strlen("manual.xy.pic=101"), 0, TRUE);
            //     pthread_mutex_unlock(&g_uart_screen_lock);
            // }

            // if (g_stepper_enable_st.z == 1)
            // {
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "manual.z.pic=98", strlen("manual.z.pic=98"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            // else
            // {
            //     pthread_mutex_lock(&g_uart_screen_lock);
            //     utils_uart_send_string(g_uart_screen_fd, "manual.z.pic=99", strlen("manual.z.pic=99"), 0, TRUE);
            //     pthread_mutex_unlock(&g_uart_screen_lock);
            // }

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page manual", strlen("page manual"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x0A00:
            if (G_AMSstate == 1)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page filament", strlen("page filament"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page monochrome", strlen("page monochrome"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x1000:

            pthread_mutex_lock(&g_uart_screen_lock);

            printf("fan %d \n", g_in_printing_data_st.speed);
            printf("fan assist_speed %d \n", g_in_printing_data_st.assist_speed);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "setsp.sp.val=%d", g_in_printing_data_st.speed);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "setsp.spdata.txt=\"%d%%\"", g_in_printing_data_st.speed);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "setsp.sp1.val=%d", g_in_printing_data_st.assist_speed);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "setsp.spdata1.txt=\"%d%%\"", g_in_printing_data_st.assist_speed);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page setsp", strlen("page setsp"), 0, TRUE);
            usleep(10);

            pthread_mutex_unlock(&g_uart_screen_lock);

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();

            if (G_chamber_fan_data.temp_actual > -20)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "vis c_fan,1", strlen("vis c_fan,1"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

        default:
            break;
        }
    }




    // lancaigang260324: =============== 命令0x0F:===============;
    if (*cmd == 0X0F){
        PRZ_LOG_PINK("=====UART RX DATA: 0x0F");
        // printf("parse_cmd printf0x0f);:");
        cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x0F %04X", lo_cmd_addres);
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        switch (lo_cmd_addres){
            case 0x0101:
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                // websocket_pthread_client_send(lo_uart_send_buffer);
                websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
                g_printer_status_readfd = 1;
                break;
            case 0x0201:
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, " {\"id\":81164,\"method\":\"server.files.get_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"root\":\"gcodes\",\"path\":\"gcodes\",\"extended\":true}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                break;
            case 0x0901:
                // printf("0x0901\n");
                wifi_manage_pthread_select_wifi_scan();
                usleep(100000);
                uart_pthread_cmddata_send(WIFIPHREAD, 0X00, 0X02, 1);
                break;
            case 0x1200:
                // printf("0x0901\n");
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page language", strlen("page language"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            case 0x0C00:
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "system.time.txt=\"%d min\"", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "system.sys_data.val=0", strlen("system.sys_data.val=0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "page system", strlen("page system"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            case 0x1D00:
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "connapp.sn.txt=\"%s\"", G_app_data.sn);
                pthread_mutex_lock(&g_uart_screen_lock);
                printf("lo_uart_send_buffer:%s\n", lo_uart_send_buffer);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "connapp.sucode.txt=\"%s\"", G_app_data.supplierCode);
                pthread_mutex_lock(&g_uart_screen_lock);
                printf("lo_uart_send_buffer:%s\n", lo_uart_send_buffer);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                if (utils_get_local_ip() == NULL){
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop_num.val=34", strlen("pop_num.val=34"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                else if (G_app_data.state == 0){
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop_num.val=33", strlen("pop_num.val=33"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                else{
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page connapp", strlen("page connapp"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    G_app_data.ui_state = 1;
                }
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            case 0x1D01:
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page connapp", strlen("page connapp"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                G_app_data.ui_state = 1;
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            case 0x1D02:
                tcpserver_send_json_response(G_app_client_fd, "unbind", NULL, NULL);
                G_app_data.state = 0;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "G_appconnect=0", strlen("G_appconnect=0"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                usleep(10);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page connapp", strlen("page connapp"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
                // case 0x0E00:
                //     // pthread_mutex_lock(&g_uart_screen_lock);
                //     // if (G_herdware_data.Auto == 1)
                //     // {
                //     //     utils_uart_send_string(g_uart_screen_fd, "vis auto_pic,1", strlen("vis auto_pic,1"), 0, TRUE);
                //     // }
                //     // if (G_herdware_data.Reson == 1)
                //     // {
                //     //     utils_uart_send_string(g_uart_screen_fd, "vis res_pic,1", strlen("vis res_pic,1"), 0, TRUE);
                //     // }
                //     // if (G_herdware_data.Temp == 1)
                //     // {
                //     //     utils_uart_send_string(g_uart_screen_fd, "vis tem_pic,1", strlen("vis tem_pic,1"), 0, TRUE);
                //     // }
                //     // pthread_mutex_unlock(&g_uart_screen_lock);

                //     break;
            case 0x0500:
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
                //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "%s/phrozen_dev", G_UsbPath);
                printf("\n%s\n", lo_uart_send_buffer);
                //   // 更新配置文件
                //     utils_UsbUpdateCFG(lo_uart_send_buffer);
                if (utils_FindVersionUpdate(lo_uart_send_buffer) == 1){
                    if (g_in_printing_data_st.free_ram < 0.2){
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                        usleep(10);
                        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=25", strlen("popup1.pop_num.val=25"), 0, TRUE);
                        usleep(10);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else{
                        // 更新配置文件
                        utils_UsbUpdateCFG(lo_uart_send_buffer);
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                        // utils_uart_send_string(g_uart_screen_fd, "p0.pic=63", strlen("p0.pic=63"), 0, TRUE);
                        utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=1", strlen("pop2_num.val=1"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                }
                else{
                    // // 更新配置文件
                    // utils_UsbUpdateCFG(lo_uart_send_buffer);
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop_num.val=2", strlen("pop_num.val=2"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                break;
            default:
                break;
        }
    }





    // lancaigang260324: =============== 命令0x10:===============;
    if (*cmd == 0x10)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x10");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x10 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0101:
            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
            g_printer_status_readfd = 1;
            break;

        case 0x0201:

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, " {\"id\":81164,\"method\":\"server.files.get_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"root\":\"gcodes\",\"path\":\"gcodes\",\"extended\":true}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;

        case 0x0E01:
            g_in_printing_data_st.out++;
            if (g_in_printing_data_st.out > 3)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);
                g_printer_status_readfd = 3;

                if (G_Picsates == 1)
                {
                    memset(lo_uart_send_buffer, 0, 256);
                    strcat(lo_uart_send_buffer, "vis exp0,1");
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                    usleep(10);
                }

                pthread_mutex_unlock(&g_uart_screen_lock);
                g_in_printing_data_st.out = 0;
            }

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x0B01:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":25419,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"prz_version\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

#if MAIN_VERSION == MKS_VERSION
            extract_version_from_file("/home/mks/printer_data/config/printer_gcode_macro.cfg");
            extract_version_from_file("/home/mks/printer_data/config/printer.cfg");
#else
            extract_version_from_file("/home/prz/printer_data/config/printer_gcode_macro.cfg");
            extract_version_from_file("/home/prz/printer_data/config/printer.cfg");
#endif

            printf("printer_gcode_macro_version: %s\n", printer_gcode_macro_version);
            printf("printer_version: %s\n", printer_version);
            main_version();

            //lcg260407: 后台5秒轮询已保证G_version_info最新, 此处直接用缓存值刷新串口屏;
            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

            // case 0x0E01:

            //     break;
        case 0x0F00:
            if (G_usbstates == 0)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=15", strlen("popup1.pop_num.val=15"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
                //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();

                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, " cp /home/mks/printer_data/logs/klippy.log %s", G_UsbPath);
                // system(lo_uart_send_buffer);

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "%s/klippy.log", G_UsbPath);

#if MAIN_VERSION == MKS_VERSION
                copyFile("/home/mks/printer_data/logs/klippy.log", lo_uart_send_buffer);
#else
                copyFile("/home/prz/printer_data/logs/klippy.log", lo_uart_send_buffer);
#endif

                /* Full diagnostics bundle for support: <usb>/phrozen_diag_<time>/ */
                diag_export_to_usb(G_UsbPath);

                sleep(2);

                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=16", strlen("popup1.pop_num.val=16"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            break;

        default:
            break;
        }
    }




    // lancaigang260324: =============== 命令0x11:===============;
    if (*cmd == 0X11)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x11");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x11 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {

        case 0x0A01:
            // clean_plr_data();

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);

            pthread_mutex_unlock(&g_uart_screen_lock);

            websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            g_printer_status_readfd = 1;
            sleep(1);
            clean_plr_data();
            break;

        default:
            break;
        }
    }




    // lancaigang260324: =============== 命令0x12:===============;
    if (*cmd == 0X12)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x12");

        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x12 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
            // 65 12 01 01 FF FF FF 00 00 00

        case 0x0101:
            if ((G_wifinameset.paga * 3) < G_wifinameset.sum)
            {

                if (G_wifinameset.wifi_info[G_wifinameset.paga * 3].is_open == 1)
                {

                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);

                    if (wifi_manage_pthread_connect_open_wifi(G_wifinameset.paga * 3) != 0)
                    {

                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else
                    {
                        sleep(1);
                        lo_num = 0;
                        while (utils_get_local_ip() == NULL)
                        {
                            sleep(2); // 获取ip
                            lo_num++;
                            if (lo_num == 15)
                            {
                                break;
                            }
                        }

                        if (lo_num < 15)
                        {

                            wifi_manage_pthread_move_exchange_wifi(G_wifinameset.paga * 3);

                            G_Wifi_Refresh = 1;

                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page setwifi", strlen("page setwifi"), 0, TRUE);
                            utils_uart_send_string(g_uart_screen_fd, "setwifi.pwifi.pic=11", strlen("setwifi.pwifi.pic=11"), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);

                            utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                            G_wifinameset.paga = 0;

                            wifi_manage_pthread_wifilist_page_send("setwifi");
                        }
                        else
                        {
                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                            utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                    }
                }
                else
                {
                    G_keyboard = 0x05;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page homekey", strlen("page homekey"), 0, TRUE);
                    utils_uart_send_string(g_uart_screen_fd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                    utils_uart_send_string(g_uart_screen_fd, "vis p1,1", strlen("vis p1,1"), 0, TRUE);

                    memset(lo_uart_send_buffer, 0, 256);
                    strcat(lo_uart_send_buffer, "t1.txt=\"");
                    strcat(lo_uart_send_buffer, G_wifinameset.wifi_info[G_wifinameset.paga * 3].name);
                    strcat(lo_uart_send_buffer, "\"");
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
            }

            break;
        case 0x0201:
            if ((G_wifinameset.paga * 3 + 1) < G_wifinameset.sum)
            {

                if (G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].is_open == 1)
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);

                    if (wifi_manage_pthread_connect_open_wifi(G_wifinameset.paga * 3 + 1) != 0)
                    {

                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else
                    {
                        sleep(1);
                        lo_num = 0;
                        while (utils_get_local_ip() == NULL)
                        {
                            sleep(2); // 获取ip
                            lo_num++;
                            if (lo_num == 15)
                            {
                                break;
                            }
                        }

                        if (lo_num < 15)
                        {

                            wifi_manage_pthread_move_exchange_wifi(G_wifinameset.paga * 3 + 1);

                            G_Wifi_Refresh = 1;

                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page setwifi", strlen("page setwifi"), 0, TRUE);
                            utils_uart_send_string(g_uart_screen_fd, "setwifi.pwifi.pic=11", strlen("setwifi.pwifi.pic=11"), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);

                            utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                            G_wifinameset.paga = 0;

                            wifi_manage_pthread_wifilist_page_send("setwifi");
                        }
                        else
                        {
                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                            utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                    }
                }
                else
                {

                    G_keyboard = 0x06;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page homekey", strlen("page homekey"), 0, TRUE);
                    utils_uart_send_string(g_uart_screen_fd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                    utils_uart_send_string(g_uart_screen_fd, "vis p1,1", strlen("vis p1,1"), 0, TRUE);

                    memset(lo_uart_send_buffer, 0, 256);
                    strcat(lo_uart_send_buffer, "t1.txt=\"");
                    strcat(lo_uart_send_buffer, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].name);
                    strcat(lo_uart_send_buffer, "\"");
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
            }

            break;
        case 0x0301:
            if ((G_wifinameset.paga * 3 + 2) < G_wifinameset.sum)
            {

                if (G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].is_open == 1)
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);

                    if (wifi_manage_pthread_connect_open_wifi(G_wifinameset.paga * 3 + 2) != 0)
                    {

                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else
                    {
                        sleep(1);
                        lo_num = 0;
                        while (utils_get_local_ip() == NULL)
                        {
                            sleep(2); // 获取ip
                            lo_num++;
                            if (lo_num == 15)
                            {
                                break;
                            }
                        }

                        if (lo_num < 15)
                        {

                            wifi_manage_pthread_move_exchange_wifi(G_wifinameset.paga * 3 + 2);

                            G_Wifi_Refresh = 1;

                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page setwifi", strlen("page setwifi"), 0, TRUE);
                            utils_uart_send_string(g_uart_screen_fd, "setwifi.pwifi.pic=11", strlen("setwifi.pwifi.pic=11"), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);

                            utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                            G_wifinameset.paga = 0;

                            wifi_manage_pthread_wifilist_page_send("setwifi");
                        }
                        else
                        {
                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                            utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                    }
                }
                else
                {
                    G_keyboard = 0x07;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page homekey", strlen("page homekey"), 0, TRUE);
                    utils_uart_send_string(g_uart_screen_fd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                    utils_uart_send_string(g_uart_screen_fd, "vis p1,1", strlen("vis p1,1"), 0, TRUE);

                    memset(lo_uart_send_buffer, 0, 256);
                    strcat(lo_uart_send_buffer, "t1.txt=\"");
                    strcat(lo_uart_send_buffer, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].name);
                    strcat(lo_uart_send_buffer, "\"");
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
            }

            break;

        case 0x0A01:
            if (G_wifinameset.paga > 0)
            {
                G_wifinameset.paga--;
                wifi_manage_pthread_wifilist_page_send("setwifi");
            }

            break;
        case 0x0B01:
            if (G_wifinameset.paga < (G_wifinameset.sum - 1) / 3)
            {
                G_wifinameset.paga++;
                wifi_manage_pthread_wifilist_page_send("setwifi");
            }
            break;
        case 0x0C01:
            wifi_manage_pthread_select_wifi_scan();
            usleep(100000);
            G_Wifi_Refresh = 1;
            wifi_manage_pthread_get_scan_wifi_result();
            G_wifinameset.paga = 0;
            wifi_manage_pthread_wifilist_page_send("setwifi");

            break;

        case 0x1201:

            wifi_manage_pthread_close_current_wifi();
            G_wifinameset.paga = 0;

            wifi_manage_pthread_wifilist_page_send("setwifi");
            usleep(100);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "setwifi.ip.txt=\"IP:127.0.0.1\"", strlen("setwifi.ip.txt=\"IP:127.0.0.1\""), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "setwifi.wifi1pic.pic=84", strlen("setwifi.wifi1pic.pic=84"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "setwifi.wifi1.pic=76", strlen("setwifi.wifi1.pic=76"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "setwifi.wifi1st.pic=81", strlen("setwifi.wifi1st.pic=81"), 0, TRUE);

            pthread_mutex_unlock(&g_uart_screen_lock);

            break;

        default:
            break;
        }
    }




    // lancaigang260324: =============== 命令0x14:===============;
    // 键盘65 14 04 00 FF FF FF 01 ....
    // 65 14 04 00 FF FF FF 01 70 00
    if (*cmd == 0X14)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x14");

        memset(lo_uart_send_buffer, 0, 256);
        int i;
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x14 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0400:
            // printf("0x0400\n");
            cmd++;
            cmd++;
            cmd++; // aa

            if (G_keyboard == 0x05) // 键盘wifi密码
            {
                // printf("0x05\n");
                cmd++;

                G_wifinameset.wifi_info[G_wifinameset.paga * 3].passlength = 0;
                for (i = 0; i < 32; i++)
                {
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3].password[i] = *cmd;
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3].passlength++;
                    cmd++;
                }

                /////////////////////
                pthread_mutex_lock(&g_uart_screen_lock);

                utils_uart_send_string(g_uart_screen_fd, "page wificon", strlen("page wificon"), 0, TRUE);
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "wificon.t1.txt=\"");
                strcat(lo_uart_send_buffer, G_wifinameset.wifi_info[G_wifinameset.paga * 3].name);
                strcat(lo_uart_send_buffer, "\"");
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                // utils_uart_send_string(g_uart_screen_fd, "page setwifi", strlen("page setwifi"), 0, TRUE);

                // memset(lo_uart_send_buffer, 0, 256);
                // strcat(lo_uart_send_buffer, "setwifi.t1.txt=\"");
                // strcat(lo_uart_send_buffer, G_wifinameset.wifi_info[G_wifinameset.paga * 3].name);
                // strcat(lo_uart_send_buffer, "\"");
                // utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                // utils_uart_send_string(g_uart_screen_fd, "setwifi.p2.y=0", strlen("setwifi.p2.y=0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "setwifi.t1.y=25", strlen("setwifi.t1.y=25"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "setwifi.p1.y=75", strlen("setwifi.p1.y=75"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "setwifi.p0.y=132", strlen("setwifi.p0.y=132"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "setwifi.gm0.y=230", strlen("setwifi.gm0.y=230"), 0, TRUE);

                // printf("11111111111111111\n");
                // printf("%s\n", lo_uart_send_buffer);

                pthread_mutex_unlock(&g_uart_screen_lock);

                if (wifi_manage_pthread_connect_encrypted_wifi(G_wifinameset.paga * 3) != 0)
                {
                    // if (utils_get_local_ip() == NULL)
                    // {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    // }
                }
                else
                {
                    sleep(1);
                    lo_num = 0;
                    while (utils_get_local_ip() == NULL)
                    {
                        sleep(2); // 获取ip
                        lo_num++;
                        if (lo_num == 15)
                        {
                            break;
                        }
                    }

                    if (lo_num < 15)
                    {

                        wifi_manage_pthread_move_exchange_wifi(G_wifinameset.paga * 3);

                        G_Wifi_Refresh = 1;

                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page setwifi", strlen("page setwifi"), 0, TRUE);
                        utils_uart_send_string(g_uart_screen_fd, "setwifi.pwifi.pic=11", strlen("setwifi.pwifi.pic=11"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);

                        utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                        G_wifinameset.paga = 0;

                        wifi_manage_pthread_wifilist_page_send("setwifi");
                    }
                    else
                    {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                }

                G_keyboard = 0x00;
            }
            if (G_keyboard == 0x06) // 键盘wifi密码
            {
                // printf("0x06\n");
                cmd++;

                G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].passlength = 0;
                for (i = 0; i < 32; i++)
                {
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].password[i] = *cmd;
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].passlength++;
                    cmd++;
                }

                /////////////////////
                pthread_mutex_lock(&g_uart_screen_lock);

                utils_uart_send_string(g_uart_screen_fd, "page wificon", strlen("page wificon"), 0, TRUE);
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "wificon.t1.txt=\"");
                strcat(lo_uart_send_buffer, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 1].name);
                strcat(lo_uart_send_buffer, "\"");
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                // printf("11111111111111111\n");
                // printf("%s\n", lo_uart_send_buffer);

                pthread_mutex_unlock(&g_uart_screen_lock);

                if (wifi_manage_pthread_connect_encrypted_wifi(G_wifinameset.paga * 3 + 1) != 0)
                {
                    // if (utils_get_local_ip() == NULL)
                    // {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    // }
                }
                else
                {
                    sleep(1);
                    lo_num = 0;
                    while (utils_get_local_ip() == NULL)
                    {
                        sleep(2); // 获取ip
                        lo_num++;
                        if (lo_num == 15)
                        {
                            break;
                        }
                    }

                    if (lo_num < 15)
                    {

                        wifi_manage_pthread_move_exchange_wifi(G_wifinameset.paga * 3 + 1);

                        G_Wifi_Refresh = 1;

                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page setwifi", strlen("page setwifi"), 0, TRUE);
                        utils_uart_send_string(g_uart_screen_fd, "setwifi.pwifi.pic=11", strlen("setwifi.pwifi.pic=11"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);

                        utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                        G_wifinameset.paga = 0;

                        wifi_manage_pthread_wifilist_page_send("setwifi");
                    }
                    else
                    {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                }

                G_keyboard = 0x00;
            }
            if (G_keyboard == 0x07) // 键盘wifi密码
            {
                // printf("0x07\n");
                cmd++;

                G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].passlength = 0;
                for (i = 0; i < 32; i++)
                {

                    G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].password[i] = *cmd;
                    G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].passlength++;
                    cmd++;
                }
                // printf("\n");
                /////////////////////
                pthread_mutex_lock(&g_uart_screen_lock);

                utils_uart_send_string(g_uart_screen_fd, "page wificon", strlen("page wificon"), 0, TRUE);
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "wificon.t1.txt=\"");
                strcat(lo_uart_send_buffer, G_wifinameset.wifi_info[G_wifinameset.paga * 3 + 2].name);
                strcat(lo_uart_send_buffer, "\"");
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                // printf("11111111111111111\n");
                // printf("%s\n", lo_uart_send_buffer);

                pthread_mutex_unlock(&g_uart_screen_lock);

                if (wifi_manage_pthread_connect_encrypted_wifi(G_wifinameset.paga * 3 + 2) != 0)
                {
                    // if (utils_get_local_ip() == NULL)
                    //{
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    //}
                }
                else
                {
                    sleep(1);
                    lo_num = 0;
                    while (utils_get_local_ip() == NULL)
                    {
                        sleep(2); // 获取ip
                        lo_num++;
                        if (lo_num == 15)
                        {
                            break;
                        }
                    }

                    if (lo_num < 15)
                    {

                        wifi_manage_pthread_move_exchange_wifi(G_wifinameset.paga * 3 + 2);

                        G_Wifi_Refresh = 1;

                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page setwifi", strlen("page setwifi"), 0, TRUE);
                        utils_uart_send_string(g_uart_screen_fd, "setwifi.pwifi.pic=11", strlen("setwifi.pwifi.pic=11"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);

                        utils_Global_Control("0", 0, 2, 1); // 更新所有wifi图标
                        G_wifinameset.paga = 0;

                        wifi_manage_pthread_wifilist_page_send("setwifi");
                    }
                    else
                    {
                        pthread_mutex_lock(&g_uart_screen_lock);
                        utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                        utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=5", strlen("popup1.pop_num.val=5"), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                }

                G_keyboard = 0x00;
            }

            if (G_keyboard == 0x08) //
            {
                // printf("0x07\n");
                cmd++;

                for (i = 0; i < 32; i++)
                {
                    G_MachineName[i] = *cmd;
                    cmd++;
                }
                // printf("\n");

                main_system_save_user_config();

                utils_Global_Control(G_MachineName, strlen(G_MachineName), 2, 2); // 更新所有页面的机台名字

                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "system.sys_data.val=0", strlen("system.sys_data.val=0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "page system", strlen("page system"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);

                G_keyboard = 0x00;
            }
            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x2401:

            if (G_keyboard == 0x05 || G_keyboard == 0x06 || G_keyboard == 0x07)
            {
                G_Wifi_Refresh = 1;

                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page setwifi", strlen("page setwifi"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);

                uart_pthread_cmddata_send(WIFIPHREAD, 0X00, 0X02, 1);
            }
            if (G_keyboard == 0x08)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "system.sys_data.val=0", strlen("system.sys_data.val=0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "page system", strlen("page system"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        default:
            break;
        }
    }




    // lancaigang260324: =============== 命令0x16 USB文件列表；===============;
    if (*cmd == 0x16){
        PRZ_LOG_PINK("=====UART RX DATA: 0x16");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x16 %04X", lo_cmd_addres);
        switch (lo_cmd_addres){
            case 0x0401:
                if (G_usbnameset.paga > 0){
                    G_usbnameset.paga--;
                    Usb_pthread_usbSend("usb");
                }
                break;
            case 0x0501:
                if (G_usbnameset.paga < (G_usbnameset.sum - 1) / 3){
                    G_usbnameset.paga++;
                    Usb_pthread_usbSend("usb");
                }
                break;
            case 0x0600:
                print_time_estimated_start(1);
                g_thumb_picture_send_flag = 1;
                uart_pthread_cmddata_send(USBPHREAD, 0X00, 0X01, 1);
                break;
            case 0x0700:
                print_time_estimated_start(2);
                g_thumb_picture_send_flag = 1;
                uart_pthread_cmddata_send(USBPHREAD, 0X00, 0X02, 1);
                break;
            case 0x0800:
                print_time_estimated_start(3);
                g_thumb_picture_send_flag = 1;
                uart_pthread_cmddata_send(USBPHREAD, 0X00, 0X03, 1);
                break;
            case 0x1700:
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page history", strlen("page history"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                G_hisnameset.paga = 0;
                Usb_pthread_hisSend("history");
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            // lancaigang260324:选择功能0x1800；USB文件列表；本地文件列表；选择编辑按钮，跳转到选择文件页面;
            // [PINK][2026-03-27 01:28:05][Uart_pthread.c][uart_pthread_init] =====UART RX DATA : 7
            // [PINK][2026-03-27 01:28:05][Uart_pthread.c][uart_pthread_dispatch_cmd] =====UART RX DATA: 0x16
            // [PINK][2026-03-27 01:28:05][Uart_pthread.c][uart_pthread_dispatch_cmd] =====UART RX DATA: 0x16 1800
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:G_usb_local=0,13
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:page choose,11
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:del.pic=167,11
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:del.pic2=167,12
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:cp.pic=164,10
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:cp.pic2=164,11
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:choose.chpath.txt="/USB",24
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:vis x1,1,8
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:vis zx1,1,9
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:vis px1,1,9
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:x1.pic=76,9
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:zx1.pic=169,11
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:choose.xt1.txt="3、圆柱模型.gcode",39
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:choose.tx1.txt="gcode",22
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:choose.px1.pic=111,18
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:vis zx1,1,9
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:vis x2,1,8
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:vis zx2,1,9
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:vis px2,1,9
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:x2.pic=76,9
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:zx2.pic=169,11
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:choose.xt2.txt="ip.txt",23
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:choose.tx2.txt="word",21
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:choose.px2.pic=110,18
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:vis zx2,1,9
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:vis x3,1,8
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:vis zx3,1,9
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:vis px3,1,9
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:x3.pic=76,9
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:zx3.pic=169,11
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:choose.xt3.txt="5_Color_Cube v1_PLA_1h9m.gcode",47
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:choose.tx3.txt="gcode",22
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:choose.px3.pic=111,18
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:vis zx3,1,9
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:choose.b4.pic=29,16
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:choose.b4.pic2=29,17
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:choose.b5.pic=27,16
            // [PINK][2026-03-27 01:28:05][utils.c][utils_uart_send_string] =====UART TX DATA:choose.b5.pic2=320,18
            case 0x1800:
                //lancaigang260324: USB文件选择功能;
                g_filelist_type_choose = 1;
                // lancaigang260324: 初始化选择文件结构体;未选择任何文件；
                g_file_choose_multi_usb_file_st.sum = 0;
                memset(g_file_choose_multi_usb_file_st.multi_fille_choosed, 0, 200);
                pthread_mutex_lock(&g_uart_screen_lock);
                // utils_uart_send_string(g_uart_screen_fd, "choose.chpic.pic=245", strlen("choose.chpic.pic=245"), 0, TRUE);
                // usleep(10);
                //lancaigang260324: 设置G_usb_local=0;
                utils_uart_send_string(g_uart_screen_fd, "G_usb_local=0", strlen("G_usb_local=0"), 0, TRUE);
                usleep(10);
                //lancaigang260324: 跳转选择文件页面;
                utils_uart_send_string(g_uart_screen_fd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                //lancaigang260324: 发送USB文件选择数据;
                usb_pthread_usbfile_choose_send("choose");
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            // lancaigang260324: 0xA301，从当前USB文件列表，跳转到本地文件列表；
            // =====lo_rx_count : 7
            // =====lo_rx_buffer_str:
            // 65 16 A3 01 FF FF FF
            // [PINK][2026-03-27 03:45:37][Uart_pthread.c][uart_pthread_init] =====UART RX DATA : 7
            // [PINK][2026-03-27 03:45:37][Uart_pthread.c][uart_pthread_dispatch_cmd] =====UART RX DATA: 0x16
            // [PINK][2026-03-27 03:45:37][Uart_pthread.c][uart_pthread_dispatch_cmd] =====UART RX DATA: 0x16 A301
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:page local,10
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:local.lolpath.txt="",20
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:vis pl0,1,9
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:vis lol1,1,10
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:local.lt1.txt=".tmp",20
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:local.tl0.txt="folder",22
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:pl0.pic=109,11
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:vis pl1,1,9
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:vis lol2,1,10
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:local.lt2.txt="FDM-多国语言250616.HMI",42
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:local.tl1.txt="word",20
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:pl1.pic=110,11
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:vis pl2,1,9
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:vis lol3,1,10
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:local.lt3.txt="貓頭鷹多色.gcode",37
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:local.tl2.txt="gcode",21
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:pl2.pic=111,11
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:local.b2.pic=29,15
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:local.b2.pic2=29,16
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:local.b3.pic=27,15
            // [PINK][2026-03-27 03:45:37][utils.c][utils_uart_send_string] =====UART TX DATA:local.b3.pic2=320,17
            // =====lo_rx_count : 7
            // =====lo_rx_buffer_str:
            // 65 01 01 02 FF FF FF
            case 0xA301:
                utils_local_fddir(G_LocalPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page local", strlen("page local"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                G_localnameset.paga = 0;
                Usb_pthread_localSend("local");
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            default:
                break;
        }
    }





    // lancaigang260324: =============== 命令0x17 选择命令解析函数===============;
    if (*cmd == 0x17)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x17");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x17 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0A01:

            if (G_Mode == 0)
            {

                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page usb", strlen("page usb"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                Usb_pthread_usbSend("usb");
            }
            else if (G_Mode == 1)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page local", strlen("page local"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                Usb_pthread_localSend("local");
            }
            else if (G_Mode == 2)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page history", strlen("page history"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                Usb_pthread_hisSend("history");
            }
            else
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x0B01:

            // if (G_active_dev_id == 1 && G_AMSstate == 1)
            // {
            //     pthread_mutex_lock(&g_uart_screen_lock);
            //     utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=22", strlen("popup1.pop_num.val=22"), 0, TRUE);
            //     usleep(10);
            //     pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            // else
            // {

            // if (G_printplan_states == 1 || G_printplan_states == 2 || G_printplan_states == 3)
            // {
            //     G_usb_copy_local = 1;
            // }

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"TP_OUT\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(1);
            // memset(lo_uart_send_buffer, 0, 256);
            // strcat(lo_uart_send_buffer, "{\"id\":38848,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);

            g_in_printing_data_st.motor_cooling_wait_time_flag = 0;

            uart_pthread_cmddata_send(WEBSOCKET, 0X00, 0X03, 1);
            // }

            break;
        case 0x0C01:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "printplan.xz.pic=169", strlen("printplan.xz.pic=169"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_BM0\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            // memset(lo_uart_send_buffer, 0, 256);
            // strcat(lo_uart_send_buffer, "{\"id\":49787,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR \\n    BED_MESH_PROFILE LOAD=phrozen\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);

            G_Bedmesh = 0;

            break;
        case 0x0C02:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "printplan.xz.pic=168", strlen("printplan.xz.pic=168"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_BM1\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            G_Bedmesh = 1;

            break;

        case 0x1A01:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "printplan.au.pic=169", strlen("printplan.au.pic=169"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            colorSet.Auto_Replace_state = 0;
            writeToJsonFile();
            usleep(10);

            break;
        case 0x1A02:
            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "printplan.au.pic=168", strlen("printplan.au.pic=168"), 0, TRUE);
            // pthread_mutex_unlock(&g_uart_screen_lock);

            // colorSet.Auto_Replace_state = 1;
            // writeToJsonFile();
            // usleep(10);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=24", strlen("pop2_num.val=24"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            break;

        default:
            break;
        }
    }





    if (*cmd == 0x18)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x18");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x18 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {

        case 0x0F01:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=3", strlen("pop2_num.val=3"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            break;
        case 0x1002:

            usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "printing.t1.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_data : g_in_printing_data_st.extruder_FahData);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "printing.t2.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater_data : g_in_printing_data_st.heater_FahData);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "printing.t3.txt=\"%d\"", g_in_printing_data_st.max_velocity);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "printing.t4.txt=\"%d\"", g_in_printing_data_st.speed);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "printing.t0.txt=\"%d\"", g_in_printing_data_st.schedule);
            // utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            // usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "printing.num1.pic=%d", g_in_printing_data_st.schedule / 10 + 300);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "printing.num2.pic=%d", (g_in_printing_data_st.schedule % 10 + 300));
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "printing.j0.val=%d", g_in_printing_data_st.schedule);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);

            if (G_Picsates == 1)
            {
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "vis exp0,1");
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);
            }

            pthread_mutex_unlock(&g_uart_screen_lock);

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;
        case 0x1003:
            clean_plr_data();

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":64577,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_CANCEL\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            if (G_AMSstate == 1)
            {
                G_print_cancel_states = 1;
                G_print_cancel = 0; // 取消时间
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                g_printer_status_readfd = 1;
            }
            else
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);

                sleep(3);

                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                g_printer_status_readfd = 1;
                sleep(1);
                clean_plr_data();
            }

            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\": null,\"fan\": null,\"toolhead\": null}}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            websocket_pthread_client_send(g_moonraker_subscribe_printer_info);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;
        case 0x1006:
            if (G_popupdata.id == 1002)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                g_printer_status_readfd = 1;
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
                // websocket_pthread_client_send(lo_uart_send_buffer);
                websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
            }

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x1201:
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":62577,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_PAUSE\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "b2.pic=102", strlen("b2.pic=102"), 0, TRUE);
            // // G_Suspend = 1;
            // pthread_mutex_unlock(&g_uart_screen_lock);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            G_print_pause_states = 1;
            G_print_pause = 10;

            if (G_AMSstate == 1)
            {
                G_print_pause = 0; // 暂停时间
            }

            break;

        case 0x1202:
            // G_Suspend = 0;
            // G_Resume = 1;
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":62580,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        case 0x1501:
            // memset(lo_uart_send_buffer, 0, 256);
            // strcat(lo_uart_send_buffer, "{\"id\":85322,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=LED VALUE=1\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);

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

            break;

        case 0x1502:
            // memset(lo_uart_send_buffer, 0, 256);
            // strcat(lo_uart_send_buffer, "{\"id\":85392,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=LED VALUE=0\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);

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

            break;

        case 0x1503:

            pthread_mutex_lock(&g_uart_screen_lock);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "standby.n0.pic=%d", (g_in_printing_data_st.schedule / 10) + 172);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "standby.n1.pic=%d", (g_in_printing_data_st.schedule % 10) + 172);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page standby", strlen("page standby"), 0, TRUE);
            usleep(10);

            if (G_Picsates == 1)
            {
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "vis exp0,1");
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);
            }

            pthread_mutex_unlock(&g_uart_screen_lock);

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        default:
            break;
        }
    }





    if (*cmd == 0x19)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x19");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x19 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0601:

            if (G_First_print == 1)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "F.x=0", strlen("F.x=0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "f_p.x=84", strlen("f_p.x=84"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "f_t.x=305", strlen("f_t.x=305"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "f_b.x=270", strlen("f_b.x=270"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
            usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            g_printer_status_readfd = 1;

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;
        default:
            break;
        }
    }





    if (*cmd == 0x1A)
    {   
        PRZ_LOG_PINK("=====UART RX DATA: 0x1A");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x1A %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0101:
            G_headmovedata = 0; // 0表示0.1
            // printf("G_headmovedata:%d\n", G_headmovedata);
            break;
        case 0x0201:
            G_headmovedata = 1;
            // printf("G_headmovedata:%d\n", G_headmovedata);

            break;
        case 0x0301:
            G_headmovedata = 10;
            // printf("G_headmovedata:%d\n", G_headmovedata);

            break;
        case 0x1601:
            G_headmovedata = 50;
            // printf("G_headmovedata:%d\n", G_headmovedata);

            break;

        case 0x0901:
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":87295,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_GCODE_VARIABLE MACRO=PRZ_PRINTING_START VARIABLE=printing_start VALUE=0\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            memset(lo_uart_send_buffer, 0, 256);
            // strcat(lo_uart_send_buffer, "{\"id\":26221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G90\\n    G28 Y0\\n    G1 Y10 F1200\\n    G4 P2000\\n    G28 X0\\n    G1 X10 F1200\"}}");
            strcat(lo_uart_send_buffer, "{\"id\":26221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        case 0x0A01:

            memset(lo_uart_send_buffer, 0, 256);
            if (G_headmovedata == 0)
            {
                sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 y0.1 F6000\\n      G90\"}}");
            }
            else
            {
                sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 y%d F6000\\n      G90\"}}", G_headmovedata);
            }

            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        case 0x0B01:

            memset(lo_uart_send_buffer, 0, 256);
            if (G_headmovedata == 0)
            {
                sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 x-0.1 F6000\\n      G90\"}}");
            }
            else
            {
                sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 x-%d F6000\\n      G90\"}}", G_headmovedata);
            }
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        case 0x0C01:
            memset(lo_uart_send_buffer, 0, 256);
            if (G_headmovedata == 0)
            {
                sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 x0.1 F6000\\n      G90\"}}");
            }
            else
            {
                sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 x%d F6000\\n      G90\"}}", G_headmovedata);
            }
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        case 0x1201:

            memset(lo_uart_send_buffer, 0, 256);
            if (G_headmovedata == 0)
            {
                sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 y-0.1 F6000\\n      G90\"}}");
            }
            else
            {
                sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 y-%d F6000\\n      G90\"}}", G_headmovedata);
            }
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        case 0x0E01:

            memset(lo_uart_send_buffer, 0, 256);
            if (G_headmovedata == 0)
            {
                sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 z0.1 F600\\n      G90\"}}");
            }
            else
            {
                sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 z%d F600\\n      G90\"}}", G_headmovedata);
            }
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        case 0x0F01:
            if (g_stepper_enable_st.x == 0 || g_stepper_enable_st.y == 0)
            {
                memset(lo_uart_send_buffer, 0, 256);
                // strcat(lo_uart_send_buffer, "{\"id\":26221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G90\\n    G28 Y0\\n    G1 Y10 F1200\\n    G4 P2000\\n    G28 X0\\n    G1 X10 F1200\"}}");
                strcat(lo_uart_send_buffer, "{\"id\":26221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                // usleep(10);
                // memset(lo_uart_send_buffer, 0, 256);
                // strcat(lo_uart_send_buffer, "{\"id\":54119,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28 Z\"}}");
                // websocket_pthread_client_send(lo_uart_send_buffer);
            }
            else
            {
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "{\"id\":26221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PGZ\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
            }

            break;

        case 0x1001:

            memset(lo_uart_send_buffer, 0, 256);
            if (G_headmovedata == 0)
            {
                sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 z-0.1 F600\\n      G90\"}}");
            }
            else
            {
                sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 z-%d F600\\n      G90\"}}", G_headmovedata);
            }
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        // case 0xA301:

        //     g_in_printing_data_st.out++;
        //     if (g_in_printing_data_st.out > 3)
        //     {
        //         memset(lo_uart_send_buffer, 0, 256);
        //         sprintf(lo_uart_send_buffer, "{\"id\":82875,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
        //         websocket_pthread_client_send(lo_uart_send_buffer);
        //         g_in_printing_data_st.out = 0;
        //     }

        //     break;
        case 0x1F01:

            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            // pthread_mutex_unlock(&g_uart_screen_lock);

            // g_printer_status_readfd = 2;
            // sleep(1);

            // memset(lo_uart_send_buffer, 0, 256);
            // strcat(lo_uart_send_buffer, "{\"id\":25221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M112\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":25221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            // printf("M112\n");
            // g_klipper_abnormal_state_code = -2;

            break;

        default:
            break;
        }
    }





    if (*cmd == 0x1B)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x1B");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x1B %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0101:
            break;

        case 0x0501:
            printf("g_in_printing_data_st.total_ram :%lf   %lf\n", g_in_printing_data_st.total_ram, g_in_printing_data_st.used_ram);
            if ((g_in_printing_data_st.total_ram - g_in_printing_data_st.used_ram) > 0.1)
            {
                // system("rm /home/mks/printer_data/config/printer-20*_*.cfg");
                // usleep(5000);

                G_calibration = 4;

                pthread_mutex_lock(&g_uart_screen_lock);

                utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "auto_num.val=1", strlen("auto_num.val=1"), 0, TRUE);
                // utils_uart_send_string(g_uart_screen_fd, "auto.p0.pic=21", strlen("auto.p0.pic=21"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis t0,1", strlen("vis t0,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "tm0.en=1", strlen("tm0.en=1"), 0, TRUE);
                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "auto.t0.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_data : (int)(g_in_printing_data_st.extruder_data * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "auto.t1.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater_data : (int)(g_in_printing_data_st.heater_data * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "{\"id\":34129,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                sleep(3);
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "{\"id\":54229,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G29\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);

                g_printer_status_readfd = 9;

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=17", strlen("pop_num.val=17"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;
        case 0x0601:
            printf("g_in_printing_data_st.total_ram :%lf   %lf\n", g_in_printing_data_st.total_ram, g_in_printing_data_st.used_ram);
            if ((g_in_printing_data_st.total_ram - g_in_printing_data_st.used_ram) > 0.1)
            {

#if MAIN_VERSION == MKS_VERSION
                cfg_archive_snapshot("pre-clean");
                system("rm /home/mks/printer_data/config/printer-20*_*.cfg");
#else
                cfg_archive_snapshot("pre-clean");
                system("rm /home/prz/printer_data/config/printer-20*_*.cfg");
#endif

                usleep(5000);

                G_calibration = 2;

                pthread_mutex_lock(&g_uart_screen_lock);

                // utils_uart_send_string(g_uart_screen_fd, "auto.work.pic=19", strlen("auto.work.pic=19"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "auto.p0.pic=182", strlen("auto.p0.pic=182"), 0, TRUE);
                // usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "auto_num.val=5", strlen("auto_num.val=5"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pro_all.val=0", strlen("pro_all.val=0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "work.x=235", strlen("work.x=235"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis work,1", strlen("vis work,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis gm0,1", strlen("vis gm0,1"), 0, TRUE);

                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "{\"id\":54229,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G40\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);

                g_printer_status_readfd = 9;

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=17", strlen("pop_num.val=17"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;
        case 0x0701:
            printf("ram :%lf   %lf\n", g_in_printing_data_st.total_ram, g_in_printing_data_st.used_ram);
            if ((g_in_printing_data_st.total_ram - g_in_printing_data_st.used_ram) > 0.1)
            {

#if MAIN_VERSION == MKS_VERSION
                cfg_archive_snapshot("pre-clean");
                system("rm /home/mks/printer_data/config/printer-20*_*.cfg");
#else
                cfg_archive_snapshot("pre-clean");
                system("rm /home/prz/printer_data/config/printer-20*_*.cfg");
#endif

                usleep(5000);

                G_calibration = 3;

                pthread_mutex_lock(&g_uart_screen_lock);
                // utils_uart_send_string(g_uart_screen_fd, "auto.work.pic=18", strlen("auto.work.pic=18"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "auto.p0.pic=182", strlen("auto.p0.pic=182"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "work.x=248", strlen("work.x=248"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis work,1", strlen("vis work,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis gm0,1", strlen("vis gm0,1"), 0, TRUE);
                utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "auto_num.val=3", strlen("auto_num.val=3"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pro_all.val=0", strlen("pro_all.val=0"), 0, TRUE);

                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "{\"id\":54229,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M303\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);

                g_printer_status_readfd = 9;

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=17", strlen("pop_num.val=17"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;
        case 0x0801:
            // system("rm /home/mks/printer_data/config/printer-20*_*.cfg");
            // usleep(5000);

            G_calibration = 1;

            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "work.x=301", strlen("work.x=301"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "auto.work.pic=20", strlen("auto.work.pic=20"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "auto.p0.pic=182", strlen("auto.p0.pic=182"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis work,1", strlen("vis work,1"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis gm0,1", strlen("vis gm0,1"), 0, TRUE);

            g_printer_status_readfd = 9;

            // pthread_mutex_unlock(&g_uart_screen_lock);

            break;

        case 0x0901:
            printf("g_in_printing_data_st.total_ram :%lf   %lf\n", g_in_printing_data_st.total_ram, g_in_printing_data_st.used_ram);
            if ((g_in_printing_data_st.total_ram - g_in_printing_data_st.used_ram) > 0.1)
            {

#if MAIN_VERSION == MKS_VERSION
                cfg_archive_snapshot("pre-clean");
                system("rm /home/mks/printer_data/config/printer-20*_*.cfg");
#else
                cfg_archive_snapshot("pre-clean");
                system("rm /home/prz/printer_data/config/printer-20*_*.cfg");
#endif

                usleep(5000);

                G_calibration = 5;

                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "auto_num.val=4", strlen("auto_num.val=4"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pro_all.val=0", strlen("pro_all.val=0"), 0, TRUE);
                // utils_uart_send_string(g_uart_screen_fd, "auto.work.pic=384", strlen("auto.work.pic=384"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "auto.p0.pic=182", strlen("auto.p0.pic=182"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "work.x=190", strlen("work.x=190"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis work,1", strlen("vis work,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis gm0,1", strlen("vis gm0,1"), 0, TRUE);

                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "{\"id\":54259,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M304\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);

                g_printer_status_readfd = 9;

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=17", strlen("pop_num.val=17"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            break;

        case 0x1F03:
            // G_check_print = 5;
            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "c_cail.c_cail_num.val=1", strlen("c_cail.c_cail_num.val=1"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "c_cail.setorfirst.val=1", strlen("c_cail.setorfirst.val=1"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "page c_cail", strlen("page c_cail"), 0, TRUE);
            // pthread_mutex_unlock(&g_uart_screen_lock);

            G_check_print = 5;
            G_Discharge_box_position = 124;
            if (G_printer_position_z < 50)
            {
                run_a_gcode("G91");
                run_a_gcode("G1 Z10");
                run_a_gcode("G90");
                usleep(500);
            }
            run_a_gcode("G28 Y");
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "c_cail.c_cail_num.val=1", strlen("c_cail.c_cail_num.val=1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "c_cail.setorfirst.val=1", strlen("c_cail.setorfirst.val=1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page c_cail", strlen("page c_cail"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);
            run_a_gcode("G90");
            sleep(1);
            run_a_gcode("G1 X149 Y290 F4000");
            sleep(1);
            run_a_gcode("G1 X149 Y321 F4000");
            sleep(1);
            run_a_gcode("G1 X124 Y321 F4000");
            sleep(1);

            break;

        case 0x1F01:
            if (utils_get_amssater() != 1)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "cutt_cail.ams_num_cail.val=0", strlen("cutt_cail.ams_num_cail.val=0"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "cutt_cail.ams_num_cail.val=1", strlen("cutt_cail.ams_num_cail.val=1"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            usleep(10);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "cutt_cail.cutt_cail_num.val=1", strlen("cutt_cail.cutt_cail_num.val=1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page cutt_cail", strlen("page cutt_cail"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;

        case 0x1F02:

            if (utils_get_amssater() != 1)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "cutt_arco.cutt_arco_num.val=1", strlen("cutt_arco.cutt_arco_num.val=1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "page cutt_arco", strlen("page cutt_arco"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":54819,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);

                G_calibration = 6;

                if (G_printer_position_z < 50)
                {
                    run_a_gcode("G91");
                    run_a_gcode("G1 Z10");
                    run_a_gcode("G90");
                    usleep(500);
                }

                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page cutt_checking", strlen("page cutt_checking"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "cutt_pro.val=1", strlen("cutt_pro.val=1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "check_num.val=1", strlen("check_num.val=1"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);

                sleep(2);

                if (G_AmsData.A1 == 1)
                {
                    run_a_gcode("p11 t1");
                }
                else if (G_AmsData.A2 == 1)
                {
                    run_a_gcode("p11 t2");
                }
                else if (G_AmsData.A3 == 1)
                {
                    run_a_gcode("p11 t3");
                }
                else if (G_AmsData.A4 == 1)
                {
                    run_a_gcode("p11 t4");
                }
                else
                {
                    sleep(2);
                    G_calibration = 0;
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=24", strlen("popup1.pop_num.val=24"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
            }

            break;

        case 0x1F04:

            G_HE_sensor = 1;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "vis www,1", strlen("vis www,1"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            sleep(1);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":43245,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_ADC\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;

        default:
            break;
        }
    }




    //lancaigang260409: =============== 命令0x1C: 进入固件版本详细页时, 主动刷新版本号; ===============;
    if (*cmd == 0x1C){
        PRZ_LOG_PINK("=====UART RX DATA: 0x1C");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x1C %04X", lo_cmd_addres);
        uint8_t frameData_payload_dataJSON[512] = {0};
        switch (lo_cmd_addres){
        case 0x0201:
            //lcg260409: 进入固件版本详细页时, 主动刷新版本号;
            main_version();
            utis_pusbams_state();
            break;
        case 0x1701:
            break;
        default:
            break;
        }
    }






    if (*cmd == 0x1E)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x1E");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x1E %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0801:
            G_set_temp = 0;
            pthread_mutex_lock(&g_uart_screen_lock);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "settem.t0.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder : (int)(g_in_printing_data_st.extruder * 1.8 + 32));
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);

            utils_uart_send_string(g_uart_screen_fd, "page settem", strlen("page settem"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "settem.pic=142", strlen("settem.pic=142"), 0, TRUE);

            pthread_mutex_unlock(&g_uart_screen_lock);

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x0901:
            G_set_temp = 0;
            pthread_mutex_lock(&g_uart_screen_lock);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "settem.t0.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater : (int)(g_in_printing_data_st.heater * 1.8 + 32));
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);

            utils_uart_send_string(g_uart_screen_fd, "page settem", strlen("page settem"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "settem.pic=141", strlen("settem.pic=141"), 0, TRUE);

            pthread_mutex_unlock(&g_uart_screen_lock);

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x0B01:
            if (g_printer_status_readfd == 3)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page print_tool", strlen("page print_tool"), 0, TRUE);

                // if (G_Picsates == 1)
                // {
                //     memset(lo_uart_send_buffer, 0, 256);
                //     strcat(lo_uart_send_buffer, "vis exp0,1");
                //     utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                //     usleep(10);
                // }

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page tool", strlen("page tool"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        default:
            break;
        }
    }





    if (*cmd == 0x1F)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x1F");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x1F %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {

        case 0x0400:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);
            if (G_Picsates == 1)
            {
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "vis exp0,1");
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);
            }
            usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "printing.b2.pic=102", strlen("printing.b2.pic=102"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x0701:

            // if (g_in_printing_data_st.speed == 0)
            // {
            //     pthread_mutex_lock(&g_uart_screen_lock);

            //     utils_uart_send_string(g_uart_screen_fd, "setsp.p0.pic=145", strlen("setsp.p0.pic=145"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "setsp.b0.pic=70", strlen("setsp.b0.pic=70"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "setsp.b0.pic2=70", strlen("setsp.b0.pic2=70"), 0, TRUE);

            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "page setsp", strlen("page setsp"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis b1,0", strlen("vis b1,0"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis b2,0", strlen("vis b2,0"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis sp,0", strlen("vis sp,0"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis spdata,0", strlen("vis spdata,0"), 0, TRUE);

            //     pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            // else
            // {
            //     pthread_mutex_lock(&g_uart_screen_lock);

            //     utils_uart_send_string(g_uart_screen_fd, "setsp.p0.pic=146", strlen("setsp.p0.pic=146"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "setsp.b0.pic=69", strlen("setsp.b0.pic=69"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "setsp.b0.pic2=69", strlen("setsp.b0.pic2=69"), 0, TRUE);
            //     usleep(10);
            //     memset(lo_uart_send_buffer, 0, 256);
            //     sprintf(lo_uart_send_buffer, "setsp.sp.val=%d", g_in_printing_data_st.speed);
            //     utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            //     usleep(10);
            //     memset(lo_uart_send_buffer, 0, 256);
            //     sprintf(lo_uart_send_buffer, "setsp.spdata.txt=\"%d%%\"", g_in_printing_data_st.speed);
            //     utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            //     // usleep(10);
            //     // memset(lo_uart_send_buffer, 0, 256);
            //     // sprintf(lo_uart_send_buffer, "setsp.spdata.x=%d", (g_in_printing_data_st.speed * 4) + 170);
            //     // utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

            //     usleep(10);

            //     utils_uart_send_string(g_uart_screen_fd, "page setsp", strlen("page setsp"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis b1,1", strlen("vis b1,1"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis b2,1", strlen("vis b2,1"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis sp,1", strlen("vis sp,1"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis spdata,1", strlen("vis spdata,1"), 0, TRUE);

            //     pthread_mutex_unlock(&g_uart_screen_lock);
            // }

            // pthread_mutex_lock(&g_uart_screen_lock);

            // utils_uart_send_string(g_uart_screen_fd, "page setsp", strlen("page setsp"), 0, TRUE);
            // usleep(10);

            // pthread_mutex_unlock(&g_uart_screen_lock);

            break;

        case 0x0801:
            if (g_printer_status_readfd == 3)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);

                if (G_Picsates == 1)
                {
                    memset(lo_uart_send_buffer, 0, 256);
                    strcat(lo_uart_send_buffer, "vis exp0,1");
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                    usleep(10);
                }

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page tool", strlen("page tool"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x0A00:

            // b0.pic=185
            // b1.pic=184
            // b2.pic=184

            if (g_in_printing_data_st.max_velocity <= 50 && g_in_printing_data_st.max_velocity > 0)
            {
                pthread_mutex_lock(&g_uart_screen_lock);

                utils_uart_send_string(g_uart_screen_fd, "page setsd", strlen("page setsd"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "sp_pic.x=184", strlen("sp_pic.x=184"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            if ((g_in_printing_data_st.max_velocity > 50 && g_in_printing_data_st.max_velocity <= 80))
            {
                pthread_mutex_lock(&g_uart_screen_lock);

                utils_uart_send_string(g_uart_screen_fd, "page setsd", strlen("page setsd"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "sp_pic.x=302", strlen("sp_pic.x=302"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            if ((g_in_printing_data_st.max_velocity > 80 && g_in_printing_data_st.max_velocity <= 100) || g_in_printing_data_st.max_velocity == 0)
            {
                pthread_mutex_lock(&g_uart_screen_lock);

                utils_uart_send_string(g_uart_screen_fd, "page setsd", strlen("page setsd"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "sp_pic.x=418", strlen("sp_pic.x=418"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            if ((g_in_printing_data_st.max_velocity > 100 && g_in_printing_data_st.max_velocity <= 120))
            {
                pthread_mutex_lock(&g_uart_screen_lock);

                utils_uart_send_string(g_uart_screen_fd, "page setsd", strlen("page setsd"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "sp_pic.x=537", strlen("sp_pic.x=537"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            if (g_in_printing_data_st.max_velocity > 120)
            {
                pthread_mutex_lock(&g_uart_screen_lock);

                utils_uart_send_string(g_uart_screen_fd, "page setsd", strlen("page setsd"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "sp_pic.x=654", strlen("sp_pic.x=654"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        default:
            break;
        }
    }





    if (*cmd == 0x20)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x20");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x20 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0xAA01:
            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            for (lo_i = 0; lo_i < 16; lo_i++)
            {
                data[lo_i] = *cmd;
                cmd++;
            }

            // printf("data : %d\n", atoi(data));

            // if (atoi(data) > 110)
            if ((atoi(data) > 110 && G_tempunit == 0) || (atoi(data) > 230 && G_tempunit == 1))
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=6", strlen("popup1.pop_num.val=6"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {

                g_in_printing_data_st.heater = atoi(data);

                if (G_tempunit == 0)
                {
                    memset(lo_uart_send_buffer, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(lo_uart_send_buffer, "{\"id\":92881,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=%d\"}}", g_in_printing_data_st.heater);
                    websocket_pthread_client_send(lo_uart_send_buffer);
                }
                else
                {
                    memset(lo_uart_send_buffer, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(lo_uart_send_buffer, "{\"id\":92881,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=%d\"}}", (g_in_printing_data_st.heater - 32) * 5 / 9);
                    websocket_pthread_client_send(lo_uart_send_buffer);

                    g_in_printing_data_st.heater = (g_in_printing_data_st.heater - 32) * 5 / 9;
                }

                if (G_set_temp == 0)
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_uart_send_buffer, 0, 256);
                    sprintf(lo_uart_send_buffer, "temperature.he.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater : (int)(g_in_printing_data_st.heater * 1.8 + 32));
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "page temperature", strlen("page temperature"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                else
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
            }
            break;

        case 0xAA02:
            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            for (lo_i = 0; lo_i < 16; lo_i++)
            {
                data[lo_i] = *cmd;
                cmd++;
            }

            // printf("data : %d\n", atoi(data));

            // if (atoi(data) > 300)
            if ((atoi(data) > 300 && G_tempunit == 0) || (atoi(data) > 572 && G_tempunit == 1))
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=7", strlen("popup1.pop_num.val=7"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {

                g_in_printing_data_st.extruder = atoi(data);

                if (G_tempunit == 0)
                {
                    memset(lo_uart_send_buffer, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(lo_uart_send_buffer, "{\"id\":53209,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\"}}", g_in_printing_data_st.extruder);
                    websocket_pthread_client_send(lo_uart_send_buffer);
                }
                else
                {
                    memset(lo_uart_send_buffer, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(lo_uart_send_buffer, "{\"id\":53209,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\"}}", (g_in_printing_data_st.extruder - 32) * 5 / 9);
                    websocket_pthread_client_send(lo_uart_send_buffer);

                    g_in_printing_data_st.extruder = (g_in_printing_data_st.extruder - 32) * 5 / 9;
                }

                if (G_set_temp == 0)
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    memset(lo_uart_send_buffer, 0, 256);
                    sprintf(lo_uart_send_buffer, "temperature.no.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder : (int)(g_in_printing_data_st.extruder * 1.8 + 32));
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "page temperature", strlen("page temperature"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                else
                {
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
            }
            break;

        case 0x1200:
            if (G_set_temp == 0)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "temperature.he.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater : (int)(g_in_printing_data_st.heater * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "page temperature", strlen("page temperature"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        default:
            break;
        }
    }





    if (*cmd == 0x21)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x21");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x21 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0101:

            if (g_printer_status_readfd == 3)
            {
                pthread_mutex_lock(&g_uart_screen_lock);

                utils_uart_send_string(g_uart_screen_fd, "page print_tool", strlen("page print_tool"), 0, TRUE);
                usleep(10);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {
                // if (g_printer_status_readfd == 1)
                // {
                pthread_mutex_lock(&g_uart_screen_lock);

                utils_uart_send_string(g_uart_screen_fd, "page tool", strlen("page tool"), 0, TRUE);
                usleep(10);

                pthread_mutex_unlock(&g_uart_screen_lock);
                // }
            }
            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;
            
        case 0x0500:

            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            g_in_printing_data_st.assist_speed = *cmd;

            printf("g_in_printing_data_st.assist_speed : %d\n", g_in_printing_data_st.assist_speed);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":31831,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=fan_assist VALUE=%.0f\"}}", (g_in_printing_data_st.assist_speed * 2.55) + 0.5);
            // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
            websocket_pthread_client_send(lo_uart_send_buffer);

            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "setsp.sp1.val=%d", g_in_printing_data_st.assist_speed);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

            pthread_mutex_unlock(&g_uart_screen_lock);

            break;

        case 0x0400:

            if (g_in_printing_data_st.assist_speed > 0)
            {
                if (g_in_printing_data_st.assist_speed > 0 && g_in_printing_data_st.assist_speed <= 10)
                {
                    g_in_printing_data_st.assist_speed = 0;
                }

                if (g_in_printing_data_st.assist_speed > 10)
                {
                    g_in_printing_data_st.assist_speed = g_in_printing_data_st.assist_speed - 10;
                }

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":31842,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=fan_assist VALUE=%.0f\"}}", (g_in_printing_data_st.assist_speed * 2.55) + 0.5);
                // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
                websocket_pthread_client_send(lo_uart_send_buffer);

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "setsp.sp1.val=%d", g_in_printing_data_st.assist_speed);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "setsp.spdata1.txt=\"%d%%\"", g_in_printing_data_st.assist_speed);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;

        case 0x0600:

            if (g_in_printing_data_st.assist_speed < 100)
            {
                if (g_in_printing_data_st.assist_speed >= 90 && g_in_printing_data_st.assist_speed < 100)
                {
                    g_in_printing_data_st.assist_speed = 100;
                }

                if (g_in_printing_data_st.assist_speed < 90)
                {
                    g_in_printing_data_st.assist_speed = g_in_printing_data_st.assist_speed + 10;
                }

                memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "{\"id\":31844,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=fan_assist VALUE=%.0f\"}}", (int)((g_in_printing_data_st.assist_speed * 2.55) + 0.5)); // lancaigang260324:
                sprintf(lo_uart_send_buffer, "{\"id\":31844,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_PIN PIN=fan_assist VALUE=%d\"}}", (int)((g_in_printing_data_st.assist_speed * 2.55) + 0.5)); // lancaigang260324:
                // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
                websocket_pthread_client_send(lo_uart_send_buffer);

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "setsp.sp1.val=%d", g_in_printing_data_st.assist_speed);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "setsp.spdata1.txt=\"%d%%\"", g_in_printing_data_st.assist_speed);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;

        case 0x0800:

            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            g_in_printing_data_st.speed = *cmd;

            printf("g_in_printing_data_st.speed : %d\n", g_in_printing_data_st.speed);

            memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":31840,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S%.0f\"}}", (int)((g_in_printing_data_st.speed * 2.55) + 0.5)); // lancaigang260324:
            sprintf(lo_uart_send_buffer, "{\"id\":31840,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S%d\"}}", (int)((g_in_printing_data_st.speed * 2.55) + 0.5)); // lancaigang260324:
            // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
            websocket_pthread_client_send(lo_uart_send_buffer);

            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "setsp.sp.val=%d", g_in_printing_data_st.speed);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            // usleep(10);
            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "speed.fan.txt=\"%d\"", g_in_printing_data_st.speed);
            // utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            break;

        case 0x0900:

            if (g_in_printing_data_st.speed > 0)
            {
                if (g_in_printing_data_st.speed > 0 && g_in_printing_data_st.speed <= 10)
                {
                    g_in_printing_data_st.speed = 0;
                }

                if (g_in_printing_data_st.speed > 10)
                {
                    g_in_printing_data_st.speed = g_in_printing_data_st.speed - 10;
                }

                memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "{\"id\":31840,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S%.0f\"}}", (int)((g_in_printing_data_st.speed * 2.55) + 0.5)); // lancaigang260324:
                sprintf(lo_uart_send_buffer, "{\"id\":31840,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S%d\"}}", (int)((g_in_printing_data_st.speed * 2.55) + 0.5)); // lancaigang260324:
                // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
                websocket_pthread_client_send(lo_uart_send_buffer);

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "setsp.sp.val=%d", g_in_printing_data_st.speed);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "setsp.spdata.txt=\"%d%%\"", g_in_printing_data_st.speed);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                // usleep(10);
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "speed.fan.txt=\"%d\"", g_in_printing_data_st.speed);
                // utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                // usleep(10);
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "setsp.spdata.x=%d", ( g_in_printing_data_st.speed * 4) + 170);
                // utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;

        case 0x0A00:

            if (g_in_printing_data_st.speed < 100)
            {
                if (g_in_printing_data_st.speed >= 90 && g_in_printing_data_st.speed < 100)
                {
                    g_in_printing_data_st.speed = 100;
                }

                if (g_in_printing_data_st.speed < 90)
                {
                    g_in_printing_data_st.speed = g_in_printing_data_st.speed + 10;
                }

                memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "{\"id\":31840,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S%.0f\"}}", (int)((g_in_printing_data_st.speed * 2.55) + 0.5)); // lancaigang260324:
                sprintf(lo_uart_send_buffer, "{\"id\":31840,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M106 S%d\"}}", (int)((g_in_printing_data_st.speed * 2.55) + 0.5)); // lancaigang260324:
                // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
                websocket_pthread_client_send(lo_uart_send_buffer);

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "setsp.sp.val=%d", g_in_printing_data_st.speed);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "setsp.spdata.txt=\"%d%%\"", g_in_printing_data_st.speed);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                // usleep(10);
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "speed.fan.txt=\"%d\"", g_in_printing_data_st.speed);
                // utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                // usleep(10);
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "setsp.spdata.x=%d", ( g_in_printing_data_st.speed * 4) + 170);
                // utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;

        case 0x1901:

            pthread_mutex_lock(&g_uart_screen_lock);

            usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "Chamber_fan.CFAN_NUM.val=%d", G_chamber_fan_data.type);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page Chamber_fan", strlen("page Chamber_fan"), 0, TRUE);

            pthread_mutex_unlock(&g_uart_screen_lock);
            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        default:
            break;
        }
    }





    if (*cmd == 0x22)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x22");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x22 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x1201:
            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            for (lo_i = 0; lo_i < 16; lo_i++)
            {
                data[lo_i] = *cmd;
                cmd++;
            }

            // printf("data : %d\n", atoi(data));

            if ((atoi(data) > 300 && G_tempunit == 0) || (atoi(data) > 572 && G_tempunit == 1))
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=8", strlen("popup1.pop_num.val=8"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {

                g_in_printing_data_st.extruder = atoi(data);

                if (G_tempunit == 0)
                {
                    memset(lo_uart_send_buffer, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(lo_uart_send_buffer, "{\"id\":53209,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\"}}", g_in_printing_data_st.extruder);
                    websocket_pthread_client_send(lo_uart_send_buffer);
                }
                else
                {
                    memset(lo_uart_send_buffer, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(lo_uart_send_buffer, "{\"id\":53209,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\"}}", (g_in_printing_data_st.extruder - 32) * 5 / 9);
                    websocket_pthread_client_send(lo_uart_send_buffer);

                    g_in_printing_data_st.extruder = (g_in_printing_data_st.extruder - 32) * 5 / 9;
                }

                pthread_mutex_lock(&g_uart_screen_lock);

                utils_uart_send_string(g_uart_screen_fd, "page extruder", strlen("page extruder"), 0, TRUE);
                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "extruder.bex.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder : (int)(g_in_printing_data_st.extruder * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x1202:
            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            for (lo_i = 0; lo_i < 16; lo_i++)
            {
                data[lo_i] = *cmd;
                cmd++;
            }

            // printf("data : %d\n", atoi(data));

            if ((atoi(data) > 300 && G_tempunit == 0) || (atoi(data) > 572 && G_tempunit == 1))
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=8", strlen("popup1.pop_num.val=8"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {

                g_in_printing_data_st.extruder = atoi(data);

                if (G_tempunit == 0)
                {
                    memset(lo_uart_send_buffer, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(lo_uart_send_buffer, "{\"id\":53209,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\"}}", g_in_printing_data_st.extruder);
                    websocket_pthread_client_send(lo_uart_send_buffer);
                }
                else
                {
                    memset(lo_uart_send_buffer, 0, 256);
                    //{"id":53209,"method":"printer.gcode.script","jsonrpc":"2.0","params":{"script":"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=210"}}
                    sprintf(lo_uart_send_buffer, "{\"id\":53209,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\"}}", (g_in_printing_data_st.extruder - 32) * 5 / 9);
                    websocket_pthread_client_send(lo_uart_send_buffer);

                    g_in_printing_data_st.extruder = (g_in_printing_data_st.extruder - 32) * 5 / 9;
                }

                if (G_extern_return == 2)
                {

                    pthread_mutex_lock(&g_uart_screen_lock);

                    // utils_uart_send_string(g_uart_screen_fd, "page filament", strlen("page filament"), 0, TRUE);
                    usleep(10);
                    memset(lo_uart_send_buffer, 0, 256);
                    sprintf(lo_uart_send_buffer, "filament.bex.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder : (int)(g_in_printing_data_st.extruder * 1.8 + 32));
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                else
                {
                    pthread_mutex_lock(&g_uart_screen_lock);

                    utils_uart_send_string(g_uart_screen_fd, "page monochrome", strlen("page monochrome"), 0, TRUE);
                    usleep(10);
                    memset(lo_uart_send_buffer, 0, 256);
                    sprintf(lo_uart_send_buffer, "monochrome.bex.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder : (int)(g_in_printing_data_st.extruder * 1.8 + 32));
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
            }
            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x0401:

            // memset(lo_uart_send_buffer, 0, 256);

            // sprintf(lo_uart_send_buffer, "{\"id\":51164,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E-10 F300\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);

            sprintf(lo_uart_send_buffer, "{\"id\":49805,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p1 i-30\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;
        case 0x0501:

            // memset(lo_uart_send_buffer, 0, 256);

            // sprintf(lo_uart_send_buffer, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E10 F300\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);

            sprintf(lo_uart_send_buffer, "{\"id\":49805,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p1 i30\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;
        case 0x0101:

            // memset(lo_uart_send_buffer, 0, 256);

            // sprintf(lo_uart_send_buffer, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E10 F300\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);

            sprintf(lo_uart_send_buffer, "{\"id\":49805,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p1 i0\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;
        case 0x0201:

            // memset(lo_uart_send_buffer, 0, 256);

            // sprintf(lo_uart_send_buffer, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E10 F300\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);

            sprintf(lo_uart_send_buffer, "{\"id\":49805,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p1 i0\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        default:
            break;
        }
    }





    if (*cmd == 0x23)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x23");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x23 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0301:
            if (G_localnameset.paga > 0)
            {
                G_localnameset.paga--;
                Usb_pthread_localSend("local");
            }

            break;
        case 0x0401:
            if (G_localnameset.paga < (G_localnameset.sum - 1) / 3)
            {
                G_localnameset.paga++;
                Usb_pthread_localSend("local");
            }
            break;
        case 0x0500:
            print_time_estimated_start(4);
            g_thumb_picture_send_flag = 1;
            uart_pthread_cmddata_send(USBPHREAD, 0X00, 0X04, 1);
            break;
        case 0x0600:
            print_time_estimated_start(5);
            g_thumb_picture_send_flag = 1;
            uart_pthread_cmddata_send(USBPHREAD, 0X00, 0X05, 1);
            break;
        case 0x0700:
            print_time_estimated_start(6);
            g_thumb_picture_send_flag = 1;
            uart_pthread_cmddata_send(USBPHREAD, 0X00, 0X06, 1);
            break;
        case 0x0707:
            // print_time_estimated_start(6);
            g_thumb_picture_send_flag = 1;
            uart_pthread_cmddata_send(USBPHREAD, 0X00, 0X10, 1);
            break;
        case 0x1700:
            g_filelist_type_choose = 2;

            g_file_choose_multi_local_file_st.sum = 0;
            memset(g_file_choose_multi_local_file_st.multi_fille_choosed, 0, 200);

            pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "choose.chpic.pic=244", strlen("choose.chpic.pic=244"), 0, TRUE);
            // usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "G_usb_local=1", strlen("G_usb_local=1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page choose", strlen("page choose"), 0, TRUE);

            pthread_mutex_unlock(&g_uart_screen_lock);

            Usb_pthread_localchooseSend("choose");

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x0F01:

            if (G_usbstates == 0)
            {

                pthread_mutex_lock(&g_uart_screen_lock);

                utils_uart_send_string(g_uart_screen_fd, "page usb", strlen("page usb"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis usbno,1", strlen("vis usbno,1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "usb.usbno.pic=151", strlen("usb.usbno.pic=151"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "usb.path.txt=\"\"", strlen("usb.path.txt=\"\""), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else
            {

                utils_usb_fddir(G_UsbPath);

                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page usb", strlen("page usb"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                G_usbnameset.paga = 0;
                Usb_pthread_usbSend("usb");
            }

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0xF300:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page history", strlen("page history"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            G_hisnameset.paga = 0;
            Usb_pthread_hisSend("history");

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        default:
            break;
        }
    }





    if (*cmd == 0x24)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x24");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x24 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0800:

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);

            if (G_Picsates == 1)
            {
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "vis exp0,1");
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);
            }

            pthread_mutex_unlock(&g_uart_screen_lock);

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;
        case 0x0901:
            g_in_printing_data_st.out++;
            if (g_in_printing_data_st.out > 3)
            {
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                g_printer_status_readfd = 1;
                g_in_printing_data_st.out = 0;
            }

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;
        default:
            break;
        }
    }





    if (*cmd == 0x25)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x25");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x25 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0201:
            break;
        default:
            break;
        }
    }






    if (*cmd == 0x26)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x26");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x26 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0101:

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":99884,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M220 S50\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            g_in_printing_data_st.max_velocity = 50;

            break;
        case 0x0201:

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":65385,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M220 S100\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            g_in_printing_data_st.max_velocity = 100;

            break;
        case 0x0301:

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":58969,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M220 S150\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            g_in_printing_data_st.max_velocity = 150;

            break;
        case 0x0400:

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page print_tool", strlen("page print_tool"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x0501:

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":61185,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M220 S80\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            g_in_printing_data_st.max_velocity = 80;

            break;
        case 0x0601:

            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":52963,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M220 S120\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            g_in_printing_data_st.max_velocity = 120;

            break;
        default:
            break;
        }
    }





    if (*cmd == 0x27)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x27");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x27 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0101:
            G_AmsData.choose = 1;

            break;

        case 0x0102:
            G_AmsData.choose = 2;

            break;

        case 0x0103:
            G_AmsData.choose = 3;

            break;

        case 0x0104:
            G_AmsData.choose = 4;

            break;

        case 0x0105:

            if (G_AmsData.adc_val == G_AmsData.choose)
            {
                G_AmsData.adc_val = 0;
                G_AmsData.adc = 0;
            }

            usleep(100);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B%d\"}}", G_AmsData.choose);
            websocket_pthread_client_send(lo_uart_send_buffer);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":43245,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        case 0x0106:

            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":41285,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P2 A6\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            // if(G_AmsData.adc==1)
            // {
            // run_a_gcode("P2 A1");
            // //}
            // sleep(3);

            if (G_AmsData.adc_val == G_AmsData.choose)
            {
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 J%d\"}}", G_AmsData.choose);
                websocket_pthread_client_send(lo_uart_send_buffer);

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n   G1 E40 F300\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
            }
            else
            {
                if (G_filamen_ams_first == 1 && G_AmsData.adc == 0)
                {
                    memset(lo_uart_send_buffer, 0, 256);
                    sprintf(lo_uart_send_buffer, "{\"id\":71271,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
                    websocket_pthread_client_send(lo_uart_send_buffer);
                    G_filamen_ams_first = 0;
                }

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 T%d\"}}", G_AmsData.choose);
                websocket_pthread_client_send(lo_uart_send_buffer);

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 J%d\"}}", G_AmsData.choose);
                websocket_pthread_client_send(lo_uart_send_buffer);

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":71221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_MANUAL_WAITING\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n   G1 E40 F300\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
            }
            G_AmsData.adc_val = G_AmsData.choose;
            G_AmsData.adc = 1;

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":43245,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        case 0x0107:

            // run_a_gcode("G28 Y");
            // usleep(500000);
            // run_a_gcode("G28 X");
            // usleep(500000);

            G_AmsData.adc = 0;
            G_AmsData.adc_val = 0;

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":41285,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P2 A2\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":43245,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p114\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        case 0x0801:
            G_AmsData.choose = 1;
            // if (G_AmsData.adc == 1)
            //{
            //  pthread_mutex_lock(&g_uart_screen_lock);
            //  utils_uart_send_string(g_uart_screen_fd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
            //  usleep(10);
            //  utils_uart_send_string(g_uart_screen_fd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);
            //  pthread_mutex_unlock(&g_uart_screen_lock);
            //}
            // else
            // {
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "EX.pic=241", strlen("EX.pic=241"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "EX.pic2=242", strlen("EX.pic2=242"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            // }

            break;
        case 0x0901:
            G_AmsData.choose = 2;
            // if (G_AmsData.adc == 1)
            // {
            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);
            // pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            // else
            // {
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "EX.pic=241", strlen("EX.pic=241"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "EX.pic2=242", strlen("EX.pic2=242"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            break;
        case 0x0A01:
            G_AmsData.choose = 3;
            // if (G_AmsData.adc == 1)
            // {
            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);
            // pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            // else
            // {
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "EX.pic=241", strlen("EX.pic=241"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "EX.pic2=242", strlen("EX.pic2=242"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            break;
        case 0x0B01:
            G_AmsData.choose = 4;
            // if (G_AmsData.adc == 1)
            // {
            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);
            // pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            // else
            // {
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "EX.pic=241", strlen("EX.pic=241"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "EX.pic2=242", strlen("EX.pic2=242"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            break;
        case 0xFD01:
            uart_pthread_cmddata_send(TIME, 0X00, 0X02, 0);
            break;
        case 0x1001:
            // uart_pthread_cmddata_send(TIME, 0X00, 0X02, 0);
            break;
        case 0x0E00:
            // if (G_AMSstate == 1)
            // {
            //     memset(lo_uart_send_buffer, 0, 256);
            //     sprintf(lo_uart_send_buffer, "{\"id\":44886,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 S0\"}}");
            //     websocket_pthread_client_send(lo_uart_send_buffer);
            // }
            G_AMSstate_states = 0;

            uart_pthread_cmddata_send(TIME, 0X00, 0X02, 0);
            break;
            // case 0x0F00:
            //     uart_pthread_cmddata_send(TIME, 0X00, 0X02, 0);

            //     break;

        case 0x1200:
            // G_timedata.sec = 10;

            G_AmsData.com = 2;
            G_CmdData.Addr = 0xFF;
            usleep(100);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B%d\"}}", G_AmsData.choose);
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        case 0x1400:

            if (G_AmsData.adc == 1)
            {
                G_AmsData.com = 1;
            }
            else
            {
                G_AmsData.com = 4;
            }
            usleep(100);

            G_CmdData.Addr = 0xFF;
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":41285,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P2 A6\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);

            G_AmsData.adcchoose = G_AmsData.choose;

            pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "PT.pic=221", strlen("PT.pic=221"), 0, TRUE);
            // usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            sleep(5);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 T%d\"}}", G_AmsData.choose);
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        case 0xF300:

            pthread_mutex_lock(&g_uart_screen_lock);
            G_AmsData.com = 3;
            G_CmdData.Addr = 0xFF;
            // usleep(100);
            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B%d\"}}", G_AmsData.choose);
            // websocket_pthread_client_send(lo_uart_send_buffer);
            usleep(100);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":44185,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P2 A6\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            pthread_mutex_unlock(&g_uart_screen_lock);

            if (G_AmsData.choose == 1)
            {
                // G_AmsData.A1 = 0;
                pthread_mutex_lock(&g_uart_screen_lock);
                // utils_uart_send_string(g_uart_screen_fd, "vis A1,0", strlen("vis A1,0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis BA1,0", strlen("vis BA1,0"), 0, TRUE);
                // usleep(10);

                utils_uart_send_string(g_uart_screen_fd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            if (G_AmsData.choose == 2)
            {
                // G_AmsData.A2 = 0;
                pthread_mutex_lock(&g_uart_screen_lock);
                // utils_uart_send_string(g_uart_screen_fd, "vis A2,0", strlen("vis A2,0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis BA2,0", strlen("vis BA2,0"), 0, TRUE);
                // usleep(10);

                utils_uart_send_string(g_uart_screen_fd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            if (G_AmsData.choose == 3)
            {
                // G_AmsData.A3 = 0;
                pthread_mutex_lock(&g_uart_screen_lock);
                // utils_uart_send_string(g_uart_screen_fd, "vis A3,0", strlen("vis A3,0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis BA3,0", strlen("vis BA3,0"), 0, TRUE);
                // usleep(10);

                utils_uart_send_string(g_uart_screen_fd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            if (G_AmsData.choose == 4)
            {
                // G_AmsData.A4 = 0;
                pthread_mutex_lock(&g_uart_screen_lock);
                // utils_uart_send_string(g_uart_screen_fd, "vis A4,0", strlen("vis A4,0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis BA4,0", strlen("vis BA4,0"), 0, TRUE);
                // usleep(10);

                utils_uart_send_string(g_uart_screen_fd, "vis XZ,0", strlen("vis XZ,0"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "RE.pic=235", strlen("RE.pic=235"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "RE.pic2=235", strlen("RE.pic2=235"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "EX.pic=240", strlen("EX.pic=240"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "EX.pic2=240", strlen("EX.pic2=240"), 0, TRUE);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            sleep(5);
            usleep(100);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":44885,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B%d\"}}", G_AmsData.choose);
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        default:
            break;
        }
    }





    if (*cmd == 0x28)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x28");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x28 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {

        case 0x0100:
            // uart_pthread_cmddata_send(TIME, 0X01, 0X02, 1);
            // // vis A4, 0 vis BA1, 0
            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "page filament", strlen("page filament"), 0, TRUE);
            // pthread_mutex_unlock(&g_uart_screen_lock);
            // if (G_AmsData.A1 == 1)
            // {
            //     pthread_mutex_lock(&g_uart_screen_lock);
            //     utils_uart_send_string(g_uart_screen_fd, "vis A1,1", strlen("vis A1,1"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis BA1,1", strlen("vis BA1,1"), 0, TRUE);
            //     pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            // usleep(10);
            // if (G_AmsData.A2 == 1)
            // {
            //     pthread_mutex_lock(&g_uart_screen_lock);
            //     utils_uart_send_string(g_uart_screen_fd, "vis A2,1", strlen("vis A2,1"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis BA2,1", strlen("vis BA2,1"), 0, TRUE);
            //     pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            // usleep(10);
            // if (G_AmsData.A3 == 1)
            // {
            //     pthread_mutex_lock(&g_uart_screen_lock);
            //     utils_uart_send_string(g_uart_screen_fd, "vis A3,1", strlen("vis A3,1"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis BA3,1", strlen("vis BA3,1"), 0, TRUE);
            //     pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            // usleep(10);
            // if (G_AmsData.A4 == 1)
            // {
            //     pthread_mutex_lock(&g_uart_screen_lock);
            //     utils_uart_send_string(g_uart_screen_fd, "vis A4,1", strlen("vis A4,1"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis BA4,1", strlen("vis BA4,1"), 0, TRUE);
            //     pthread_mutex_unlock(&g_uart_screen_lock);
            // }

            break;
        case 0x0200:
            // uart_pthread_cmddata_send(TIME, 0X01, 0X02, 1);
            // // vis A4, 0 vis BA1, 0
            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "page filament", strlen("page filament"), 0, TRUE);
            // pthread_mutex_unlock(&g_uart_screen_lock);
            // if (G_AmsData.A1 == 1)
            // {
            //     pthread_mutex_lock(&g_uart_screen_lock);
            //     utils_uart_send_string(g_uart_screen_fd, "vis A1,1", strlen("vis A1,1"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis BA1,1", strlen("vis BA1,1"), 0, TRUE);
            //     pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            // usleep(10);
            // if (G_AmsData.A2 == 1)
            // {
            //     pthread_mutex_lock(&g_uart_screen_lock);
            //     utils_uart_send_string(g_uart_screen_fd, "vis A2,1", strlen("vis A2,1"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis BA2,1", strlen("vis BA2,1"), 0, TRUE);
            //     pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            // usleep(10);
            // if (G_AmsData.A3 == 1)
            // {
            //     pthread_mutex_lock(&g_uart_screen_lock);
            //     utils_uart_send_string(g_uart_screen_fd, "vis A3,1", strlen("vis A3,1"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis BA3,1", strlen("vis BA3,1"), 0, TRUE);
            //     pthread_mutex_unlock(&g_uart_screen_lock);
            // }
            // usleep(10);
            // if (G_AmsData.A4 == 1)
            // {
            //     pthread_mutex_lock(&g_uart_screen_lock);
            //     utils_uart_send_string(g_uart_screen_fd, "vis A4,1", strlen("vis A4,1"), 0, TRUE);
            //     usleep(10);
            //     utils_uart_send_string(g_uart_screen_fd, "vis BA4,1", strlen("vis BA4,1"), 0, TRUE);
            //     pthread_mutex_unlock(&g_uart_screen_lock);
            // }

            break;

        default:
            break;
        }
    }





    if (*cmd == 0x29)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x29");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x29 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {

        case 0x0C00:
            uart_pthread_cmddata_send(TIME, 0X00, 0X03, 0);
            break;

        case 0x0600:

            if (G_AmsData.adc == 1)
            {
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":35006,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=220\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
            }

            uart_pthread_cmddata_send(TIME, 0X02, 0X03, 1);

            break;

        case 0x0700:

            if (G_AmsData.adc == 1)
            {
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":35007,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=220\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
            }

            uart_pthread_cmddata_send(TIME, 0X03, 0X03, 1);

            break;

        case 0x1E01:
            G_extern_return = 1;
            break;

        case 0x1E02:
            G_extern_return = 2;
            G_filamen_ams_first = 1;
            G_AmsData.adc_val = 0;
            run_a_gcode("p0 M0");
            break;

        default:
            break;
        }
    }





    if (*cmd == 0x2A)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x2A");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x2A %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {

        case 0x0400:
            G_keyboard = 0x08;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page homekey", strlen("page homekey"), 0, TRUE);

            usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "homekey.t0.txt=\"%s\"", G_MachineName);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);

            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x0500:
            pthread_mutex_lock(&g_uart_screen_lock);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "settime.min.txt=\"%d min\"", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "settime.min_num.val=%d", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "settime.setime.val=%d", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);

            utils_uart_send_string(g_uart_screen_fd, "page settime", strlen("page settime"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x0B00:

            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            // pthread_mutex_unlock(&g_uart_screen_lock);

            // memset(G_MachineName, 0, 32);
            // strcat(G_MachineName, "ARCO");
            // g_screensaver_set_wait_time = 12;

            // main_system_save_user_config();
            // utils_Global_Control(G_MachineName, strlen(G_MachineName), 2, 2); // 更新所有页面的机台名字

            // sleep(1);

            // pthread_mutex_lock(&g_uart_screen_lock);

            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "system.time.txt=\"%d min\"", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
            // utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "page system", strlen("page system"), 0, TRUE);

            // pthread_mutex_unlock(&g_uart_screen_lock);

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page first", strlen("page first"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            G_first_teach = 1;
            //lcg260408: 记录首次使用教程按钮触发和G_first_teach赋值
            utils_system_log("[GUIDE] 首次使用教程按钮触发, 设置G_first_teach=1");

            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;
        case 0x0C00:

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
            utils_uart_send_string(g_uart_screen_fd, "popup2.pop2_num.val=18", strlen("popup2.pop2_num.val=18"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            break;

        case 0x0E00:

            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
            utils_uart_send_string(g_uart_screen_fd, "popup2.pop2_num.val=16", strlen("popup2.pop2_num.val=16"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            break;

        case 0x1601:
            G_tempunit = 0;
            g_in_printing_data_st.extruder_data = 0;
            g_in_printing_data_st.heater_data = 0;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "G_tempunit=0", strlen("G_tempunit=0"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            main_system_save_user_config();
            g_in_printing_data_st.extruder_data = 0;
            g_in_printing_data_st.heater_data = 0;

            break;
        case 0x1701:
            G_tempunit = 1;
            g_in_printing_data_st.extruder_data = 0;
            g_in_printing_data_st.heater_data = 0;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "G_tempunit=1", strlen("G_tempunit=1"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            main_system_save_user_config();

            break;

        default:
            break;
        }
    }





    if (*cmd == 0x2B)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x2B");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x2B %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0300:

            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            lo_i = *cmd;

            g_screensaver_set_wait_time = lo_i * 12;
            utils_system_log("[SCREENSAVER] 屏保时间设置: %d min", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10); //lcg260408: 记录屏保设置变更;

            main_system_save_user_config();

            pthread_mutex_lock(&g_uart_screen_lock);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "system.time.txt=\"%d min\"", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);

            pthread_mutex_unlock(&g_uart_screen_lock);

            // printf("g_screensaver_set_wait_time : %d\n", g_screensaver_set_wait_time);

            break;

        case 0x0201:

            if (g_screensaver_set_wait_time >= 132) // 11分钟
            {

                g_screensaver_set_wait_time = g_screensaver_set_wait_time - 12;

                main_system_save_user_config();

                pthread_mutex_lock(&g_uart_screen_lock);

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "system.time.txt=\"%d min\"", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "settime.min.txt=\"%d min\"", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "settime.setime.val=%d", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            // printf("g_screensaver_set_wait_time : %d\n", g_screensaver_set_wait_time);

            break;

        case 0x0401:

            if (g_screensaver_set_wait_time <= 348) // 29 分钟
            {

                g_screensaver_set_wait_time = g_screensaver_set_wait_time + 12;

                main_system_save_user_config();

                pthread_mutex_lock(&g_uart_screen_lock);

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "system.time.txt=\"%d min\"", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "settime.min.txt=\"%d min\"", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "settime.setime.val=%d", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);

                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            // printf("g_screensaver_set_wait_time : %d\n", g_screensaver_set_wait_time);

            break;

        case 0x0F00:

            g_screensaver_set_wait_time = 5 * 12;
            main_system_save_user_config();
            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "system.time.txt=\"%d min\"", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x1000:
            g_screensaver_set_wait_time = 30 * 12;
            main_system_save_user_config();
            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "system.time.txt=\"%d min\"", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x1200:
            g_screensaver_set_wait_time = 120 * 12;
            main_system_save_user_config();
            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "system.time.txt=\"%d min\"", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;

        default:
            break;
        }
    }





    if (*cmd == 0x2C)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x2C");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x2C %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {

        case 0x0101:
            G_z_offset = 0.01;
            break;
        case 0x0201:
            G_z_offset = 0.05;
            break;
        case 0x0301:
            G_z_offset = 0.1;
            break;
        case 0x0401:
            G_z_offset = 0.2;
            break;

        case 0x0901:

            g_in_printing_data_st.z_offset = g_in_printing_data_st.z_offset + G_z_offset;

            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "offdet.z_offset.txt=\"%0.3f\"", g_in_printing_data_st.z_offset);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":80613,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_GCODE_OFFSET Z_ADJUST=+%0.3f MOVE=1\"}}", G_z_offset);
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        case 0x0801:

            g_in_printing_data_st.z_offset = g_in_printing_data_st.z_offset - G_z_offset;

            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "offdet.z_offset.txt=\"%0.3f\"", g_in_printing_data_st.z_offset);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":80625,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_GCODE_OFFSET Z_ADJUST=-%0.3f MOVE=1\"}}", G_z_offset);
            websocket_pthread_client_send(lo_uart_send_buffer);

            break;

        default:
            break;
        }
    }





    if (*cmd == 0x2D)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x2D");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x2D %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0600:

            cmd++;

            cmd++;

            cmd++;

            // 65 20 AA 02 FF FF FF 31 32 ...

            g_in_printing_data_st.extrude_factor = *cmd;

            // printf("g_in_printing_data_st.extrude_factor : %d\n", g_in_printing_data_st.extrude_factor);

            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":80821,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", g_in_printing_data_st.extrude_factor);
            // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
            websocket_pthread_client_send(lo_uart_send_buffer);

            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "flow.flowdata.txt=\"%d%%\"", g_in_printing_data_st.extrude_factor);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "flow.sp.val=%d", g_in_printing_data_st.extrude_factor);
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);

            break;

        case 0x0401:

            if (g_in_printing_data_st.extrude_factor > 10)
            {
                if (g_in_printing_data_st.extrude_factor > 10 && g_in_printing_data_st.extrude_factor <= 20)
                {
                    g_in_printing_data_st.extrude_factor = 10;
                }

                if (g_in_printing_data_st.extrude_factor > 20)
                {
                    g_in_printing_data_st.extrude_factor = g_in_printing_data_st.extrude_factor - 10;
                }

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":80821,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", g_in_printing_data_st.extrude_factor);
                // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
                websocket_pthread_client_send(lo_uart_send_buffer);

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "flow.flowdata.txt=\"%d%%\"", g_in_printing_data_st.extrude_factor);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "flow.sp.val=%d", g_in_printing_data_st.extrude_factor);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;

        case 0x0701:

            if (g_in_printing_data_st.extrude_factor < 150)
            {
                if (g_in_printing_data_st.extrude_factor >= 140 && g_in_printing_data_st.extrude_factor < 150)
                {
                    g_in_printing_data_st.extrude_factor = 150;
                }

                if (g_in_printing_data_st.extrude_factor < 140)
                {
                    g_in_printing_data_st.extrude_factor = g_in_printing_data_st.extrude_factor + 10;
                }

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":80821,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", g_in_printing_data_st.extrude_factor);
                // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
                websocket_pthread_client_send(lo_uart_send_buffer);

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "flow.flowdata.txt=\"%d%%\"", g_in_printing_data_st.extrude_factor);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "flow.sp.val=%d", g_in_printing_data_st.extrude_factor);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;

        case 0x1601:

            if (g_in_printing_data_st.extrude_factor < 150)
            {

                g_in_printing_data_st.extrude_factor = g_in_printing_data_st.extrude_factor + 1;

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":81221,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", g_in_printing_data_st.extrude_factor);
                // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
                websocket_pthread_client_send(lo_uart_send_buffer);

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "flow.sp.val=%d", g_in_printing_data_st.extrude_factor);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;

        case 0x1602:

            if (g_in_printing_data_st.extrude_factor < 145)
            {

                g_in_printing_data_st.extrude_factor = g_in_printing_data_st.extrude_factor + 5;

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":80831,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", g_in_printing_data_st.extrude_factor);
                // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
                websocket_pthread_client_send(lo_uart_send_buffer);

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "flow.sp.val=%d", g_in_printing_data_st.extrude_factor);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;

        case 0x1603:

            if (g_in_printing_data_st.extrude_factor < 140)
            {

                g_in_printing_data_st.extrude_factor = g_in_printing_data_st.extrude_factor + 10;

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":82821,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", g_in_printing_data_st.extrude_factor);
                // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
                websocket_pthread_client_send(lo_uart_send_buffer);

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "flow.sp.val=%d", g_in_printing_data_st.extrude_factor);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;

        case 0x1501:

            if (g_in_printing_data_st.extrude_factor > 0)
            {

                g_in_printing_data_st.extrude_factor = g_in_printing_data_st.extrude_factor - 1;

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":80821,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", g_in_printing_data_st.extrude_factor);
                // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
                websocket_pthread_client_send(lo_uart_send_buffer);

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "flow.sp.val=%d", g_in_printing_data_st.extrude_factor);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;

        case 0x1502:

            if (g_in_printing_data_st.extrude_factor > 5)
            {

                g_in_printing_data_st.extrude_factor = g_in_printing_data_st.extrude_factor - 5;

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":80821,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", g_in_printing_data_st.extrude_factor);
                // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
                websocket_pthread_client_send(lo_uart_send_buffer);

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "flow.sp.val=%d", g_in_printing_data_st.extrude_factor);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;

        case 0x1503:

            if (g_in_printing_data_st.extrude_factor > 10)
            {

                g_in_printing_data_st.extrude_factor = g_in_printing_data_st.extrude_factor - 10;

                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":80821,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M221 S%d\"}}", g_in_printing_data_st.extrude_factor);
                // printf("lo_uart_send_buffer :%s", lo_uart_send_buffer);
                websocket_pthread_client_send(lo_uart_send_buffer);

                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "flow.sp.val=%d", g_in_printing_data_st.extrude_factor);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }

            break;

        default:
            break;
        }
    }





    if (*cmd == 0x2E)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x2E");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x2E %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        case 0x0101:
            clean_plr_data();
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            //lcg260407: 页面切换时刷新状态栏控件(pams/pusb/pconn);
            utis_pusbams_state();
            break;

        case 0x0201:
            plr_data.states = 1;
            start_plr_print();
            break;
        }
    }





    if (*cmd == 0x30)
    {
        PRZ_LOG_PINK("=====UART RX DATA: 0x30");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x30 %04X", lo_cmd_addres);
        switch (lo_cmd_addres)
        {
        // 英文
        case 0x0101:
            G_Language = 0;
            main_system_save_user_config();
            utils_system_log("[LANGUAGE] 语言切换: G_Language=%d (英文)", G_Language); //lcg260408: 记录语言切换;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "G_language=0", strlen("G_language=0"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        // 简体中文
        case 0x0201:
            G_Language = 1;
            main_system_save_user_config();
            utils_system_log("[LANGUAGE] 语言切换: G_Language=%d (简体中文)", G_Language); //lcg260408: 记录语言切换;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "G_language=1", strlen("G_language=1"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        // 繁体中文
        case 0x0301:
            G_Language = 2;
            main_system_save_user_config();
            utils_system_log("[LANGUAGE] 语言切换: G_Language=%d (繁体中文)", G_Language); //lcg260408: 记录语言切换;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "G_language=2", strlen("G_language=2"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        // 日语
        case 0x0401:
            G_Language = 3;
            main_system_save_user_config();
            utils_system_log("[LANGUAGE] 语言切换: G_Language=%d (日语)", G_Language); //lcg260408: 记录语言切换;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "G_language=3", strlen("G_language=3"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        default:
            break;
        }
    }





    if (*cmd == 0x31){
        PRZ_LOG_PINK("=====UART RX DATA: 0x31");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x31 %04X", lo_cmd_addres);
        switch (lo_cmd_addres){
        case 0x0201:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":53209,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\"}}", 200);
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x0301:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E1 F300\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x0302:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E10 F300\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x0303:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E20 F300\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x0304:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E50 F300\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x0401:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E-1 F300\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x0402:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E-10 F300\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x0403:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E-20 F300\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x0404:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E-50 F300\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x0E01:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X-25 F7800\\n      G90\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":51173,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 Y-25 F7800\\n      G90\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x0F01:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28 X\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x1001:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X25 F7800\\n      G90\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":51975,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 Y25 F7800\\n      G90\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x1201:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x1401:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 T1\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x1402:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 T2\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x1403:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 T3\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x1404:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 T4\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x1405:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B1\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x1406:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B2\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x1407:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B3\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x1408:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":17959,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"P1 B4\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x2301:
            if (utils_get_videosater() == 1){
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "sw0.val=1", strlen("sw0.val=1"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            break;
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        default:
            break;
        }
    }





    if (*cmd == 0x32){
        PRZ_LOG_PINK("=====UART RX DATA: 0x32");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x32 %04X", lo_cmd_addres);
        switch (lo_cmd_addres){
            case 0x0400:
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":52573,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_KINEMATIC_POSITION Z=100\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                usleep(100);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 z180 F600\\n      G90\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                break;
            default:
                break;
        }
    }





    if (*cmd == 0x33){
        PRZ_LOG_PINK("=====UART RX DATA: 0x33");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x33 %04X", lo_cmd_addres);
        switch (lo_cmd_addres){
        case 0x0501:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":13573,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(2);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":53777,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G90\\n    G1 X310 Y290 F8000\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            G_Cutting_blade_position = 310;
            break;
        case 0x0701:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X-1 F600\\n      G90\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            G_Cutting_blade_position--;
            break;
        case 0x0801:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":51763,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X1 F600\\n      G90\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            G_Cutting_blade_position++;
            break;
        case 0x0A01:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X-50 F600\\n      G90\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            #if MAIN_VERSION == MKS_VERSION
            modify_config_file("/home/mks/printer_data/config/printer.cfg", "fila_cut_x_pos", G_Cutting_blade_position);
            #else
            modify_config_file("/home/prz/printer_data/config/printer.cfg", "fila_cut_x_pos", G_Cutting_blade_position);
            #endif
            main_system_save_user_config();
            break;
        default:
            break;
        }
    }





    if (*cmd == 0x34){
        PRZ_LOG_PINK("=====UART RX DATA: 0x34");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x34 %04X", lo_cmd_addres);
        switch (lo_cmd_addres){
            case 0x0301:
                #if MAIN_VERSION == MKS_VERSION
                read_bed_mesh_points("/home/mks/printer_data/config/printer.cfg", points);
                #else
                read_bed_mesh_points("/home/prz/printer_data/config/printer.cfg", points);
                #endif
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "phrozen.txt=\"%.6f\"", G_max_points_value - G_min_points_value);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                for (lo_i = 1; lo_i <= 36; lo_i++){
                    if (points[lo_i] > 0.2){
                        pthread_mutex_lock(&g_uart_screen_lock);
                        memset(lo_uart_send_buffer, 0, 256);
                        sprintf(lo_uart_send_buffer, "data%d.txt=\"%.2f\"", lo_i, points[lo_i]);
                        utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                        usleep(10);
                        memset(lo_uart_send_buffer, 0, 256);
                        sprintf(lo_uart_send_buffer, "data%d.bco=63488", lo_i);
                        utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else if (points[lo_i] < -0.2){
                        pthread_mutex_lock(&g_uart_screen_lock);
                        memset(lo_uart_send_buffer, 0, 256);
                        sprintf(lo_uart_send_buffer, "data%d.txt=\"%.2f\"", lo_i, points[lo_i]);
                        utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                        usleep(10);
                        memset(lo_uart_send_buffer, 0, 256);
                        sprintf(lo_uart_send_buffer, "data%d.bco=1055", lo_i);
                        utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    else{
                        pthread_mutex_lock(&g_uart_screen_lock);
                        memset(lo_uart_send_buffer, 0, 256);
                        sprintf(lo_uart_send_buffer, "data%d.txt=\"%.2f\"", lo_i, points[lo_i]);
                        utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                        usleep(10);
                        memset(lo_uart_send_buffer, 0, 256);
                        sprintf(lo_uart_send_buffer, "data%d.bco=31793", lo_i);
                        utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                        pthread_mutex_unlock(&g_uart_screen_lock);
                    }
                    usleep(10);
                }
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "data.txt=\"%.3f %.3f %.3f %.3f %.3f %.3f \\r%.3f %.3f %.3f %.3f %.3f %.3f \\r%.3f %.3f %.3f %.3f %.3f %.3f \\r%.3f %.3f %.3f %.3f %.3f %.3f \\r%.3f %.3f %.3f %.3f %.3f %.3f \\r%.3f %.3f %.3f %.3f %.3f %.3f \"",
                //     points[1], points[2], points[3], points[4], points[5],points[6],
                //     points[7], points[8], points[9], points[10], points[11],points[12],
                //     points[13],points[14], points[15], points[16], points[17],points[18],
                //     points[19], points[20],points[21], points[22], points[23],points[24],
                //     points[25], points[26], points[27], points[28], points[29],points[30],
                //     points[31], points[32], points[33], points[34], points[35], points[36]);
                // printf("lo_uart_send_buffer:%s\n",lo_uart_send_buffer);
                // utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                break;
            default:
                break;
        }
    }





    if (*cmd == 0x35){
        PRZ_LOG_PINK("=====UART RX DATA: 0x35");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x35 %04X", lo_cmd_addres);
        switch (lo_cmd_addres){
            // case 0x0601:
            //     extractColorsFromFile("qwem.gcode");
            //     printf("Found %d colors:\n", colorSet.count);
            //     for (int i = 0; i < colorSet.count; ++i)
            //     {
            //         printf("%s\n", colorSet.colors[i]);
            //         color_convert(colorSet.colors[i], &colorSet.ui_colors[i], HEX_TO_RGB_INT);
            //         printf("%d\n", colorSet.ui_colors[i]);
            //         pthread_mutex_lock(&g_uart_screen_lock);
            //         memset(lo_uart_send_buffer, 0, 256);
            //         sprintf(lo_uart_send_buffer, "polychrome.color_r%d.bco=%d", i, colorSet.ui_colors[i]);
            //         utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            //         usleep(10);
            //         memset(lo_uart_send_buffer, 0, 256);
            //         sprintf(lo_uart_send_buffer, "polychrome.color_r%d.pco=%d", i, colorSet.ui_colors[i]);
            //         utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            //         pthread_mutex_unlock(&g_uart_screen_lock);
            //     }
            //     break;
            case 0x1001:
                colorSet.Channel_selected = 0;
                break;
            case 0x1002:
                colorSet.Channel_selected = 1;
                break;
            case 0x1003:
                colorSet.Channel_selected = 2;
                break;
            case 0x1004:
                colorSet.Channel_selected = 3;
                break;
            case 0x1401:
                colorSet.Channel_selected_num = 1;
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "colortxt_%d.txt=\"A%d\"", colorSet.Channel_selected, colorSet.Channel_selected_num);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                colorSet.Chroma_Kit_access[colorSet.Channel_selected] = colorSet.Channel_selected_num;
                writeToJsonFile();
                sleep(1);
                break;
            case 0x1501:
                colorSet.Channel_selected_num = 2;
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "colortxt_%d.txt=\"A%d\"", colorSet.Channel_selected, colorSet.Channel_selected_num);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                colorSet.Chroma_Kit_access[colorSet.Channel_selected] = colorSet.Channel_selected_num;
                writeToJsonFile();
                sleep(1);
                break;
            case 0x1601:
                colorSet.Channel_selected_num = 3;
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "colortxt_%d.txt=\"A%d\"", colorSet.Channel_selected, colorSet.Channel_selected_num);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                colorSet.Chroma_Kit_access[colorSet.Channel_selected] = colorSet.Channel_selected_num;
                writeToJsonFile();
                sleep(1);
                break;
            case 0x1701:
                colorSet.Channel_selected_num = 4;
                pthread_mutex_lock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "colortxt_%d.txt=\"A%d\"", colorSet.Channel_selected, colorSet.Channel_selected_num);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                colorSet.Chroma_Kit_access[colorSet.Channel_selected] = colorSet.Channel_selected_num;
                writeToJsonFile();
                sleep(1);
                break;
            case 0x1801:
                G_ams_ui_state = 0;
                if (G_active_dev_id == 1 && G_AMSstate == 1){
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=22", strlen("popup1.pop_num.val=22"), 0, TRUE);
                    usleep(10);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
                else{
                    // ams打印
                    pthread_mutex_lock(&g_uart_screen_lock);
                    if (G_Bedmesh == 0){
                        utils_uart_send_string(g_uart_screen_fd, "getready.get_num.val=5", strlen("getready.get_num.val=5"), 0, TRUE);
                    }
                    else{
                        utils_uart_send_string(g_uart_screen_fd, "getready.get_num.val=1", strlen("getready.get_num.val=1"), 0, TRUE);
                    }
                    usleep(10);
                    memset(lo_uart_send_buffer, 0, 256);
                    strcat(lo_uart_send_buffer, "page getready");
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                    usleep(10);
                    memset(lo_uart_send_buffer, 0, 256);
                    sprintf(lo_uart_send_buffer, "t0.txt=\"%d%%\"", 0);
                    utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    // if (plr_data.if_need_reprint == false)
                    // {
                    memset(lo_uart_send_buffer, 0, 256);
                    sprintf(lo_uart_send_buffer, "{\"id\":58946,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"BED_MESH_CLEAR \\n    BED_MESH_PROFILE LOAD=phrozen\"}}");
                    websocket_pthread_client_send(lo_uart_send_buffer);
                    sleep(2);
                    memset(lo_uart_send_buffer, 0, 256);
                    sprintf(lo_uart_send_buffer, "{\"id\":30046,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\" M140 S60 \\n    M104 S140 \\n    M190 S60 \\n    M109 S140 \"}}");
                    if (g_in_printing_data_st.levelling_bed_temperature != 0){
                        memset(lo_uart_send_buffer, 0, 256);
                        sprintf(lo_uart_send_buffer, "{\"id\":30046,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\" M140 S%d \\n    M104 S140 \\n    M190 S%d \\n    M109 S140 \"}}", g_in_printing_data_st.levelling_bed_temperature, g_in_printing_data_st.levelling_bed_temperature);
                    }
                    printf("lo_uart_send_buffer:%s\n", lo_uart_send_buffer);
                    websocket_pthread_client_send(lo_uart_send_buffer);
                    // }
                    sleep(2);
                    g_printer_status_readfd = 4; // 准备打印
                    memset(lo_uart_send_buffer, 0, 256);
                    strcat(lo_uart_send_buffer, "{\"id\":32748,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_PRINTING_START\"}}");
                    websocket_pthread_client_send(lo_uart_send_buffer);
                }
                break;
            case 0x0601:
                G_ams_ui_state = 0;
                if (G_printplan_states == 1){
                    // printf("usb1\n");
                    G_usbnameset.printing = G_usbnameset.paga * 3;
                    Usb_pthread_usbSkip(G_usbnameset.paga * 3);
                    g_thumb_picture_send_flag = 0;
                    G_CmdData.states = 0;
                }
                if (G_printplan_states == 2){
                    // printf("usb1\n");
                    G_usbnameset.printing = G_usbnameset.paga * 3 + 1;
                    Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 1);
                    g_thumb_picture_send_flag = 0;
                    G_CmdData.states = 0;
                }
                if (G_printplan_states == 3){
                    // printf("usb1\n");
                    G_usbnameset.printing = G_usbnameset.paga * 3 + 2;
                    Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 2);
                    g_thumb_picture_send_flag = 0;
                    G_CmdData.states = 0;
                }
                if (G_printplan_states == 4){
                    // printf("local\n");
                    G_localnameset.printing = G_localnameset.paga * 3;
                    Usb_pthread_localSkip(G_localnameset.paga * 3);
                    g_thumb_picture_send_flag = 0;
                    G_CmdData.states = 0;
                }
                if (G_printplan_states == 5){
                    // printf("local\n");
                    G_localnameset.printing = G_localnameset.paga * 3 + 1;
                    Usb_pthread_localSkip(G_localnameset.paga * 3 + 1);
                    g_thumb_picture_send_flag = 0;
                    G_CmdData.states = 0;
                }
                if (G_printplan_states == 6){
                    // printf("local\n");
                    G_localnameset.printing = G_localnameset.paga * 3 + 2;
                    Usb_pthread_localSkip(G_localnameset.paga * 3 + 2);
                    g_thumb_picture_send_flag = 0;
                    G_CmdData.states = 0;
                }
                if (G_printplan_states == 7){
                    // printf("his\n");
                    G_hisnameset.printing = G_hisnameset.paga * 3;
                    Usb_pthread_hisSkip(G_hisnameset.paga * 3);
                    g_thumb_picture_send_flag = 0;
                    G_CmdData.states = 0;
                }
                if (G_printplan_states == 8){
                    // printf("his\n");
                    G_hisnameset.printing = G_hisnameset.paga * 3 + 1;
                    Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 1);
                    g_thumb_picture_send_flag = 0;
                    G_CmdData.states = 0;
                }
                if (G_printplan_states == 9){
                    // printf("his\n");
                    G_hisnameset.printing = G_hisnameset.paga * 3 + 2;
                    Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 2);
                    g_thumb_picture_send_flag = 0;
                    G_CmdData.states = 0;
                }
                break;
            default:
                break;
        }
    }





    if (*cmd == 0x37){
        PRZ_LOG_PINK("=====UART RX DATA: 0x37");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x37 %04X", lo_cmd_addres);
        switch (lo_cmd_addres){
        case 0x1501:
            G_chamber_fan_data.state = 1;
            G_chamber_fan_data.type = 1;
            G_chamber_fan_data.temp_plan = 20;
            cJSON *data4 = cJSON_CreateObject();
            cJSON_AddStringToObject(data4, "setting", "PLA");
            cJSON_AddBoolToObject(data4, "connected", true);
            tcpserver_send_json_response(G_app_client_fd, "shield_status", NULL, data4);
            usleep(10);
            cJSON_Delete(data4); // 发送后释放 data
            break;
        case 0x1502:
            G_chamber_fan_data.state = 0;
            G_chamber_fan_data.type = 0;
            printf("Turning fan OFF\n");
            //lancaigang260324：关闭铠甲风扇；
            run_a_gcode("M106 P3 S0");
            cJSON *data5 = cJSON_CreateObject();
            cJSON_AddStringToObject(data5, "setting", " ");
            cJSON_AddBoolToObject(data5, "connected", false);
            tcpserver_send_json_response(G_app_client_fd, "shield_status", NULL, data5);
            usleep(10);
            cJSON_Delete(data5); // 发送后释放 data
            break;
        case 0x0c01:
            G_chamber_fan_data.state = 1; // PLA
            G_chamber_fan_data.type = 1;
            G_chamber_fan_data.temp_plan = 20;
            cJSON *data = cJSON_CreateObject();
            cJSON_AddStringToObject(data, "setting", "PLA");
            cJSON_AddBoolToObject(data, "connected", true);
            tcpserver_send_json_response(G_app_client_fd, "shield_status", NULL, data);
            usleep(10);
            cJSON_Delete(data); // 发送后释放 data
            break;
        case 0x0c02:
            G_chamber_fan_data.state = 1; // PETG
            G_chamber_fan_data.type = 2;
            G_chamber_fan_data.temp_plan = 25;
            cJSON *data1 = cJSON_CreateObject();
            cJSON_AddStringToObject(data1, "setting", "PETG");
            cJSON_AddBoolToObject(data1, "connected", true);
            tcpserver_send_json_response(G_app_client_fd, "shield_status", NULL, data1);
            usleep(10);
            cJSON_Delete(data1); // 发送后释放 data
            break;
        case 0x0c03:
            G_chamber_fan_data.state = 1;
            G_chamber_fan_data.type = 3;
            G_chamber_fan_data.temp_plan = 80;
            break;
        case 0x0c04:
            G_chamber_fan_data.state = 1; // TPU
            G_chamber_fan_data.type = 4;
            G_chamber_fan_data.temp_plan = 20;
            cJSON *data2 = cJSON_CreateObject();
            cJSON_AddStringToObject(data2, "setting", "TPU");
            cJSON_AddBoolToObject(data2, "connected", true);
            tcpserver_send_json_response(G_app_client_fd, "shield_status", NULL, data2);
            usleep(10);
            cJSON_Delete(data2); // 发送后释放 data
            break;
        case 0x0c05:
            G_chamber_fan_data.state = 1; // TPE
            G_chamber_fan_data.type = 5;
            G_chamber_fan_data.temp_plan = 20;
            cJSON *data3 = cJSON_CreateObject();
            cJSON_AddStringToObject(data3, "setting", "TPE");
            cJSON_AddBoolToObject(data3, "connected", true);
            tcpserver_send_json_response(G_app_client_fd, "shield_status", NULL, data3);
            usleep(10);
            cJSON_Delete(data3); // 发送后释放 data
            break;
        default:
            break;
        }
    }





    if (*cmd == 0x38){
        PRZ_LOG_PINK("=====UART RX DATA: 0x38");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x38 %04X", lo_cmd_addres);
        switch (lo_cmd_addres){
        case 0x1801:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 x-0.5 F6000\\n      G90\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            G_Discharge_box_position = G_Discharge_box_position - 0.5;
            break;
        case 0x1901:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":51243,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 x0.5 F6000\\n      G90\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            G_Discharge_box_position = G_Discharge_box_position + 0.5;
            break;
        case 0x1201:
            G_Discharge_box_position = G_Discharge_box_position + 0.5;
            #if MAIN_VERSION == MKS_VERSION
            modify_config_file_new("/home/mks/printer_data/config/printer_gcode_macro.cfg", "variable_g_spitting_start_x", TYPE_DOUBLE, G_Discharge_box_position);
            #else
            modify_config_file_new("/home/prz/printer_data/config/printer_gcode_macro.cfg", "variable_g_spitting_start_x", TYPE_DOUBLE, G_Discharge_box_position);
            #endif
            system("sync");
            if (G_check_print == 1){
                // 第一次打印
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E20 F300\"}}");
                // websocket_pthread_client_send(lo_uart_send_buffer);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
                usleep(10);
                G_First_calibrationNum = 1;
                utils_uart_send_string(g_uart_screen_fd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "{\"id\":59211,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
                // websocket_pthread_client_send(lo_uart_send_buffer);
                // sleep(1);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E-10 F300\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                sleep(1);
                run_a_gcode("M106 S255");
                sleep(3);
                run_a_gcode("G1 X149 Y321 F8000");
                sleep(1);
                run_a_gcode("M106 S0");
                sleep(1);
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                sleep(1);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                g_in_printing_data_st.extruder_data_sta = 1;
                g_in_printing_data_st.print_test = 1;
                g_printer_status_readfd = 7;
            }
            if (G_check_print == 2){
                // 第一次打印
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E20 F300\"}}");
                // websocket_pthread_client_send(lo_uart_send_buffer);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
                usleep(10);
                G_First_calibrationNum = 1;
                utils_uart_send_string(g_uart_screen_fd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "{\"id\":59118,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
                // websocket_pthread_client_send(lo_uart_send_buffer);
                // sleep(1);
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E-10 F300\"}}");
                // websocket_pthread_client_send(lo_uart_send_buffer);
                // sleep(1);
                // run_a_gcode("M106 S255");
                // sleep(5);
                // run_a_gcode("G1 X149 Y321 F8000");
                // sleep(1);
                // run_a_gcode("M106 S0");
                // sleep(1);
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "{\"id\":71214,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n        G1 E-10 F300\"}}");
                // websocket_pthread_client_send(lo_uart_send_buffer);
                // sleep(1);
                // run_a_gcode("G1 X149 Y321 F8000");
                // sleep(1);
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                sleep(1);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                g_in_printing_data_st.extruder_data_sta = 1;
                g_in_printing_data_st.print_test = 2;
                g_printer_status_readfd = 7;
            }
            if (G_check_print == 3){
                // 跳过列印测试
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
                usleep(10);
                G_First_calibrationNum = 1;
                utils_uart_send_string(g_uart_screen_fd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                sleep(1);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                g_in_printing_data_st.extruder_data_sta = 1;
                g_printer_status_readfd = 7;
            }
            if (G_check_print == 4){
                // 跳过列印测试
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
                usleep(10);
                G_First_calibrationNum = 1;
                utils_uart_send_string(g_uart_screen_fd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                sleep(1);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                g_in_printing_data_st.extruder_data_sta = 1;
                g_printer_status_readfd = 7;
            }
            if (G_check_print == 5){
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "{\"id\":53777,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SAVE_CONFIG\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
                g_printer_status_readfd = 7;
                sleep(15);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "her_data.val=3", strlen("her_data.val=3"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "page herdware", strlen("page herdware"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "vis ex_pic,1", strlen("vis ex_pic,1"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                g_printer_status_readfd = 1;
                websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
                usleep(50);
                memset(lo_uart_send_buffer, 0, 256);
                strcat(lo_uart_send_buffer, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
                websocket_pthread_client_send(lo_uart_send_buffer);
            }
            G_check_print = 0;
            break;
        default:
            break;
        }
    }





    if (*cmd == 0x39){
        PRZ_LOG_PINK("=====UART RX DATA: 0x39");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x39 %04X", lo_cmd_addres);
        switch (lo_cmd_addres){
        case 0x0F04:
            // memset(lo_uart_send_buffer, 0, 256);
            // strcat(lo_uart_send_buffer, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=200\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page cutt_checking", strlen("page cutt_checking"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "check_num.val=1", strlen("check_num.val=1"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            run_a_gcode("G28 Y");
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);
            run_a_gcode("P2 A3");
            sleep(20);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=25", strlen("pop2_num.val=25"), 0, TRUE);
            usleep(10);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x0F03:
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=220\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x0F01:
            if (G_printer_position_z < 50){
                run_a_gcode("G91");
                run_a_gcode("G1 Z10");
                run_a_gcode("G90");
                usleep(500);
            }
            run_a_gcode("G28 Y");
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":53777,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G90\\n    G1 X310 Y260 F6000\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            G_Cutting_blade_position = 310;
            break;
        case 0x0F02:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X-50 F600\\n      G90\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            #if MAIN_VERSION == MKS_VERSION
            modify_config_file("/home/mks/printer_data/config/printer.cfg", "fila_cut_x_pos", G_Cutting_blade_position);
            #else
            modify_config_file("/home/prz/printer_data/config/printer.cfg", "fila_cut_x_pos", G_Cutting_blade_position);
            #endif
            main_system_save_user_config();
            system("sync");
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":53777,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SAVE_CONFIG\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            g_printer_status_readfd = 7;
            sleep(15);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "her_data.val=2", strlen("her_data.val=2"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page herdware", strlen("page herdware"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "vis cut1_pic,1", strlen("vis cut1_pic,1"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            g_printer_status_readfd = 1;
            websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
            usleep(50);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=0\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            usleep(50);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x1701:
            memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X-1 F600\\n      G90\"}}");
            sprintf(lo_uart_send_buffer, "{\"id\":77723,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M83\\n G1 E30 F300\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x1702:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X-1 F600\\n      G90\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            G_Cutting_blade_position--;
            break;
        case 0x1703:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":51763,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G91\\n      G1 X1 F600\\n      G90\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            G_Cutting_blade_position++;
            break;
        default:
            break;
        }
    }





    if (*cmd == 0x3D){
        PRZ_LOG_PINK("=====UART RX DATA: 0x3D");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x3D %04X", lo_cmd_addres);
        uint8_t frameData_payload_dataJSON[512] = {0};
        switch (lo_cmd_addres)
        {
        case 0x0F00:
            G_ota_data.cancel_state = 0;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            if (g_in_printing_data_st.free_ram < 0.2){
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=25", strlen("popup1.pop_num.val=25"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else{
                // 检查网络 无网络直接退出
                if (utils_get_local_ip() != NULL){
                    // // 有更新啧提示更新信息
                    // // 跳转更新
                    printf("在线升级发送检查更新！\n");
                    printf("在线升级发送检查更新！%d\n", G_ota_client_fd);
                    // // FW_VERSION
                    //  构造 data 对象
                    if (G_ota_client_fd != -1){
                        printf("在线升级发送检查更新！%d\n", G_ota_client_fd);
                        cJSON *data = cJSON_CreateObject();
                        cJSON_AddNumberToObject(data, "old_version", FW_VERSION);
                        if (G_AMSstate == 1){
                            cJSON_AddNumberToObject(data, "ams_version", G_version_info.v_AMS_SN1.fwVersion); //
                        }
                        else{
                            cJSON_AddNumberToObject(data, "ams_version", 0);
                        }
                        tcpserver_send_json_response(G_ota_client_fd, "ota_update_check", NULL, data);
                        cJSON_Delete(data); // 发送后释放 data
                    }
                    else{
                        printf("连接中 %d\n", G_ota_client_fd);
                        tcpserver_launch_single_instance(OTA_PROCESS);
                        sleep(15);
                        printf("连接后 %d\n", G_ota_client_fd);
                        if (G_ota_client_fd != -1){
                            printf("在线升级发送检查更新！%d\n", G_ota_client_fd);
                            cJSON *data = cJSON_CreateObject();
                            cJSON_AddNumberToObject(data, "old_version", FW_VERSION);
                            tcpserver_send_json_response(G_ota_client_fd, "ota_update_check", NULL, data);
                            cJSON_Delete(data); // 发送后释放 data
                        }
                        else{
                            pthread_mutex_lock(&g_uart_screen_lock);
                            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                            usleep(10);
                            utils_uart_send_string(g_uart_screen_fd, "pop_num.val=27", strlen("pop_num.val=27"), 0, TRUE);
                            usleep(10);
                            // utils_uart_send_string(g_uart_screen_fd, "pop_txt.txt=\"未连接成功！\"", strlen("pop_txt.txt=\"未连接成功！\""), 0, TRUE);
                            pthread_mutex_unlock(&g_uart_screen_lock);
                        }
                    }
                }
                else{
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                    usleep(10);
                    utils_uart_send_string(g_uart_screen_fd, "pop_num.val=3", strlen("pop_num.val=3"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                }
            }
            break;
        case 0x1500:
            G_ota_data.cancel_state = 1;
            G_ota_data.download_time = 0;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            sleep(2);
            if (G_ota_client_fd != -1){
                printf("lo_i : %d\n", lo_i);
                printf("ota_update_nodowm_check lo_i : %d\n", lo_i);
                cJSON *data = cJSON_CreateObject();
                cJSON_AddNumberToObject(data, "old_version", FW_VERSION);
                if (G_AMSstate == 1){
                    cJSON_AddNumberToObject(data, "ams_version", G_version_info.v_AMS_SN1.fwVersion); //
                }
                else{
                    cJSON_AddNumberToObject(data, "ams_version", 0);
                }
                tcpserver_send_json_response(G_ota_client_fd, "ota_update_cancel_dowming", NULL, data);
                cJSON_Delete(data); // 发送后释放 data
            }
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            sleep(2);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page update_check", strlen("page update_check"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        default:
            break;
        }
    }





    if (*cmd == 0x3C){
        PRZ_LOG_PINK("=====UART RX DATA: 0x3C");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0x3C %04X", lo_cmd_addres);
        switch (lo_cmd_addres){
            case 0x0900:
                G_app_data.ui_state = 0;
                break;
            case 0x0901:
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=26", strlen("pop2_num.val=26"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                break;
            default:
                break;
        }
    }




    //lancaigang260408: 添加0xAA指令; 
    if (*cmd == 0xAA){
        PRZ_LOG_PINK("=====UART RX DATA: 0xAA");
        // printf("parse_cmd :");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0xAA %04X", lo_cmd_addres);
        switch (lo_cmd_addres){
        case 0x1503:
            g_klipper_abnormal_state_code = -3;
            break;
        case 0x1504:
            // printf("aa 1504 \n");
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":64577,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_CANCEL\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "{\"id\":94919,\"method\":\"printer.objects.subscribe\",\"jsonrpc\":\"2.0\",\"params\":{\"objects\":{\"extruder\":null,\"stepper_enable\":null,\"gcode_move\":null,\"heater_bed\":null,\"print_stats\":null,\"virtual_sdcard\":null,\"fan\":null,\"toolhead\":null,\"output_pin LED\":null}}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":65210,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SDCARD_RESET_FILE\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            g_printer_status_readfd = 1;
            break;
        case 0x1505:
            // printf("aa 1505 \n");
            // G_Suspend = 0;
            // G_Resume = 1;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":64578,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"PRZ_RESUME\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x1506:
            // printf("aa 1506 \n");
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page check", strlen("page check"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "check.pic=40", strlen("check.pic=40"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;

        case 0x1507:
            G_check_print = 3;
            G_Discharge_box_position = 124;
            if (G_printer_position_z < 50){
                run_a_gcode("G91");
                run_a_gcode("G1 Z10");
                run_a_gcode("G90");
                usleep(500);
            }
            run_a_gcode("G28 Y");
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "c_cail.c_cail_num.val=1", strlen("c_cail.c_cail_num.val=1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page c_cail", strlen("page c_cail"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);
            run_a_gcode("G90");
            sleep(1);
            run_a_gcode("G1 X149 Y290 F4000");
            sleep(1);
            run_a_gcode("G1 X149 Y321 F4000");
            sleep(1);
            run_a_gcode("G1 X124 Y321 F4000");
            sleep(1);
            /*
            // 跳过列印测试
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
            usleep(10);
            G_First_calibrationNum = 1;
            utils_uart_send_string(g_uart_screen_fd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(1);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            g_in_printing_data_st.extruder_data_sta = 1;
            g_printer_status_readfd = 7;
            */
            break;
        case 0x1508:
            if (G_AMSstate == 1){
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page check", strlen("page check"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "check.pic=43", strlen("check.pic=43"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b5,0", strlen("vis b5,0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b6,0", strlen("vis b6,0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b0,1", strlen("vis b0,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b1,1", strlen("vis b1,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b2,1", strlen("vis b2,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b3,0", strlen("vis b3,0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b4,0", strlen("vis b4,0"), 0, TRUE);
                // usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            if (G_AMSstate == 0){
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page check", strlen("page check"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b5,0", strlen("vis b5,0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b6,0", strlen("vis b6,0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b0,1", strlen("vis b0,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "check.pic=46", strlen("check.pic=46"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b3,1", strlen("vis b3,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b4,1", strlen("vis b4,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b1,0", strlen("vis b1,0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis b2,0", strlen("vis b2,0"), 0, TRUE);
                // usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            break;
        case 0x1509:
            G_check_print = 4;
            G_Discharge_box_position = 124;
            if (G_printer_position_z < 50){
                run_a_gcode("G91");
                run_a_gcode("G1 Z10");
                run_a_gcode("G90");
                usleep(500);
            }
            run_a_gcode("G28 Y");
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "c_cail.c_cail_num.val=1", strlen("c_cail.c_cail_num.val=1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page c_cail", strlen("page c_cail"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            sleep(1);
            run_a_gcode("G28 X");
            sleep(1);
            run_a_gcode("G90");
            sleep(1);
            run_a_gcode("G1 X149 Y290 F4000");
            sleep(1);
            run_a_gcode("G1 X149 Y321 F4000");
            sleep(1);
            run_a_gcode("G1 X124 Y321 F4000");
            sleep(1);
            /*
            // 跳过列印测试
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page NoButLoad", strlen("page NoButLoad"), 0, TRUE);
            usleep(10);
            G_First_calibrationNum = 1;
            utils_uart_send_string(g_uart_screen_fd, "NO_num.val=1", strlen("NO_num.val=1"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":54219,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(1);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":59181,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=140\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":95654,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=60\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            g_in_printing_data_st.extruder_data_sta = 1;
            g_printer_status_readfd = 7;
            */
            break;
        case 0x150A:
            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "settem.t0.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater : (int)(g_in_printing_data_st.heater * 1.8 + 32));
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page settem", strlen("page settem"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "settem.pic=141", strlen("settem.pic=141"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x150B:
            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "settem.t0.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder : (int)(g_in_printing_data_st.extruder * 1.8 + 32));
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page settem", strlen("page settem"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "settem.pic=142", strlen("settem.pic=142"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x150C:
            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "page extruder", strlen("page extruder"), 0, TRUE);
            // usleep(10);
            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "extruder.bex.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder : (int)(g_in_printing_data_st.extruder * 1.8 + 32));
            // utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            // pthread_mutex_unlock(&g_uart_screen_lock);
            if (G_extern_return == 2){
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page filament", strlen("page filament"), 0, TRUE);
                usleep(10);
                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "filament.bex.txt=\"%d\"", 0);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else{
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page monochrome", strlen("page monochrome"), 0, TRUE);
                usleep(10);
                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "monochrome.bex.txt=\"%d\"", 0);
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            break;
        case 0x150F:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
            g_printer_status_readfd = 1;
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x1520:
            if (G_calibration == 6){
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page cutt_checking", strlen("page cutt_checking"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "check_num.val=1", strlen("check_num.val=1"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            if (G_calibration == 5){
                pthread_mutex_lock(&g_uart_screen_lock);
                // utils_uart_send_string(g_uart_screen_fd, "auto.work.pic=385", strlen("auto.work.pic=385"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "auto.p0.pic=182", strlen("auto.p0.pic=182"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "work.x=190", strlen("work.x=190"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis work,0", strlen("vis work,0"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis gm0,1", strlen("vis gm0,1"), 0, TRUE);
                utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "auto_num.val=4", strlen("auto_num.val=4"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            if (G_calibration == 4){
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "auto_num.val=1", strlen("auto_num.val=1"), 0, TRUE);
                // utils_uart_send_string(g_uart_screen_fd, "auto.p0.pic=21", strlen("auto.p0.pic=21"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis t0,1", strlen("vis t0,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis t1,1", strlen("vis t1,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "tm0.en=1", strlen("tm0.en=1"), 0, TRUE);
                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "auto.t0.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.extruder_data : (int)(g_in_printing_data_st.extruder_data * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                usleep(10);
                memset(lo_uart_send_buffer, 0, 256);
                sprintf(lo_uart_send_buffer, "auto.t1.txt=\"%d\"", (G_tempunit == 0) ? g_in_printing_data_st.heater_data : (int)(g_in_printing_data_st.heater_data * 1.8 + 32));
                utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            if (G_calibration == 1){
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "auto_num.val=2", strlen("auto_num.val=2"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            if (G_calibration == 2){
                pthread_mutex_lock(&g_uart_screen_lock);
                // utils_uart_send_string(g_uart_screen_fd, "auto.work.pic=19", strlen("auto.work.pic=19"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "auto.p0.pic=182", strlen("auto.p0.pic=182"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "work.x=235", strlen("work.x=235"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis work,1", strlen("vis work,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis gm0,1", strlen("vis gm0,1"), 0, TRUE);
                utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "auto_num.val=5", strlen("auto_num.val=5"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            if (G_calibration == 3){
                pthread_mutex_lock(&g_uart_screen_lock);
                // utils_uart_send_string(g_uart_screen_fd, "auto.work.pic=18", strlen("auto.work.pic=18"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "auto.p0.pic=182", strlen("auto.p0.pic=182"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "work.x=248", strlen("work.x=248"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis work,1", strlen("vis work,1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "vis gm0,1", strlen("vis gm0,1"), 0, TRUE);
                utils_uart_send_string(g_uart_screen_fd, "page auto", strlen("page auto"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "auto_num.val=3", strlen("auto_num.val=3"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            break;
        case 0x1521:
            // memset(lo_uart_send_buffer, 0, 256);
            // strcat(lo_uart_send_buffer, "{\"id\":16785,\"method\":\"printer.emergency_stop\",\"jsonrpc\":\"2.0\"}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            // pthread_mutex_unlock(&g_uart_screen_lock);
            // G_herdware_data.state = 1;
            // g_klipper_abnormal_state_code = -5;
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":16785,\"method\":\"printer.emergency_stop\",\"jsonrpc\":\"2.0\"}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            G_herdware_data.state = 1;
            g_klipper_abnormal_state_code = -6;
            break;
        case 0x1522:
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":83902,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"p1 e%d\"}}", G_Passage);
            websocket_pthread_client_send(lo_uart_send_buffer);
            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=16", strlen("pop2_num.val=16"), 0, TRUE);
            // pthread_mutex_unlock(&g_uart_screen_lock);
            G_Passage = 0;
            break;
        case 0x1523:
            // pthread_mutex_lock(&g_uart_screen_lock);
            // utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "p0.pic=276", strlen("p0.pic=276"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "resume.y=350", strlen("resume.y=350"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "but.y=326", strlen("but.y=326"), 0, TRUE);
            // pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x1524:
            g_file_choose_multi_local_file_st.sum = 0;
            memset(g_file_choose_multi_local_file_st.multi_fille_choosed, 0, 200);
            g_file_choose_multi_usb_file_st.sum = 0;
            memset(g_file_choose_multi_usb_file_st.multi_fille_choosed, 0, 200);
            if (g_filelist_type_choose == 1){
                // printf("0xFF01\n");
                utils_usb_fddir(G_UsbPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                usb_pthread_usbfile_choose_send("choose");
            }
            if (g_filelist_type_choose == 2){
                utils_local_fddir(G_LocalPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                Usb_pthread_localchooseSend("choose");
            }
            break;
        case 0x1525:
            if (g_filelist_type_choose == 1){
                for (lo_i = 0; lo_i < G_usbnameset.sum; lo_i++){
                    if (g_file_choose_multi_usb_file_st.multi_fille_choosed[lo_i] == 1){
                        utils_delete_usb_localdata(lo_i, g_filelist_type_choose);
                    }
                }
            }
            if (g_filelist_type_choose == 2){
                for (lo_i = 0; lo_i < G_localnameset.sum; lo_i++){
                    if (g_file_choose_multi_local_file_st.multi_fille_choosed[lo_i] == 1){
                        utils_delete_usb_localdata(lo_i, g_filelist_type_choose);
                    }
                }
            }
            g_file_choose_multi_local_file_st.sum = 0;
            memset(g_file_choose_multi_local_file_st.multi_fille_choosed, 0, 200);
            g_file_choose_multi_usb_file_st.sum = 0;
            memset(g_file_choose_multi_usb_file_st.multi_fille_choosed, 0, 200);
            if (g_filelist_type_choose == 1){
                utils_usb_fddir(G_UsbPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                usleep(10);
                usb_pthread_usbfile_choose_send("choose");
            }
            if (g_filelist_type_choose == 2){
                utils_local_fddir(G_LocalPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                usleep(10);
                Usb_pthread_localchooseSend("choose");
            }
            break;
        //lancaigang260330：检查复制文件是否已存在；
        case 0x1526:
            g_file_choose_data_st.stats = 1;
            for (lo_i = 0; lo_i < G_usbnameset.sum; lo_i++){
                if (g_file_choose_multi_usb_file_st.multi_fille_choosed[lo_i] == 1){
                    if (utils_check_copy_file_if_exist(lo_i, g_filelist_type_choose) == 1){
                        lo_i = 9999;
                        break;
                    }
                }
            }
            if (lo_i == 9999){
                g_file_choose_data_st.stats = 0;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=15", strlen("pop2_num.val=15"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else{
                // memset(lo_uart_send_buffer, 0, 256);
                // sprintf(lo_uart_send_buffer, "{\"id\":89052,\"method\":\"server.files.copy\",\"jsonrpc\":\"2.0\",\"params\":{\"source\":\"gcodes%s\",\"dest\":\"gcodes/%s\"}}", g_file_choose_data_st.Pname, g_file_choose_data_st.name);
                // websocket_pthread_client_send(lo_uart_send_buffer);
                // // printf("lo_uart_send_buffer :%s\n", lo_uart_send_buffer);
                //lcg260407: 屏蔽进度条模式, 保留转圈圈等待页面;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                usleep(10);
                // // lancaigang260330: 显示进度条模式;
                // utils_uart_send_string(g_uart_screen_fd, "wait_data.val=1", strlen("wait_data.val=1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "update_j.val=0", strlen("update_j.val=0"), 0, TRUE);
                // usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
                // lancaigang260330: 记录本次复制的总文件数;
                g_file_choose_data_st.total = g_file_choose_multi_usb_file_st.sum;
                g_file_choose_multi_usb_file_st.dele_now = 0;
                for (lo_i = 0; lo_i < G_usbnameset.sum; lo_i++){
                    if (g_file_choose_multi_usb_file_st.multi_fille_choosed[lo_i] == 1){
                        printf("(89052-G_usbnameset.sum + g_file_choose_multi_usb_file_st.dele_now) :%d\n", (89052 - g_file_choose_multi_usb_file_st.sum + g_file_choose_multi_usb_file_st.dele_now + 1));
                        utils_copy_file_to_target(lo_i, g_filelist_type_choose, (89052 - g_file_choose_multi_usb_file_st.sum + g_file_choose_multi_usb_file_st.dele_now + 1), 0);
                        g_file_choose_multi_usb_file_st.dele_now++;
                    }
                }
                g_file_choose_multi_usb_file_st.dele_now = 0;
            }
            break;
        //lancaigang260330：检查复制文件是否已存在；
        case 0x1527:
            g_file_choose_data_st.stats = 1;
            memset(g_file_choose_data_st.name, 0, 128);
            strcat(g_file_choose_data_st.name, G_localnameset.local_info[G_localnameset.paga * 3 + g_file_choose_data_st.num].name);
            // printf("g_file_choose_data_st.name :%s\n", g_file_choose_data_st.name);
            memset(g_file_choose_data_st.Pname, 0, 128);
            sprintf(g_file_choose_data_st.Pname, "/%s/%s", G_localnameset.relativepath, G_localnameset.local_info[G_localnameset.paga * 3 + g_file_choose_data_st.num].name);
            for (lo_i = 0; lo_i < G_localnameset.sum; lo_i++){
                if (g_file_choose_multi_local_file_st.multi_fille_choosed[lo_i] == 1){
                    if (utils_check_copy_file_if_exist(lo_i, g_filelist_type_choose) == 1){
                        lo_i = 9999;
                        break;
                    }
                }
            }
            if (lo_i == 9999){
                g_file_choose_data_st.stats = 0;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop2_num.val=15", strlen("pop2_num.val=15"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else{
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                usleep(10);
                // lancaigang260330: 显示进度条模式;
                utils_uart_send_string(g_uart_screen_fd, "wait_data.val=1", strlen("wait_data.val=1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "update_j.val=0", strlen("update_j.val=0"), 0, TRUE);
                usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
                // lancaigang260330: 记录本次复制的总文件数;
                g_file_choose_data_st.total = g_file_choose_multi_local_file_st.sum;
                g_file_choose_multi_local_file_st.dele_now = 0;
                for (lo_i = 0; lo_i < G_localnameset.sum; lo_i++){
                    if (g_file_choose_multi_local_file_st.multi_fille_choosed[lo_i] == 1){
                        printf("(89052-G_localnameset.sum + g_file_choose_multi_local_file_st.dele_now) :%d\n", (89052 - g_file_choose_multi_local_file_st.sum + g_file_choose_multi_local_file_st.dele_now + 1));
                        utils_copy_file_to_target(lo_i, g_filelist_type_choose, (89052 - g_file_choose_multi_local_file_st.sum + g_file_choose_multi_local_file_st.dele_now + 1), 0);
                        g_file_choose_multi_local_file_st.dele_now++;
                    }
                }
                g_file_choose_multi_local_file_st.dele_now = 0;
            }
            break;
        case 0x1528:
            g_file_choose_multi_local_file_st.sum = 0;
            memset(g_file_choose_multi_local_file_st.multi_fille_choosed, 0, 200);
            g_file_choose_multi_usb_file_st.sum = 0;
            memset(g_file_choose_multi_usb_file_st.multi_fille_choosed, 0, 200);
            if (g_filelist_type_choose == 1){
                utils_usb_fddir(G_UsbPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                usb_pthread_usbfile_choose_send("choose");
            }
            if (g_filelist_type_choose == 2){
                utils_local_fddir(G_LocalPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                Usb_pthread_localchooseSend("choose");
            }
            break;
        case 0x1529:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "vis banx,1", strlen("vis banx,1"), 0, TRUE);
            usleep(10);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x1530:
            g_file_choose_multi_local_file_st.sum = 0;
            memset(g_file_choose_multi_local_file_st.multi_fille_choosed, 0, 200);
            g_file_choose_multi_usb_file_st.sum = 0;
            memset(g_file_choose_multi_usb_file_st.multi_fille_choosed, 0, 200);
            if (g_filelist_type_choose == 1){
                utils_usb_fddir(G_UsbPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                usb_pthread_usbfile_choose_send("choose");
            }
            if (g_filelist_type_choose == 2){
                utils_local_fddir(G_LocalPath);
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page choose", strlen("page choose"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                Usb_pthread_localchooseSend("choose");
            }
            break;
        //lancaigang260330：文件已存在，弹窗，执行覆盖；
        case 0x1531:
            if (g_filelist_type_choose == 1){
                g_file_choose_data_st.stats = 1;
                //lcg260407: 屏蔽进度条模式, 保留转圈圈等待页面;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                usleep(10);
                // // lancaigang260330: 显示进度条模式;
                // utils_uart_send_string(g_uart_screen_fd, "wait_data.val=1", strlen("wait_data.val=1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "update_j.val=0", strlen("update_j.val=0"), 0, TRUE);
                // usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
                // lancaigang260330: 记录本次复制的总文件数;
                g_file_choose_data_st.total = g_file_choose_multi_usb_file_st.sum;
                g_file_choose_multi_usb_file_st.dele_now = 0;
                for (lo_i = 0; lo_i < G_usbnameset.sum; lo_i++){
                    if (g_file_choose_multi_usb_file_st.multi_fille_choosed[lo_i] == 1){
                        printf("(89052-G_usbnameset.sum + g_file_choose_multi_usb_file_st.dele_now) :%d\n", (89052 - g_file_choose_multi_usb_file_st.sum + g_file_choose_multi_usb_file_st.dele_now + 1));
                        utils_copy_file_to_target(lo_i, g_filelist_type_choose, (89052 - g_file_choose_multi_usb_file_st.sum + g_file_choose_multi_usb_file_st.dele_now + 1), 1);
                        g_file_choose_multi_usb_file_st.dele_now++;
                    }
                }
                g_file_choose_multi_usb_file_st.dele_now = 0;
            }
            if (g_filelist_type_choose == 2){
                g_file_choose_data_st.stats = 1;
                //lcg260407: 屏蔽进度条模式, 保留转圈圈等待页面;
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
                usleep(10);
                // // lancaigang260330: 显示进度条模式;
                // utils_uart_send_string(g_uart_screen_fd, "wait_data.val=1", strlen("wait_data.val=1"), 0, TRUE);
                // usleep(10);
                // utils_uart_send_string(g_uart_screen_fd, "update_j.val=0", strlen("update_j.val=0"), 0, TRUE);
                // usleep(10);
                pthread_mutex_unlock(&g_uart_screen_lock);
                // lancaigang260330: 记录本次复制的总文件数;
                g_file_choose_data_st.total = g_file_choose_multi_local_file_st.sum;
                g_file_choose_multi_local_file_st.dele_now = 0;
                for (lo_i = 0; lo_i < G_localnameset.sum; lo_i++){
                    if (g_file_choose_multi_local_file_st.multi_fille_choosed[lo_i] == 1){
                        printf("(89052-G_localnameset.sum + g_file_choose_multi_local_file_st.dele_now) :%d\n", (89052 - g_file_choose_multi_local_file_st.sum + g_file_choose_multi_local_file_st.dele_now + 1));
                        utils_copy_file_to_target(lo_i, g_filelist_type_choose, (89052 - g_file_choose_multi_local_file_st.sum + g_file_choose_multi_local_file_st.dele_now + 1), 0);
                        g_file_choose_multi_local_file_st.dele_now++;
                    }
                }
                g_file_choose_multi_local_file_st.dele_now = 0;
            }
            break;
        case 0x1532:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page history", strlen("page history"), 0, TRUE);
            usleep(10);
            pthread_mutex_unlock(&g_uart_screen_lock);
            Usb_pthread_hisSend("history");
            break;
        case 0x1533:
            g_file_choose_multi_history_file_st.dele_now = 0;
            for (lo_i = 0; lo_i < G_hisnameset.sum; lo_i++){
                // printf("lo_i :%d\n", lo_i);
                // printf("G_hisnameset.sum :%d\n", G_hisnameset.sum);
                if (g_file_choose_multi_history_file_st.multi_fille_choosed[lo_i] == 1){
                    utils_delete_hisdata(lo_i - g_file_choose_multi_history_file_st.dele_now);
                    g_file_choose_multi_history_file_st.dele_now++;
                }
            }
            g_file_choose_multi_history_file_st.dele_now = 0;
            usleep(100);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page history", strlen("page history"), 0, TRUE);
            usleep(10);
            pthread_mutex_unlock(&g_uart_screen_lock);
            Usb_pthread_hisSend("history");
            break;
        case 0x1534:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "system.sys_data.val=1", strlen("system.sys_data.val=1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page system", strlen("page system"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "b0.pic=28", strlen("b0.pic=28"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "b3.pic=26", strlen("b3.pic=26"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "system.pic=299", strlen("system.pic=299"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis temname,0", strlen("vis temname,0"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis time,0", strlen("vis time,0"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis b5,0", strlen("vis b5,0"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis b6,1", strlen("vis b6,1"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis b7,1", strlen("vis b7,1"), 0, TRUE);
            // usleep(10);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x1535: // 恢复出厂
            utils_system_log("[FACTORY-RESET] 用户触发恢复出厂设置, addr=0x1535"); //lcg260408: 记录恢复出厂设置;
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            // memset(lo_uart_send_buffer, 0, 256);
            // strcat(lo_uart_send_buffer, "{\"id\":52139,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"G28\"}}");
            // websocket_pthread_client_send(lo_uart_send_buffer);
            // memset(G_MachineName, 0, 32);
            // strcat(G_MachineName, "ARCO");
            // g_screensaver_set_wait_time = 120; // 10分钟
            main_reset_factory_default_config_file();                                               // 重置
            //lcg260408: 修复恢复出厂未重置use_conf_update.txt导致误入教程逻辑;
            main_reset_firmware_update_config_file(0);
            G_first_teach = 0;
            utils_system_log("[FACTORY-RESET] 已重置use_conf_update.txt, G_first_teach=%d", G_first_teach);
            utils_Global_Control(G_MachineName, strlen(G_MachineName), 2, 2); // 更新所有页面的机台名字
            utils_local_fddir(G_LocalPath);
            sleep(1);
            for (lo_i = 0; lo_i < G_localnameset.sum; lo_i++){
                if (strcmp(G_localnameset.local_info[lo_i].type, "folder") == 0){
                    memset(lo_uart_send_buffer, 0, 256);
                    sprintf(lo_uart_send_buffer, "{\"id\":78131,\"method\":\"server.files.delete_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s\",\"force\":true}}", G_localnameset.local_info[lo_i].name);
                    websocket_pthread_client_send(lo_uart_send_buffer);
                }
                else{
                    memset(lo_uart_send_buffer, 0, 256);
                    sprintf(lo_uart_send_buffer, "{\"id\":47171,\"method\":\"server.files.delete_file\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s\"}}", G_localnameset.local_info[lo_i].name);
                    websocket_pthread_client_send(lo_uart_send_buffer);
                }
            }
            sleep(1);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":99272,\"method\":\"server.history.reset_totals\",\"jsonrpc\":\"2.0\"}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":12394,\"method\":\"server.history.delete_job\",\"jsonrpc\":\"2.0\",\"params\":{\"all\":true}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(3);
            #if MAIN_VERSION == MKS_VERSION
            // 定义要执行的shell命令//////////////////
            char L_path_rm[256] = {0};
            sprintf(L_path_rm, "rm %s", "/home/mks/printer_data/gcodes/FDM_TEST.gcode");
            const char *command_rm = L_path_rm;
            printf("command:%s\n", command_rm);
            // 执行shell命令
            system(command_rm);
            sleep(1);
            system("rm /home/mks/printer_data/gcodes/Chroma_Kit_TEST.gcode");
            sleep(1);
            char L_path[256] = {0};
            sprintf(L_path, "cp -f %s %s", "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.gcode", "/home/mks/printer_data/gcodes/");
            const char *command = L_path;
            printf("command:%s\n", command);
            // 执行shell命令
            system(command);
            sleep(1);
            system("cp -f /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/Chroma_Kit_TEST.gcode /home/mks/printer_data/gcodes/");
            sleep(1);
            #else
            // 定义要执行的shell命令//////////////////
            char L_path_rm[256] = {0};
            sprintf(L_path_rm, "rm %s", "/home/prz/printer_data/gcodes/FDM_TEST.gcode");
            const char *command_rm = L_path_rm;
            printf("command:%s\n", command_rm);
            // 执行shell命令
            system(command_rm);
            sleep(1);
            system("rm /home/prz/printer_data/gcodes/Chroma_Kit_TEST.gcode");
            sleep(1);
            char L_path[256] = {0};
            sprintf(L_path, "cp -f %s %s", "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.gcode", "/home/prz/printer_data/gcodes/");
            const char *command = L_path;
            printf("command:%s\n", command);
            // 执行shell命令
            system(command);
            sleep(1);
            system("cp -f /home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/Chroma_Kit_TEST.gcode /home/prz/printer_data/gcodes/");
            sleep(1);
            #endif
            system("sync");
            sleep(1);
            wifi_manage_pthread_clear_all_exist_wifi();
            sleep(5);
            pthread_mutex_lock(&g_uart_screen_lock);
            // memset(lo_uart_send_buffer, 0, 256);
            // sprintf(lo_uart_send_buffer, "system.time.txt=\"%d min\"", (g_screensaver_set_wait_time / 12) > 0 ? g_screensaver_set_wait_time / 12 : 10);
            // utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "system.sys_data.val=0", strlen("system.sys_data.val=0"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "page system", strlen("page system"), 0, TRUE);
            //lcg260408: 恢复出厂设置时设置lifting页面控制变量, val=3跳过lifting引导避免Z抬升撞顶;
            utils_uart_send_string(g_uart_screen_fd, "lifting.firstnum.val=3", strlen("lifting.firstnum.val=3"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page first", strlen("page first"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            utils_system_log("[FACTORY-RESET] 设置lifting.firstnum.val=3(跳过lifting), 跳转page first");
            break;
        case 0x1536: // 删除本地文件记录
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            utils_local_fddir(G_LocalPath);
            sleep(1);
            for (lo_i = 0; lo_i < G_localnameset.sum; lo_i++){
                if (strcmp(G_localnameset.local_info[lo_i].type, "folder") == 0){
                    memset(lo_uart_send_buffer, 0, 256);
                    sprintf(lo_uart_send_buffer, "{\"id\":78131,\"method\":\"server.files.delete_directory\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s\",\"force\":true}}", G_localnameset.local_info[lo_i].name);
                    websocket_pthread_client_send(lo_uart_send_buffer);
                }
                else{
                    memset(lo_uart_send_buffer, 0, 256);
                    sprintf(lo_uart_send_buffer, "{\"id\":47171,\"method\":\"server.files.delete_file\",\"jsonrpc\":\"2.0\",\"params\":{\"path\":\"gcodes/%s\"}}", G_localnameset.local_info[lo_i].name);
                    websocket_pthread_client_send(lo_uart_send_buffer);
                }
            }
            sleep(1);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":99272,\"method\":\"server.history.reset_totals\",\"jsonrpc\":\"2.0\"}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":12394,\"method\":\"server.history.delete_job\",\"jsonrpc\":\"2.0\",\"params\":{\"all\":true}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":11111,\"method\":\"server.history.list\",\"jsonrpc\":\"2.0\",\"params\":{\"limit\":50}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(3);
            #if MAIN_VERSION == MKS_VERSION
            // 定义要执行的shell命令///////////////////////////////////
            char L_path_rm_2[256] = {0};
            sprintf(L_path_rm_2, "rm %s", "/home/mks/printer_data/gcodes/FDM_TEST.gcode");
            const char *command_rm_2 = L_path_rm_2;
            printf("command:%s\n", command_rm_2);
            // 执行shell命令
            system(command_rm_2);
            sleep(1);
            system("rm /home/mks/printer_data/gcodes/Chroma_Kit_TEST.gcode");
            sleep(1);
            char L_path_2[256] = {0};
            sprintf(L_path_2, "cp -f %s %s", "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.gcode", "/home/mks/printer_data/gcodes/");
            const char *command_2 = L_path_2;
            printf("command:%s\n", command_2);
            // 执行shell命令
            system(command_2);
            sleep(1);
            system("cp -f /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/Chroma_Kit_TEST.gcode /home/mks/printer_data/gcodes/");
            sleep(1);
            if (checkFile("/home/mks/hdlDat/DriveCodeFile.dat") != 1 && checkFile("/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat") != 0){
                system("cp /home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat /home/mks/hdlDat/DriveCodeFile.dat");
            }
            sleep(1);
            #else
            // 定义要执行的shell命令///////////////////////////////////
            char L_path_rm_2[256] = {0};
            sprintf(L_path_rm_2, "rm %s", "/home/prz/printer_data/gcodes/FDM_TEST.gcode");
            const char *command_rm_2 = L_path_rm_2;
            printf("command:%s\n", command_rm_2);
            // 执行shell命令
            system(command_rm_2);
            sleep(1);
            system("rm /home/prz/printer_data/gcodes/Chroma_Kit_TEST.gcode");
            sleep(1);
            char L_path_2[256] = {0};
            sprintf(L_path_2, "cp -f %s %s", "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/FDM_TEST.gcode", "/home/prz/printer_data/gcodes/");
            const char *command_2 = L_path_2;
            printf("command:%s\n", command_2);
            // 执行shell命令
            system(command_2);
            sleep(1);
            system("cp -f /home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/Chroma_Kit_TEST.gcode /home/prz/printer_data/gcodes/");
            sleep(1);
            if (checkFile("/home/prz/hdlDat/DriveCodeFile.dat") != 1 && checkFile("/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat") != 0){
                system("cp /home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/DriveCodeFile.dat /home/prz/hdlDat/DriveCodeFile.dat");
            }
            sleep(1);
            #endif
            system("sync");
            sleep(5);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "system.sys_data.val=1", strlen("system.sys_data.val=1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page system", strlen("page system"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "b0.pic=28", strlen("b0.pic=28"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "b3.pic=26", strlen("b3.pic=26"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "system.pic=299", strlen("system.pic=299"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis temname,0", strlen("vis temname,0"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis time,0", strlen("vis time,0"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis b5,0", strlen("vis b5,0"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis b6,1", strlen("vis b6,1"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "vis b7,1", strlen("vis b7,1"), 0, TRUE);
            // usleep(10);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x1537:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "pop_num.val=13", strlen("pop_num.val=13"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "resume.y=350", strlen("resume.y=350"), 0, TRUE);
            // usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "but.y=326", strlen("but.y=326"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x1538:
            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "page home");
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x1539:
            pthread_mutex_lock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "page info");
            utils_uart_send_string(g_uart_screen_fd, lo_uart_send_buffer, strlen(lo_uart_send_buffer), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x153A:
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":16785,\"method\":\"printer.emergency_stop\",\"jsonrpc\":\"2.0\"}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            g_klipper_abnormal_state_code = -6;
            break;
        case 0x153B:
            clean_plr_data();
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "pop_num.val=12", strlen("pop_num.val=12"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            sleep(5);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":12567,\"method\":\"server.info\",\"jsonrpc\":\"2.0\"}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x153C:
            if (G_AMSstate == 1){
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=21", strlen("pop_num.val=21"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            else{
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
                usleep(10);
                utils_uart_send_string(g_uart_screen_fd, "pop_num.val=20", strlen("pop_num.val=20"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
            }
            break;
        case 0x153D:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page tool", strlen("page tool"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            break;
        case 0x153E:
            G_ams_ui_state = 0;
            if (G_printplan_states == 1){
                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 2){
                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3 + 1;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 1);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 3){
                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3 + 2;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 2);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 4){
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3;
                Usb_pthread_localSkip(G_localnameset.paga * 3);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 5){
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3 + 1;
                Usb_pthread_localSkip(G_localnameset.paga * 3 + 1);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 6){
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3 + 2;
                Usb_pthread_localSkip(G_localnameset.paga * 3 + 2);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 7){
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 8){
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3 + 1;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 1);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 9){
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3 + 2;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 2);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            break;
        case 0x1541:
            if (G_printplan_states == 1){
                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 2){
                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3 + 1;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 1);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 3){
                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3 + 2;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 2);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 4){
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3;
                Usb_pthread_localSkip(G_localnameset.paga * 3);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 5){
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3 + 1;
                Usb_pthread_localSkip(G_localnameset.paga * 3 + 1);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 6){
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3 + 2;
                Usb_pthread_localSkip(G_localnameset.paga * 3 + 2);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 7){
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 8){
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3 + 1;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 1);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 9){
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3 + 2;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 2);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "printplan.au.pic=169", strlen("printplan.au.pic=169"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            colorSet.Auto_Replace_state = 0;
            writeToJsonFile();
            usleep(10);
            break;
        case 0x1542:
            if (G_printplan_states == 1){
                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 2){
                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3 + 1;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 1);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 3){
                // printf("usb1\n");
                G_usbnameset.printing = G_usbnameset.paga * 3 + 2;
                Usb_pthread_usbSkip(G_usbnameset.paga * 3 + 2);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 4){
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3;
                Usb_pthread_localSkip(G_localnameset.paga * 3);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 5){
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3 + 1;
                Usb_pthread_localSkip(G_localnameset.paga * 3 + 1);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 6){
                // printf("local\n");
                G_localnameset.printing = G_localnameset.paga * 3 + 2;
                Usb_pthread_localSkip(G_localnameset.paga * 3 + 2);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 7){
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 8){
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3 + 1;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 1);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            if (G_printplan_states == 9){
                // printf("his\n");
                G_hisnameset.printing = G_hisnameset.paga * 3 + 2;
                Usb_pthread_hisSkip(G_hisnameset.paga * 3 + 2);
                g_thumb_picture_send_flag = 0;
                G_CmdData.states = 0;
            }
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "printplan.au.pic=168", strlen("printplan.au.pic=168"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            colorSet.Auto_Replace_state = 1;
            writeToJsonFile();
            usleep(10);
            break;
        case 0x1543:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "her_data.val=2", strlen("her_data.val=2"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page herdware", strlen("page herdware"), 0, TRUE);
            usleep(10);
            pthread_mutex_unlock(&g_uart_screen_lock);
            websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
            break;
        case 0x1544:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=24", strlen("popup1.pop_num.val=24"), 0, TRUE);
            usleep(10);
            pthread_mutex_unlock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":35007,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(1);
            // websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
            usleep(50);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=0\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            usleep(50);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        case 0x1545:
            pthread_mutex_lock(&g_uart_screen_lock);
            utils_uart_send_string(g_uart_screen_fd, "her_data.val=2", strlen("her_data.val=2"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "page herdware", strlen("page herdware"), 0, TRUE);
            usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "vis cut2_pic,1", strlen("vis cut2_pic,1"), 0, TRUE);
            pthread_mutex_unlock(&g_uart_screen_lock);
            memset(lo_uart_send_buffer, 0, 256);
            sprintf(lo_uart_send_buffer, "{\"id\":35007,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            sleep(1);
            // websocket_pthread_client_send(g_moonraker_subscribe_printer_info);
            usleep(50);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"SET_HEATER_TEMPERATURE HEATER=extruder TARGET=0\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            usleep(50);
            memset(lo_uart_send_buffer, 0, 256);
            strcat(lo_uart_send_buffer, "{\"id\":47344,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"M84\"}}");
            websocket_pthread_client_send(lo_uart_send_buffer);
            break;
        default:
            break;
        }
    }




    if (*cmd == 0xAB){
        PRZ_LOG_PINK("=====UART RX DATA: 0xAB");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0xAB %04X", lo_cmd_addres);
        // uint8_t frameData_payload_dataJSON[512] = {0};
        switch (lo_cmd_addres){
            case 0x0000:
                // sprintf(frameData_payload_dataJSON, "{\"Cluster_ID\":0,\"Command\":6003,\"Data\": {\"ImageId\": \"0\"}}");
                //  模拟升级AMS主板固件；json数据
                // UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON), frameData_payload_dataJSON);
                break;
            case 0x0001:
                G_version_update.states = 0;
                main_system_save_user_config();
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                break;
            case 0x0002:
                G_version_update.states = 0;
                main_system_save_user_config();
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                break;
            case 0x0003:
                G_version_update.states = 0;
                main_system_save_user_config();
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page printerinfo", strlen("page printerinfo"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            default:
                break;
        }
    }




    if (*cmd == 0xAC){
        PRZ_LOG_PINK("=====UART RX DATA: 0xAC");
        cmd++;
        lo_cmd_addres = ((*cmd++ << 8));
        lo_cmd_addres |= *cmd++;
        PRZ_LOG_PINK("=====UART RX DATA: 0xAC %04X", lo_cmd_addres);
        // uint8_t frameData_payload_dataJSON[512] = {0};
        switch (lo_cmd_addres){
            case 0x0001:
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page printerinfo", strlen("page printerinfo"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                //lcg260408: 页面切换时刷新状态栏控件(pams/pusb/pconn);
                utis_pusbams_state();
                break;
            case 0x0002:
                UDSClient_filedown();
                break;
            case 0x0201:
                pthread_mutex_lock(&g_uart_screen_lock);
                utils_uart_send_string(g_uart_screen_fd, "page update_check", strlen("page update_check"), 0, TRUE);
                pthread_mutex_unlock(&g_uart_screen_lock);
                break;
            default:
                break;
        }
    }
}


/*
*********************************************************************
作者: lancaigang260324
文件: Uart_pthread.c
函数: uart_pthread_init
功能: 串口通信主线程函数, 负责循环读取串口屏数据并分发处理
参数:
  - arg : pthread 传入参数 (未使用)
返回値: void*
  - NULL : 线程退出 (实际不退出, 内部永久循环)
说明:
  升级过程中暂停串口收发, 避免干扰升级流程;
  图片发送期间跳过数据读取;
  使用带超时的读取函数, 超时 300ms;
  屏保唤醒时先发送 dim=100 恢复亮度;
  读取到数据后调用 uart_pthread_dispatch_cmd 进行命令解析.
*********************************************************************
*/
void *uart_pthread_init(void *arg)
{
    int lo_rx_count, lo_n;                   //lancaigang260324: lo_rx_count=读取字节数, n=循环索引;
    int lo_time_count = 0;                   //lancaigang260324: 计时变量 (未使用);
    char lo_rx_buffer_str[100] = {0};       //lancaigang260324: 串口接收缓冲区;
    char lo_send_buffer[250];              //lancaigang260324: 发送缓冲区;
    while (1){
        // lancaigang260324: 升级过程中暂停串口收发, 避免干扰升级流程;
        if (g_updating_process_flag == 1){
            usleep(5000);
            continue;
        }
        // lancaigang260324: 非图片发送状态时才读取串口数据;
        if (g_thumb_picture_send_flag != 1){
            usleep(10);
            // lancaigang260324: 带超时读取串口数据, 超时 300ms;
            if ((lo_rx_count = utils_fd_read_buffer_with_timeout(g_uart_screen_fd, lo_rx_buffer_str, sizeof(lo_rx_buffer_str), 300)) > 0){
                // lancaigang260330: 判断是否为触摸事件 (TJC 触摸事件首字节 0x65), 只有触摸事件才重置屏保计时;
                int lo_is_touch_event = (lo_rx_buffer_str[0] == 0x65);
                if (lo_is_touch_event && g_screensaver_wait_time_count == g_screensaver_set_wait_time){
                    // lancaigang260330: 触摸唤醒屏保, 恢复屏幕亮度;
                    //PRZ_LOG_DEBUG("g_screensaver_wait_time_count == g_screensaver_set_wait_time: screensaver wake up");
                    //PRZ_LOG_DEBUG("g_screensaver_set_wait_time=%d", g_screensaver_set_wait_time);
                    pthread_mutex_lock(&g_uart_screen_lock);
                    utils_uart_send_string(g_uart_screen_fd, "dim=100", strlen("dim=100"), 0, TRUE);
                    pthread_mutex_unlock(&g_uart_screen_lock);
                    g_screensaver_wait_time_count = 0;
                }
                else if (lo_is_touch_event){
                    // lancaigang260330: 触摸事件重置屏保计时;
                    g_screensaver_wait_time_count = 0;
                    //PRZ_LOG_DEBUG("g_screensaver_wait_time_count: %d", g_screensaver_wait_time_count);
                    //PRZ_LOG_DEBUG("g_screensaver_set_wait_time: %d", g_screensaver_set_wait_time);
                    printf("=====lo_rx_count : %d\r\n", lo_rx_count);         //lancaigang260324: 调试输出接收字节数;
                    printf("=====lo_rx_buffer_str:\r\n");                    //lancaigang260324: 调试输出接收数据;
                    for (lo_n = 0; lo_n < lo_rx_count; lo_n++){
                        printf("%02X ", lo_rx_buffer_str[lo_n]);
                        //PRZ_LOGI("%02X ", lo_rx_buffer_str[lo_n]);
                    }
                    printf("\r\n");
                    PRZ_LOG_PINK("=====UART RX DATA : %d", lo_rx_count);
                    char *Lo_cmd = lo_rx_buffer_str;                //lancaigang260324: 获取命令指针;
                    //lancaigang260324: 调用命令解析函数;
                    uart_pthread_dispatch_cmd(Lo_cmd);
                    memset(lo_rx_buffer_str, 0, sizeof(lo_rx_buffer_str));  //lancaigang260324: 清空接收缓冲区;
                }
                else{
                    // lancaigang260330: 非触摸数据 (如错误返回码 0x02 FF FF FF), 不重置屏保计时, 仍进行命令解析;
                    printf("=====lo_rx_count : %d\r\n", lo_rx_count);         //lancaigang260324: 调试输出接收字节数;
                    printf("=====lo_rx_buffer_str:\r\n");                    //lancaigang260324: 调试输出接收数据;
                    for (lo_n = 0; lo_n < lo_rx_count; lo_n++){
                        printf("%02X ", lo_rx_buffer_str[lo_n]);
                        //PRZ_LOGI("%02X ", lo_rx_buffer_str[lo_n]);
                    }
                    printf("\r\n");
                    PRZ_LOG_PINK("=====UART RX DATA : %d", lo_rx_count);
                    char *Lo_cmd = lo_rx_buffer_str;                //lancaigang260324: 获取命令指针;
                    //lancaigang260324: 调用命令解析函数;
                    uart_pthread_dispatch_cmd(Lo_cmd);
                    memset(lo_rx_buffer_str, 0, sizeof(lo_rx_buffer_str));  //lancaigang260324: 清空接收缓冲区;
                }
            }
        }
        usleep(5000);               //lancaigang260324: 线程休眠 5ms;
        if (lo_time_count < 1000){
            lo_time_count++;
        }
    }
}








