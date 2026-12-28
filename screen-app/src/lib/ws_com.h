
#ifndef _WS_COM_H_
#define _WS_COM_H_

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdbool.h> //引入 bool 类型
#include <stdint.h>  //引入 int8_t uint8_t int32_t uint32_t 等

// #define WS_DEBUG //开启debug打印



// websocket根据data[0]判别数据包类型
// 比如0x81 = 0x80 | 0x1 为一个txt类型数据包
typedef enum
{
    WDT_NULL = 0, // 非标准数据包
    WDT_MINDATA,  // 0x0：中间数据包
    WDT_TXTDATA,  // 0x1：txt类型数据包
    WDT_BINDATA,  // 0x2：bin类型数据包
    WDT_DISCONN,  // 0x8：断开连接类型数据包 收到后需手动 close(fd)
    WDT_PING,     // 0x8：ping类型数据包 ws_com_receive 函数内自动回复pong
    WDT_PONG,     // 0xA：pong类型数据包
} WebsocketDataTypeST;





int32_t ws_com_client_request_server(char* ip, int32_t port, char* path, int32_t timeoutMs);
int32_t ws_com_server_reply_client(int32_t fd, char* buff, int32_t buffLen, char* path);

int32_t ws_com_send(int32_t fd, void* buff, int32_t buffLen, bool mask, WebsocketDataTypeST type);
int32_t ws_com_receive(int32_t fd, void* buff, int32_t buffSize, WebsocketDataTypeST *retType);

//返回时间戳,格式如"20:45:30"
char* ws_com_time_local_str(void);

//域名转IP工具,成功返回大于0请求时长ms,失败返回负值的请求时长ms
int ws_com_get_ip_by_hostname(const char* hostName, char* retIp, int timeoutMs);

//延时工具
void ws_com_delayus(uint32_t us);
void ws_com_delayms(uint32_t ms);

#ifdef __cplusplus
}
#endif

#endif // _WS_COM_H_







