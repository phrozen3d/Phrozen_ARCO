/*
*********************************************************************
作者: lancaigang260324
文件: prz_reprint.c
功能: 3D打印机断电续打功能模块
       本文件实现了打印机断电恢复(Power Loss Recovery, PLR)的完整功能，
       确保打印任务在意外断电后能够从中断点继续打印。

       主要功能包括:
       1) 续打数据获取 - get_plr_data()收集当前打印状态信息
       2) 续打数据保存 - save_plr_data()将状态数据以JSON格式持久化存储
       3) 续打数据加载 - load_plr_data()从文件恢复断电前的打印状态
       4) 续打数据清理 - clean_plr_data()清除已完成的续打记录
       5) 续打执行流程 - start_plr_print()执行完整的断电恢复打印流程
       6) 图片显示处理 - Continue_playing_pthread_pic()处理续打时的UI图片显示
       7) G代码执行接口 - run_a_gcode()通过WebSocket发送G代码指令
       8) 后台保存线程 - reprint_pthread()周期性保存打印状态

       数据存储采用双文件轮替机制(A/B文件)，确保数据可靠性。
       恢复时选择较早保存点的文件，保证打印不丢失层。

       依赖库: cJSON(JSON解析)、pthread(多线程)
       依赖模块: Global.h、WebSocket通信、串口屏通信
*********************************************************************
*/

// lancaigang260324: 引入全局头文件，包含所有公共定义和外部模块接口;
#include "Global.h"

// lancaigang260324: 续打数据全局结构体，存储断电续打所需的所有打印状态信息;
MKS_REPRINT_DATA plr_data;

// lancaigang260324: 根据主板版本定义不同的续打数据文件路径;
#if MAIN_VERSION == MKS_VERSION
// lancaigang260324: MKS版本的默认续打数据文件路径;
#define PLR_DATA_FILE_PATH_DEFAULT "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/plr_data_default.json"
// lancaigang260324: MKS版本的A备份文件路径;
#define PLR_DATA_FILE_PATH_A "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/plr_data_A.json"
// lancaigang260324: MKS版本的B备份文件路径;
#define PLR_DATA_FILE_PATH_B "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/plr_data_B.json"
#else
// lancaigang260324: PRZ版本的默认续打数据文件路径;
#define PLR_DATA_FILE_PATH_DEFAULT "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/plr_data_default.json"
// lancaigang260324: PRZ版本的A备份文件路径;
#define PLR_DATA_FILE_PATH_A "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/plr_data_A.json"
// lancaigang260324: PRZ版本的B备份文件路径;
#define PLR_DATA_FILE_PATH_B "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/plr_data_B.json"
#endif

// lancaigang260324: 当前续打数据保存路径，采用A/B轮替策略保存，恢复时选择较早保存点的文件;
char plr_data_save_path[128] = PLR_DATA_FILE_PATH_A;

// lancaigang260324: 续打文件操作互斥锁，保护文件读写的线程安全;
pthread_mutex_t plr_file_mutex;







