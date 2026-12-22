#include "Global.h"

MKS_REPRINT_DATA plr_data;

#if MAIN_VERSION == MKS_VERSION
#define PLR_DATA_FILE_PATH_DEFAULT "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/plr_data_default.json"
#define PLR_DATA_FILE_PATH_A "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/plr_data_A.json"
#define PLR_DATA_FILE_PATH_B "/home/mks/klipper/klippy/extras/phrozen_dev/serial-screen/plr_data_B.json"
#else
#define PLR_DATA_FILE_PATH_DEFAULT "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/plr_data_default.json"
#define PLR_DATA_FILE_PATH_A "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/plr_data_A.json"
#define PLR_DATA_FILE_PATH_B "/home/prz/klipper/klippy/extras/phrozen_dev/serial-screen/plr_data_B.json"
#endif

char plr_data_save_path[128] = PLR_DATA_FILE_PATH_A; // 轮流保存，A文件或B文件，恢复的时候谁保存的数据旧就用谁的

pthread_mutex_t plr_file_mutex;

// 获取要保存的信息
void get_plr_data()
{
    pthread_mutex_lock(&plr_file_mutex);

    memset(&plr_data, 0, sizeof(plr_data));
    strcpy(plr_data.print_file_name, G_printingdata.Print_name);
    //    strcpy(G_printingdata.print_file_path, (char *)"test/30x24X180_测试圆柱_PLA_2h14m.gcode");
    printf("print_file_path: %s\n", G_printingdata.print_file_path);
    strcpy(plr_data.print_file_path, G_printingdata.print_file_path);
    plr_data.if_need_reprint = true;
    plr_data.file_position = G_printingdata.file_position;
    // plr_data.extruder_target = G_printingdata.extruder_target;
    // plr_data.heater_bed_target = G_printingdata.heater_target;
    plr_data.extruder_target = G_printingdata.extruder_data;
    plr_data.heater_bed_target = G_printingdata.heater_data;
    plr_data.x_position = G_printingdata.x_position;
    plr_data.y_position = G_printingdata.y_position;
    plr_data.z_position = G_printingdata.z_position;
    plr_data.e_position = G_printingdata.e_position;
    plr_data.absolute_e = G_printingdata.absolute_e;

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
    pthread_mutex_unlock(&plr_file_mutex);
}

// 保存信息
void save_plr_data()
{
    pthread_mutex_lock(&plr_file_mutex);

    // 创建一个空的JSON对象
    cJSON *root = cJSON_CreateObject();

    // 向JSON对象中添加键值对
    cJSON_AddItemToObject(root, "if_need_reprint", cJSON_CreateBool(plr_data.if_need_reprint));
    cJSON_AddItemToObject(root, "print_file_name", cJSON_CreateString(plr_data.print_file_name));
    cJSON_AddItemToObject(root, "print_file_path", cJSON_CreateString(plr_data.print_file_path));
    cJSON_AddItemToObject(root, "file_position", cJSON_CreateNumber(plr_data.file_position));
    cJSON_AddItemToObject(root, "extruder_target", cJSON_CreateNumber(plr_data.extruder_target));
    cJSON_AddItemToObject(root, "heater_bed_target", cJSON_CreateNumber(plr_data.heater_bed_target));
    cJSON_AddItemToObject(root, "x_position", cJSON_CreateNumber(plr_data.x_position));
    cJSON_AddItemToObject(root, "y_position", cJSON_CreateNumber(plr_data.y_position));
    cJSON_AddItemToObject(root, "z_position", cJSON_CreateNumber(plr_data.z_position + 0.2));
    cJSON_AddItemToObject(root, "e_position", cJSON_CreateNumber(plr_data.e_position));
    cJSON_AddItemToObject(root, "absolute_e", cJSON_CreateBool(plr_data.absolute_e));

    // 将JSON对象转换为字符串
    char *jsonString = cJSON_Print(root);

    // 将字符串写入文件
    FILE *plr_file = fopen(plr_data_save_path, "w");
    // fprintf(plr_file, "%s", jsonString);
    if (fprintf(plr_file, "%s", jsonString) < 0)
    {
        printf("Failed to write to file\n");
    }
    else
    {
        printf("Write to file successfully\n");
    }
    fflush(plr_file);
    fclose(plr_file);

    // 释放JSON对象的内存
    cJSON_Delete(root);
    free(jsonString);

    pthread_mutex_unlock(&plr_file_mutex);
}

