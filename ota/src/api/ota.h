#ifndef _OTA_H_
#define _OTA_H_

#ifdef __cplusplus
extern "C" {
#endif

#define LIB_PRZOTA_VERSION "1.1.0"

typedef enum {
    EVENT_PARAM_GET,
    EVENT_MQTT_CONNECT,
    EVENT_MQTT_DISCONNECT,
    EVENT_PRINT_STOP,
    EVENT_TAKE_PHOTO,
    EVENT_BIND_SUCCESS,
    EVENT_BINDINFO_GET,
    EVENT_PRINTERINFO_QUERY, // 该事件请上报打印数据，调用 ota_mqtt_send_printerinfo()
    EVENT_UNBIND,
    EVENT_BIND_ALREADY,
    EVENT_LIVE_START,
    EVENT_LIVE_STOP,
} EVENT_CODE_T;

// 处理完成返回 0
typedef void (*OTA_CALLBACK_T) (void *ctxt, void *cbctxt, EVENT_CODE_T event, void *data);

/*
    除回调部分外的参数必填，否则返回空指针
*/
void *ota_init(char* sn, char* machineType, char *version, void *cbctxt, OTA_CALLBACK_T callback);
void ota_exit(void *ctxt);

#define OTA_FIRMWARE_TYPE        "firmwareType" //RW
#define OTA_LAN                  "lan" //RW 
#define OTA_MACHINE_TYPE         "machineType" //RW
#define OTA_VERSION              "version" //RW
#define OTA_NESTED_PATH          "nestedPath"    //RW
#define OTA_DOWNLOAD_DIR         "download_dir" //RW
#define OTA_GET_URL_HEAD         "get_url_head" //RW
#define OTA_DEVICE_SN            "device_sn"    // RW
#define OTA_DEVICE_MODEL         "device_model" // RW
#define OTA_DEVICE_SUPPLIER      "device_supplier_code" // RW
#define OTA_HARDWARE_VERSION     "hardware_version" // WR
#define OTA_USERNAME             "mqtt_username"
#define OTA_PASSWORD             "mqtt_password"
#define OTA_MQTT_PORT            "mqtt_port"
#define OTA_MQTT_IP              "mqtt_ip"
#define OTA_DISP_AREA_WH         "disp_area_wh"
#define OTA_DOWNLOAD_URL         "download_url" //R
#define OTA_MD5_HASH             "md5_hash" // R
#define OTA_DOWNLOAD_FULLPATH    "download_fullpath" // R
#define OTA_PROGRESS             "progress" // R
#define OTA_UPDATE_STRATEGY      "update_strategy" // R
#define OTA_NEW_VERSION          "new_version"     // R
#define OTA_MQTT_CONNECT         "mqtt_isconnect"  // R
#define OTA_MQTT_USER            "mqtt_user"       // R
#define OTA_PRINTER_NAME         "printer_name"    // RW
#define OTA_DOWNLOAD_STOP        "download_stop"   // W
#define OTA_LOCAL_IP             "local_ip"        // W 当前局域网 IP
int ota_opt_set(void *ctxt, char *opt, void *val);
long ota_opt_get(void *ctxt, char *opt);

/*
作用： 从 OTA 服务器获取升级信息
参数：
    ctxt： ota_init() 返回的上下文指针
    执行成功后， ctxt 中的 download_url / md5_hash / download_fullpath / filename / update_strategy / new_version 字段会被填充
返回值： 0 成功， -1 失败, -2 不需要升级， 其他值表示 HTTP 错误码
 */
int mqtt_http_checkBind(void *ctxt);
int ota_update_check(void *ctxt);
int ota_download_package(void *ctxt, int md5_verify);
int ota_post(char *url, char *postdata, int postlen, char *recvdata, int recvlen);
int mqtt_photo_upload(void *ctxt, char *filepath, char *recvdata, int recvlen, int starttime, int layer_cur, int layer_total);
int mqtt_video_upload(void *ctxt, char *filepath, char *recvdata, int recvlen, int printId);
// mqtt sn: 前四位0，后12位为 MAC 地址
int  ota_mqtt_register(void *ctxt, char *sn, char *model, char *supplierCode);
int  mqtt_login(void *ctxt);
int  mqtt_unbind(void *ctxt);
int ota_mqtt_publish(void *ctxt, char *msg);
void ota_mqtt_send_devinfo(void *ctxt);
void ota_mqtt_send_bindinfo(void *ctxt);
void mqtt_get_bind_qrcode(void *ctxt, char *qrcode_msg, int len);

typedef enum {
    STATE_IDLE = 0,              // 空闲状态
    STATE_PRINT,                 // 正在打印
    STATE_PAUSE,                 // 暂停打印
    STATE_CANCEL,                // 打印取消
    STATE_STOP,                  // 打印停止中
    STATE_DONE,                  // 打印完成
    STATE_ERROR,                 // 打印异常
    STATE_FOREIGNOBJECT_DETECT,  // 异物检测
    STATE_HIGHFAILURE_DETECT,    // 失败检测
    STATE_RESIN_CONTAINER_FULL,  // 树脂瓶已满
    STATE_RESIN_CONTAINER_EMPTY, // 树脂瓶空
    STATE_MAX,
} state_code_t;


extern int G_new_version;
extern char G_download_fullpath[256];

/*
function: 在打印状态改变的时候自主上报打印信息，或在服务器查询时上报。
param:
    ctxt: ota_init() 返回的上下文指针
    state: 填入 state_code_t 枚举值
    file_printing: 正在打印的文件名
    layer_cur: 当前层数
    layer_num: 总层数
    time_use: 已使用时间（单位：秒）
    time_total: 总时间（单位：秒）
    time_start: 开始时间（单位：毫秒）
    print_id：打印ID, 打印结束时传入，用于匹配
*/
int ota_mqtt_send_printerinfo(void *ctxt, state_code_t state, char *file_printing, int layer_cur, int layer_num, int time_use, int time_total, int time_start, int print_id);

/* utils */
/* SHA256 RSA 签名*/
void prz_easy_rsa_sign(char *sn, char *model, char * supplierCode, char *timestamp, char *result, int len);
void getCurrentTime(char *time_str, int len);
#ifdef __cplusplus
}
#endif

#endif