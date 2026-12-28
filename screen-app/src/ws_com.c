/*******************************************************************/
/*                                                                 */
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 日期: 2026-03-23                                                */
/* 功能: WebSocket通信协议实现模块                                  */
/*                                                                 */
/* 功能概述:                                                        */
/*   本文件实现了完整的WebSocket客户端/服务端通信功能,包括:         */
/*   1. 域名解析: 支持将域名转换为IP地址,带超时控制                 */
/*   2. Base64编解码: 用于WebSocket握手过程中的密钥编码             */
/*   3. SHA1哈希算法: 用于生成WebSocket握手响应密钥                 */
/*   4. WebSocket握手: 支持客户端发起连接和服务端响应连接           */
/*   5. WebSocket数据帧: 支持数据打包/解包,掩码处理,多种数据类型    */
/*   6. 数据收发: 支持文本/二进制数据传输,PING/PONG心跳机制         */
/*                                                                 */
/* 主要函数:                                                        */
/*   - ws_com_get_ip_by_hostname: 域名转IP地址                             */
/*   - ws_com_base64_encode/decode: Base64编解码                        */
/*   - ws_com_sha1_hash: SHA1哈希计算                                      */
/*   - ws_com_client_build_shakekey: 构建客户端握手密钥                         */
/*   - ws_com_server_build_rsp_shakekey: 构建服务端响应密钥                  */
/*   - ws_com_tx_data_enpackage: WebSocket数据帧打包                            */
/*   - ws_com_rx_data_depackage: WebSocket数据帧解包                            */
/*   - ws_com_client_request_server: 客户端请求连接服务器                       */
/*   - ws_com_server_reply_client: 服务端响应客户端连接                         */
/*   - ws_com_send: 发送WebSocket数据                                   */
/*   - ws_com_receive: 接收WebSocket数据                                   */
/*                                                                 */
/* 通信协议:                                                        */
/*   遵循RFC 6455 WebSocket协议规范,支持:                           */
/*   - HTTP升级握手(Upgrade: websocket)                             */
/*   - Sec-WebSocket-Key/Accept密钥验证                             */
/*   - 数据帧FIN/OPCODE/MASK/Payload Length字段解析                 */
/*   - 支持7bit/16bit/64bit三种长度编码方式                         */
/*   - 支持客户端掩码加密和服务端明文传输                           */
/*                                                                 */
/*******************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>     //lcg: 使用malloc,calloc等动态分配内存方法;
#include <time.h>       //lcg: 获取系统时间;
#include <errno.h>
#include <pthread.h>
#include <fcntl.h>      //lcg: 非阻塞IO控制;
#include <sys/un.h>
#include <arpa/inet.h>  //lcg: inet_addr()地址转换;
#include <unistd.h>     //lcg: close()关闭文件描述符;
#include <sys/types.h>  //lcg: 文件IO操作类型定义;
#include <sys/socket.h> //lcg: socket套接字操作;
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include <netdb.h>      //lcg: gethostbyname域名解析函数;
#include <sys/un.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <sys/ioctl.h>  //lcg: SIOCSIFADDR网络接口控制;

#include "./lib/ws_com.h"
#include <sys/time.h>



//lcg: WebSocket信息打印宏,输出函数名和行号;
#define WS_COM_INFO_PRINTF(...) fprintf(stdout, "[WS_COM_INFO_PRINTF] %s(%d): ", __FUNCTION__, __LINE__),fprintf(stdout, __VA_ARGS__)
//lcg: WebSocket错误打印宏,输出到stderr;
#define WS_ERR(...) fprintf(stderr, "[WS_ERR] %s(%d): ", __FUNCTION__, __LINE__),fprintf(stderr, __VA_ARGS__)



//lcg: 域名解析线程参数结构体;
typedef struct
{
    pthread_t thread_id;    //lcg: 线程ID;
    char ip[256];           //lcg: 输入域名/输出IP地址;
    bool result;            //lcg: 解析结果标志;
    bool actionEnd;         //lcg: 操作完成标志;
} GetHostName_Struct;


//lcg: Base64编解码使用的64字符集;
static const char ws_base64char[] ="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

//lcg: SHA1上下文结构体,保存哈希计算中间状态;
typedef struct SHA1Context
{
    uint32_t Message_Digest[5];     //lcg: 160位消息摘要(5个32位字);
    uint32_t Length_Low;            //lcg: 消息长度低32位;
    uint32_t Length_High;           //lcg: 消息长度高32位;
    uint8_t Message_Block[64];      //lcg: 512位消息块;
    int32_t Message_Block_Index;    //lcg: 消息块当前索引;
    int32_t Computed;               //lcg: 是否已计算完成;
    int32_t Corrupted;              //lcg: 是否数据损坏;
} SHA1Context;

//lcg: SHA1循环左移宏;
#define SHA1CircularShift(bits, word) ((((word) << (bits)) & 0xFFFFFFFF) | ((word) >> (32 - (bits))))



/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_hex_printf                                                    */
/* 功能: 以十六进制格式打印数据缓冲区内容,用于调试                  */
/* 参数:                                                           */
/*   - f: 输出文件流指针(stdout/stderr)                            */
/*   - dat: 要打印的数据缓冲区指针                                 */
/*   - len: 数据长度                                               */
/* 返回值: 无                                                       */
/* 说明: 每个字节以"%02X "格式输出,末尾换行                         */
/*******************************************************************/
static void ws_com_hex_printf(FILE* f, void* dat, uint32_t len)
{
    uint8_t* p = (uint8_t*)dat;         //lcg: 转换为字节指针便于遍历;
    uint32_t i;
    for (i = 0; i < len; i++)
        fprintf(f, "%02X ", p[i]);      //lcg: 输出单字节十六进制;
    fprintf(f, "\r\n");                 //lcg: 输出换行符;
}