/*
*********************************************************************
作者: lancaigang260324
文件: prz_reprint.c
函数: get_plr_data
功能: 获取当前打印状态并存储到续打数据结构体
参数: 无
返回值: void - 无返回值
说明:
  主逻辑:
  1) 加锁保护数据操作
  2) 清空plr_data结构体
  3) 从全局打印数据g_in_printing_data_st复制各项状态信息
  4) 输出调试信息显示获取的数据内容
  5) 切换下次保存使用的文件路径(A/B轮替)
  6) 解锁释放互斥量
*********************************************************************
*/
void get_plr_data()
{
    // lancaigang260324: 加锁保护续打数据操作;
    pthread_mutex_lock(&plr_file_mutex);

    // lancaigang260324: 清空续打数据结构体;
    memset(&plr_data, 0, sizeof(plr_data));
    // lancaigang260324: 复制打印文件名;
    strcpy(plr_data.print_file_name, g_in_printing_data_st.Print_name);
    // lancaigang260324: 输出当前打印文件路径调试信息;
    printf("print_file_path: %s\n", g_in_printing_data_st.print_file_path);
    // lancaigang260324: 复制打印文件路径;
    strcpy(plr_data.print_file_path, g_in_printing_data_st.print_file_path);
    // lancaigang260324: 标记需要续打;
    plr_data.if_need_reprint = true;
    // lancaigang260324: 保存当前文件读取位置;
    plr_data.file_position = g_in_printing_data_st.file_position;
    // lancaigang260324: 保存当前挤出机实际温度作为目标温度;
    plr_data.extruder_target = g_in_printing_data_st.extruder_data;
    // lancaigang260324: 保存当前热床实际温度作为目标温度;
    plr_data.heater_bed_target = g_in_printing_data_st.heater_data;
    // lancaigang260324: 保存X轴当前位置;
    plr_data.x_position = g_in_printing_data_st.x_position;
    // lancaigang260324: 保存Y轴当前位置;
    plr_data.y_position = g_in_printing_data_st.y_position;
    // lancaigang260324: 保存Z轴当前位置;
    plr_data.z_position = g_in_printing_data_st.z_position;
    // lancaigang260324: 保存E轴(挤出机)当前位置;
    plr_data.e_position = g_in_printing_data_st.e_position;
    // lancaigang260324: 保存挤出机绝对/相对模式标志;
    plr_data.absolute_e = g_in_printing_data_st.absolute_e;

    // lancaigang260324: 输出获取到的续打数据调试信息;
    printf("\n========获取续打数据为==============\n");
    printf("if_need_reprint: %d\n", plr_data.if_need_reprint);
    printf("print_file_name: %s\n", plr_data.print_file_name);
    printf("print_file_path: %s\n", plr_data.print_file_path);
    printf("file_position: %d\n", plr_data.file_position);
    printf("extruder_target: %d\n", plr_data.extruder_target);
    printf("heater_bed_target: %d\n", plr_data.heater_bed_target);
    printf("x_position: %.3f\n", plr_data.x_position);
    printf("y_position: %.3f\n", plr_data.y_position);
    printf("z_position: %.3f\n", plr_data.z_position);
    printf("e_position: %.3f\n", plr_data.e_position);
    printf("absolute_e: %d\n", plr_data.absolute_e);

    // lancaigang260324: A/B文件轮替逻辑，当前为A则下次用B，反之亦然;
    if (strcmp(plr_data_save_path, PLR_DATA_FILE_PATH_A) == 0)
    {
        printf("使用B文件保存\n");
        strcpy(plr_data_save_path, PLR_DATA_FILE_PATH_B);
    }
    else
    {
        printf("使用A文件保存\n");
        strcpy(plr_data_save_path, PLR_DATA_FILE_PATH_A);
    }
    // lancaigang260324: 解锁释放互斥量;
    pthread_mutex_unlock(&plr_file_mutex);
}

/*
*********************************************************************
作者: lancaigang260324
文件: prz_reprint.c
函数: save_plr_data
功能: 将续打数据以JSON格式保存到文件
参数: 无
返回值: void - 无返回值
说明:
  主逻辑:
  1) 加锁保护文件操作
  2) 创建cJSON对象并填充所有续打数据字段
  3) 将JSON对象转换为格式化字符串
  4) 写入到轮替文件中并刷新缓冲区
  5) 释放JSON对象和字符串内存
  6) 解锁释放互斥量
*********************************************************************
*/
void save_plr_data()
{
    // lancaigang260324: 加锁保护文件写入操作;
    pthread_mutex_lock(&plr_file_mutex);

    // lancaigang260324: 创建空的JSON根对象;
    cJSON *root = cJSON_CreateObject();

    // lancaigang260324: 添加续打标志字段;
    cJSON_AddItemToObject(root, "if_need_reprint", cJSON_CreateBool(plr_data.if_need_reprint));
    // lancaigang260324: 添加打印文件名字段;
    cJSON_AddItemToObject(root, "print_file_name", cJSON_CreateString(plr_data.print_file_name));
    // lancaigang260324: 添加打印文件路径字段;
    cJSON_AddItemToObject(root, "print_file_path", cJSON_CreateString(plr_data.print_file_path));
    // lancaigang260324: 添加文件位置字段;
    cJSON_AddItemToObject(root, "file_position", cJSON_CreateNumber(plr_data.file_position));
    // lancaigang260324: 添加挤出机目标温度字段;
    cJSON_AddItemToObject(root, "extruder_target", cJSON_CreateNumber(plr_data.extruder_target));
    // lancaigang260324: 添加热床目标温度字段;
    cJSON_AddItemToObject(root, "heater_bed_target", cJSON_CreateNumber(plr_data.heater_bed_target));
    // lancaigang260324: 添加X轴位置字段;
    cJSON_AddItemToObject(root, "x_position", cJSON_CreateNumber(plr_data.x_position));
    // lancaigang260324: 添加Y轴位置字段;
    cJSON_AddItemToObject(root, "y_position", cJSON_CreateNumber(plr_data.y_position));
    // lancaigang260324: 添加Z轴位置字段，预留0.2mm安全高度;
    cJSON_AddItemToObject(root, "z_position", cJSON_CreateNumber(plr_data.z_position + 0.2));
    // lancaigang260324: 添加E轴位置字段;
    cJSON_AddItemToObject(root, "e_position", cJSON_CreateNumber(plr_data.e_position));
    // lancaigang260324: 添加挤出机绝对模式标志字段;
    cJSON_AddItemToObject(root, "absolute_e", cJSON_CreateBool(plr_data.absolute_e));

    // lancaigang260324: 将JSON对象转换为格式化字符串;
    char *jsonString = cJSON_Print(root);

    // lancaigang260324: 打开文件准备写入;
    FILE *plr_file = fopen(plr_data_save_path, "w");
    // lancaigang260324: 写入JSON字符串并检查结果;
    if (fprintf(plr_file, "%s", jsonString) < 0)
    {
        printf("Failed to write to file\n");
    }
    else
    {
        printf("Write to file successfully\n");
    }
    // lancaigang260324: 刷新文件缓冲区确保数据写入磁盘;
    fflush(plr_file);
    // lancaigang260324: 关闭文件;
    fclose(plr_file);

    // lancaigang260324: 释放JSON对象内存;
    cJSON_Delete(root);
    // lancaigang260324: 释放JSON字符串内存;
    free(jsonString);

    // lancaigang260324: 解锁释放互斥量;
    pthread_mutex_unlock(&plr_file_mutex);
}