void clean_plr_data()
{
    char cmd_buf[256];
    memset(cmd_buf, 0, sizeof(cmd_buf));
    sprintf(cmd_buf, "cp -f %s %s", PLR_DATA_FILE_PATH_DEFAULT, PLR_DATA_FILE_PATH_A);
    system(cmd_buf);

    memset(cmd_buf, 0, sizeof(cmd_buf));
    sprintf(cmd_buf, "cp -f %s %s", PLR_DATA_FILE_PATH_DEFAULT, PLR_DATA_FILE_PATH_B);
    system(cmd_buf);

    system("sync");
    plr_data.if_need_reprint = false;
}

int get_file_position(const char *filepath)
{
    pthread_mutex_lock(&plr_file_mutex);
    // 读取文件
    FILE *file = fopen((char *)filepath, "rb");
    if (!file)
    {
        printf("Failed to open %s\n", filepath);
        return -1;
    }
    fseek(file, 0, SEEK_END);
    long len = ftell(file);
    rewind(file);
    char *json_data = (char *)malloc(len + 1);
    fread(json_data, 1, len, file);
    json_data[len] = '\0';
    fclose(file);
    pthread_mutex_unlock(&plr_file_mutex);

    // 解析JSON
    cJSON *json = cJSON_Parse(json_data);
    if (!json)
    {
        printf("Error parsing JSON\n");
        free(json_data);
        return -1;
    }

    // 读取file_position
    cJSON *file_position = cJSON_GetObjectItem(json, "file_position");
    if (file_position != NULL)
    {
        printf("file_position: %d\n", file_position->valueint);
        cJSON_Delete(json);
        free(json_data);
        return file_position->valueint;
    }
    else
    {
        cJSON_Delete(json);
        free(json_data);
        printf("file_position not found\n");
        return 0;
    }
}

void run_a_gcode(char *gcode)
{
    char gcode_buf[200];
    printf("%s\n", gcode);
    memset(gcode_buf, 0, sizeof(gcode_buf));
    sprintf(gcode_buf, "{\"id\":51973,\"method\":\"printer.gcode.script\",\"jsonrpc\":\"2.0\",\"params\":{\"script\":\"%s\"}}", gcode);
    Websocket_pthread_client_send(gcode_buf);
}