/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_delayus                                                */
/* 功能: 微秒级精确延时函数                                         */
/* 参数:                                                           */
/*   - us: 延时时间(微秒)                                          */
/* 返回值: 无                                                       */
/* 说明: 使用select实现精确延时,比usleep更准确                      */
/*******************************************************************/
void ws_com_delayus(uint32_t us)
{
    struct timeval tim;
    tim.tv_sec = us / 1000000;          //lcg: 计算秒数部分;
    tim.tv_usec = us % 1000000;         //lcg: 计算微秒部分;
    select(0, NULL, NULL, NULL, &tim);  //lcg: 使用select实现延时;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_delayms                                                */
/* 功能: 毫秒级延时函数                                             */
/* 参数:                                                           */
/*   - ms: 延时时间(毫秒)                                          */
/* 返回值: 无                                                       */
/* 说明: 内部调用ws_com_delayus实现                                     */
/*******************************************************************/
void ws_com_delayms(uint32_t ms)
{
    ws_com_delayus(ms * 1000);              //lcg: 毫秒转微秒后调用;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_time_local_str                                                   */
/* 功能: 获取当前时间戳字符串                                       */
/* 参数: 无                                                         */
/* 返回值: char* - 格式为HH:MM:SS的时间字符串指针                   */
/* 说明: 返回静态缓冲区,非线程安全,时区为UTC+8                      */
/*******************************************************************/
char* ws_com_time_local_str(void)
{
    static char timeStr[9] = {0};       //lcg: 静态缓冲区存储时间字符串;
    struct timeval tv = {0};
    gettimeofday(&tv, NULL);            //lcg: 获取当前时间;
    snprintf(timeStr, sizeof(timeStr), "%02ld:%02ld:%02ld",
             (tv.tv_sec % 86400 / 3600 + 8) % 24,   //lcg: 小时(UTC+8时区);
             tv.tv_sec % 3600 / 60,                 //lcg: 分钟;
             tv.tv_sec % 60);                       //lcg: 秒;
    return timeStr;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_get_host_dns_thread                                          */
/* 功能: 域名解析线程函数,在独立线程中执行DNS查询                   */
/* 参数:                                                           */
/*   - argv: GetHostName_Struct结构体指针                          */
/* 返回值: void* - 始终返回NULL                                     */
/* 说明: 使用可重入函数gethostbyname_r避免多线程问题                */
/*******************************************************************/
static void* ws_com_get_host_dns_thread(void* argv)
{
    int32_t ret;
    char buf[1024];
    struct hostent host_body, *host = NULL;
    struct in_addr **addr_list;
    GetHostName_Struct *gs = (GetHostName_Struct *)argv;
    //lcg: 使用可重入版本gethostbyname_r进行域名解析;
    if (gethostbyname_r(gs->ip, &host_body, buf, sizeof(buf), &host, &ret)){
        gs->actionEnd = true;           //lcg: 解析失败,标记结束;
        return NULL;
    }
    if (host == NULL){
        gs->actionEnd = true;           //lcg: 无解析结果,标记结束;
        return NULL;
    }
    addr_list = (struct in_addr **)host->h_addr_list;
    //lcg: 一个域名可解析出多个IP,这里只使用第一个;
    if (addr_list[0] == NULL){
        gs->actionEnd = true;           //lcg: IP列表为空,标记结束;
        return NULL;
    }
    memset(gs->ip, 0, sizeof(gs->ip));
    strcpy(gs->ip, (char*)(inet_ntoa(*addr_list[0])));  //lcg: 复制第一个IP;
    gs->result = true;                  //lcg: 标记解析成功;
    gs->actionEnd = true;               //lcg: 标记操作结束;
    return NULL;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_get_ip_by_hostname                                        */
/* 功能: 域名转IP地址工具函数,支持超时控制                          */
/* 参数:                                                           */
/*   - hostName: 输入的域名字符串                                  */
/*   - retIp: 输出的IP地址字符串缓冲区                             */
/*   - timeoutMs: 超时时间(毫秒)                                   */
/* 返回值: >0成功返回请求时长ms, <0失败返回负的请求时长ms           */
/* 说明: 使用独立线程执行DNS查询,主线程轮询等待结果                 */
/*******************************************************************/
int32_t ws_com_get_ip_by_hostname(const char* hostName, char* retIp, int32_t timeoutMs)
{
    int32_t timeout = 0;
    GetHostName_Struct gs;
    if (!hostName || strlen(hostName) < 1)
        return -1;                      //lcg: 参数检查失败;
    //lcg: 初始化结构体并启动解析线程;
    memset(&gs, 0, sizeof(GetHostName_Struct));
    strcpy(gs.ip, hostName);
    gs.result = false;
    gs.actionEnd = false;
    if (pthread_create(&gs.thread_id, NULL, ws_com_get_host_dns_thread, &gs) < 0)
        return -1;                      //lcg: 线程创建失败;
    //lcg: 轮询等待解析结果;
    do {
        ws_com_delayms(1);
    }
    while (!gs.actionEnd && ++timeout < timeoutMs);
    pthread_join(gs.thread_id, NULL);   //lcg: 等待线程结束;
    if (!gs.result)
        return -timeout;                //lcg: 解析失败返回负超时值;
    //lcg: 复制解析结果到输出缓冲区;
    memset(retIp, 0, strlen((const char*)retIp));
    strcpy(retIp, gs.ip);
    return timeout;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_base64_encode                                          */
/* 功能: 将二进制数据编码为Base64字符串                             */
/* 参数:                                                           */
/*   - bindata: 输入的二进制数据指针                               */
/*   - base64: 输出的Base64字符串缓冲区                            */
/*   - binlength: 输入数据长度                                     */
/* 返回值: int32_t - Base64字符串长度                               */
/* 说明: 每3字节转换为4个Base64字符,不足部分用'='填充               */
/*******************************************************************/
int32_t ws_com_base64_encode(const uint8_t* bindata, char* base64, int32_t binlength)
{
    int32_t i, j;
    uint8_t current;
    for (i = 0, j = 0; i < binlength; i += 3){
        //lcg: 取第1字节高6位;
        current = (bindata[i] >> 2);
        current &= (uint8_t)0x3F;
        base64[j++] = ws_base64char[(int32_t)current];
        //lcg: 取第1字节低2位+第2字节高4位;
        current = ((uint8_t)(bindata[i] << 4)) & ((uint8_t)0x30);
        if (i + 1 >= binlength){
            base64[j++] = ws_base64char[(int32_t)current];
            base64[j++] = '=';          //lcg: 填充字符;
            base64[j++] = '=';
            break;
        }
        current |= ((uint8_t)(bindata[i + 1] >> 4)) & ((uint8_t)0x0F);
        base64[j++] = ws_base64char[(int32_t)current];
        //lcg: 取第2字节低4位+第3字节高2位;
        current = ((uint8_t)(bindata[i + 1] << 2)) & ((uint8_t)0x3C);
        if (i + 2 >= binlength){
            base64[j++] = ws_base64char[(int32_t)current];
            base64[j++] = '=';          //lcg: 填充字符;
            break;
        }
        current |= ((uint8_t)(bindata[i + 2] >> 6)) & ((uint8_t)0x03);
        base64[j++] = ws_base64char[(int32_t)current];
        //lcg: 取第3字节低6位;
        current = ((uint8_t)bindata[i + 2]) & ((uint8_t)0x3F);
        base64[j++] = ws_base64char[(int32_t)current];
    }
    base64[j] = '\0';                   //lcg: 字符串结束符;
    return j;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_base64_decode                                          */
/* 功能: 将Base64字符串解码为二进制数据                             */
/* 参数:                                                           */
/*   - base64: 输入的Base64字符串                                  */
/*   - bindata: 输出的二进制数据缓冲区                             */
/* 返回值: int32_t - 解码后的二进制数据长度                         */
/* 说明: 每4个Base64字符转换为3字节,遇到'='停止解码                 */
/*******************************************************************/
int32_t ws_com_base64_decode(const char* base64, uint8_t* bindata)
{
    int32_t i, j;
    uint8_t k;
    uint8_t temp[4];
    for (i = 0, j = 0; base64[i] != '\0'; i += 4){
        memset(temp, 0xFF, sizeof(temp));
        //lcg: 查找4个Base64字符在字符集中的索引;
        for (k = 0; k < 64; k++){
            if (ws_base64char[k] == base64[i])
                temp[0] = k;
        }
        for (k = 0; k < 64; k++){
            if (ws_base64char[k] == base64[i + 1])
                temp[1] = k;
        }
        for (k = 0; k < 64; k++){
            if (ws_base64char[k] == base64[i + 2])
                temp[2] = k;
        }
        for (k = 0; k < 64; k++){
            if (ws_base64char[k] == base64[i + 3])
                temp[3] = k;
        }
        //lcg: 组合第1字节;
        bindata[j++] = ((uint8_t)(((uint8_t)(temp[0] << 2)) & 0xFC)) |
                       ((uint8_t)((uint8_t)(temp[1] >> 4) & 0x03));
        if (base64[i + 2] == '=')
            break;                      //lcg: 遇到填充符停止;
        //lcg: 组合第2字节;
        bindata[j++] = ((uint8_t)(((uint8_t)(temp[1] << 4)) & 0xF0)) |
                       ((uint8_t)((uint8_t)(temp[2] >> 2) & 0x0F));
        if (base64[i + 3] == '=')
            break;                      //lcg: 遇到填充符停止;
        //lcg: 组合第3字节;
        bindata[j++] = ((uint8_t)(((uint8_t)(temp[2] << 6)) & 0xF0)) |
                       ((uint8_t)(temp[3] & 0x3F));
    }
    return j;
}


/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_sha1_process_message_block                                   */
/* 功能: 处理一个512位的消息块,更新SHA1摘要                         */
/* 参数:                                                           */
/*   - context: SHA1上下文结构体指针                               */
/* 返回值: 无                                                       */
/* 说明: SHA1核心算法,执行80轮变换                                  */
/*******************************************************************/
static void ws_com_sha1_process_message_block(SHA1Context *context)
{
    const uint32_t K[] = {0x5A827999, 0x6ED9EBA1, 0x8F1BBCDC, 0xCA62C1D6};   //lcg: SHA1常量;
    int32_t t;
    uint32_t temp;
    uint32_t W[80];                     //lcg: 80个32位字的消息调度数组;
    uint32_t A, B, C, D, E;             //lcg: 5个工作变量;
    //lcg: 将16个32位字从消息块复制到W[0..15];
    for (t = 0; t < 16; t++){
        W[t] = ((uint32_t)context->Message_Block[t * 4]) << 24;
        W[t] |= ((uint32_t)context->Message_Block[t * 4 + 1]) << 16;
        W[t] |= ((uint32_t)context->Message_Block[t * 4 + 2]) << 8;
        W[t] |= ((uint32_t)context->Message_Block[t * 4 + 3]);
    }
    //lcg: 扩展W[16..79];
    for (t = 16; t < 80; t++)
        W[t] = SHA1CircularShift(1, W[t - 3] ^ W[t - 8] ^ W[t - 14] ^ W[t - 16]);
    //lcg: 初始化工作变量;
    A = context->Message_Digest[0];
    B = context->Message_Digest[1];
    C = context->Message_Digest[2];
    D = context->Message_Digest[3];
    E = context->Message_Digest[4];
    //lcg: 执行80轮变换,每20轮使用不同的逻辑函数;
    for (t = 0; t < 20; t++){
        temp = SHA1CircularShift(5, A) + ((B & C) | ((~B) & D)) + E + W[t] + K[0];
        temp &= 0xFFFFFFFF;
        E = D;
        D = C;
        C = SHA1CircularShift(30, B);
        B = A;
        A = temp;
    }
    for (t = 20; t < 40; t++){
        temp = SHA1CircularShift(5, A) + (B ^ C ^ D) + E + W[t] + K[1];
        temp &= 0xFFFFFFFF;
        E = D;
        D = C;
        C = SHA1CircularShift(30, B);
        B = A;
        A = temp;
    }
    for (t = 40; t < 60; t++){
        temp = SHA1CircularShift(5, A) + ((B & C) | (B & D) | (C & D)) + E + W[t] + K[2];
        temp &= 0xFFFFFFFF;
        E = D;
        D = C;
        C = SHA1CircularShift(30, B);
        B = A;
        A = temp;
    }
    for (t = 60; t < 80; t++){
        temp = SHA1CircularShift(5, A) + (B ^ C ^ D) + E + W[t] + K[3];
        temp &= 0xFFFFFFFF;
        E = D;
        D = C;
        C = SHA1CircularShift(30, B);
        B = A;
        A = temp;
    }
    //lcg: 更新消息摘要;
    context->Message_Digest[0] = (context->Message_Digest[0] + A) & 0xFFFFFFFF;
    context->Message_Digest[1] = (context->Message_Digest[1] + B) & 0xFFFFFFFF;
    context->Message_Digest[2] = (context->Message_Digest[2] + C) & 0xFFFFFFFF;
    context->Message_Digest[3] = (context->Message_Digest[3] + D) & 0xFFFFFFFF;
    context->Message_Digest[4] = (context->Message_Digest[4] + E) & 0xFFFFFFFF;
    context->Message_Block_Index = 0;   //lcg: 重置消息块索引;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_sha1_reset                                                 */
/* 功能: 重置SHA1上下文,初始化为标准初始值                          */
/* 参数:                                                           */
/*   - context: SHA1上下文结构体指针                               */
/* 返回值: 无                                                       */
/* 说明: 必须在开始新的哈希计算前调用                               */
/*******************************************************************/
static void ws_com_sha1_reset(SHA1Context* context)
{
    context->Length_Low = 0;
    context->Length_High = 0;
    context->Message_Block_Index = 0;
    //lcg: SHA1标准初始化常量;
    context->Message_Digest[0] = 0x67452301;
    context->Message_Digest[1] = 0xEFCDAB89;
    context->Message_Digest[2] = 0x98BADCFE;
    context->Message_Digest[3] = 0x10325476;
    context->Message_Digest[4] = 0xC3D2E1F0;
    context->Computed = 0;
    context->Corrupted = 0;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_sha1_pad_message                                            */
/* 功能: 对消息进行填充,使其长度为512位的倍数                       */
/* 参数:                                                           */
/*   - context: SHA1上下文结构体指针                               */
/* 返回值: 无                                                       */
/* 说明: 填充格式:1位'1'+若干'0'+64位长度                           */
/*******************************************************************/
static void ws_com_sha1_pad_message(SHA1Context* context)
{
    //lcg: 如果消息块索引>55,需要两个块来完成填充;
    if (context->Message_Block_Index > 55){
        context->Message_Block[context->Message_Block_Index++] = 0x80;  //lcg: 填充1位'1';
        while (context->Message_Block_Index < 64)
            context->Message_Block[context->Message_Block_Index++] = 0; //lcg: 填充'0';
        ws_com_sha1_process_message_block(context);
        while (context->Message_Block_Index < 56)
            context->Message_Block[context->Message_Block_Index++] = 0;
    }
    else{
        context->Message_Block[context->Message_Block_Index++] = 0x80;  //lcg: 填充1位'1';
        while (context->Message_Block_Index < 56)
            context->Message_Block[context->Message_Block_Index++] = 0; //lcg: 填充'0';
    }
    //lcg: 附加64位消息长度(位数);
    context->Message_Block[56] = (context->Length_High >> 24) & 0xFF;
    context->Message_Block[57] = (context->Length_High >> 16) & 0xFF;
    context->Message_Block[58] = (context->Length_High >> 8) & 0xFF;
    context->Message_Block[59] = (context->Length_High) & 0xFF;
    context->Message_Block[60] = (context->Length_Low >> 24) & 0xFF;
    context->Message_Block[61] = (context->Length_Low >> 16) & 0xFF;
    context->Message_Block[62] = (context->Length_Low >> 8) & 0xFF;
    context->Message_Block[63] = (context->Length_Low) & 0xFF;
    ws_com_sha1_process_message_block(context);   //lcg: 处理最后一个消息块;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_sha1_result                                                */
/* 功能: 完成SHA1计算并返回结果                                     */
/* 参数:                                                           */
/*   - context: SHA1上下文结构体指针                               */
/* 返回值: int32_t - 1成功, 0失败(数据损坏)                         */
/* 说明: 调用后Message_Digest中包含最终哈希值                       */
/*******************************************************************/
static int32_t ws_com_sha1_result(SHA1Context* context)
{
    if (context->Corrupted){
        return 0;                       //lcg: 数据损坏返回失败;
    }
    if (!context->Computed){
        ws_com_sha1_pad_message(context);        //lcg: 执行消息填充;
        context->Computed = 1;          //lcg: 标记计算完成;
    }
    return 1;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_sha1_input                                                 */
/* 功能: 向SHA1上下文输入消息数据                                   */
/* 参数:                                                           */
/*   - context: SHA1上下文结构体指针                               */
/*   - message_array: 输入消息数据                                 */
/*   - length: 消息长度                                            */
/* 返回值: 无                                                       */
/* 说明: 可多次调用输入大量数据                                     */
/*******************************************************************/
static void ws_com_sha1_input(SHA1Context* context, const char* message_array, uint32_t length)
{
    if (!length)
        return;                         //lcg: 长度为0直接返回;
    if (context->Computed || context->Corrupted){
        context->Corrupted = 1;         //lcg: 已计算或已损坏则标记损坏;
        return;
    }
    while (length-- && !context->Corrupted){
        //lcg: 将消息字节添加到消息块;
        context->Message_Block[context->Message_Block_Index++] = (*message_array & 0xFF);
        //lcg: 更新消息长度(位数);
        context->Length_Low += 8;
        context->Length_Low &= 0xFFFFFFFF;
        if (context->Length_Low == 0){
            context->Length_High++;
            context->Length_High &= 0xFFFFFFFF;
            if (context->Length_High == 0)
                context->Corrupted = 1; //lcg: 消息过长导致溢出;
        }
        //lcg: 消息块满512位时处理;
        if (context->Message_Block_Index == 64){
            ws_com_sha1_process_message_block(context);
        }
        message_array++;
    }
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_sha1_hash                                                 */
/* 功能: 计算字符串的SHA1哈希值                                     */
/* 参数:                                                           */
/*   - source: 输入字符串                                          */
/* 返回值: char* - 40字符的十六进制哈希字符串(需free释放)           */
/* 说明: 返回值需要调用者释放内存                                   */
/*******************************************************************/
static char* ws_com_sha1_hash(const char* source)
{
    SHA1Context sha;
    char* buff = NULL;
    ws_com_sha1_reset(&sha);                    //lcg: 初始化SHA1上下文;
    ws_com_sha1_input(&sha, source, strlen(source));    //lcg: 输入数据;
    if (!ws_com_sha1_result(&sha))
        WS_ERR("SHA1 ERROR: Could not compute message digest \r\n");
    else{
        buff = (char*)calloc(128, sizeof(char));
        //lcg: 格式化为40字符十六进制字符串;
        sprintf(buff, "%08X%08X%08X%08X%08X",
                sha.Message_Digest[0],
                sha.Message_Digest[1],
                sha.Message_Digest[2],
                sha.Message_Digest[3],
                sha.Message_Digest[4]);
    }
    return buff;
}



/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_get_random_string                                        */
/* 功能: 生成指定长度的随机字节序列                                 */
/* 参数:                                                           */
/*   - buff: 存储随机字节的缓冲区                                  */
/*   - len: 要生成的随机字节数                                     */
/* 返回值: 无                                                       */
/* 说明: 用于生成WebSocket握手密钥的随机数据                        */
/*******************************************************************/
static void ws_com_get_random_string(char* buff, uint32_t len)
{
    uint32_t i;
    uint8_t temp;
    srand((int32_t)time(0));            //lcg: 使用当前时间作为随机种子;
    for (i = 0; i < len; i++){
        temp = (uint8_t)(rand() % 256);
        if (temp == 0)                  //lcg: 随机数不要0,避免字符串截断;
            temp = 128;
        buff[i] = temp;
    }
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_client_build_shakekey                                          */
/* 功能: 构建客户端WebSocket握手密钥                                */
/* 参数:                                                           */
/*   - key: 输出的Base64编码密钥字符串                             */
/* 返回值: int32_t - 密钥字符串长度                                 */
/* 说明: 生成16字节随机数据并Base64编码                             */
/*******************************************************************/
static int32_t ws_com_client_build_shakekey(char* key)
{
    char tempKey[16] = {0};
    ws_com_get_random_string(tempKey, 16);    //lcg: 生成16字节随机数据;
    return ws_com_base64_encode((const uint8_t*)tempKey, (char*)key, 16);   //lcg: Base64编码;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_server_build_rsp_shakekey                                   */
/* 功能: 构建服务端WebSocket握手响应密钥                            */
/* 参数:                                                           */
/*   - acceptKey: 客户端发送的Sec-WebSocket-Key                    */
/*   - acceptKeyLen: 密钥长度                                      */
/*   - respondKey: 输出的Sec-WebSocket-Accept响应密钥              */
/* 返回值: int32_t - 响应密钥字符串长度                             */
/* 说明: acceptKey+GUID进行SHA1哈希后Base64编码                     */
/*******************************************************************/
static int32_t ws_com_server_build_rsp_shakekey(char* acceptKey, uint32_t acceptKeyLen, char* respondKey)
{
    char* clientKey;
    char* sha1DataTemp;
    uint8_t* sha1Data;
    int32_t i, j, sha1DataTempLen, ret;
    const char guid[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";  //lcg: WebSocket协议规定的GUID;
    uint32_t guidLen;
    if (acceptKey == NULL)
        return 0;
    guidLen = sizeof(guid);
    //lcg: 拼接acceptKey和GUID;
    clientKey = (char*)calloc(acceptKeyLen + guidLen + 10, sizeof(char));
    memcpy(clientKey, acceptKey, acceptKeyLen);
    memcpy(&clientKey[acceptKeyLen], guid, guidLen);
    //lcg: 计算SHA1哈希;
    sha1DataTemp = ws_com_sha1_hash(clientKey);
    sha1DataTempLen = strlen((const char*)sha1DataTemp);
    sha1Data = (uint8_t*)calloc(sha1DataTempLen / 2 + 1, sizeof(char));
    //lcg: 将十六进制字符串转换为字节数组;
    for (i = j = 0; i < sha1DataTempLen;){
        if (sha1DataTemp[i] > '9')
            sha1Data[j] = (10 + sha1DataTemp[i] - 'A') << 4;
        else
            sha1Data[j] = (sha1DataTemp[i] - '0') << 4;
        i += 1;
        if (sha1DataTemp[i] > '9')
            sha1Data[j] |= (10 + sha1DataTemp[i] - 'A');
        else
            sha1Data[j] |= (sha1DataTemp[i] - '0');
        i += 1;
        j += 1;
    }
    //lcg: Base64编码生成响应密钥;
    ret = ws_com_base64_encode((const uint8_t*)sha1Data, (char*)respondKey, j);
    free(sha1DataTemp);
    free(sha1Data);
    free(clientKey);
    return ret;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_verify_server_rsp_shakeKey_if_match                                          */
/* 功能: 验证服务端返回的握手响应密钥是否正确                       */
/* 参数:                                                           */
/*   - clientKey: 客户端发送的原始密钥                             */
/*   - clientKeyLen: 客户端密钥长度                                */
/*   - acceptKey: 服务端返回的响应密钥                             */
/*   - acceptKeyLen: 响应密钥长度                                  */
/* 返回值: int32_t - 0匹配成功, -1匹配失败                          */
/* 说明: 客户端用于验证服务端握手响应的合法性                       */
/*******************************************************************/
static int32_t ws_com_verify_server_rsp_shakeKey_if_match(char* clientKey, int32_t clientKeyLen, char* acceptKey, int32_t acceptKeyLen)
{
    int32_t retLen;
    char tempKey[256] = {0};
    //lcg: 根据客户端密钥计算期望的响应密钥;
    retLen = ws_com_server_build_rsp_shakekey(clientKey, clientKeyLen, tempKey);
    if (retLen != acceptKeyLen){
        WS_ERR("len err, clientKey[%d] != acceptKey[%d]\r\n", retLen, acceptKeyLen);
        return -1;
    }
    else if (strcmp((const char*)tempKey, (const char*)acceptKey) != 0){
        WS_ERR("strcmp err, clientKey[%s -> %s] != acceptKey[%s]\r\n", clientKey, tempKey, acceptKey);
        return -1;
    }
    return 0;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_client_build_http_req_head                                          */
/* 功能: 构建客户端WebSocket握手HTTP请求头                          */
/* 参数:                                                           */
/*   - ip: 服务器IP地址                                            */
/*   - port: 服务器端口                                            */
/*   - path: 请求路径(如"/ws")                                     */
/*   - shakeKey: 握手密钥(Sec-WebSocket-Key)                       */
/*   - package: 输出的完整HTTP请求字符串                           */
/* 返回值: 无                                                       */
/* 说明: 生成标准的WebSocket升级请求                                */
/*******************************************************************/
static void ws_com_client_build_http_req_head(char* ip, int32_t port, char* path, char* shakeKey, char* package)
{
    //lcg: WebSocket握手HTTP请求模板;
    const char httpDemo[] =
        "GET %s HTTP/1.1\r\n"
        "Connection: Upgrade\r\n"
        "Host: %s:%d\r\n"
        "Sec-WebSocket-Key: %s\r\n"
        "Sec-WebSocket-Version: 13\r\n"
        "Upgrade: websocket\r\n\r\n";
    sprintf(package, httpDemo, path, ip, port, shakeKey);
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_server_build_http_rsp                                       */
/* 功能: 构建服务端WebSocket握手HTTP响应                            */
/* 参数:                                                           */
/*   - acceptKey: 客户端发送的Sec-WebSocket-Key                    */
/*   - acceptKeyLen: 密钥长度                                      */
/*   - package: 输出的完整HTTP响应字符串                           */
/* 返回值: 无                                                       */
/* 说明: 生成101 Switching Protocols响应                            */
/*******************************************************************/
static void ws_com_server_build_http_rsp(char* acceptKey, uint32_t acceptKeyLen, char* package)
{
    //lcg: WebSocket握手HTTP响应模板;
    const char httpDemo[] =
        "HTTP/1.1 101 Switching Protocols\r\n"
        "Upgrade: websocket\r\n"
        "Server: Microsoft-HTTPAPI/2.0\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Accept: %s\r\n"
        "%s\r\n\r\n";
    time_t now;
    struct tm *tm_now;
    char timeStr[256] = {0};
    char respondShakeKey[256] = {0};
    //lcg: 构建响应握手密钥;
    ws_com_server_build_rsp_shakekey(acceptKey, acceptKeyLen, respondShakeKey);
    //lcg: 构建时间字符串;
    time(&now);
    tm_now = localtime(&now);
    strftime(timeStr, sizeof(timeStr), "Date: %a, %d %b %Y %T %Z", tm_now);
    //lcg: 组装HTTP响应;
    sprintf(package, httpDemo, respondShakeKey, timeStr);
}



/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_tx_data_enpackage                                              */
/* 功能: WebSocket数据帧打包                                        */
/* 参数:                                                           */
/*   - data: 要发送的原始数据                                      */
/*   - dataLen: 数据长度                                           */
/*   - package: 输出的打包后数据                                   */
/*   - packageMaxLen: 输出缓冲区最大长度                           */
/*   - mask: 是否使用掩码(客户端到服务端必须使用)                   */
/*   - type: 数据类型(文本/二进制/PING/PONG等)                     */
/* 返回值: >0打包后长度, <=0打包失败                                */
/* 说明: 遵循RFC6455数据帧格式                                      */
/*******************************************************************/
static int32_t ws_com_tx_data_enpackage(uint8_t* data,
                                        uint32_t dataLen,
                                        uint8_t* package,
                                        uint32_t packageMaxLen,
                                        bool mask,
                                        WebsocketDataTypeST type)
{
    uint32_t i, pkgLen = 0;
    uint8_t maskKey[4] = {0};           //lcg: 4字节掩码密钥;
    uint32_t maskCount = 0;
    //lcg: 最小长度检查;
    if (packageMaxLen < 2)
        return -1;
    //lcg: 根据包类型设置第一字节(FIN+OPCODE);
    if (type == WDT_MINDATA)
        *package++ = 0x80;              //lcg: 延续帧;
    else if (type == WDT_TXTDATA)
        *package++ = 0x81;              //lcg: 文本帧;
    else if (type == WDT_BINDATA)
        *package++ = 0x82;              //lcg: 二进制帧;
    else if (type == WDT_DISCONN)
        *package++ = 0x88;              //lcg: 关闭帧;
    else if (type == WDT_PING)
        *package++ = 0x89;              //lcg: PING帧;
    else if (type == WDT_PONG)
        *package++ = 0x8A;              //lcg: PONG帧;
    else
        return -1;
    pkgLen += 1;
    //lcg: 设置掩码位;
    if (mask)
        *package = 0x80;
    //lcg: 7位长度编码(0-125);
    if (dataLen < 126){
        *package++ |= (dataLen & 0x7F);
        pkgLen += 1;
    }
    //lcg: 16位长度编码(126-65535);
    else if (dataLen < 65536){
        if (packageMaxLen < 4)
            return -1;
        *package++ |= 0x7E;             //lcg: 长度标记126;
        *package++ = (uint8_t)((dataLen >> 8) & 0xFF);
        *package++ = (uint8_t)((dataLen >> 0) & 0xFF);
        pkgLen += 3;
    }
    //lcg: 64位长度编码(>65535);
    else{
        if (packageMaxLen < 10)
            return -1;
        *package++ |= 0x7F;             //lcg: 长度标记127;
        *package++ = 0;                 //lcg: 高32位置0(uint32_t暂不支持那么大数据);
        *package++ = 0;
        *package++ = 0;
        *package++ = 0;
        *package++ = (uint8_t)((dataLen >> 24) & 0xFF);
        *package++ = (uint8_t)((dataLen >> 16) & 0xFF);
        *package++ = (uint8_t)((dataLen >> 8) & 0xFF);
        *package++ = (uint8_t)((dataLen >> 0) & 0xFF);
        pkgLen += 9;
    }
    //lcg: 使用掩码时,数据与掩码密钥异或;
    if (mask){
        if (packageMaxLen < pkgLen + dataLen + 4)
            return -1;                  //lcg: 长度不足;
        //lcg: 随机生成4字节掩码密钥;
        ws_com_get_random_string((char*)maskKey, sizeof(maskKey));
        *package++ = maskKey[0];
        *package++ = maskKey[1];
        *package++ = maskKey[2];
        *package++ = maskKey[3];
        pkgLen += 4;
        //lcg: 数据与掩码异或加密;
        for (i = 0, maskCount = 0; i < dataLen; i++, maskCount++){
            if (maskCount == 4)         //lcg: 掩码循环使用;
                maskCount = 0;
            *package++ = maskKey[maskCount] ^ data[i];
        }
        pkgLen += i;
        *package = '\0';                //lcg: 字符串结束符;
    }
    //lcg: 不使用掩码,直接复制数据;
    else{
        if (packageMaxLen < pkgLen + dataLen)
            return -1;                  //lcg: 长度不足;
        for (i = 0; i < dataLen; i++)
            *package++ = data[i];       //lcg: 手动复制避免指针重叠问题;
        pkgLen += i;
        *package = '\0';                //lcg: 字符串结束符;
    }
    return pkgLen;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_rx_data_depackage                                              */
/* 功能: WebSocket数据帧解包                                        */
/* 参数:                                                           */
/*   - data: 输入的原始数据,解包后数据覆写到此                      */
/*   - len: 原始数据长度                                           */
/*   - retDataLen: 输出解包后数据长度                              */
/*   - retHeadLen: 输出帧头长度                                    */
/*   - retPkgType: 输出数据类型                                    */
/* 返回值: >0解包成功返回数据长度, <0数据不完整返回缺失长度, 0格式错误 */
/* 说明: 建议先recv14字节解析头部,再根据返回值recv剩余数据          */
/*******************************************************************/
static int32_t ws_com_rx_data_depackage(uint8_t* data,
                                        uint32_t len,
                                        uint32_t* retDataLen,
                                        uint32_t* retHeadLen,
                                        WebsocketDataTypeST* retPkgType)
{
    uint32_t cIn, cOut;
    uint8_t type;                       //lcg: 包类型;
    uint32_t dataOffset = 2;            //lcg: 数据段起始偏移;
    uint32_t dataLen = 0;               //lcg: 数据段长度;
    uint8_t maskKey[4] = {0};           //lcg: 掩码密钥;
    bool mask = false;                  //lcg: 是否有掩码;
    uint8_t maskCount = 0;
    //lcg: 数据长度过短;
    if (len < 2)
        return 0;
    //lcg: 解析第一字节(FIN+OPCODE);
    if ((data[0] & 0x80) == 0x80){
        type = data[0] & 0x0F;
        if (type == 0x00)
            *retPkgType = WDT_MINDATA;  //lcg: 延续帧;
        else if (type == 0x01)
            *retPkgType = WDT_TXTDATA;  //lcg: 文本帧;
        else if (type == 0x02)
            *retPkgType = WDT_BINDATA;  //lcg: 二进制帧;
        else if (type == 0x08)
            *retPkgType = WDT_DISCONN;  //lcg: 关闭帧;
        else if (type == 0x09)
            *retPkgType = WDT_PING;     //lcg: PING帧;
        else if (type == 0x0A)
            *retPkgType = WDT_PONG;     //lcg: PONG帧;
        else
            return 0;
    }
    else
        return 0;
    //lcg: 解析第二字节(MASK+长度);
    if ((data[1] & 0x80) == 0x80){
        mask = true;                    //lcg: 有掩码;
        maskCount = 4;
    }
    //lcg: 获取数据长度;
    dataLen = data[1] & 0x7F;
    //lcg: 16位长度编码;
    if (dataLen == 126){
        if (len < 4)
            return 0;                   //lcg: 数据不足以包含长度信息;
        dataLen = data[2];
        dataLen = (dataLen << 8) + data[3];
        *retDataLen = dataLen;
        *retHeadLen = 4 + maskCount;
        if (len < (uint32_t)(4 + maskCount))
            return -(int32_t)(4 + maskCount + dataLen - len);
        //lcg: 获取掩码密钥;
        if (mask){
            maskKey[0] = data[4];
            maskKey[1] = data[5];
            maskKey[2] = data[6];
            maskKey[3] = data[7];
            dataOffset = 8;
        }
        else
            dataOffset = 4;
    }
    //lcg: 64位长度编码;
    else if (dataLen == 127){
        if (len < 10)
            return 0;                   //lcg: 数据不足以包含长度信息;
        //lcg: 前4字节必须为0(不支持超大数据);
        if (data[2] != 0 || data[3] != 0 || data[4] != 0 || data[5] != 0)
            return 0;
        dataLen = data[6];
        dataLen = (dataLen << 8) | data[7];
        dataLen = (dataLen << 8) | data[8];
        dataLen = (dataLen << 8) | data[9];
        *retDataLen = dataLen;
        *retHeadLen = 10 + maskCount;
        if (len < (uint32_t)(10 + maskCount))
            return -(int32_t)(10 + maskCount + dataLen - len);
        //lcg: 获取掩码密钥;
        if (mask){
            maskKey[0] = data[10];
            maskKey[1] = data[11];
            maskKey[2] = data[12];
            maskKey[3] = data[13];
            dataOffset = 14;
        }
        else
            dataOffset = 10;
    }
    //lcg: 7位长度编码;
    else{
        *retDataLen = dataLen;
        *retHeadLen = 2 + maskCount;
        if (len < (uint32_t)(2 + maskCount))
            return -(int32_t)(2 + maskCount + dataLen - len);
        //lcg: 获取掩码密钥;
        if (mask){
            maskKey[0] = data[2];
            maskKey[1] = data[3];
            maskKey[2] = data[4];
            maskKey[3] = data[5];
            dataOffset = 6;
        }
        else
            dataOffset = 2;
    }
    //lcg: 检查数据是否完整;
    if (len < dataLen + dataOffset)
        return -(int32_t)(dataLen + dataOffset - len);
    //lcg: 有掩码时进行异或解密;
    if (mask){
        cIn = dataOffset;
        cOut = 0;
        maskCount = 0;
        for (; cOut < dataLen; cIn++, cOut++, maskCount++){
            if (maskCount == 4)         //lcg: 掩码循环使用;
                maskCount = 0;
            data[cOut] = maskKey[maskCount] ^ data[cIn];
        }
        data[cOut] = '\0';              //lcg: 字符串结束符;
    }
    //lcg: 无掩码直接复制数据;
    else{
        cIn = dataOffset;
        cOut = 0;
        for (; cOut < dataLen; cIn++, cOut++)
            data[cOut] = data[cIn];     //lcg: 手动复制避免指针重叠问题;
        data[dataLen] = '\0';           //lcg: 字符串结束符;
    }
    //lcg: 特殊包数据段长度可能为0,置为1以区分格式错误;
    if (dataLen == 0)
        dataLen = 1;
    return dataLen;
}


/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_client_request_server                                          */
/* 功能: 客户端发起WebSocket连接请求                                */
/* 参数:                                                           */
/*   - ip: 服务器IP地址或域名                                      */
/*   - port: 服务器端口                                            */
/*   - path: 请求路径(如"/ws")                                     */
/*   - timeoutMs: 连接超时时间(毫秒),0使用默认1000ms               */
/* 返回值: >0连接成功返回socket描述符, <=0失败返回负的耗时ms        */
/* 说明: 自动进行域名解析和HTTP握手                                 */
/*******************************************************************/
int32_t ws_com_client_request_server(char* ip, int32_t port, char* path, int32_t timeoutMs)
{
    int32_t ret, fd;
    int32_t timeoutCount = 0;
    char retBuff[512] = {0};
    char httpHead[512] = {0};
    char shakeKey[128] = {0};
    char tempIp[128] = {0};
    char* p;
    //lcg: 配置服务器地址结构体;
    struct sockaddr_in report_addr;
    memset(&report_addr, 0, sizeof(report_addr));
    report_addr.sin_family = AF_INET;           //lcg: IPv4;
    report_addr.sin_port = htons(port);         //lcg: 端口号;
    //lcg: 解析服务器IP地址,支持域名自动转换;
    if ((report_addr.sin_addr.s_addr = inet_addr(ip)) == INADDR_NONE){
        ret = ws_com_get_ip_by_hostname(ip, tempIp, 1000);
        if (ret < 0)
            return ret;
        else if (strlen((const char*)tempIp) < 7)
            return -ret;
        else
            timeoutCount += ret;
        if ((report_addr.sin_addr.s_addr = inet_addr(tempIp)) == INADDR_NONE)
            return -ret;
        #ifdef WS_DEBUG
        WS_COM_INFO_PRINTF("Host(%s) to IP(%s)\r\n", ip, tempIp);
        #endif
    }
    //lcg: 默认超时1秒;
    if (timeoutMs == 0)
        timeoutMs = 1000;
    //lcg: 创建TCP socket;
    if ((fd = socket(AF_INET, SOCK_STREAM, 0)) < 0){
        WS_ERR("socket error\r\n");
        return -1;
    }
    //lcg: 连接服务器,支持超时;
    timeoutCount = 0;
    while (connect(fd, (struct sockaddr *)&report_addr, sizeof(struct sockaddr)) != 0){
        if (++timeoutCount > timeoutMs){
            WS_ERR("connect to %s:%d timeout(%dms)\r\n", ip, port, timeoutCount);
            close(fd);
            return -timeoutCount;
        }
        ws_com_delayms(1);
    }
    //lcg: 设置非阻塞模式;
    ret = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, ret | O_NONBLOCK);
    //lcg: 构建并发送HTTP握手请求;
    memset(shakeKey, 0, sizeof(shakeKey));
    ws_com_client_build_shakekey(shakeKey);                 //lcg: 生成握手密钥;
    memset(httpHead, 0, sizeof(httpHead));
    ws_com_client_build_http_req_head(ip, port, path, "qQIXdp+1Ob2l9fdx1A/5PA==", (char*)httpHead);
    send(fd, httpHead, strlen((const char*)httpHead), MSG_NOSIGNAL);
    WS_COM_INFO_PRINTF("connect: %dms\r\n%s\r\n", timeoutCount, httpHead);
    //lcg: 等待服务器响应;
    while (1){
        memset(retBuff, 0, sizeof(retBuff));
        ret = recv(fd, retBuff, sizeof(retBuff), MSG_NOSIGNAL);
        if (ret > 0){
            WS_COM_INFO_PRINTF("recv: len %d / %dms\r\n%s\r\n", ret, timeoutCount, retBuff);
            //lcg: 检查是否为HTTP响应;
            if (strncmp((const char*)retBuff, "HTTP", 4) == 0){
                return fd;//lcg: 握手成功返回socket;
            }
            else{
                WS_ERR("recv: len %d / unknown context\r\n%s\r\n", ret, retBuff);
                ws_com_hex_printf(stderr, retBuff, ret);
            }
        }
        ws_com_delayms(1);
        //lcg: 超时检查;
        if (++timeoutCount > timeoutMs * 2)
            break;
    }
    //lcg: 连接失败,关闭socket并返回负耗时;
    close(fd);
    return -timeoutCount;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_server_reply_client                                            */
/* 功能: 服务端响应客户端WebSocket连接请求                          */
/* 参数:                                                           */
/*   - fd: socket描述符                                            */
/*   - buff: 接收到的客户端HTTP请求数据                            */
/*   - buffLen: 数据长度                                           */
/*   - path: 路径匹配检查,NULL则不检查                             */
/* 返回值: >0发送成功返回字节数, <=0失败                            */
/* 说明: 解析客户端请求并返回101响应完成握手                        */
/*******************************************************************/
int32_t ws_com_server_reply_client(int32_t fd, char* buff, int32_t buffLen, char* path)
{
    char* keyOffset;
    int32_t ret;
    char recvShakeKey[512] = {0};
    char respondPackage[1024] = {0};
    #ifdef WS_DEBUG
    WS_COM_INFO_PRINTF("recv: len %d \r\n%s\r\n", buffLen, buff);
    #endif
    //lcg: 路径匹配检查;
    if (path && !strstr((char*)buff, path)){
        WS_ERR("path not matched\r\n");
        return -1;
    }
    //lcg: 查找Sec-WebSocket-Key;
    if (!(keyOffset = strstr((char*)buff, "Sec-WebSocket-Key: "))){
        WS_ERR("Sec-WebSocket-Key not found\r\n");
        return -1;
    }
    //lcg: 提取握手密钥;
    keyOffset += strlen("Sec-WebSocket-Key: ");
    sscanf((const char*)keyOffset, "%s", recvShakeKey);
    ret = strlen((const char*)recvShakeKey);
    if (ret < 1){
        WS_ERR("Sec-WebSocket-Key not matched\r\n");
        return -1;
    }
    //lcg: 构建并发送HTTP响应;
    ws_com_server_build_http_rsp(recvShakeKey, (uint32_t)ret, respondPackage);
    return send(fd, respondPackage, strlen((const char*)respondPackage), MSG_NOSIGNAL);
}



/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_send                                                   */
/* 功能: 发送WebSocket数据                                          */
/* 参数:                                                           */
/*   - fd: socket描述符                                            */
/*   - buff: 要发送的数据                                          */
/*   - buffLen: 数据长度                                           */
/*   - mask: 是否使用掩码(客户端到服务端必须为true)                 */
/*   - type: 数据类型(WDT_NULL时直接发送不打包)                     */
/* 返回值: send函数返回值                                           */
/* 说明: 自动进行WebSocket数据帧打包                                */
/*******************************************************************/
int32_t ws_com_send(int32_t fd, void* buff, int32_t buffLen, bool mask, WebsocketDataTypeST type)
{
    uint8_t* wsPkg = NULL;
    int32_t retLen, ret;
    //lcg: 参数检查;
    if (buffLen < 0)
        return 0;
    //lcg: WDT_NULL类型直接发送原始数据;
    if (type == WDT_NULL)
        return send(fd, buff, buffLen, MSG_NOSIGNAL);
    //lcg: 分配打包缓冲区(+14预留头部空间);
    wsPkg = (uint8_t*)calloc(buffLen + 14, sizeof(uint8_t));
    retLen = ws_com_tx_data_enpackage((uint8_t*)buff, buffLen, wsPkg, (buffLen + 14), mask, type);
    if (retLen <= 0){
        free(wsPkg);
        return 0;
    }
    #ifdef WS_DEBUG
    WS_COM_INFO_PRINTF("ws_com_send: len/%d\r\n", retLen);
    ws_com_hex_printf(stdout, wsPkg, retLen);
    #endif
    ret = send(fd, wsPkg, retLen, MSG_NOSIGNAL);
    free(wsPkg);
    return ret;
}

/*******************************************************************/
/* 作者: lancaigang260320                                          */
/* 文件: ws_com.c                                                  */
/* 函数: ws_com_receive                                                   */
/* 功能: 接收并解包WebSocket数据                                    */
/* 参数:                                                           */
/*   - fd: socket描述符                                            */
/*   - buff: 数据接收缓冲区                                        */
/*   - buffSize: 缓冲区大小(至少16字节)                            */
/*   - retType: 输出数据类型                                       */
/* 返回值: >0成功返回数据长度, =0无有效数据或特殊包, <0非标准数据    */
/* 说明: 自动处理PING/PONG/DISCONN等控制帧                          */
/*******************************************************************/
int32_t ws_com_receive(int32_t fd, void* buff, int32_t buffSize, WebsocketDataTypeST* retType)
{
    int32_t ret;
    int32_t retRecv = 0;                //lcg: recv返回值;
    int32_t retDePkg;                   //lcg: 解包返回值;
    uint32_t retDataLen = 0;            //lcg: 解包数据长度;
    uint32_t retHeadLen = 0;            //lcg: 解包头部长度;
    int32_t retFinal = 0;               //lcg: 最终返回值;
    uint32_t timeout = 0;               //lcg: 接收超时计数;
    char tmp[16];                       //lcg: 临时缓冲区用于丢弃数据;
    WebsocketDataTypeST retPkgType = WDT_NULL;  //lcg: 包类型;
    char* cBuff = (char*)buff;
    //lcg: 无效缓冲区时丢弃所有数据;
    if (!buff || buffSize < 1){
        while (recv(fd, tmp, sizeof(tmp), MSG_NOSIGNAL) > 0)
            ;
    }
    //lcg: 先接收头部(最大14字节);else
    {
        if (buffSize < 16)
            WS_ERR("error, buffSize must be >= 16 \r\n");
        else
            retRecv = recv(fd, buff, 14, MSG_NOSIGNAL);
    }
    if (retRecv > 0){
        //lcg: 尝试解包;
        retDePkg = ws_com_rx_data_depackage((uint8_t*)buff, retRecv, &retDataLen, &retHeadLen, &retPkgType);
        //lcg: 非标准数据包或缓冲区不足;
        if (retDePkg == 0 || (retDePkg < 0 && retRecv - retDePkg > buffSize)){
            retRecv += recv(fd, &cBuff[retRecv], buffSize - retRecv, MSG_NOSIGNAL);
            if (retDePkg < 0){
                WS_ERR("warnning, pkgLen(%d) > buffSize(%d)\r\n", retRecv - retDePkg, buffSize);
                //lcg: 丢弃超大包数据避免影响后续;
                while (recv(fd, tmp, sizeof(tmp), MSG_NOSIGNAL) > 0)
                    ;
            }
            retFinal = -retRecv;
            #ifdef WS_DEBUG
            WS_COM_INFO_PRINTF("ws_com_receive1: len/%d retDePkg/%d retDataLen/%d retHeadLen/%d retPkgType/%d\r\n",retRecv, retDePkg, retDataLen, retHeadLen, retPkgType);
            ws_com_hex_printf(stdout, buff, retRecv);
            #endif
        }
        //lcg: 正常收包;
        else{
            //lcg: 检查是否需要续传;
            if (retDePkg < 0){
                ret = recv(fd, &cBuff[retRecv], -retDePkg, MSG_NOSIGNAL);
                if (ret > 0){
                    retRecv += ret;
                    retDePkg += ret;
                }
                //lcg: 大数据需要多次recv,200ms超时;
                for (timeout = 0; timeout < 200 && retDePkg < 0;){
                    ws_com_delayms(5);
                    timeout += 5;
                    ret = recv(fd, &cBuff[retRecv], -retDePkg, MSG_NOSIGNAL);
                    if (ret > 0){
                        timeout = 0;
                        retRecv += ret;
                        retDePkg += ret;
                    }
                }
                #ifdef WS_DEBUG
                WS_COM_INFO_PRINTF("ws_com_receive2: len/%d retDePkg/%d retDataLen/%d retHeadLen/%d retPkgType/%d\r\n",retRecv, retDePkg, retDataLen, retHeadLen, retPkgType);
                ws_com_hex_printf(stdout, buff, retRecv);
                #endif
                //lcg: 二次解包;
                retDePkg = ws_com_rx_data_depackage((uint8_t*)buff, retRecv, &retDataLen, &retHeadLen, &retPkgType);
            }
            #ifdef WS_DEBUG
            WS_COM_INFO_PRINTF("ws_com_receive3: len/%d retDePkg/%d retDataLen/%d retHeadLen/%d retPkgType/%d\r\n", retRecv, retDePkg, retDataLen, retHeadLen, retPkgType);
            ws_com_hex_printf(stdout, buff, retRecv);
            #endif
            //lcg: 数据包完整接收;
            if (retDePkg > 0){
                //lcg: 收到PING包自动回复PONG;
                if (retPkgType == WDT_PING){
                    ws_com_send(fd, NULL, 0, false, WDT_PONG);
                    retFinal = 0;
                }
                //lcg: 收到PONG包;
                else if (retPkgType == WDT_PONG){
                    retFinal = 0;
                }
                //lcg: 收到断开连接包;
                else if (retPkgType == WDT_DISCONN){
                    retFinal = 0;
                }
                //lcg: 其他正常数据包;
                else
                    retFinal = retDePkg;
            }
            else
                retFinal = -retRecv;
        }
    }
    //lcg: 返回包类型;
    *retType = retPkgType;
    return retFinal;
}