/*
*********************************************************************
作者: lancaigang260324
文件: prz_reprint.c
函数: clean_plr_data
功能: 清除续打数据，将A/B文件恢复为默认内容
参数: 无
返回值: void - 无返回值
说明:
  主逻辑:
  1) 使用cp命令将默认文件复制到A文件
  2) 使用cp命令将默认文件复制到B文件
  3) 执行sync确保文件系统同步
  4) 重置续打标志为false
*********************************************************************
*/
void clean_plr_data()
{
    // lancaigang260324: 命令缓冲区;
    char cmd_buf[256];
    // lancaigang260324: 清空缓冲区并构建复制A文件的命令;
    memset(cmd_buf, 0, sizeof(cmd_buf));
    sprintf(cmd_buf, "cp -f %s %s", PLR_DATA_FILE_PATH_DEFAULT, PLR_DATA_FILE_PATH_A);
    // lancaigang260324: 执行系统命令复制默认文件到A;
    system(cmd_buf);

    // lancaigang260324: 清空缓冲区并构建复制B文件的命令;
    memset(cmd_buf, 0, sizeof(cmd_buf));
    sprintf(cmd_buf, "cp -f %s %s", PLR_DATA_FILE_PATH_DEFAULT, PLR_DATA_FILE_PATH_B);
    // lancaigang260324: 执行系统命令复制默认文件到B;
    system(cmd_buf);

    // lancaigang260324: 同步文件系统确保数据写入磁盘;
    system("sync");
    // lancaigang260324: 重置续打标志;
    plr_data.if_need_reprint = false;
}

/*
*********************************************************************
作者: lancaigang260324
文件: prz_reprint.c
函数: get_file_position
功能: 从JSON文件中读取file_position字段值
参数:
  - filepath : 要读取的JSON文件路径
返回值: int - 返回file_position值，失败返回-1，字段不存在返回0
说明:
  主逻辑:
  1) 加锁保护文件读取
  2) 打开文件并读取全部内容到内存
  3) 解锁释放互斥量
  4) 解析JSON数据
  5) 获取file_position字段值并返回
  6) 释放JSON对象和数据内存
*********************************************************************
*/
int get_file_position(const char *filepath)
{
    // lancaigang260324: 加锁保护文件读取操作;
    pthread_mutex_lock(&plr_file_mutex);
    // lancaigang260324: 以二进制读模式打开文件;
    FILE *file = fopen((char *)filepath, "rb");
    if (!file)
    {
        printf("Failed to open %s\n", filepath);
        return -1;
    }
    // lancaigang260324: 获取文件大小;
    fseek(file, 0, SEEK_END);
    long len = ftell(file);
    rewind(file);
    // lancaigang260324: 分配内存并读取文件内容;
    char *json_data = (char *)malloc(len + 1);
    fread(json_data, 1, len, file);
    json_data[len] = '\0';
    // lancaigang260324: 关闭文件;
    fclose(file);
    // lancaigang260324: 解锁释放互斥量;
    pthread_mutex_unlock(&plr_file_mutex);

    // lancaigang260324: 解析JSON数据;
    cJSON *json = cJSON_Parse(json_data);
    if (!json)
    {
        printf("Error parsing JSON\n");
        free(json_data);
        return -1;
    }

    // lancaigang260324: 获取file_position字段;
    cJSON *file_position = cJSON_GetObjectItem(json, "file_position");
    if (file_position != NULL)
    {
        printf("file_position: %d\n", file_position->valueint);
        // lancaigang260324: 释放资源并返回文件位置值;
        cJSON_Delete(json);
        free(json_data);
        return file_position->valueint;
    }
    else
    {
        // lancaigang260324: 字段不存在，释放资源并返回0;
        cJSON_Delete(json);
        free(json_data);
        printf("file_position not found\n");
        return 0;
    }
}