// 加载续打数据
void load_plr_data()
{
    int file_position_A = get_file_position(PLR_DATA_FILE_PATH_A);
    int file_position_B = get_file_position(PLR_DATA_FILE_PATH_B);

    char filepath[200];
    if (file_position_A != 0 && file_position_B != 0)
    {
        if (file_position_A < file_position_B)
            strcpy(filepath, PLR_DATA_FILE_PATH_A);
        else
            strcpy(filepath, PLR_DATA_FILE_PATH_B);
    }
    else if (file_position_A != 0 && file_position_B == 0)
    {
        strcpy(filepath, PLR_DATA_FILE_PATH_A);
    }
    else if (file_position_A == 0 && file_position_B != 0)
    {
        strcpy(filepath, PLR_DATA_FILE_PATH_B);
    }
    else
    {
        printf("文件位置出错！！！\n");
        plr_data.if_need_reprint = false;
        return;
    }

    pthread_mutex_lock(&plr_file_mutex);
    // 读取文件
    FILE *file = fopen(filepath, "rb");
    if (!file)
    {
        printf("Failed to open %s\n", filepath);
        return;
    }
    fseek(file, 0, SEEK_END);
    long len = ftell(file);
    rewind(file);
    char *json_data = (char *)malloc(len + 1);
    fread(json_data, 1, len, file);
    json_data[len] = '\0';
    fclose(file);
    pthread_mutex_unlock(&plr_file_mutex);

    // 解析JSON
    cJSON *json = cJSON_Parse(json_data);
    if (!json)
    {
        printf("Error parsing JSON\n");
        free(json_data);
        return;
    }

    // 读取if_need_reprint
    cJSON *if_need_reprint = cJSON_GetObjectItem(json, "if_need_reprint");
    if (if_need_reprint != NULL)
    {
        plr_data.if_need_reprint = if_need_reprint->valueint;
    }

    // 读取print_file_name
    cJSON *print_file_name = cJSON_GetObjectItem(json, "print_file_name");
    if (print_file_name != NULL)
    {
        strcpy(plr_data.print_file_name, print_file_name->valuestring);
    }

    // 读取print_file_path
    cJSON *print_file_path = cJSON_GetObjectItem(json, "print_file_path");
    if (print_file_path != NULL)
    {
        strcpy(plr_data.print_file_path, print_file_path->valuestring);

        memset(G_printingdata.print_file_path, 0, 200);
        sprintf(G_printingdata.print_file_path, "%s", print_file_path->valuestring);
        printf("G_printingdata.print_file_path:%s\n", G_printingdata.print_file_path);
    }

    // 读取file_position
    cJSON *file_position = cJSON_GetObjectItem(json, "file_position");
    if (file_position != NULL)
    {
        plr_data.file_position = file_position->valueint;
    }

    // 读取extruder_target
    cJSON *extruder_target = cJSON_GetObjectItem(json, "extruder_target");
    if (extruder_target != NULL)
    {
        plr_data.extruder_target = extruder_target->valueint;
    }

    // 读取heater_bed_target
    cJSON *heater_bed_target = cJSON_GetObjectItem(json, "heater_bed_target");
    if (heater_bed_target != NULL)
    {
        plr_data.heater_bed_target = heater_bed_target->valueint;
    }

    // 读取x_position
    cJSON *x_position = cJSON_GetObjectItem(json, "x_position");
    if (x_position != NULL)
    {
        plr_data.x_position = x_position->valuedouble;
    }

    // 读取y_position
    cJSON *y_position = cJSON_GetObjectItem(json, "y_position");
    if (y_position != NULL)
    {
        plr_data.y_position = y_position->valuedouble;
    }

    // 读取z_position
    cJSON *z_position = cJSON_GetObjectItem(json, "z_position");
    if (z_position != NULL)
    {
        plr_data.z_position = z_position->valuedouble;
    }

    // 读取e_position
    cJSON *e_position = cJSON_GetObjectItem(json, "e_position");
    if (e_position != NULL)
    {
        plr_data.e_position = e_position->valuedouble;
    }

    // 读取absolute_e
    cJSON *absolute_e = cJSON_GetObjectItem(json, "absolute_e");
    if (absolute_e != NULL)
    {
        plr_data.absolute_e = absolute_e->valueint;

        G_printingdata.absolute_e = plr_data.absolute_e;

        if (G_printingdata.absolute_e == true)
        {
            run_a_gcode("M82");
        }
        else
        {
            run_a_gcode("M83");
        }
    }

    cJSON_Delete(json);
    free(json_data);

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

void Continue_playing_pthread_pic(const char *filename)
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
    // sprintf(Lo_png, "/home/mks/printer_data/gcodes/%s/%s.gcode", Lo_gcodepath, Lo_name);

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

    //   G_Bedmesh = 0; // 不调平

    //   G_printingdata.win_usb = 0;

    //   pthread_mutex_lock(&G_UartMute);

    //   Utils_sendstring(G_Uartfd, "getready.get_num.val=5", strlen("getready.get_num.val=5"), 0, TRUE);

    //   usleep(10);
    //   memset(Lo_send, 0, 256);
    //   strcat(Lo_send, "page getready"); // printing
    //   Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    //   usleep(10);

    //   memset(Lo_send, 0, 256);
    //   sprintf(Lo_send, "t0.txt=\"%d%%\"", 0);
    //   Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);

    //   G_temp_real_time = 1;

    //   pthread_mutex_unlock(&G_UartMute);
}