/*
*********************************************************************
作者: lancaigang260324
文件: prz_reprint.c
函数: run_a_gcode
功能: 通过WebSocket发送单条G代码指令到打印机
参数:
  - gcode : 要执行的G代码字符串
返回值: void - 无返回值
说明:
  主逻辑:
  1) 输出调试信息显示要执行的G代码
  2) 构建JSON-RPC格式的WebSocket消息
  3) 通过WebSocket客户端发送指令
*********************************************************************
*/
void run_a_gcode(char *gcode)
{
    // lancaigang260324: G代码发送缓冲区;
    char gcode_buf[200];
    // lancaigang260324: 输出调试信息;
    printf("%s\n", gcode);
    // lancaigang260324: 清空缓冲区并构建JSON-RPC格式消息;
    memset(gcode_buf, 0, sizeof(gcode_buf));
    sprintf(gcode_buf, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"%s\"}}", gcode);
    // lancaigang260324: 通过WebSocket发送G代码指令;
    websocket_pthread_client_send(gcode_buf);
}

/*
*********************************************************************
作者: lancaigang260324
文件: prz_reprint.c
函数: load_plr_data
功能: 从JSON文件加载续打数据到plr_data结构体
参数: 无
返回值: void - 无返回值
说明:
  主逻辑:
  1) 读取A/B文件的file_position确定使用哪个文件
  2) 选择较早保存点的文件(file_position较小者)
  3) 读取选中文件的全部内容
  4) 解析JSON并提取所有续打数据字段
  5) 根据挤出机模式设置M82/M83
  6) 输出加载的续打数据调试信息
*********************************************************************
*/
void load_plr_data()
{
    // lancaigang260324: 获取A文件的文件位置;
    int file_position_A = get_file_position(PLR_DATA_FILE_PATH_A);
    // lancaigang260324: 获取B文件的文件位置;
    int file_position_B = get_file_position(PLR_DATA_FILE_PATH_B);

    // lancaigang260324: 文件路径缓冲区;
    char filepath[200];
    // lancaigang260324: 选择使用哪个文件进行恢复;
    if (file_position_A != 0 && file_position_B != 0)
    {
        // lancaigang260324: 两个文件都有数据，选择较早保存点的文件;
        if (file_position_A < file_position_B)
            strcpy(filepath, PLR_DATA_FILE_PATH_A);
        else
            strcpy(filepath, PLR_DATA_FILE_PATH_B);
    }
    else if (file_position_A != 0 && file_position_B == 0)
    {
        // lancaigang260324: 只有A文件有数据;
        strcpy(filepath, PLR_DATA_FILE_PATH_A);
    }
    else if (file_position_A == 0 && file_position_B != 0)
    {
        // lancaigang260324: 只有B文件有数据;
        strcpy(filepath, PLR_DATA_FILE_PATH_B);
    }
    else
    {
        // lancaigang260324: 两个文件都没有有效数据，返回;
        printf("文件位置出错！！！\n");
        plr_data.if_need_reprint = false;
        return;
    }

    // lancaigang260324: 加锁保护文件读取操作;
    pthread_mutex_lock(&plr_file_mutex);
    // lancaigang260324: 打开选中的文件;
    FILE *file = fopen(filepath, "rb");
    if (!file)
    {
        printf("Failed to open %s\n", filepath);
        return;
    }
    // lancaigang260324: 获取文件大小;
    fseek(file, 0, SEEK_END);
    long len = ftell(file);
    rewind(file);
    // lancaigang260324: 分配内存并读取文件内容;
    char *json_data = (char *)malloc(len + 1);
    fread(json_data, 1, len, file);
    json_data[len] = '\0';
    // lancaigang260324: 关闭文件;
    fclose(file);
    // lancaigang260324: 解锁释放互斥量;
    pthread_mutex_unlock(&plr_file_mutex);

    // lancaigang260324: 解析JSON数据;
    cJSON *json = cJSON_Parse(json_data);
    if (!json)
    {
        printf("Error parsing JSON\n");
        free(json_data);
        return;
    }

    // lancaigang260324: 读取续打标志字段;
    cJSON *if_need_reprint = cJSON_GetObjectItem(json, "if_need_reprint");
    if (if_need_reprint != NULL)
    {
        plr_data.if_need_reprint = if_need_reprint->valueint;
    }

    // lancaigang260324: 读取打印文件名字段;
    cJSON *print_file_name = cJSON_GetObjectItem(json, "print_file_name");
    if (print_file_name != NULL)
    {
        strcpy(plr_data.print_file_name, print_file_name->valuestring);
    }

    // lancaigang260324: 读取打印文件路径字段并同步到全局打印数据;
    cJSON *print_file_path = cJSON_GetObjectItem(json, "print_file_path");
    if (print_file_path != NULL)
    {
        strcpy(plr_data.print_file_path, print_file_path->valuestring);

        memset(g_in_printing_data_st.print_file_path, 0, 200);
        sprintf(g_in_printing_data_st.print_file_path, "%s", print_file_path->valuestring);
        printf("g_in_printing_data_st.print_file_path:%s\n", g_in_printing_data_st.print_file_path);
    }

    // lancaigang260324: 读取文件位置字段;
    cJSON *file_position = cJSON_GetObjectItem(json, "file_position");
    if (file_position != NULL)
    {
        plr_data.file_position = file_position->valueint;
    }

    // lancaigang260324: 读取挤出机目标温度字段;
    cJSON *extruder_target = cJSON_GetObjectItem(json, "extruder_target");
    if (extruder_target != NULL)
    {
        plr_data.extruder_target = extruder_target->valueint;
    }

    // lancaigang260324: 读取热床目标温度字段;
    cJSON *heater_bed_target = cJSON_GetObjectItem(json, "heater_bed_target");
    if (heater_bed_target != NULL)
    {
        plr_data.heater_bed_target = heater_bed_target->valueint;
    }

    // lancaigang260324: 读取X轴位置字段;
    cJSON *x_position = cJSON_GetObjectItem(json, "x_position");
    if (x_position != NULL)
    {
        plr_data.x_position = x_position->valuedouble;
    }

    // lancaigang260324: 读取Y轴位置字段;
    cJSON *y_position = cJSON_GetObjectItem(json, "y_position");
    if (y_position != NULL)
    {
        plr_data.y_position = y_position->valuedouble;
    }

    // lancaigang260324: 读取Z轴位置字段;
    cJSON *z_position = cJSON_GetObjectItem(json, "z_position");
    if (z_position != NULL)
    {
        plr_data.z_position = z_position->valuedouble;
    }

    // lancaigang260324: 读取E轴位置字段;
    cJSON *e_position = cJSON_GetObjectItem(json, "e_position");
    if (e_position != NULL)
    {
        plr_data.e_position = e_position->valuedouble;
    }

    // lancaigang260324: 读取挤出机绝对模式标志并设置相应的G代码模式;
    cJSON *absolute_e = cJSON_GetObjectItem(json, "absolute_e");
    if (absolute_e != NULL)
    {
        plr_data.absolute_e = absolute_e->valueint;

        g_in_printing_data_st.absolute_e = plr_data.absolute_e;

        // lancaigang260324: 根据挤出机模式发送M82(绝对)或M83(相对)指令;
        if (g_in_printing_data_st.absolute_e == true)
        {
            run_a_gcode("M82");
        }
        else
        {
            run_a_gcode("M83");
        }
    }

    // lancaigang260324: 释放JSON对象和数据内存;
    cJSON_Delete(json);
    free(json_data);

    // lancaigang260324: 输出加载的续打数据调试信息;
    printf("\n========读取续打数据为==============\n");
    printf("if_need_reprint: %d\n", plr_data.if_need_reprint);
    printf("print_file_name: %s\n", plr_data.print_file_name);
    printf("print_file_path: %s\n", plr_data.print_file_path);
    printf("file_position: %d\n", plr_data.file_position);
    printf("extruder_target: %d\n", plr_data.extruder_target);
    printf("heater_bed_target: %d\n", plr_data.heater_bed_target);
    printf("x_position: %.3f\n", plr_data.x_position);
    printf("y_position: %.3f\n", plr_data.y_position);
    printf("z_position: %.3f\n", plr_data.z_position);
    printf("e_position: %.3f\n", plr_data.e_position);
    printf("absolute_e: %d\n", plr_data.absolute_e);
}