void start_plr_print()
{
    char str_buf[256];
    char Lo_send[256];

    char Lo_png[128];
    char Lo_jpeg[128];

    // 调转到打印页面  等待页面
    pthread_mutex_lock(&G_UartMute);
    Utils_sendstring(G_Uartfd, "page wait", strlen("page wait"), 0, TRUE);
    pthread_mutex_unlock(&G_UartMute);

    // 清除调平数据
    run_a_gcode("BED_MESH_CLEAR");
    usleep(500000);
    run_a_gcode("BED_MESH_PROFILE LOAD=phrozen");
    usleep(500000);

    if (plr_data.extruder_target < 200)
    {
        plr_data.extruder_target = 200;
    }

    // 恢复断电前喷嘴温度
    memset(str_buf, 0, sizeof(str_buf));
    sprintf(str_buf, "M104 T0 S%d", plr_data.extruder_target);
    run_a_gcode(str_buf);
    usleep(500000);

    // 恢复断电前热床温度
    memset(str_buf, 0, sizeof(str_buf));
    sprintf(str_buf, "M140 T0 S%d", plr_data.heater_bed_target);
    run_a_gcode(str_buf);
    usleep(500000);

    if (utils_get_amssater() == 1)
    {
        // 设置当前Z坐标为断电前z坐标
        memset(str_buf, 0, sizeof(str_buf));
        sprintf(str_buf, "SET_KINEMATIC_POSITION Z=%.3f", plr_data.z_position - 0.17);
        run_a_gcode(str_buf);
        usleep(700000);
    }
    else
    {
        // 设置当前Z坐标为断电前z坐标
        memset(str_buf, 0, sizeof(str_buf));
        sprintf(str_buf, "SET_KINEMATIC_POSITION Z=%.3f", plr_data.z_position - 0.1);
        run_a_gcode(str_buf);
        usleep(700000);
    }

    // 恢复断电前喷嘴温度并等待
    memset(str_buf, 0, sizeof(str_buf));
    sprintf(str_buf, "M109 T0 S%d", plr_data.extruder_target);
    run_a_gcode(str_buf);
    usleep(500000);

    // 恢复断电前热床温度并等待
    memset(str_buf, 0, sizeof(str_buf));
    sprintf(str_buf, "M190 T0 S%d", plr_data.heater_bed_target);
    run_a_gcode(str_buf);
    usleep(500000);

    // 抬升Z轴
    run_a_gcode("G91");
    run_a_gcode("G1 Z10");
    run_a_gcode("G90");
    usleep(500000);
    // 等待移动完成
    run_a_gcode("M400");

    usleep(500000);
    // 回零xy
    run_a_gcode("G28 Y");
    usleep(500000);
    run_a_gcode("G28 X");

    usleep(500000);
    run_a_gcode("G1 X149 Y250 F4000");

    usleep(500000);
    run_a_gcode("G1 X149 Y290 F4000");

    if (utils_get_amssater() == 1)
    {
        // usleep(500000);
        // run_a_gcode("SET_GCODE_OFFSET z=0.15 move=1"); // + 0.2

        usleep(500000);
        run_a_gcode("PRZ_SPITTING");
    }
    else
    {
        usleep(500000);
        // run_a_gcode("SET_GCODE_OFFSET z=0.07 move=1"); // + 0.2
    }

    usleep(500000);
    run_a_gcode("PRZ_WIPEMOUTH");

    // usleep(500000);
    // run_a_gcode("PRZ_SPITTING");

    usleep(500000);
    // 等待移动完成
    run_a_gcode("M400");
    usleep(500000);
    // 移动到模型附近
    memset(str_buf, 0, sizeof(str_buf));
    // sprintf(str_buf, "G1 X%.3f Y%.3f F3000", plr_data.x_position, plr_data.y_position);
    //  run_a_gcode(str_buf);
    run_a_gcode("G1 X149 Y290 F3000");
    usleep(500000);
    // 恢复到断电前的高度
    memset(str_buf, 0, sizeof(str_buf));
    sprintf(str_buf, "G1 Z%.3f", (plr_data.z_position)); // + 0.2+ 0.1+ 0.05
    run_a_gcode(str_buf);
    usleep(500000);

    // run_a_gcode("G91");
    // run_a_gcode("G1 Z0.02");
    // run_a_gcode("G90");

    // 等待移动完成
    run_a_gcode("M400");
    usleep(500000);
    // 恢复E轴
    if (plr_data.absolute_e)
    {
        // 设置挤出模式为绝对模式
        run_a_gcode("M82");
        // 设置当前E坐标为断电前E轴坐标
        memset(str_buf, 0, sizeof(str_buf));
        sprintf(str_buf, "G92 E%.3f", plr_data.e_position);
        run_a_gcode(str_buf);
        usleep(500000);
    }
    else
    {
        // 设置挤出为相对模式
        run_a_gcode("M83");
        run_a_gcode("G92 E0");
        usleep(500000);
    }

    normalize_path(plr_data.print_file_path);

    ////////////////////

    Continue_playing_pthread_pic(plr_data.print_file_path);
    sleep(1);
    print_time_estimated_start(11);
    sleep(1);
    ////////////////////

    // 选中gcode文件
    memset(str_buf, 0, sizeof(str_buf));
    sprintf(str_buf, "SDCARD_SELECT_FILE FILENAME='%s'", plr_data.print_file_path);
    printf("str_buf: %s\n");
    run_a_gcode(str_buf);
    usleep(500000);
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

    // 设置打印位置
    // memset(str_buf, 0, sizeof(str_buf));
    // sprintf(str_buf, "M26 S%d", plr_data.file_position + 8192);
    run_a_gcode(str_buf);
    usleep(500000);
    // 继续打印
    run_a_gcode("M24");

    usleep(500000);
    // 打开风扇
    run_a_gcode("M106 S255");

    pthread_mutex_lock(&G_UartMute);
    // 调转到打印页面
    Utils_sendstring(G_Uartfd, "page printing", strlen("page printing"), 0, TRUE);
    usleep(10);

    if (G_Picsates == 1)
    {
        printf("Utils_pic_send(Lo_jpeg) == 1\n");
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
        Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
        usleep(100);
    }

    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printing.cname.txt=\"%s\"", plr_data.print_file_name);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "printfinish.fname.txt=\"%s\"", plr_data.print_file_name);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    usleep(10);
    memset(Lo_send, 0, 256);
    sprintf(Lo_send, "standby.sname.txt=\"%s\"", plr_data.print_file_name);
    Utils_sendstring(G_Uartfd, Lo_send, strlen(Lo_send), 0, TRUE);
    pthread_mutex_unlock(&G_UartMute);

    sleep(5);
    run_a_gcode("PRZ_RESTORE");

    // G_webreadfd = 3 ;
}

int time_differ(int duration, int start_time)
{
    int tmp;
    tmp = time(NULL);
    tmp = tmp - start_time;
    if (tmp > duration)
    {
        return 1;
    }
    else
    {
        return 0;
    }
}

void *reprint_pthread(void *arg)
{
    static int start_time;
    start_time = time(NULL);
    while (1)
    {
        if (G_webreadfd == 3)
        {
            if (plr_data.z_position != G_printingdata.z_position || time_differ(1, start_time)) //
            {
                start_time = time(NULL);
                get_plr_data();
                save_plr_data();
            }
        }
        usleep(100000);
    }
}