/*
*********************************************************************
作者: lancaigang260324
文件: prz_reprint.c
函数: Continue_playing_pthread_pic
功能: 续打时处理打印预览图片的显示
参数:
  - filename : 打印文件的相对路径名
返回值: void - 无返回值
说明:
  主逻辑:
  1) 设置全局模式为打印模式(G_Mode=2)
  2) 根据主板版本构建完整的文件路径
  3) 尝试提取并转换打印预览图片
  4) 加锁保护串口操作
  5) 向串口屏发送图片数据
  6) 根据图片发送结果设置UI显示状态
  7) 等待图片发送完成后解锁
*********************************************************************
*/
void Continue_playing_pthread_pic(const char *filename)
{
    // lancaigang260324: 短暂延时;
    usleep(10);
    // lancaigang260324: 设置全局模式为打印模式;
    G_Mode = 2;
    // lancaigang260324: 重置调平标志;
    G_Bedmesh = 0;

    // lancaigang260324: 局部变量声明;
    int i, j;
    char Lo_path[128];
    char Lo_send[256];
    char Lo_name[128];
    char Lo_png[128];
    char Lo_jpeg[128];

    // lancaigang260324: 清空PNG路径缓冲区;
    memset(Lo_png, 0, 128);

    // lancaigang260324: 根据主板版本构建完整的gcode文件路径;
#if MAIN_VERSION == MKS_VERSION
    sprintf(Lo_png, "/home/mks/printer_data/gcodes/%s", filename);

#else
    sprintf(Lo_png, "/home/prz/printer_data/gcodes/%s", filename);
#endif

    // lancaigang260324: 设置输出的JPEG文件路径;
    memset(Lo_jpeg, 0, 128);
    sprintf(Lo_jpeg, "./output.jpg");

    // lancaigang260324: 尝试提取预览图片并设置图片状态标志;
    if (utils_pic_new(Lo_png) != 0)
    {
        G_Picsates = 0;
    }
    else
    {
        G_Picsates = 1;
    }

    // lancaigang260324: 标记非USB打印;
    g_in_printing_data_st.win_usb = 0;
    // lancaigang260324: 加锁保护串口操作;
    pthread_mutex_lock(&g_uart_screen_lock);
    // lancaigang260324: 短暂延时;
    usleep(10);

    // lancaigang260324: 标记开始发送图片;
    g_thumb_picture_send_flag = 1;
    // lancaigang260324: 如果图片提取成功，发送图片到串口屏;
    if (G_Picsates == 1)
    {
        if (Utils_pic_send(Lo_jpeg) != 1)
        {
            G_Picsates = 0;
        }
    }
    // lancaigang260324: 输出图片状态调试信息;
    printf("G_Picsates:%d\n", G_Picsates);
    // lancaigang260324: 根据图片发送结果设置UI显示;
    if (G_Picsates == 1)
    {
        // lancaigang260324: 图片发送成功，显示预览图片控件;
        G_Picsates = 1;
        memset(Lo_send, 0, 256);
        strcat(Lo_send, "vis exp0,1");
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(10);
    }
    else
    {
        // lancaigang260324: 图片发送失败，显示默认模型图标;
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

    // lancaigang260324: 标记图片发送完成;
    g_thumb_picture_send_flag = 0;

    // lancaigang260324: 等待图片发送完成;
    sleep(2);

    // lancaigang260324: 解锁释放串口互斥量;
    pthread_mutex_unlock(&g_uart_screen_lock);
}

/*
*********************************************************************
作者: lancaigang260324
文件: prz_reprint.c
函数: start_plr_print
功能: 执行完整的断电续打流程
参数: 无
返回值: void - 无返回值
说明:
  主逻辑:
  1) 跳转到等待页面
  2) 清除并加载调平数据
  3) 恢复挤出机和热床目标温度
  4) 设置当前Z坐标为断电前位置(AMS/非AMS有不同偏移)
  5) 等待挤出机和热床达到目标温度
  6) 抬升Z轴后回零XY轴
  7) 移动到擦嘴位置并执行喷料/擦嘴动作
  8) 恢复到断电前的XYZ位置
  9) 根据挤出机模式恢复E轴坐标
  10) 显示打印预览图片
  11) 选中gcode文件并设置打印位置
  12) 开始继续打印并打开风扇
  13) 更新串口屏UI显示
*********************************************************************
*/
void start_plr_print()
{
    // lancaigang260324: 通用字符串缓冲区;
    char str_buf[256];
    // lancaigang260324: 串口发送缓冲区;
    char Lo_send[256];

    // lancaigang260324: 图片路径相关变量(未使用);
    char Lo_png[128];
    char Lo_jpeg[128];

    // lancaigang260324: 跳转到等待页面;
    pthread_mutex_lock(&g_uart_screen_lock);
    utils_uart_send_string(g_uart_screen_fd, "page wait", strlen("page wait"), 0, TRUE);
    pthread_mutex_unlock(&g_uart_screen_lock);

    // lancaigang260324: 清除当前调平数据;
    run_a_gcode("BED_MESH_CLEAR");
    usleep(500000);
    // lancaigang260324: 加载保存的调平配置;
    run_a_gcode("BED_MESH_PROFILE LOAD=phrozen");
    usleep(500000);

    // lancaigang260324: 确保挤出机目标温度不低于200度;
    if (plr_data.extruder_target < 200)
    {
        plr_data.extruder_target = 200;
    }

    // lancaigang260324: 设置挤出机目标温度(不等待);
    memset(str_buf, 0, sizeof(str_buf));
    sprintf(str_buf, "M104 T0 S%d", plr_data.extruder_target);
    run_a_gcode(str_buf);
    usleep(500000);

    // lancaigang260324: 设置热床目标温度(不等待);
    memset(str_buf, 0, sizeof(str_buf));
    sprintf(str_buf, "M140 T0 S%d", plr_data.heater_bed_target);
    run_a_gcode(str_buf);
    usleep(500000);

    // lancaigang260324: 根据是否有AMS设置不同的Z轴偏移量;
    if (utils_get_amssater() == 1)
    {
        // lancaigang260324: AMS模式下设置Z坐标，偏移0.17mm;
        memset(str_buf, 0, sizeof(str_buf));
        sprintf(str_buf, "SET_KINEMATIC_POSITION Z=%.3f", plr_data.z_position - 0.17);
        run_a_gcode(str_buf);
        usleep(700000);
    }
    else
    {
        // lancaigang260324: 非AMS模式下设置Z坐标，偏移0.1mm;
        memset(str_buf, 0, sizeof(str_buf));
        sprintf(str_buf, "SET_KINEMATIC_POSITION Z=%.3f", plr_data.z_position - 0.1);
        run_a_gcode(str_buf);
        usleep(700000);
    }

    // lancaigang260324: 等待挤出机达到目标温度;
    memset(str_buf, 0, sizeof(str_buf));
    sprintf(str_buf, "M109 T0 S%d", plr_data.extruder_target);
    run_a_gcode(str_buf);
    usleep(500000);

    // lancaigang260324: 等待热床达到目标温度;
    memset(str_buf, 0, sizeof(str_buf));
    sprintf(str_buf, "M190 T0 S%d", plr_data.heater_bed_target);
    run_a_gcode(str_buf);
    usleep(500000);

    // lancaigang260324: 切换到相对坐标模式抬升Z轴10mm;
    run_a_gcode("G91");
    run_a_gcode("G1 Z10");
    run_a_gcode("G90");
    usleep(500000);
    // lancaigang260324: 等待移动完成;
    run_a_gcode("M400");

    usleep(500000);
    // lancaigang260324: 回零Y轴;
    run_a_gcode("G28 Y");
    usleep(500000);
    // lancaigang260324: 回零X轴;
    run_a_gcode("G28 X");

    usleep(500000);
    // lancaigang260324: 移动到擦嘴准备位置;
    run_a_gcode("G1 X149 Y250 F4000");

    usleep(500000);
    // lancaigang260324: 移动到擦嘴位置;
    run_a_gcode("G1 X149 Y290 F4000");

    // lancaigang260324: 根据是否有AMS执行喷料动作;
    if (utils_get_amssater() == 1)
    {
        usleep(500000);
        // lancaigang260324: AMS模式下执行喷料宏;
        run_a_gcode("PRZ_SPITTING");
    }
    else
    {
        usleep(500000);
    }

    usleep(500000);
    // lancaigang260324: 执行擦嘴宏;
    run_a_gcode("PRZ_WIPEMOUTH");

    usleep(500000);
    // lancaigang260324: 等待移动完成;
    run_a_gcode("M400");
    usleep(500000);
    // lancaigang260324: 移动到模型附近的安全位置;
    memset(str_buf, 0, sizeof(str_buf));
    run_a_gcode("G1 X149 Y290 F3000");
    usleep(500000);
    // lancaigang260324: 恢复到断电前的Z轴高度;
    memset(str_buf, 0, sizeof(str_buf));
    sprintf(str_buf, "G1 Z%.3f", (plr_data.z_position));
    run_a_gcode(str_buf);
    usleep(500000);

    // lancaigang260324: 等待移动完成;
    run_a_gcode("M400");
    usleep(500000);
    // lancaigang260324: 根据挤出机模式恢复E轴坐标;
    if (plr_data.absolute_e)
    {
        // lancaigang260324: 设置挤出模式为绝对模式;
        run_a_gcode("M82");
        // lancaigang260324: 设置当前E坐标为断电前E轴坐标;
        memset(str_buf, 0, sizeof(str_buf));
        sprintf(str_buf, "G92 E%.3f", plr_data.e_position);
        run_a_gcode(str_buf);
        usleep(500000);
    }
    else
    {
        // lancaigang260324: 设置挤出为相对模式;
        run_a_gcode("M83");
        // lancaigang260324: 重置E轴坐标为0;
        run_a_gcode("G92 E0");
        usleep(500000);
    }

    // lancaigang260324: 规范化文件路径;
    normalize_path(plr_data.print_file_path);

    // lancaigang260324: 显示打印预览图片;
    Continue_playing_pthread_pic(plr_data.print_file_path);
    sleep(1);
    // lancaigang260324: 启动打印时间估算;
    print_time_estimated_start(11);
    sleep(1);

    // lancaigang260324: 选中gcode文件;
    memset(str_buf, 0, sizeof(str_buf));
    sprintf(str_buf, "SDCARD_SELECT_FILE FILENAME='%s'", plr_data.print_file_path);
    printf("str_buf: %s\n", str_buf);
    run_a_gcode(str_buf);
    usleep(500000);
    // lancaigang260324: 根据是否有AMS设置不同的文件位置偏移量;
    if (utils_get_amssater() == 1)
    {
        memset(str_buf, 0, sizeof(str_buf));
        sprintf(str_buf, "M26 S%d", plr_data.file_position + 8192);
    }
    else
    {
        memset(str_buf, 0, sizeof(str_buf));
        sprintf(str_buf, "M26 S%d", plr_data.file_position + 4192);
    }

    // lancaigang260324: 设置打印位置;
    run_a_gcode(str_buf);
    usleep(500000);
    // lancaigang260324: 开始继续打印;
    run_a_gcode("M24");

    usleep(500000);
    // lancaigang260324: 打开模型冷却风扇;
    run_a_gcode("M106 S255");

    // lancaigang260324: 加锁保护串口操作;
    pthread_mutex_lock(&g_uart_screen_lock);
    // lancaigang260324: 跳转到打印页面;
    utils_uart_send_string(g_uart_screen_fd, "page printing", strlen("page printing"), 0, TRUE);
    usleep(10);

    // lancaigang260324: 根据图片状态设置UI显示;
    if (G_Picsates == 1)
    {
        printf("Utils_pic_send(Lo_jpeg) == 1\n");
        G_Picsates = 1;
        memset(Lo_send, 0, 256);
        strcat(Lo_send, "vis exp0,1");
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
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
        utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(100);
    }

    // lancaigang260324: 设置打印页面文件名显示;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printing.cname.txt=\"%s\"", plr_data.print_file_name);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    // lancaigang260324: 设置打印完成页面文件名显示;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printfinish.fname.txt=\"%s\"", plr_data.print_file_name);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    // lancaigang260324: 设置待机页面文件名显示;
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "standby.sname.txt=\"%s\"", plr_data.print_file_name);
    utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
    // lancaigang260324: 解锁释放串口互斥量;
    pthread_mutex_unlock(&g_uart_screen_lock);

    // lancaigang260324: 等待5秒后执行恢复宏;
    sleep(5);
    run_a_gcode("PRZ_RESTORE");
}

/*
*********************************************************************
作者: lancaigang260324
文件: prz_reprint.c
函数: time_differ
功能: 判断当前时间与起始时间的差值是否超过指定时长
参数:
  - duration : 指定的时长阈值(秒)
  - start_time : 起始时间戳(秒)
返回值: int - 超过返回1，未超过返回0
说明:
  主逻辑:
  1) 获取当前时间戳
  2) 计算与起始时间的差值
  3) 比较差值与指定时长
*********************************************************************
*/
int time_differ(int duration, int start_time)
{
    // lancaigang260324: 临时变量存储时间差;
    int tmp;
    // lancaigang260324: 获取当前时间戳;
    tmp = time(NULL);
    // lancaigang260324: 计算时间差;
    tmp = tmp - start_time;
    // lancaigang260324: 判断是否超过指定时长;
    if (tmp > duration)
    {
        return 1;
    }
    else
    {
        return 0;
    }
}

/*
*********************************************************************
作者: lancaigang260324
文件: prz_reprint.c
函数: reprint_pthread
功能: 续打数据保存后台线程，周期性保存打印状态
参数:
  - arg : 线程参数(未使用)
返回值: void* - 线程返回值(永不返回)
说明:
  主逻辑:
  1) 初始化起始时间戳
  2) 进入无限循环
  3) 当处于打印状态(g_printer_status_readfd==3)时检测是否需要保存
  4) 当Z轴位置变化或超过1秒时间间隔时执行保存
  5) 每100ms检测一次
*********************************************************************
*/
void *reprint_pthread(void *arg)
{
    // lancaigang260324: 静态变量保存起始时间戳;
    static int start_time;
    // lancaigang260324: 初始化起始时间;
    start_time = time(NULL);
    // lancaigang260324: 进入无限循环;
    while (1)
    {
        // lancaigang260324: 检测是否处于打印状态;
        if (g_printer_status_readfd == 3)
        {
            // lancaigang260324: 当Z轴位置变化或超过1秒时保存续打数据;
            if (plr_data.z_position != g_in_printing_data_st.z_position || time_differ(1, start_time))
            {
                // lancaigang260324: 更新起始时间;
                start_time = time(NULL);
                // lancaigang260324: 获取并保存续打数据;
                get_plr_data();
                save_plr_data();
            }
        }
        // lancaigang260324: 每100ms检测一次;
        usleep(100000);
    }
}














