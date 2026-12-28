/***************************************************************/
// 项目名称：
// 芯片类型:
// 研发人员：
// 开发时间: 20240402
/**************************************************************/

#include "Global.h"

uint16 G_UDSClientFd10 = -1;
uint16 G_UDSClientFd11 = -1;
uint16 G_UDSClientFd12 = -1;
uint16 G_UDSClientFdUpdateChannel = -1;

int G_UDSClientConnectFlag10 = -1;
int G_UDSClientConnectFlag11 = -1;
int G_UDSClientConnectFlag12 = -1;

int g_unixSocketReconnectFlag = 0;
uint16 pthreadCreateUnixSocketClientPollFlag = 0;
pthread_t unixSocketClientPollid;
uint16 writeFlag = 0;
pthread_mutex_t cond_mutex_STM32SerialPortVirtualDriverWrite = PTHREAD_MUTEX_INITIALIZER;
/* 1.定义信号量 */
sem_t sem;
int semFlag = 0;
static struct sockaddr_un srv_addr;

// lancaigang240408：添加标志位，升级过程中不允许其他线程收发串口屏数据
uint8_t g_updating_process_flag = 0;
int g_upgrade_last_progress = -1;    //lcg260407: 上次记录的升级进度值;
int g_upgrade_stalled_count = 0;     //lcg260407: 进度停滞计数;
volatile int g_upgrade_uds_response_received = 0; //lcg260409: 升级UDS响应标志(通用);

void UDSClient_RxProcess(uint16_t UDSClientFd);
void UDSClient_Write(uint16_t UDSClientFd, uint8_t *buf, uint16_t len);
int UDSClient_ReconnectAfterUpgrade(void);

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
void UDSClient_Write(uint16_t UDSClientFd, uint8_t *buf, uint16_t len)
{
  /////  //printf("[UDSClient.c(UDSClient_Write)]\n");

  // printf("len %d\n", len);
  writeFlag = 1;
  int writeSize = 0;
  if (UDSClientFd < 0 || unixSocketConnectToServerFlag == 0)
  {
    // printf("[UDSClient.c(UDSClient_Write)]if (UDSClientFd < 0 || unixSocketConnectToServerFlag==0){\n");
    writeFlag = 0;
    return;
  }
  while (len)
  {
    if (UDSClientFd > 0 && len > 0 && unixSocketConnectToServerFlag)
    {
      // printf("write\n");
      pthread_mutex_lock(&cond_mutex_STM32SerialPortVirtualDriverWrite);
      writeSize = write(UDSClientFd, buf, len);
      pthread_mutex_unlock(&cond_mutex_STM32SerialPortVirtualDriverWrite);
      if (writeSize > 0)
      {
        // printf("write:%d\n", writeSize);
      }
      else
      {
        writeFlag = 0;
        // printf("errno=%d\n", errno);
        // printf("Mesg:%s\n", strerror(errno));
        // printf("writeSize:%d\n", writeSize);
        return;
      }
    }
    len -= writeSize;
  } // while
  writeFlag = 0;
  return;
}
/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
int UDSClient_VirtualAppSendJson(uint16 datalen, uint8 *data)
{
  // f9
  // 05
  // 1d 00 //字节数
  // 7b 22 43 6c 75 73 74 65 72 5f 49 44 22 3a 30 2c 22 43 6f 6d 6d 61 6e 64 22 3a 39 33 7d
  //{
  //"Cluster_ID":0,
  //"Command":93
  // }//获取设备列表
  /////  //printf("[UDSClient.c(UDSClient_VirtualAppSendJson)]\n");
  // printf("datalen:0x%04x\n", datalen);
  uint8 *buf;
  uint16 data_len = datalen;
  uint16 n = 0;
  cJSON *Json, *JsonItem_Token, *JsonItem_MacAddr, *JsonItem_Epoint = NULL;
  cJSON *JsonItem_ClusterID, *JsonItem_Command, *JsonItem_SendMode, *JsonItem_Data = NULL;
  cJSON *JsonItem_Device_ID = NULL;
  uint16_t Command = 0xffff;
  if (data_len > 0)
  {
    // printf("JSON:%s\n", data);
    Json = cJSON_Parse(data); // deserialize
    if (!Json)
    {
      // printf("Error before");
      cJSON_Delete(Json);
      return -1;
    }
    else
    {
      JsonItem_Command = cJSON_GetObjectItem(Json, "Command");
      if (JsonItem_Command && JsonItem_Command->type == cJSON_Number)
      {
        // printf("Command:%d\n", JsonItem_Command->valueint);
        Command = JsonItem_Command->valueint & 0x0000ffff;
      }
    }
    uint8 *buf = (uint8 *)malloc(data_len * sizeof(uint8) + (1 + 1 + 2));
    if (buf != NULL)
    {
      memset(buf, 0, sizeof(buf));
      buf[0] = 0xf9;                // head
      buf[1] = 0x05;                // 发送json数据
      buf[2] = LO_UINT16(data_len); // data_len
      buf[3] = HI_UINT16(data_len);
      if (data_len > 0)
      {
        for (n = 0; n < data_len; n++)
        {
          buf[4 + n] = data[n];
        }
      }
      UDSClient_Write(G_UDSClientFd12, buf, data_len + 4);
      free(buf);
    }
  }
  cJSON_Delete(Json);
  return 0;
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
uint16 UDSClient_InitUDSSocket10(void)
{
  /////  //printf("[UDSClient.c(UDSClient_InitUDSSocket10)]\n");

  // socket套接字fd
  G_UDSClientFd10 = socket(PF_UNIX, SOCK_STREAM, 0);
  if (G_UDSClientFd10 < 0)
  {
    perror("[UDSClient.c(UDSClient_InitUDSSocket10)]socket failsure\n");
    return -1;
  }
  // ////printf("G_UDSClientFd10 %d\n", G_UDSClientFd10);
  int flags;
  // 使用非阻塞io
  if (flags = fcntl(STDIN_FILENO, F_GETFL, 0) < 0)
  {
    perror("fcntl");
    return -1;
  }
  flags |= O_NONBLOCK;
  if (fcntl(STDIN_FILENO, F_SETFL, flags) < 0)
  {
    perror("fcntl");
    return -1;
  }
  return G_UDSClientFd10;
}
/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
uint16 UDSClient_InitUDSSocket11(void)
{
  /////  //printf("[UDSClient.c(UDSClient_InitUDSSocket11)]\n");

  // socket套接字fd
  G_UDSClientFd11 = socket(PF_UNIX, SOCK_STREAM, 0);
  if (G_UDSClientFd11 < 0)
  {
    perror("[UDSClient.c(UDSClient_InitUDSSocket11)]socket failsure\n");
    return -1;
  }
  // ////printf("G_UDSClientFd11 %d\n", G_UDSClientFd11);
  int flags;
  // 使用非阻塞io
  if (flags = fcntl(STDIN_FILENO, F_GETFL, 0) < 0)
  {
    perror("fcntl");
    return -1;
  }
  flags |= O_NONBLOCK;
  if (fcntl(STDIN_FILENO, F_SETFL, flags) < 0)
  {
    perror("fcntl");
    return -1;
  }
  return G_UDSClientFd11;
}
/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
uint16 UDSClient_InitUDSSocket12(void)
{
  /////  //printf("[UDSClient.c(UDSClient_InitUDSSocket11)]\n");

  // socket套接字fd
  G_UDSClientFd12 = socket(PF_UNIX, SOCK_STREAM, 0);
  if (G_UDSClientFd12 < 0)
  {
    perror("[UDSClient.c(UDSClient_InitUDSSocket11)]socket failsure\n");
    return -1;
  }
  // ////printf("G_UDSClientFd12 %d\n", G_UDSClientFd12);
  int flags;
  // 使用非阻塞io
  if (flags = fcntl(STDIN_FILENO, F_GETFL, 0) < 0)
  {
    perror("fcntl");
    return -1;
  }
  flags |= O_NONBLOCK;
  if (fcntl(STDIN_FILENO, F_SETFL, flags) < 0)
  {
    perror("fcntl");
    return -1;
  }
  return G_UDSClientFd12;
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
int UDSClient_Connect10(const char *servername)
{
  /////  //printf("[UDSClient.c(UDSClient_Connect10)]\n");

  srv_addr.sun_family = AF_UNIX;
  strcpy(srv_addr.sun_path, servername);
  // ////printf("G_UDSClientFd10=%d\n", G_UDSClientFd10);
  G_UDSClientConnectFlag10 = connect(G_UDSClientFd10, (struct sockaddr *)&srv_addr, sizeof(srv_addr));
  // ////printf("G_UDSClientConnectFlag10=%d\n", G_UDSClientConnectFlag10);
  if (G_UDSClientConnectFlag10 == -1)
  {
    perror("connect to the server fail\n");
    return -1;
  }
  else
  {
    // printf("connect to the server success\n");
  }

  return G_UDSClientConnectFlag10;
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
int UDSClient_Connect11(const char *servername)
{
  /////  //printf("[UDSClient.c(UDSClient_Connect11)]\n");

  srv_addr.sun_family = AF_UNIX;
  strcpy(srv_addr.sun_path, servername);
  // ////printf("G_UDSClientFd11=%d\n", G_UDSClientFd11);
  G_UDSClientConnectFlag11 = connect(G_UDSClientFd11, (struct sockaddr *)&srv_addr, sizeof(srv_addr));
  // ////printf("G_UDSClientConnectFlag11=%d\n", G_UDSClientConnectFlag11);
  if (G_UDSClientConnectFlag11 == -1)
  {
    perror("connect to the server fail\n");
    return -1;
  }
  else
  {
    // printf("connect to the server success\n");
  }

  return G_UDSClientConnectFlag11;
}
/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
int UDSClient_Connect12(const char *servername)
{
  /////  //printf("[UDSClient.c(UDSClient_Connect12)]\n");

  srv_addr.sun_family = AF_UNIX;
  strcpy(srv_addr.sun_path, servername);
  // ////printf("G_UDSClientFd12=%d\n", G_UDSClientFd12);
  G_UDSClientConnectFlag12 = connect(G_UDSClientFd12, (struct sockaddr *)&srv_addr, sizeof(srv_addr));
  // ////printf("G_UDSClientConnectFlag12=%d\n", G_UDSClientConnectFlag12);
  if (G_UDSClientConnectFlag12 == -1)
  {
    perror("connect to the server fail\n");
    return -1;
  }
  else
  {
    // printf("connect to the server success\n");
  }

  return G_UDSClientConnectFlag12;
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
int UDSClient_HMIScreenVersionInfo(uint16_t UDSClientFd, uint16 HwVersion, uint16 ImageType, uint16 FwVersion)
{
  /////  //printf("[UDSClient.c(UDSClient_HMIScreenVersionInfo)]...\n");
  uint8 *buf;
  uint16 n = 0;
  uint16 data_len = 0x0008; // 2+2+2+2
  // uint16 HwVersion=0x0003;
  // uint16 FwVersion=0x0003;
  // uint16 ImageType=0x0003;
  uint16 DriveId = 0x0000;
  if (data_len > 0)
  {
    uint8 *buf = (uint8 *)malloc(data_len * sizeof(uint8) + (1 + 1 + 2));
    if (buf != NULL)
    {
      // printf("buf malloc success\n");
      buf[0] = 0xf9;                // head
      buf[1] = 0x07;                // dataID
      buf[2] = LO_UINT16(data_len); // data_len
      buf[3] = HI_UINT16(data_len);
      buf[4] = LO_UINT16(HwVersion);
      buf[5] = HI_UINT16(HwVersion);
      buf[6] = LO_UINT16(FwVersion);
      buf[7] = HI_UINT16(FwVersion);
      buf[8] = LO_UINT16(ImageType);
      buf[9] = HI_UINT16(ImageType);
      buf[10] = LO_UINT16(DriveId);
      buf[11] = HI_UINT16(DriveId);

      UDSClient_Write(UDSClientFd, buf, data_len + 4);

      free(buf);
    }
    else
    {
    }
  }
  else
  {
  }
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
int UDSClient_HMIScreenTftUpdatePercent(uint16_t UDSClientFd, int Percent)
{
  /////  //printf("[UDSClient.c(UDSClient_HMIScreenTftUpdatePercent)]Percent=%d\n", Percent);

  uint8 *buf;
  uint16 data_len = 0x0001;
  uint16 n = 0;
  if (data_len > 0)
  {
    uint8 *buf = (uint8 *)malloc(data_len * sizeof(uint8) + (1 + 1 + 2));
    if (buf != NULL)
    {
      memset(buf, 0, sizeof(buf));
      buf[0] = 0xf9;                // head
      buf[1] = 0x0a;                // dataID
      buf[2] = LO_UINT16(data_len); // data_len
      buf[3] = HI_UINT16(data_len);
      buf[4] = Percent; // data

      UDSClient_Write(UDSClientFd, buf, data_len + 4);
      free(buf);
    }
    else
    {
      // printf("malloc fail\n");
    }
  }
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
int UDSClient_HMIScreenLogin(uint16_t UDSClientFd, uint32 driverID)
{
  /////  //printf("[UDSClient.c(UDSClient_HMIScreenLogin)]driverID=%d\n", driverID);

  uint8 *buf;
  uint16 data_len = sizeof(uint32);
  uint16 n = 0;
  if (data_len > 0)
  {
    uint8 *buf = (uint8 *)malloc(data_len * sizeof(uint8) + (1 + 1 + 2));
    if (buf != NULL)
    {
      memset(buf, 0, sizeof(buf));
      buf[0] = 0xf9;                // head
      buf[1] = 0x01;                // dataID
      buf[2] = LO_UINT16(data_len); // data_len
      buf[3] = HI_UINT16(data_len);
      buf[4] = BREAK_UINT32(driverID, 0); // data
      buf[5] = BREAK_UINT32(driverID, 1);
      buf[6] = BREAK_UINT32(driverID, 2);
      buf[7] = BREAK_UINT32(driverID, 3);

      UDSClient_Write(UDSClientFd, buf, data_len + 4);
      free(buf);
    }
    else
    {
      // printf("malloc fail\n");
    }
  }
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
int UDSClient_HMIScreenVirtualAppLogin(uint32 driverID)
{
  // f9 04 00 00
  /////  //printf("[UDSClient.c(UDSClient_HMIScreenVirtualAppLogin)]");
  uint8 *buf;
  uint16 data_len = 0;
  uint16 n = 0;
  if (data_len == 0)
  {
    uint8 *buf = (uint8 *)malloc(data_len * sizeof(uint8) + (1 + 1 + 2));
    if (buf != NULL)
    {
      memset(buf, 0, sizeof(buf));
      buf[0] = 0xf9;                // head
      buf[1] = 0x04;                // dataID 虚拟APP登录
      buf[2] = LO_UINT16(data_len); // data_len
      buf[3] = HI_UINT16(data_len);
      UDSClient_Write(G_UDSClientFd12, buf, data_len + 4);
      free(buf);
    }
    else
    {
      // printf("malloc fail\n");
    }
  }
  else
  {
  }
}
/***************************************************
 *  函数名称：
 *  输入参数：
 *  返 回 值:
 *  功能描述：
 ***************************************************/
void UDSClient_unixSocketConnectPollLogin(void)
{
  /////  //printf("[UDSClient.c(UDSClient_unixSocketConnectPollLogin)]");

  // lancaigang240419：串口屏后台程序自己
  UDSClient_HMIScreenLogin(G_UDSClientFd10, 10);
  sleep(1);
  // 串口屏前台HMI
  UDSClient_HMIScreenLogin(G_UDSClientFd11, 11);
  sleep(1);
  // 串口屏虚拟App
  UDSClient_HMIScreenVirtualAppLogin(12);
}
/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
void UDSClient_filedown()
{
  // 在线升级下载文件
  // if (G_version_update.count > 0)
  // {
  //   if (G_version_update.update[0] == 1)
  //   {

  //     uint8_t frameData_payload_dataJSON1[512] = {0};
  //     ////printf("下载第一个----------------\n");

  //     sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":6001,\"Data\":{\"DistributeMark\":\"%s\",\"DownloadPath\":\"/tmp/\",\"FileName\":\"phrozen_dev.zip\"}}", G_version_info.v_klipper_phrozen.identifier);

  //     ////printf("%s\n", frameData_payload_dataJSON1);
  //     // 模拟升级AMS主板固件；json数据
  //     UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
  //   }
  // }

  G_version_update.down = 0;

  if (G_version_update.count > 0)
  {
    if (G_version_update.update[G_version_update.down] == 1)
    {

      uint8_t frameData_payload_dataJSON1[512] = {0};

      G_version_update.down++;

      g_printer_status_readfd = 0xa;

      // printf("下载第一个----------------\n");

      sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":6001,\"Data\":{\"DistributeMark\":\"%s\",\"DownloadPath\":\"/tmp/\",\"FileName\":\"%s\"}}", G_version_info.V_AMs_hub.identifier, G_version_update.V_AMs_hub);
      // 模拟升级AMS主板固件；json数据
      UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
    }
    else if (G_version_update.update[G_version_update.down] == 2)
    {

      uint8_t frameData_payload_dataJSON1[512] = {0};

      G_version_update.down++;

      g_printer_status_readfd = 0xa;

      // printf("下载第一个----------------\n");

      sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":6001,\"Data\":{\"DistributeMark\":\"%s\",\"DownloadPath\":\"/tmp/\",\"FileName\":\"%s\"}}", G_version_info.v_AMS_SN1.identifier, G_version_update.v_AMS_SN1);
      UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
    }
    else if (G_version_update.update[G_version_update.down] == 3)
    {

      uint8_t frameData_payload_dataJSON1[512] = {0};

      G_version_update.down++;

      g_printer_status_readfd = 0xa;

      // printf("下载第一个----------------\n");

      sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":6001,\"Data\":{\"DistributeMark\":\"%s\",\"DownloadPath\":\"/tmp/\",\"FileName\":\"%s\"}}", G_version_info.v_ui.identifier, G_version_update.v_ui);
      UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
    }
    else if (G_version_update.update[G_version_update.down] == 4)
    {

      uint8_t frameData_payload_dataJSON1[512] = {0};

      G_version_update.down++;

      g_printer_status_readfd = 0xa;

      // printf("下载第一个----------------\n");

      sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":6001,\"Data\":{\"DistributeMark\":\"%s\",\"DownloadPath\":\"/tmp/\",\"FileName\":\"%s\"}}", G_version_info.v_klipper_phrozen.identifier, G_version_update.v_klipper_phrozen);
      UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
    }
    else
    {
      pthread_mutex_lock(&g_uart_screen_lock);
      utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
      pthread_mutex_unlock(&g_uart_screen_lock);

      g_printer_status_readfd = 1;
    }
  }
}
/***************************************************
函数名称：
输入参数：
返 回 值:

功能描述：
***************************************************/
int UDSClient_VersionJson(uint8 *data)
{
  cJSON *Json;
  int Lo_i = 0;
  int Lo_size = 0;
  int Lo_newVersion = 0;
  char Lo_send[256];
  Json = cJSON_Parse(data); // deserialize
  if (!Json)
  {
    // printf("Error before:[%s]\n", cJSON_GetErrorPtr());

    cJSON_Delete(Json);
    return 0;
  }
  else
  {
    G_version_update.count = 0;
    cJSON *Lo_dataList = cJSON_GetObjectItem(Json, "data");
    if (Lo_dataList != NULL)
    {

      Lo_size = cJSON_GetArraySize(Lo_dataList);
      for (Lo_i = 0; Lo_i < Lo_size; Lo_i++)
      {
        // printf("---------------------------------------\n");
        cJSON *arr = cJSON_GetArrayItem(Lo_dataList, Lo_i);
        if (arr != NULL)
        {
          cJSON *Lo_realName = cJSON_GetObjectItem(arr, "realName");
          cJSON *Lo_imageId = cJSON_GetObjectItem(arr, "imageId");
          cJSON *Lo_hwVersion = cJSON_GetObjectItem(arr, "hwVersion");
          cJSON *Lo_fwVersion = cJSON_GetObjectItem(arr, "fwVersion");
          cJSON *Lo_identifier = cJSON_GetObjectItem(arr, "identifier");

          if (Lo_realName != NULL && Lo_imageId != NULL && Lo_hwVersion != NULL && Lo_fwVersion != NULL && Lo_identifier != NULL)
          {
            // printf("realName : %s\n", Lo_realName->valuestring);
            if (strstr(Lo_realName->valuestring, "_H7I7_") != NULL) // AMS-16HUB-RC.bin
            {
              // printf("imageId:%d - %d\n", G_version_info.V_AMs_hub.imageId, Lo_imageId->valueint);
              // printf("hwVersion:%d - %d\n", G_version_info.V_AMs_hub.hwVersion, Lo_hwVersion->valueint);
              // printf("fwVersion:%d - %d\n", G_version_info.V_AMs_hub.fwVersion, Lo_fwVersion->valueint);
              if (G_version_info.V_AMs_hub.fwVersion > 0 &&  //lcg260409: 版本为0时跳过升级判断, 避免UDS通讯不稳定导致误升级;
                  G_version_info.V_AMs_hub.imageId == Lo_imageId->valueint &&
                  G_version_info.V_AMs_hub.hwVersion == Lo_hwVersion->valueint &&
                  G_version_info.V_AMs_hub.fwVersion < Lo_fwVersion->valueint)
              {

                Lo_newVersion = (Lo_fwVersion->valueint > Lo_newVersion) ? Lo_fwVersion->valueint : Lo_newVersion;

                memset(G_version_info.V_AMs_hub.identifier, 0, 60);
                strcat(G_version_info.V_AMs_hub.identifier, Lo_identifier->valuestring);
                // printf("%s\n", G_version_info.V_AMs_hub.identifier);

                memset(G_version_update.V_AMs_hub, 0, 128);
                strcat(G_version_update.V_AMs_hub, Lo_realName->valuestring);
                // printf("%s\n", G_version_update.V_AMs_hub);

                // printf("111111111111111\n");
                G_version_update.update[G_version_update.count] = 1;
                G_version_update.count++;
              }
            }
            if (strstr(Lo_realName->valuestring, "_H1I1_") != NULL) // AMS-MB-CB.bin
            {
              // printf("imageId:%d - %d\n", G_version_info.v_AMS_SN1.imageId, Lo_imageId->valueint);
              // printf("hwVersion:%d - %d\n", G_version_info.v_AMS_SN1.hwVersion, Lo_hwVersion->valueint);
              // printf("fwVersion:%d - %d\n", G_version_info.v_AMS_SN1.fwVersion, Lo_fwVersion->valueint);
              if (G_version_info.v_AMS_SN1.fwVersion > 0 &&  //lcg260409: 版本为0时跳过升级判断, 避免UDS通讯不稳定导致误升级;
                  G_version_info.v_AMS_SN1.imageId == Lo_imageId->valueint &&
                  G_version_info.v_AMS_SN1.hwVersion == Lo_hwVersion->valueint &&
                  G_version_info.v_AMS_SN1.fwVersion < Lo_fwVersion->valueint)
              {

                Lo_newVersion = (Lo_fwVersion->valueint > Lo_newVersion) ? Lo_fwVersion->valueint : Lo_newVersion;

                memset(G_version_info.v_AMS_SN1.identifier, 0, 60);
                strcat(G_version_info.v_AMS_SN1.identifier, Lo_identifier->valuestring);
                // printf("%s\n", G_version_info.v_AMS_SN1.identifier);

                memset(G_version_update.v_AMS_SN1, 0, 128);
                strcat(G_version_update.v_AMS_SN1, Lo_realName->valuestring);
                // printf("%s\n", G_version_update.v_AMS_SN1);

                // printf("111111111111111\n");
                G_version_update.update[G_version_update.count] = 2;
                G_version_update.count++;

                // printf("%s\n", Lo_identifier->valuestring);

                // memset(G_version_info.v_AMS_SN1.identifier, 0, 32);
                // strcpy(G_version_info.v_AMS_SN1.identifier, Lo_identifier->valuestring);
              }
            }
            // if (strstr(Lo_realName->valuestring, "_H10I10_") != NULL) // phrozen_dev.zip
            if (strstr(Lo_realName->valuestring, "phrozen_dev.zip") != NULL) // phrozen_dev.zip
            {
              // printf("imageId:%d - %d\n", G_version_info.v_klipper_phrozen.imageId, Lo_imageId->valueint);
              // printf("hwVersion:%d - %d\n", G_version_info.v_klipper_phrozen.hwVersion, Lo_hwVersion->valueint);
              // printf("fwVersion:%d - %d\n", G_version_info.v_klipper_phrozen.fwVersion, Lo_fwVersion->valueint);
              if (G_version_info.v_klipper_phrozen.fwVersion > 0 &&  //lcg260409: 版本为0时跳过升级判断, 避免UDS通讯不稳定导致误升级;
                  G_version_info.v_klipper_phrozen.imageId == Lo_imageId->valueint &&
                  G_version_info.v_klipper_phrozen.hwVersion == Lo_hwVersion->valueint &&
                  G_version_info.v_klipper_phrozen.fwVersion < Lo_fwVersion->valueint)
              {
                // if (1)
                // {
                Lo_newVersion = (Lo_fwVersion->valueint > Lo_newVersion) ? Lo_fwVersion->valueint : Lo_newVersion;

                memset(G_version_info.v_klipper_phrozen.identifier, 0, 60);
                strcat(G_version_info.v_klipper_phrozen.identifier, Lo_identifier->valuestring);
                // printf("%s\n", G_version_info.v_klipper_phrozen.identifier);

                memset(G_version_update.v_klipper_phrozen, 0, 128);
                strcat(G_version_update.v_klipper_phrozen, Lo_realName->valuestring);
                // printf("%s\n", G_version_update.v_klipper_phrozen);

                // printf("111111111111111\n");
                G_version_update.update[G_version_update.count] = 4;
                G_version_update.count++;

                // memset(G_version_info.v_klipper_phrozen.identifier, 0, 32);
                // strcpy(G_version_info.v_klipper_phrozen.identifier, Lo_identifier->valuestring);
              }
            }
            if (strstr(Lo_realName->valuestring, "_H11I11_") != NULL) // FDM.tft
            {
              // printf("imageId:%d - %d\n", G_version_info.v_ui.imageId, Lo_imageId->valueint);
              // printf("hwVersion:%d - %d\n", G_version_info.v_ui.hwVersion, Lo_hwVersion->valueint);
              // printf("fwVersion:%d - %d\n", G_version_info.v_ui.fwVersion, Lo_fwVersion->valueint);
              if (G_version_info.v_ui.fwVersion > 0 &&  //lcg260409: 版本为0时跳过升级判断, 避免UDS通讯不稳定导致误升级;
                  G_version_info.v_ui.imageId == Lo_imageId->valueint &&
                  G_version_info.v_ui.hwVersion == Lo_hwVersion->valueint &&
                  G_version_info.v_ui.fwVersion < Lo_fwVersion->valueint)
              {

                Lo_newVersion = (Lo_fwVersion->valueint > Lo_newVersion) ? Lo_fwVersion->valueint : Lo_newVersion;

                memset(G_version_info.v_ui.identifier, 0, 60);
                strcat(G_version_info.v_ui.identifier, Lo_identifier->valuestring);
                // printf("%s\n", G_version_info.v_ui.identifier);

                memset(G_version_update.v_ui, 0, 128);
                strcat(G_version_update.v_ui, Lo_realName->valuestring);
                // printf("%s\n", G_version_update.v_ui);

                // printf("111111111111111\n");
                G_version_update.update[G_version_update.count] = 3;
                G_version_update.count++;

                // memset(G_version_info.v_ui.identifier, 0, 32);
                // strcpy(G_version_info.v_ui.identifier, Lo_identifier->valuestring);
              }
            }
          }
        }
      }
    }
    // printf("G_version_update.count:%d\n", G_version_update.count);
    // printf("G_version_update.update[0]:%d\n", G_version_update.update[0]);
    // printf("G_version_update.update[1]:%d\n", G_version_update.update[1]);
    // printf("G_version_update.update[2]:%d\n", G_version_update.update[2]);
    // printf("G_version_update.update[3]:%d\n", G_version_update.update[3]);

    utils_bubbleSort(G_version_update.update, G_version_update.count);

    for (Lo_i = 0; Lo_i < G_version_update.count; Lo_i++)
    {
      // printf("G_version_update.update: %d\n", G_version_update.update[Lo_i]);
    }

    if (G_version_update.count > 0)
    {
      // G_version_info.V_Sum
      pthread_mutex_lock(&g_uart_screen_lock);
      utils_uart_send_string(g_uart_screen_fd, "page popup2", strlen("page popup2"), 0, TRUE);
      usleep(10);
      utils_uart_send_string(g_uart_screen_fd, "popup2.pop2_num.val=2", strlen("popup2.pop2_num.val=2"), 0, TRUE);

      usleep(10);
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "popup2.pop_txt.txt=\"Current: %s                    Latest: v%d.%d.%d\"", G_version_info.V_Sum, (Lo_newVersion / 1000), ((Lo_newVersion % 1000) - (Lo_newVersion % 10)) / 10, (Lo_newVersion % 10));
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

      usleep(10);
      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "popup2.update_txt.txt=\"1.优化页面！\"");
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

      pthread_mutex_unlock(&g_uart_screen_lock);

      return 1;
    }

    return 0;
    // 跳转文件下载
    // UDSClient_filedown();
  }

  cJSON_Delete(Json);
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
void UDSClient_VirtualAppParseJson(uint16 datalen, uint8 *data)
{
  // f8   05   c3 01   7b 22 54 69 6d 65 22 20 3a 20 31 35 35 30 30 36 38 31 36 38 20 2c 20 0a 09 22 44 65 76 69 63 65 5f 49 44 22 3a 09 31 30 32 36 2c 0a 09 22 44 65 76 69 63 65 41 64 64 72 22 3a 09 22 33 38 33 33 35 39 34 65 30 35 64 36 61 66 34 63 22 2c 0a 09 22 45 70 6f 69 6e 74 22 3a 09 38 2c 0a 09 22 44 61 74 61 5f 49 44 22 3a 09 39 34 2c 0a 09 22 44 61 74 61 22 3a 09 7b 0a 09 09 22 4a 6f 69 6e 54 69 6d 65 22 3a 09 31 35 35 30 30 35 38 30 37 30 2c 0a 09 09 22 5a 69 67 62 65 65 54 79 70 65 22 3a 09 31 2c 0a 09 09 22 4e 77 6b 41 64 64 72 22 3a 09 34 34 38 37 36 2c 0a 09 09 22 44 65 76 69 63 65 54 79 70 65 22 3a 09 33 34 39 35 32 2c 0a 09 09 22 50 72 6f 66 69 6c 65 22 3a 09 32 36 30 2c 0a 09 09 22 49 73 4e 65 77 44 65 76 22 3a 09 30 2c 0a 09 09 22 4d 61 63 41 64 64 72 5f 48 22 3a 09 31 32 38 36 35 39 32 30 30 35 2c 0a 09 09 22 4d 61 63 41 64 64 72 5f 4c 22 3a 09 31 33 31 34 34 36 38 36 36 34 2c 0a 09 09 22 44 72 69 76 65 43 6f 64 65 22 3a 09 36 35 35 33 35 2c 0a 09 09 22 49 6e 43 6c 75 73 74 65 72 4c 69 73 74 22 3a 09 5b 7b 0a 09 09 09 09 22 49 6e 43 6c 75 73 74 65 72 22 3a 09 30 0a 09 09 09 7d 2c 20 7b 0a 09 09 09 09 22 49 6e 43 6c 75 73 74 65 72 22 3a 09 33 0a 09 09 09 7d 2c 20 7b 0a 09 09 09 09 22 49 6e 43 6c 75 73 74 65 72 22 3a 09 31 32 38 30 0a 09 09 09 7d 5d 2c 0a 09 09 22 4f 75 74 43 6c 75 73 74 65 72 4c 69 73 74 22 3a 09 5b 5d 0a 09 7d 0a 7d
  /*
  ////////////////////////////////////////////////主题:0cefafd270a9/DeviceInfoRespon
  {   "Time" : 1550109218 ,
      "Device_ID":    1026,
      "DeviceAddr":   "3833594e05d6c898",
      "Epoint":   1,
      "Data_ID":  93,
      "Data": {
          "TotalNum": 18,
          "DeviceNum":    18,
          "JoinTime": 1550107971,
          "ZigbeeType":   1,
          "NwkAddr":  51352,
          "DeviceType":   34952,
          "Profile":  260,
          "MacName":  "",
          "DeviceName":   "",
          "IsOnline": 1,
          "ImgVersion":   "1.0.2",
          "DriveCode":    65535,
          "InClusterList":    [{
                  "InCluster":    0
              }, {
                  "InCluster":    3
              }, {
                  "InCluster":    1280
              }],
          "OutClusterList":   [],
          "AttributeStatus":  []
      }
  }
  */
  char Lo_send[256];

  /////  //printf("[UDSClient.c(UDSClient_VirtualAppParseJson)]");
  cJSON *Json, *JsonItem_Token, *JsonItem_MacAddr, *JsonItem_Epoint = NULL;
  cJSON *JsonItem_ClusterID, *JsonItem_Command, *JsonItem_SendMode = NULL;
  cJSON *JsonItem_Device_ID, *JsonItem_Data_ID, *JsonItem_Data = NULL;
  cJSON *JsonItem_Data_ID_result = NULL;
  uint16_t ClusterId = 0xffff;
  uint16_t Device_ID = 0xffff;
  uint16_t Data_ID = 0xffff;
  uint16_t Data_IDResult = 0xffff;
  uint16_t Command = 0xffff;
  uint8_t Epoint = 0;
  char MacAddr[17];
  memset(MacAddr, 0, sizeof(MacAddr));
  uint8_t SendMode = 0x02;
  uint16_t GroupId = 0;
  uint8 *JsonStream = NULL;
  Json = cJSON_Parse(data);       // deserialize
  JsonStream = cJSON_Print(Json); // serialize
  //{"Time" : 1558789844 , "Data_ID":93,"Data":{"TotalNum":13,"result":0}}
  int Lo_i;
  if (!Json)
  {
    // printf("Error before:[%s]\n", cJSON_GetErrorPtr());
    free(JsonStream);
    cJSON_Delete(Json);
    return;
  }
  else
  {
    // printf("\n");
    // printf("JSON:%s\n", data);
    // printf("\n");
    cJSON *Lo_code = cJSON_GetObjectItem(Json, "code");
    // 获取数据库信息
    if (Lo_code != NULL && Lo_code->valueint == 0)
    {
      // printf("获取数据库信息！\n");
      UDSClient_VersionJson(data);
    }

    // JSON:{"Data_ID":504,"Data":{"Flag":2,"DriveCode":7,"Percent":38}}
    cJSON *Lo_Data = cJSON_GetObjectItem(Json, "Data");
    if (Lo_Data != NULL)
    {
      cJSON *Lo_Percent = cJSON_GetObjectItem(Lo_Data, "Percent");
      cJSON *Lo_Flag = cJSON_GetObjectItem(Lo_Data, "Flag");
      cJSON *Lo_DriveCode = cJSON_GetObjectItem(Lo_Data, "DriveCode");
      if (Lo_Percent != NULL && Lo_Flag != NULL && G_version_update.states == 1)
      {
        // printf("Lo_Percent:%d\n", Lo_Percent->valueint);

        if (Lo_Percent->valueint < 100)
        {
          printf("升级%d---\n", Lo_Percent->valueint);
          //lcg260407: 升级进度日志(每10%记录一次, 避免频繁写日志);
          if (Lo_Percent->valueint % 10 == 0) {
              utils_upgrade_log("Upgrade progress: DriveCode=%d, Percent=%d%%", G_version_update.DriveCode, Lo_Percent->valueint);
          }
          G_ams_update_value = Lo_Percent->valueint;
          memset(Lo_send, 0, 256);
          sprintf(Lo_send, "update.j0.val=%d", Lo_Percent->valueint);
          utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
        }

        if (Lo_Flag->valueint == 0 && Lo_DriveCode->valueint == G_version_update.DriveCode)
        {
          sleep(1);
          //lcg260407: 升级组件完成日志;
          utils_upgrade_log("Upgrade complete: DriveCode=%d, next num=%d", G_version_update.DriveCode, G_version_update.num);

          if (G_version_update.num < G_version_update.count)
          {
            if (G_version_update.update[G_version_update.num] == 2)
            {
              g_updating_process_flag = 1;

              G_ams_update_state = 1;
              G_ams_update_time = 0;
              G_ams_update_value = 0;

              memset(Lo_send, 0, 256);
              sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
              utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
              usleep(100);
              utils_uart_send_string(g_uart_screen_fd, "update.j0.val=0", strlen("update.j0.val=0"), 0, TRUE);
              usleep(100);
              utils_uart_send_string(g_uart_screen_fd, "update.n0.val=0", strlen("update.n0.val=0"), 0, TRUE);

              uint8_t frameData_payload_dataJSON1[512] = {0};

              G_version_update.num++;

              g_printer_status_readfd = 0xa;

              G_version_update.DriveCode = 1;

              // printf("升级第2个----------------\n");

              //lcg260408: 升级下一组件前检查UDS连接, 未连接则主动触发重连;
              if (unixSocketConnectToServerFlag != 1) {
                  utils_upgrade_log("[UPG] 组件间UDS断连(等待SN1), 主动触发重连...");
                  UDSClient_ReconnectAfterUpgrade();
                  if (unixSocketConnectToServerFlag != 1) {
                      utils_upgrade_log("[UPG] UDS重连失败, 终止后续升级");
                      g_updating_process_flag = 0;
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                      return;  //lcg260408: 函数内不在循环中, 用return安全退出;
                  }
                  utils_upgrade_log("[UPG] UDS重连成功, 继续升级");
              }

              sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":1}}", G_version_update.v_AMS_SN1, G_ALLUpdatePath);
              UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
            }
            else if (G_version_update.update[G_version_update.num] == 3)
            {

              memset(Lo_send, 0, 256);
              sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
              utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

              usleep(100);
              utils_uart_send_string(g_uart_screen_fd, "update.j0.val=0", strlen("update.j0.val=0"), 0, TRUE);
              usleep(100);
              utils_uart_send_string(g_uart_screen_fd, "update.n0.val=0", strlen("update.n0.val=0"), 0, TRUE);

              uint8_t frameData_payload_dataJSON1[512] = {0};

              G_version_update.num++;

              g_printer_status_readfd = 0xa;

              G_version_update.DriveCode = 11;

              // printf("升级第3个----------------\n");

              sleep(2);

              //lcg260408: 升级下一组件前检查UDS连接, 未连接则主动触发重连;
              if (unixSocketConnectToServerFlag != 1) {
                  utils_upgrade_log("[UPG] 组件间UDS断连(等待UI), 主动触发重连...");
                  UDSClient_ReconnectAfterUpgrade();
                  if (unixSocketConnectToServerFlag != 1) {
                      utils_upgrade_log("[UPG] UDS重连失败, 终止后续升级");
                      g_updating_process_flag = 0;
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                      return;  //lcg260408: 函数内不在循环中, 用return安全退出;
                  }
                  utils_upgrade_log("[UPG] UDS重连成功, 继续升级");
              }

              sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":11}}", G_version_update.v_ui, G_ALLUpdatePath);
              UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
            }
            else if (G_version_update.update[G_version_update.num] == 4)
            {

              memset(Lo_send, 0, 256);
              sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
              utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

              usleep(100);
              utils_uart_send_string(g_uart_screen_fd, "update.j0.val=0", strlen("update.j0.val=0"), 0, TRUE);
              usleep(100);
              utils_uart_send_string(g_uart_screen_fd, "update.n0.val=0", strlen("update.n0.val=0"), 0, TRUE);

              // 定义要执行的shell命令
              // char L_path[256] = {0};
              char L_path[512] = {0}; // lancaigang260320
              snprintf(L_path, sizeof(L_path), "cp %s%s  /tmp/", G_ALLUpdatePath, G_version_update.v_klipper_phrozen);
              const char *command = L_path; //"cp /home/mks/printer_data/gcodes/USB/phrozen_dev/phrozen_dev.zip /tmp/";
              // printf("command:%s\n", command);

              // 执行shell命令
              int result = system(command);
              //lcg260407: UDSClient Klipper 文件复制结果日志;
              utils_upgrade_log("[UDS] Klipper cp result: command='%s', ret=%d", command, result);
              system("sync");
              sleep(1);
              // 检查命令是否成功执行
              if (result == -1)
              {
                // 如果system返回-1，则表示有错误发生（比如找不到/bin/sh）
                perror("Error executing command");
              }
              else if (WIFEXITED(result) && WEXITSTATUS(result) != 0)
              {
                // 如果命令执行完毕但退出状态非0，通常意味着命令执行失败
                // printf("Command did not execute successfully. Exit status: %d\n", WEXITSTATUS(result));
              }
              else
              {
                // 命令执行成功
                // printf("Command executed successfully.\n");
              }

              uint8_t frameData_payload_dataJSON1[512] = {0};

              G_version_update.num++;

              g_printer_status_readfd = 0xa;

              G_version_update.DriveCode = 16;

              sleep(1);

              pthread_mutex_lock(&g_uart_screen_lock);
              utils_uart_send_string(g_uart_screen_fd, "update.dev.val=1", strlen("update.dev.val=1"), 0, TRUE);
              pthread_mutex_unlock(&g_uart_screen_lock);
              sleep(1);

              printf("升级第4个123----------------\n");

              //lcg260408: 升级下一组件前检查UDS连接, 未连接则主动触发重连;
              if (unixSocketConnectToServerFlag != 1) {
                  utils_upgrade_log("[UPG] 组件间UDS断连(等待Klipper), 主动触发重连...");
                  UDSClient_ReconnectAfterUpgrade();
                  if (unixSocketConnectToServerFlag != 1) {
                      utils_upgrade_log("[UPG] UDS重连失败, 终止后续升级");
                      g_updating_process_flag = 0;
                      pthread_mutex_lock(&g_uart_screen_lock);
                      utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
                      pthread_mutex_unlock(&g_uart_screen_lock);
                      return;  //lcg260408: 函数内不在循环中, 用return安全退出;
                  }
                  utils_upgrade_log("[UPG] UDS重连成功, 继续升级");
              }

              // sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":507,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\"}}", G_version_update.v_klipper_phrozen, G_ALLUpdatePath);

              sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":507,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"/tmp/\"}}", G_version_update.v_klipper_phrozen); // G_ALLUpdatePath%s

              // ////printf("G_ALLUpdatePath : %s\n",G_ALLUpdatePath);
              UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
            }
          }
          else
          {
            memset(Lo_send, 0, 256);
            strcat(Lo_send, "{\"id\":26508,\"method\":\"machine.services.restart\",\"jsonrpc\":\"2.0\",\"params\":{\"service\":\"klipper\"}}");
            websocket_pthread_client_send(Lo_send);

            printf("升级完成123----------------\n");
            //lcg260407: 所有升级完成日志;
            utils_upgrade_log("=== All upgrades completed (UDS), restarting klipper ===");

            sleep(20);

            // 升级后klipper重启导致UDS连接断开, 需要重新连接
            UDSClient_ReconnectAfterUpgrade();

            utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
            usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "popup1.p0.pic=344", strlen("popup1.p0.pic=344"), 0, TRUE);
            // usleep(10);
            utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=1", strlen("popup1.pop_num.val=1"), 0, TRUE);
            usleep(10);
            // utils_uart_send_string(g_uart_screen_fd, "popup1.Txt.txt=\"更新成功!!\"", strlen("popup1.Txt.txt=\"更新成功!!\""), 0, TRUE);
            // usleep(10);

            G_version_update.states = 0;
            main_system_save_user_config();

            sleep(1);

            g_updating_process_flag = 0;  //lcg260407: 所有升级完成后重置标志, 恢复websocket正常处理;
            g_printer_status_readfd = 1;
          }
          // else
          // {

          //   memset(Lo_send, 0, 256);
          //   strcat(Lo_send, "{\"id\":26508,\"method\":\"machine.services.restart\",\"jsonrpc\":\"2.0\",\"params\":{\"service\":\"klipper\"}}");
          //   websocket_pthread_client_send(Lo_send);

          //   sleep(20);

          //   utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);

          //   g_printer_status_readfd = 1;
          // }
        }
      }
    }

    JsonItem_Data_ID = cJSON_GetObjectItem(Json, "Data_ID");
    if (JsonItem_Data_ID && JsonItem_Data_ID->type == cJSON_Number)
    {
      // printf("DataID:%d\n", JsonItem_Data_ID->valueint);
      Data_ID = JsonItem_Data_ID->valueint & 0x0000ffff;
      // printf("DataID:%d\n", Data_ID);
      if (Data_ID == 95)
      {
        cJSON *Lo_Data = cJSON_GetObjectItem(Json, "Data");
        if (Lo_Data != NULL)
        {

          cJSON *Lo_MainImage = cJSON_GetObjectItem(Lo_Data, "MainImage");
          cJSON *Lo_MainHWVersion = cJSON_GetObjectItem(Lo_Data, "MainHWVersion");
          cJSON *Lo_MainFWVersion = cJSON_GetObjectItem(Lo_Data, "MainFWVersion");
          if (Lo_MainImage != NULL && Lo_MainHWVersion != NULL && Lo_MainFWVersion != NULL)
          {

            G_version_info.v_klipper_15.fwVersion = Lo_MainFWVersion->valueint;
            G_version_info.v_klipper_15.hwVersion = Lo_MainHWVersion->valueint;
            G_version_info.v_klipper_15.imageId = Lo_MainImage->valueint;
          }

          cJSON *Lo_DriveCodeList = cJSON_GetObjectItem(Lo_Data, "DriveCodeList");
          if (Lo_DriveCodeList != NULL)
          {
            //lcg260407: AMS断连去抖(连续N次未检测到AMS才判定断连);
            static int g_ams_disconnect_count = 0;
            #define AMS_DISCONNECT_THRESHOLD 20  //lcg260408: 提高AMS断连去抖阈值, 20次×6秒≈120秒, 避免通讯不稳定导致版本误清零;
            int lo_ams_detected = 0;  // 本次响应是否检测到AMS
            for (Lo_i = 0; Lo_i < cJSON_GetArraySize(Lo_DriveCodeList); Lo_i++)
            {
              // printf("---------------------------------------\n");
              cJSON *arr = cJSON_GetArrayItem(Lo_DriveCodeList, Lo_i);
              if (arr != NULL)
              {
                cJSON *Lo_DriveCode = cJSON_GetObjectItem(arr, "DriveCode");
                cJSON *Lo_DriveImageType = cJSON_GetObjectItem(arr, "DriveImageType");
                cJSON *Lo_DriveHwVersion = cJSON_GetObjectItem(arr, "DriveHwVersion");
                cJSON *Lo_DriveFwVersion = cJSON_GetObjectItem(arr, "DriveFwVersion");
                cJSON *Lo_DriveId = cJSON_GetObjectItem(arr, "DriveId");
                if (Lo_DriveCode != NULL && Lo_DriveImageType != NULL && Lo_DriveHwVersion != NULL && Lo_DriveFwVersion != NULL && Lo_DriveId != NULL)
                {
                  // printf("Lo_DriveCode:%d\n", Lo_DriveCode->valueint);

                  // printf("Lo_DriveImageType:%d\n", Lo_DriveImageType->valueint);

                  // printf("Lo_DriveHwVersion:%d\n", Lo_DriveHwVersion->valueint);

                  // printf("Lo_DriveFwVersion:%d\n", Lo_DriveFwVersion->valueint);

                  // printf("Lo_DriveId:%d\n", Lo_DriveId->valueint);

                  if (Lo_DriveCode->valueint == 16)
                  {
                    G_version_info.v_klipper_phrozen.fwVersion = Lo_DriveFwVersion->valueint;
                    G_version_info.v_klipper_phrozen.DriveCode = Lo_DriveCode->valueint;
                    G_version_info.v_klipper_phrozen.hwVersion = Lo_DriveHwVersion->valueint;
                    G_version_info.v_klipper_phrozen.imageId = Lo_DriveImageType->valueint;
                    G_version_info.v_klipper_phrozen.DriveId = Lo_DriveId->valueint;
                    utils_common_log("[VERSION] Klipper fwVersion=%d hwVersion=%d imageId=%d DriveId=%d",
                        Lo_DriveFwVersion->valueint, Lo_DriveHwVersion->valueint,
                        Lo_DriveImageType->valueint, Lo_DriveId->valueint); //lcg260408: 记录Klipper版本;
                  }
                  if (Lo_DriveCode->valueint == 7)
                  {
                    lo_ams_detected = 1;
                    G_version_info.V_AMs_hub.fwVersion = Lo_DriveFwVersion->valueint;
                    G_version_info.V_AMs_hub.DriveCode = Lo_DriveCode->valueint;
                    G_version_info.V_AMs_hub.hwVersion = Lo_DriveHwVersion->valueint;
                    G_version_info.V_AMs_hub.imageId = Lo_DriveImageType->valueint;
                    G_version_info.V_AMs_hub.DriveId = Lo_DriveId->valueint;
                    utils_common_log("[VERSION] AMS Hub fwVersion=%d hwVersion=%d imageId=%d DriveId=%d",
                        Lo_DriveFwVersion->valueint, Lo_DriveHwVersion->valueint,
                        Lo_DriveImageType->valueint, Lo_DriveId->valueint); //lcg260408: 记录AMS Hub版本;
                  }
                  if (Lo_DriveCode->valueint == 11)
                  {
                    G_version_info.v_ui.fwVersion = Lo_DriveFwVersion->valueint;
                    G_version_info.v_ui.DriveCode = Lo_DriveCode->valueint;
                    G_version_info.v_ui.hwVersion = Lo_DriveHwVersion->valueint;
                    G_version_info.v_ui.imageId = Lo_DriveImageType->valueint;
                    G_version_info.v_ui.DriveId = Lo_DriveId->valueint;
                    utils_common_log("[VERSION] HMI fwVersion=%d hwVersion=%d imageId=%d DriveId=%d",
                        Lo_DriveFwVersion->valueint, Lo_DriveHwVersion->valueint,
                        Lo_DriveImageType->valueint, Lo_DriveId->valueint); //lcg260408: 记录HMI版本;
                  }

                  if (Lo_DriveCode->valueint == 1)
                  {
                    lo_ams_detected = 1;
                    G_version_info.v_AMS_SN1.fwVersion = Lo_DriveFwVersion->valueint;
                    G_version_info.v_AMS_SN1.DriveCode = Lo_DriveCode->valueint;
                    G_version_info.v_AMS_SN1.hwVersion = Lo_DriveHwVersion->valueint;
                    G_version_info.v_AMS_SN1.imageId = Lo_DriveImageType->valueint;
                    G_version_info.v_AMS_SN1.DriveId = Lo_DriveId->valueint;
                    utils_common_log("[VERSION] AMS SN1 fwVersion=%d hwVersion=%d imageId=%d DriveId=%d",
                        Lo_DriveFwVersion->valueint, Lo_DriveHwVersion->valueint,
                        Lo_DriveImageType->valueint, Lo_DriveId->valueint); //lcg260408: 记录AMS SN1版本;
                    // memset(G_version_info.v_AMS_SN1, 0, 32);
                    // if (Lo_DriveImageType->valueint == 1)
                    // {
                    //   sprintf(G_version_info.v_AMS_SN1, "1_%d", Lo_DriveFwVersion->valueint);
                    // }
                    // else
                    // {
                    //   sprintf(G_version_info.v_AMS_SN1, "--");
                    // }
                  }
                  if (Lo_DriveCode->valueint == 2)
                  {
                    lo_ams_detected = 1;
                    G_version_info.v_AMS_SN2.fwVersion = Lo_DriveFwVersion->valueint;
                    G_version_info.v_AMS_SN2.DriveCode = Lo_DriveCode->valueint;
                    G_version_info.v_AMS_SN2.hwVersion = Lo_DriveHwVersion->valueint;
                    G_version_info.v_AMS_SN2.imageId = Lo_DriveImageType->valueint;
                    G_version_info.v_AMS_SN2.DriveId = Lo_DriveId->valueint;
                    // memset(G_version_info.v_AMS_SN2, 0, 32);
                    // if (Lo_DriveImageType->valueint == 1)
                    // {
                    //   sprintf(G_version_info.v_AMS_SN2, "2_%d", Lo_DriveFwVersion->valueint);
                    // }
                    // else
                    // {
                    //   sprintf(G_version_info.v_AMS_SN2, "--");
                    // }
                  }
                  if (Lo_DriveCode->valueint == 3)
                  {
                    lo_ams_detected = 1;
                    G_version_info.v_AMS_SN3.fwVersion = Lo_DriveFwVersion->valueint;
                    G_version_info.v_AMS_SN3.DriveCode = Lo_DriveCode->valueint;
                    G_version_info.v_AMS_SN3.hwVersion = Lo_DriveHwVersion->valueint;
                    G_version_info.v_AMS_SN3.imageId = Lo_DriveImageType->valueint;
                    G_version_info.v_AMS_SN3.DriveId = Lo_DriveId->valueint;
                    // memset(G_version_info.v_AMS_SN3, 0, 32);
                    // if (Lo_DriveImageType->valueint == 1)
                    // {
                    //   sprintf(G_version_info.v_AMS_SN3, "3_%d", Lo_DriveFwVersion->valueint);
                    // }
                    // else
                    // {

                    //   sprintf(G_version_info.v_AMS_SN3, "--");
                    // }
                  }
                  if (Lo_DriveCode->valueint == 4)
                  {
                    lo_ams_detected = 1;
                    G_version_info.v_AMS_SN4.fwVersion = Lo_DriveFwVersion->valueint;
                    G_version_info.v_AMS_SN4.DriveCode = Lo_DriveCode->valueint;
                    G_version_info.v_AMS_SN4.hwVersion = Lo_DriveHwVersion->valueint;
                    G_version_info.v_AMS_SN4.imageId = Lo_DriveImageType->valueint;
                    G_version_info.v_AMS_SN4.DriveId = Lo_DriveId->valueint;
                    // memset(G_version_info.v_AMS_SN4, 0, 32);
                    // if (Lo_DriveImageType->valueint == 1)
                    // {
                    //   sprintf(G_version_info.v_AMS_SN4, "4_%d", Lo_DriveFwVersion->valueint);
                    // }
                    // else
                    // {
                    //   sprintf(G_version_info.v_AMS_SN4, "--");
                    // }
                  }
                  if (Lo_DriveCode->valueint == 5)
                  {
                    G_version_info.v_klipper_5.fwVersion = Lo_DriveFwVersion->valueint;
                    G_version_info.v_klipper_5.DriveCode = Lo_DriveCode->valueint;
                    G_version_info.v_klipper_5.hwVersion = Lo_DriveHwVersion->valueint;
                    G_version_info.v_klipper_5.imageId = Lo_DriveImageType->valueint;
                    G_version_info.v_klipper_5.DriveId = Lo_DriveId->valueint;
                  }
                }
              }
            }
            //lcg260407: AMS断连去抖判断;
            if (lo_ams_detected) {
              if (g_ams_disconnect_count > 0) {
                printf("[AMS-DEBOUNCE] AMS detected, reset count from %d to 0\n", g_ams_disconnect_count);
              }
              g_ams_disconnect_count = 0;  // AMS在线, 重置计数器
            } else {
              g_ams_disconnect_count++;
              printf("[AMS-DEBOUNCE] AMS not detected, count=%d/%d\n", g_ams_disconnect_count, AMS_DISCONNECT_THRESHOLD);
              if (g_ams_disconnect_count >= AMS_DISCONNECT_THRESHOLD) {
                //lcg260408: AMS断连超过120秒, 确认断连, 清零版本;
                printf("[AMS-DEBOUNCE] Threshold reached, clearing AMS versions\n");
                G_version_info.v_AMS_SN1.fwVersion = 0;
                G_version_info.v_AMS_SN2.fwVersion = 0;
                G_version_info.v_AMS_SN3.fwVersion = 0;
                G_version_info.v_AMS_SN4.fwVersion = 0;
                G_version_info.V_AMs_hub.fwVersion = 0;
              }
            }
          }
        }
        //lcg260407: 周期轮询只更新G_version_info内存, 不刷新串口屏(由0x0B01按需调用main_version);
        //main_version();
      }

      if (Data_ID == 505)
      {
        // 字节数=85 00
        // json字符ascii码=0x7b, 0x22, 0x43, 0x6c, 0x75, 0x73, 0x74, 0x65, 0x72, 0x5f, 0x49, 0x44, 0x22, 0x3a, 0x30, 0x2c, 0x22, 0x43, 0x6f, 0x6d, 0x6d, 0x61, 0x6e, 0x64, 0x22, 0x3a, 0x35, 0x30, 0x34, 0x2c, 0x22, 0x44, 0x61, 0x74, 0x61, 0x22, 0x3a, 0x7b, 0x22, 0x49, 0x6d, 0x61, 0x67, 0x65, 0x4e, 0x61, 0x6d, 0x65, 0x22, 0x3a, 0x22, 0x41, 0x4d, 0x53, 0x2d, 0x31, 0x36, 0x48, 0x55, 0x42, 0x2d, 0x52, 0x43, 0x2e, 0x62, 0x69, 0x6e, 0x22, 0x2c, 0x22, 0x49, 0x6d, 0x61, 0x67, 0x65, 0x50, 0x61, 0x74, 0x68, 0x22, 0x3a, 0x22, 0x2f, 0x68, 0x6f, 0x6d, 0x65, 0x2f, 0x6d, 0x6b, 0x73, 0x2f, 0x70, 0x72, 0x69, 0x6e, 0x74, 0x65, 0x72, 0x5f, 0x64, 0x61, 0x74, 0x61, 0x2f, 0x67, 0x63, 0x6f, 0x64, 0x65, 0x73, 0x2f, 0x55, 0x53, 0x42, 0x2f, 0x22, 0x2c, 0x22, 0x44, 0x72, 0x69, 0x76, 0x65, 0x43, 0x6f, 0x64, 0x65, 0x22, 0x3a, 0x37, 0x7d, 0x7d
        //{"Cluster_ID" : 0, "Command" : 504, "Data": { "ImageName" : "AMS-16HUB-RC.bin", "ImagePath" : "/tmp/", "DriveCode" : 7 }}
        // uint16_t frameData_payload_datalen=0;
        uint8_t frameData_payload_dataJSON[512] = {0};
        // sprintf(frameData_payload_dataJSON, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"AMS-16HUB-RC.bin\",\"ImagePath\":\"%s\",\"DriveCode\":7}}", G_UsbPath);
        // sprintf(frameData_payload_dataJSON, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"AMS-MB-CB.bin\",\"ImagePath\":\"%s\",\"DriveCode\":3}}", G_UsbPath);
        sprintf(frameData_payload_dataJSON, "{\"Cluster_ID\":0,\"Command\":95}");

        // 模拟升级AMS主板固件；json数据
        UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON), frameData_payload_dataJSON);
      }

      if (Data_ID == 6001)
      {

        if (G_version_update.down < G_version_update.count)
        {
          if (G_version_update.update[G_version_update.down] == 2)
          {

            uint8_t frameData_payload_dataJSON1[512] = {0};

            G_version_update.down++;

            // printf("下载第2个----------------\n");

            sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":6001,\"Data\":{\"DistributeMark\":\"%s\",\"DownloadPath\":\"/tmp/\",\"FileName\":\"%s\"}}", G_version_info.v_AMS_SN1.identifier, G_version_update.v_AMS_SN1);
            // 模拟升级AMS主板固件；json数据
            UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
          }
          else if (G_version_update.update[G_version_update.down] == 3)
          {

            uint8_t frameData_payload_dataJSON1[512] = {0};

            G_version_update.down++;

            // printf("下载第3个----------------\n");
            sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":6001,\"Data\":{\"DistributeMark\":\"%s\",\"DownloadPath\":\"/tmp/\",\"FileName\":\"%s\"}}", G_version_info.v_ui.identifier, G_version_update.v_ui);
            // 模拟升级AMS主板固件；json数据
            UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
          }
          else if (G_version_update.update[G_version_update.down] == 4)
          {

            uint8_t frameData_payload_dataJSON1[512] = {0};

            G_version_update.down++;

            // printf("下载第4个----------------\n");
            sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":6001,\"Data\":{\"DistributeMark\":\"%s\",\"DownloadPath\":\"/tmp/\",\"FileName\":\"%s\"}}", G_version_info.v_klipper_phrozen.identifier, G_version_update.v_klipper_phrozen);
            // 模拟升级AMS主板固件；json数据
            UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
          }
        }
        else
        {
          // printf("下载完成----------------\n");
          // printf("下载完成----------------\n");
          // printf("下载完成----------------\n");
          // printf("G_version_update.count:%d\n", G_version_update.count);
          // printf("G_version_update.update[0]:%d\n", G_version_update.update[0]);
          // printf("G_version_update.update[1]:%d\n", G_version_update.update[1]);
          // printf("G_version_update.update[2]:%d\n", G_version_update.update[2]);
          // printf("G_version_update.update[3]:%d\n", G_version_update.update[3]);

          memset(G_ALLUpdatePath, 0, 128);
          strcat(G_ALLUpdatePath, "/tmp/");

          G_version_update.num = 0;

          if (G_version_update.count > 0)
          {
            if (G_version_update.update[G_version_update.num] == 1)
            {

              uint8_t frameData_payload_dataJSON1[512] = {0};

              pthread_mutex_lock(&g_uart_screen_lock);
              utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
              memset(Lo_send, 0, 256);
              sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
              utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
              pthread_mutex_unlock(&g_uart_screen_lock);

              G_version_update.num++;

              g_printer_status_readfd = 0xa;

              G_version_update.DriveCode = 7;

              G_version_update.states = 1;
              // main_system_save_user_config();

              // printf("升级第一个----------------\n");

              sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":7}}", G_version_update.V_AMs_hub, G_ALLUpdatePath);
              // 模拟升级AMS主板固件；json数据
              UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
            }
            else if (G_version_update.update[G_version_update.num] == 2)
            {
              g_updating_process_flag = 1;

              G_ams_update_state = 1;
              G_ams_update_time = 0;
              G_ams_update_value = 0;

              pthread_mutex_lock(&g_uart_screen_lock);
              utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
              memset(Lo_send, 0, 256);
              sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
              utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
              pthread_mutex_unlock(&g_uart_screen_lock);

              uint8_t frameData_payload_dataJSON1[512] = {0};

              G_version_update.num++;

              g_printer_status_readfd = 0xa;

              G_version_update.DriveCode = 1;

              G_version_update.states = 1;
              // main_system_save_user_config();

              // printf("升级第2个----------------\n");

              sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":1}}", G_version_update.v_AMS_SN1, G_ALLUpdatePath);
              UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
            }
            else if (G_version_update.update[G_version_update.num] == 3)
            {

              pthread_mutex_lock(&g_uart_screen_lock);
              utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
              memset(Lo_send, 0, 256);
              sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
              utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
              pthread_mutex_unlock(&g_uart_screen_lock);

              uint8_t frameData_payload_dataJSON1[512] = {0};

              G_version_update.num++;

              g_printer_status_readfd = 0xa;

              G_version_update.DriveCode = 11;

              G_version_update.states = 1;
              // main_system_save_user_config();

              // printf("升级第3个----------------\n");
              sleep(2);

              sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":11}}", G_version_update.v_ui, G_ALLUpdatePath);
              UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
            }
            else if (G_version_update.update[G_version_update.num] == 4)
            {

              pthread_mutex_lock(&g_uart_screen_lock);
              utils_uart_send_string(g_uart_screen_fd, "page update", strlen("page update"), 0, TRUE);
              memset(Lo_send, 0, 256);
              sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
              utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);
              pthread_mutex_unlock(&g_uart_screen_lock);

              // 定义要执行的shell命令
              // char L_path[256] = {0};
              char L_path[512] = {0}; // lancaigang260320
              snprintf(L_path, sizeof(L_path), "cp %s%s  /tmp/", G_ALLUpdatePath, G_version_update.v_klipper_phrozen);
              const char *command = L_path; //"cp /home/mks/printer_data/gcodes/USB/phrozen_dev/phrozen_dev.zip /tmp/";
              // printf("command:%s\n", command);

              // 执行shell命令
              int result = system(command);
              system("sync");
              sleep(1);
              // 检查命令是否成功执行
              if (result == -1)
              {
                // 如果system返回-1，则表示有错误发生（比如找不到/bin/sh）
                perror("Error executing command");
              }
              else if (WIFEXITED(result) && WEXITSTATUS(result) != 0)
              {
                // 如果命令执行完毕但退出状态非0，通常意味着命令执行失败
                // printf("Command did not execute successfully. Exit status: %d\n", WEXITSTATUS(result));
              }
              else
              {
                // 命令执行成功
                // printf("Command executed successfully.\n");
              }

              uint8_t frameData_payload_dataJSON1[512] = {0};

              G_version_update.num++;

              g_printer_status_readfd = 0xa;

              G_version_update.DriveCode = 16;

              G_version_update.states = 1;
              // main_system_save_user_config();

              pthread_mutex_lock(&g_uart_screen_lock);
              utils_uart_send_string(g_uart_screen_fd, "update.dev.val=1", strlen("update.dev.val=1"), 0, TRUE);
              pthread_mutex_unlock(&g_uart_screen_lock);
              sleep(1);

              printf("升级第4个31----------------\n");

              // sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":507,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\"}}", G_version_update.v_klipper_phrozen, G_ALLUpdatePath);
              sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":507,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"/tmp/\"}}", G_version_update.v_klipper_phrozen); // G_ALLUpdatePath%s

              // ////printf("G_ALLUpdatePath : %s\n",G_ALLUpdatePath);
              UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
            }
            else
            {
              pthread_mutex_lock(&g_uart_screen_lock);
              utils_uart_send_string(g_uart_screen_fd, "page home", strlen("page home"), 0, TRUE);
              pthread_mutex_unlock(&g_uart_screen_lock);

              g_updating_process_flag = 0;  //lcg260407: 升级完成后重置标志, 恢复websocket正常处理;
              g_printer_status_readfd = 1;
            }
          }
        }
      }
    }
  }
  free(JsonStream);
  cJSON_Delete(Json);
}

/***************************************************
 *  函数名称：
 *  输入参数：
 *  返 回 值:
 *  功能描述：
 ***************************************************/
int UDSClient_Reconnect(void) // UnixSocket重连
{
  /////  //printf("[UDSClient.c(UDSClient_Reconnect)]");

  // if (pthreadCreateUnixSocketClientPollFlag)
  // {
  //   FILE *fp;

  //   close(G_UDSClientFd);

  //   UDSClient_InitUDSSocket10();
  //   if (G_UDSClientFd > 0 )
  //   {
  //     unixSocketConnectToServerFlag = 0;
  //     unixSocketClientConnectCount = DEF_UNIXSOCKETCONNECTCNT;
  //   }
  //   else
  //   {
  //     ////printf("G_UDSClientFd fail\n");
  //   }

  //   if (fp != NULL)
  //   {
  //     pclose(fp);
  //   }
  // }
  // return (-1);
}

/***************************************************
 *  函数名称：UDSClient_ReconnectAfterUpgrade
 *  输入参数：无
 *  返 回 值: 0=成功, -1=超时失败
 *  功能描述：升级后重建UDS连接, 等待klipper UDS服务就绪后重新连接
 ***************************************************/
int UDSClient_ReconnectAfterUpgrade(void)
{
    printf("[UDSClient] 升级后开始重建 UDS连接...\n");
    //lcg260408: 升级后触发UDS重连, 记录到uds.log;
    utils_uds_log("升级后UDS重连开始");
    
    // 标记连接断开, 阻止其他线程通过旧连接发送数据
    unixSocketConnectToServerFlag = 0;
    
    // 关闭旧的UDS连接
    if (G_UDSClientFd10 > 0) { close(G_UDSClientFd10); G_UDSClientFd10 = -1; }
    if (G_UDSClientFd11 > 0) { close(G_UDSClientFd11); G_UDSClientFd11 = -1; }
    if (G_UDSClientFd12 > 0) { close(G_UDSClientFd12); G_UDSClientFd12 = -1; }
    
    // 重新初始化UDS Socket
    UDSClient_InitUDSSocket10();
    UDSClient_InitUDSSocket11();
    UDSClient_InitUDSSocket12();
    
    // 触发连接轮询线程重新尝试连接
    unixSocketClientConnectCount = DEF_UNIXSOCKETCONNECTCNT;
    
    // 等待连接成功, 最长等待60秒
    int wait_count = 0;
    while (unixSocketConnectToServerFlag == 0 && wait_count < 60) {
        sleep(1);
        wait_count++;
    }
    
    if (unixSocketConnectToServerFlag == 1) {
        printf("[UDSClient] UDS重连成功, 耗时%d秒\n", wait_count);
        //lcg260408: 重连结果记录到uds.log;
        utils_uds_log("UDS重连%s (等待%d秒)", unixSocketConnectToServerFlag == 1 ? "成功" : "超时失败", wait_count);
        return 0;
    } else {
        printf("[UDSClient] UDS重连超时(60秒), 连接失败\n");
        utils_uds_log("UDS重连%s (等待%d秒)", unixSocketConnectToServerFlag == 1 ? "成功" : "超时失败", wait_count);
        return -1;
    }
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
// f8 01 0400 09000100
// f8 00 1200 fe0f000000000000020100fc000100b40000
void UDSClient_RxProcess(uint16_t UDSClientFd)
{
  {
    // f8 01 0400 09000100
    uint8 frameHead; // head
    uint8 frameDataID;
    uint16 frameDatalen; // datalen
    uint16 frameDatalen2;
    uint8 frameDatalenBuf[2];
    uint8 *frameData = NULL; // data
    uint16 i = 0;
    uint8_t retryAttempts = 0;
    int byteRead;
    uint8_t index = 0;
    uint8_t ReadZoreNum = 0;
    read(UDSClientFd, &frameHead, 1);
    if (frameHead == 0xf8)
    {
      // printf("[UDSClient.c(UDSClient_RxProcess)]\n");
      // printf("UDSClientFd:%d\n", UDSClientFd);
      // printf("frameHead:0x%02x\n", frameHead);
      usleep(100);
      if (read(UDSClientFd, &frameDataID, 1))
      {
        // printf("frameDataID:0x%02x\n", frameDataID);
      }
      byteRead = read(UDSClientFd, frameDatalenBuf, 2);
      if (byteRead == 2)
      {
        frameDatalen = ((0x00ff & frameDatalenBuf[1]) << 8) | frameDatalenBuf[0];
        // printf("frameDatalen:0x%04x\n", frameDatalen);
        frameData = malloc(frameDatalen * sizeof(uint8_t) + 1);
        frameDatalen2 = frameDatalen;
        if (frameData)
        {
          while (frameDatalen2 > 0)
          {
            usleep(520);
            byteRead = read(UDSClientFd, frameData + index, frameDatalen2);
            // printf("while byteRead:0x%04x\n", byteRead);
            if (byteRead == 0)
            {
              ReadZoreNum++;
              if (ReadZoreNum > 3)
              {
                free(frameData);
                retryAttempts = 0;
                return;
              }
              usleep(50 * 1000);
            }
            if (byteRead > frameDatalen2 || byteRead < 0)
            {
              if (retryAttempts++ < 25)
              {
                usleep(20);
                byteRead = 0;
              }
              else
              {
                free(frameData);
                retryAttempts = 0;
                return;
              }
            }
            frameDatalen2 -= byteRead;
            index += byteRead;
          } // while
          // printf("frameData:\n");
          uint8 *sprintfChar = (uint8 *)calloc(frameDatalen, 2);
          if (sprintfChar)
          {
            for (i = 0; i < frameDatalen; i++)
            {
              // printf("%02x ", frameData[i]);
              //   sprintf( sprintfChar+2*i,"%02x",frameData[i]);
            }
            free(sprintfChar);
          }
          else
          {
            // printf("calloc error\n");
          }

          switch (frameDataID)
          {
          // f8 01 0400 09000100
          case 0x01: // driverId驱动号处理
            // printf("\ndriverId\n");
            if (frameDatalen > 0)
            {
              // printf("UDSClientFd=%d\n", UDSClientFd);
              if (UDSClientFd == G_UDSClientFd10)
              {
                // ////printf("G_UDSClientFd10=%d\n", G_UDSClientFd10);
                UDSClient_HMIScreenVersionInfo(UDSClientFd, HW_VERSION, IMAGE_VERSION, FW_VERSION);
              }
            }
            break;
          // f8 00 1200 fe0f000000000000020100fc000100b40000
          case 0x00: // 协调器协议处理处理
            // printf("coordProtocal\n");
            if (frameDatalen > 0)
            {
            }
            break;
          // f8 03 0100 01
          case 0x03: // heartbeat心跳包处理
            // printf("heartbeat\n");
            if (frameDatalen > 0)
            {
              unixsocketHeartbeatNum = 0;
              // printf("unixsocketHeartbeatNum=0\n");
              unixsocketHeartbeatFlag = 0;
              // printf("unixsocketHeartbeatFlag=0\n");
            }
            break;
          // f8 06   05 00   fe 00 4d 04 49
          // f8 06   07 00   fe 02 4d 04 00 00 49
          case 0x06: // 升级
            // printf("FWUpgrade\n");
            if (frameDatalen > 0)
            {
              G_UDSClientFdUpdateChannel = UDSClientFd;
              /////  //printf("G_UDSClientFdUpdateChannel=%d\n", G_UDSClientFdUpdateChannel);
              // 传完文件再发送此条命令
              /// tmp/FDM.tft

              // lancaigang240408：添加标志位，升级过程中不允许其他线程收发串口屏数据
              //lcg260409: 诊断日志-收到DataID=0x06升级响应;
              utils_upgrade_log("UDS received DataID=0x06 upgrade response: ImageName=%s, ImagePath=%s", G_version_update.v_ui, G_ALLUpdatePath);
              //lcg260409: 设置升级UDS响应标志, 通知TcpServer线程已收到响应;
              g_upgrade_uds_response_received = 1;
              g_updating_process_flag = 1;
              sleep(2);
              // char Lo_path[200] = {0};
              char Lo_path[512] = {0}; // lancaigang260320
              snprintf(Lo_path, sizeof(Lo_path), "%s/%s", G_ALLUpdatePath, G_version_update.v_ui);
              /////  //printf("Lo_path=%s\n", Lo_path);
              //lcg260407: HMI 固件升级开始日志;
              utils_upgrade_log("HMI firmware update start: path=%s", Lo_path);

              //lcg260409: 诊断日志-检查HMI升级条件;
              utils_upgrade_log("HMI upgrade check: Lo_path=%s", Lo_path);
              utils_upgrade_log("HMI upgrade check: H11I11=%d, .tft=%d, checkFile=%d",
                  strstr(Lo_path, "H11I11") != NULL ? 1 : 0,
                  strstr(Lo_path, ".tft") != NULL ? 1 : 0,
                  checkFile(Lo_path));

              if (strstr(Lo_path, "H11I11") != NULL && strstr(Lo_path, ".tft") != NULL && checkFile(Lo_path) == 1)
              {
                //lcg260409: 诊断日志-主路径条件满足;
                utils_upgrade_log("HMI upgrade: calling main_screen_fw_update(%s)", Lo_path);
                pthread_mutex_lock(&g_uart_screen_lock);
                main_screen_fw_update(Lo_path);
                pthread_mutex_unlock(&g_uart_screen_lock);
              }
              else if (checkFile("/tmp/FDM.tft") == 1)
              {
                //lcg260409: 诊断日志-备用路径/tmp/FDM.tft;
                utils_upgrade_log("HMI upgrade: fallback calling main_screen_fw_update(/tmp/FDM.tft)");
                pthread_mutex_lock(&g_uart_screen_lock);
                main_screen_fw_update("/tmp/FDM.tft");
                pthread_mutex_unlock(&g_uart_screen_lock);
              }
              else
              {
                //lcg260409: 诊断日志-HMI升级条件不满足;
                utils_upgrade_log("[ERROR] HMI upgrade skipped: conditions not met for path=%s, fallback /tmp/FDM.tft also not found", Lo_path);
              }
              //lcg260407: HMI 固件升级完成日志;
              utils_upgrade_log("HMI firmware update done, g_updating_process_flag=%d", 0);
              g_updating_process_flag = 0;
            }

            break;
          default:
            // printf("\nDataId unknown\n ");
            break;
          }
          free(frameData);
        }
        else
        {
          // printf("\nmalloc error\n");
        }
      }
    } // 0xf8
  }
}

/***************************************************
函数名称：
输入参数：
返 回 值:
功能描述：
***************************************************/
void UDSClient_RxProcessVirtualApp(uint16_t UDSClientFd)
{
  // f8   04   00 00
  // f8   05   c3 01   7b 22 54 69 6d 65 22 20 3a 20 31 35 35 30 30 36 38 31 36 38 20 2c 20 0a 09 22 44 65 76 69 63 65 5f 49 44 22 3a 09 31 30 32 36 2c 0a 09 22 44 65 76 69 63 65 41 64 64 72 22 3a 09 22 33 38 33 33 35 39 34 65 30 35 64 36 61 66 34 63 22 2c 0a 09 22 45 70 6f 69 6e 74 22 3a 09 38 2c 0a 09 22 44 61 74 61 5f 49 44 22 3a 09 39 34 2c 0a 09 22 44 61 74 61 22 3a 09 7b 0a 09 09 22 4a 6f 69 6e 54 69 6d 65 22 3a 09 31 35 35 30 30 35 38 30 37 30 2c 0a 09 09 22 5a 69 67 62 65 65 54 79 70 65 22 3a 09 31 2c 0a 09 09 22 4e 77 6b 41 64 64 72 22 3a 09 34 34 38 37 36 2c 0a 09 09 22 44 65 76 69 63 65 54 79 70 65 22 3a 09 33 34 39 35 32 2c 0a 09 09 22 50 72 6f 66 69 6c 65 22 3a 09 32 36 30 2c 0a 09 09 22 49 73 4e 65 77 44 65 76 22 3a 09 30 2c 0a 09 09 22 4d 61 63 41 64 64 72 5f 48 22 3a 09 31 32 38 36 35 39 32 30 30 35 2c 0a 09 09 22 4d 61 63 41 64 64 72 5f 4c 22 3a 09 31 33 31 34 34 36 38 36 36 34 2c 0a 09 09 22 44 72 69 76 65 43 6f 64 65 22 3a 09 36 35 35 33 35 2c 0a 09 09 22 49 6e 43 6c 75 73 74 65 72 4c 69 73 74 22 3a 09 5b 7b 0a 09 09 09 09 22 49 6e 43 6c 75 73 74 65 72 22 3a 09 30 0a 09 09 09 7d 2c 20 7b 0a 09 09 09 09 22 49 6e 43 6c 75 73 74 65 72 22 3a 09 33 0a 09 09 09 7d 2c 20 7b 0a 09 09 09 09 22 49 6e 43 6c 75 73 74 65 72 22 3a 09 31 32 38 30 0a 09 09 09 7d 5d 2c 0a 09 09 22 4f 75 74 43 6c 75 73 74 65 72 4c 69 73 74 22 3a 09 5b 5d 0a 09 7d 0a 7d
  /*
  ////////////////////////////////////////////////主题:0cefafd270a9/DeviceInfoRespon
  {   "Time" : 1550109218 ,
      "Device_ID":    1026,
      "DeviceAddr":   "3833594e05d6c898",
      "Epoint":   1,
      "Data_ID":  93,
      "Data": {
          "TotalNum": 18,
          "DeviceNum":    18,
          "JoinTime": 1550107971,
          "ZigbeeType":   1,
          "NwkAddr":  51352,
          "DeviceType":   34952,
          "Profile":  260,
          "MacName":  "",
          "DeviceName":   "",
          "IsOnline": 1,
          "ImgVersion":   "1.0.2",
          "DriveCode":    65535,
          "InClusterList":    [{
                  "InCluster":    0
              }, {
                  "InCluster":    3
              }, {
                  "InCluster":    1280
              }],
          "OutClusterList":   [],
          "AttributeStatus":  []
      }
  }
  */
  {
    // f8 04 00 00
    uint8 frameHead;          // frameHead
    uint8 frameDataID;        // frameDataID
    uint16 frameDatalen;      // frameDatalen
    uint16 frameDatalen2;     //
    uint8 frameDatalenBuf[2]; //
    uint8 *frameData = NULL;  // frameData
    uint16 i = 0;
    uint8_t retryAttempts = 0;
    int byteRead;
    uint8_t index = 0;
    uint8_t ReadZoreNum = 0;
    read(UDSClientFd, &frameHead, 1);
    if (frameHead == 0xf8)
    { // 帧头
      // printf("[UDSClient.c(UDSClient_RxProcessVirtualApp)]\n");
      // printf("UDSClientFd:%d\n", UDSClientFd);
      // printf("frameHead:0x%02x\n", frameHead);
      usleep(100);
      if (read(UDSClientFd, &frameDataID, 1))
      {
        // printf("frameDataID:0x%02x\n", frameDataID);
      }
      byteRead = read(UDSClientFd, frameDatalenBuf, 2);
      if (byteRead == 2)
      {
        frameDatalen = ((0x00ff & frameDatalenBuf[1]) << 8) | frameDatalenBuf[0];
        // printf("frameDatalen:0x%04x\n", frameDatalen);
        frameData = malloc(frameDatalen * sizeof(uint8_t) + 1);
        frameDatalen2 = frameDatalen;
        if (frameData)
        {
          while (frameDatalen2 > 0)
          {
            usleep(520);
            byteRead = read(UDSClientFd, frameData + index, frameDatalen2);
            // printf("while byteRead:0x%04x\n", byteRead);
            if (byteRead == 0)
            {
              ReadZoreNum++;
              if (ReadZoreNum > 3)
              {
                free(frameData);
                retryAttempts = 0;
                // ////printf("\npthread_mutex_unlock\n");
                // pthread_mutex_unlock(&cond_mutex1);
                return;
              }
              usleep(50 * 1000);
            }
            if (byteRead > frameDatalen2 || byteRead < 0)
            {
              if (retryAttempts++ < 25)
              {
                usleep(20);
                byteRead = 0;
              }
              else
              {
                free(frameData);
                retryAttempts = 0;
                // ////printf("\npthread_mutex_unlock\n");
                // pthread_mutex_unlock(&cond_mutex1);
                return;
              }
            }
            frameDatalen2 -= byteRead;
            index += byteRead;
          } // while
          // printf("frameData:\n");
          uint8 *sprintfChar = (uint8 *)calloc(frameDatalen, 2);
          if (sprintfChar)
          {
            for (i = 0; i < frameDatalen; i++)
            {
              // printf("%02x ", frameData[i]);
              //   sprintf( sprintfChar+2*i,"%02x",frameData[i]);
            }
            // hdlLog_WriteHDLLog(sprintfChar);
            free(sprintfChar);
          }
          else
          {
            // printf("calloc error\n");
          }
          switch (frameDataID)
          {
          // f8 04 00 00
          case 0x04: // 虚拟APP登录返回
            // printf("login rsp\n");

            break;
          case 0x05: // 发送JSON数据给虚拟APP
                     /////  //printf("json :%s\n", frameData);
                     /////  //printf("json :%d\n", strlen(frameData));
            UDSClient_VirtualAppParseJson(frameDatalen, frameData);
            break;
          case 0x03: // 发送虚拟APP心跳包
            // printf("Heartbeat rsp\n");
            break;
          default:
            // printf("unknown rsp\n ");
            break;
          }
          free(frameData);
        }
        else
        {
          // printf("malloc error\n");
        }
      }

    } // 0xf8
  }
}

/***************************************************
 *  函数名称：
 *  输入参数：
 *  返 回 值:
 *  功能描述：
 ***************************************************/
void *UDSClient_unixSocketClientPollThread(void *arg)
{
  /////  //printf("[UDSClient.c(UDSClient_unixSocketClientPollThread)]");

  struct pollfd pollfds[3];
  pollfds[0].fd = G_UDSClientFd10;
  pollfds[0].events = POLLIN;
  pollfds[1].fd = G_UDSClientFd11;
  pollfds[1].events = POLLIN;
  pollfds[2].fd = G_UDSClientFd12;
  pollfds[2].events = POLLIN;
  int unixSocketClientPollFlag = 0;
  pthreadCreateUnixSocketClientPollFlag = 1;
  int ret = 0;

  while (1)
  {
    if (g_unixSocketReconnectFlag == 1)
    { // 重连刷新
      pollfds[0].fd = G_UDSClientFd10;
      pollfds[0].events = POLLIN;
      pollfds[1].fd = G_UDSClientFd11;
      pollfds[1].events = POLLIN;
      pollfds[2].fd = G_UDSClientFd12;
      pollfds[2].events = POLLIN;
    }
    ret = poll(pollfds, 3, 2 * 1000); /* /本处的应用程序在while(1)中持续的调用poll函数 */
    // ////printf("[UDSClient.c(UDSClient_unixSocketClientPollThread)] poll ret:%s\n", strerror(errno));
    if (ret <= 0)
    {
      // printf("[UDSClient.c(UDSClient_unixSocketClientPollThread)] no event\n");
    }
    else
    {
      if (pollfds[0].revents & POLLIN)
      {
        // ////printf("[UDSClient.c(UDSClient_unixSocketClientPollThread)]G_UDSClientFd10 Success\n");
        if (unixSocketConnectToServerFlag == 1 && semFlag == 0)
        {
          semFlag = 1;
          if (unixSocketClientPollFlag == 0)
          {
            unixSocketClientPollFlag = 1;
            UDSClient_RxProcess(G_UDSClientFd10);
            unixSocketClientPollFlag = 0;
          }
          semFlag = 0;
        }
      }
      if (pollfds[1].revents & POLLIN)
      {
        // ////printf("[UDSClient.c(UDSClient_unixSocketClientPollThread)]G_UDSClientFd11 Success\n");
        if (unixSocketConnectToServerFlag == 1 && semFlag == 0)
        {
          semFlag = 1;
          if (unixSocketClientPollFlag == 0)
          {
            unixSocketClientPollFlag = 1;
            UDSClient_RxProcess(G_UDSClientFd11);
            unixSocketClientPollFlag = 0;
          }
          semFlag = 0;
        }
      }

      if (pollfds[2].revents & POLLIN)
      { // UUDS客户端：虚拟APP
        // ////printf("[UDSClient.c(UDSClient_unixSocketClientPollThread)]G_UDSClientFd12 Success\n");
        if (unixSocketConnectToServerFlag == 1 && semFlag == 0)
        { /* &&PermitJoin_SendEasyProgrammingFlag==0) */
          semFlag = 1;
          if (unixSocketClientPollFlag == 0)
          {
            unixSocketClientPollFlag = 1;
            UDSClient_RxProcessVirtualApp(G_UDSClientFd12);
            unixSocketClientPollFlag = 0;
          }
          semFlag = 0;
        }
      }

      // 检测连接断开事件(POLLHUP/POLLERR)
      if ((pollfds[0].revents & (POLLHUP | POLLERR)) ||
          (pollfds[1].revents & (POLLHUP | POLLERR)) ||
          (pollfds[2].revents & (POLLHUP | POLLERR)))
      {
        printf("[UDSClient] poll检测到UDS连接断开(POLLHUP/POLLERR), 触发自动重连\n");
        // 标记连接断开
        unixSocketConnectToServerFlag = 0;
        // 关闭旧fd
        if (G_UDSClientFd10 > 0) { close(G_UDSClientFd10); G_UDSClientFd10 = -1; }
        if (G_UDSClientFd11 > 0) { close(G_UDSClientFd11); G_UDSClientFd11 = -1; }
        if (G_UDSClientFd12 > 0) { close(G_UDSClientFd12); G_UDSClientFd12 = -1; }
        // 重新初始化socket
        UDSClient_InitUDSSocket10();
        UDSClient_InitUDSSocket11();
        UDSClient_InitUDSSocket12();
        // 触发连接轮询线程重新连接
        unixSocketClientConnectCount = DEF_UNIXSOCKETCONNECTCNT;
        // 更新本线程的pollfds
        pollfds[0].fd = G_UDSClientFd10;
        pollfds[0].events = POLLIN;
        pollfds[1].fd = G_UDSClientFd11;
        pollfds[1].events = POLLIN;
        pollfds[2].fd = G_UDSClientFd12;
        pollfds[2].events = POLLIN;
      }
    }
    usleep(5 * 1000);
  } /* while1 */
}

void UDSClient_skip_amsupdate()
{

  char Lo_send[256];

  if (G_version_update.num < G_version_update.count)
  {
    if (G_version_update.update[G_version_update.num] == 2)
    {
      g_updating_process_flag = 1;

      G_ams_update_state = 1;
      G_ams_update_time = 0;
      G_ams_update_value = 0;

      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

      usleep(100);
      utils_uart_send_string(g_uart_screen_fd, "update.j0.val=0", strlen("update.j0.val=0"), 0, TRUE);
      usleep(100);
      utils_uart_send_string(g_uart_screen_fd, "update.n0.val=0", strlen("update.n0.val=0"), 0, TRUE);

      uint8_t frameData_payload_dataJSON1[512] = {0};

      G_version_update.num++;

      g_printer_status_readfd = 0xa;

      G_version_update.DriveCode = 1;

      // printf("升级第2个----------------\n");

      sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":1}}", G_version_update.v_AMS_SN1, G_ALLUpdatePath);
      UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
    }
    else if (G_version_update.update[G_version_update.num] == 3)
    {

      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

      usleep(100);
      utils_uart_send_string(g_uart_screen_fd, "update.j0.val=0", strlen("update.j0.val=0"), 0, TRUE);
      usleep(100);
      utils_uart_send_string(g_uart_screen_fd, "update.n0.val=0", strlen("update.n0.val=0"), 0, TRUE);

      uint8_t frameData_payload_dataJSON1[512] = {0};

      G_version_update.num++;

      g_printer_status_readfd = 0xa;

      G_version_update.DriveCode = 11;

      // printf("升级第3个----------------\n");

      sleep(2);

      sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":504,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\",\"DriveCode\":11}}", G_version_update.v_ui, G_ALLUpdatePath);
      UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
    }
    else if (G_version_update.update[G_version_update.num] == 4)
    {

      memset(Lo_send, 0, 256);
      sprintf(Lo_send, "update.L_update.txt=\"%d / %d\"", G_version_update.num + 1, G_version_update.count);
      utils_uart_send_string(g_uart_screen_fd, Lo_send, strlen(Lo_send), 0, TRUE);

      usleep(100);
      utils_uart_send_string(g_uart_screen_fd, "update.j0.val=0", strlen("update.j0.val=0"), 0, TRUE);
      usleep(100);
      utils_uart_send_string(g_uart_screen_fd, "update.n0.val=0", strlen("update.n0.val=0"), 0, TRUE);

      // 定义要执行的shell命令
      // char L_path[256] = {0};
      char L_path[512] = {0}; // lancaigang260320
      snprintf(L_path, sizeof(L_path), "cp %s%s  /tmp/", G_ALLUpdatePath, G_version_update.v_klipper_phrozen);
      const char *command = L_path; //"cp /home/mks/printer_data/gcodes/USB/phrozen_dev/phrozen_dev.zip /tmp/";
      // printf("command:%s\n", command);

      // 执行shell命令
      int result = system(command);
      system("sync");
      // 检查命令是否成功执行
      if (result == -1)
      {
        // 如果system返回-1，则表示有错误发生（比如找不到/bin/sh）
        perror("Error executing command");
      }
      else if (WIFEXITED(result) && WEXITSTATUS(result) != 0)
      {
        // 如果命令执行完毕但退出状态非0，通常意味着命令执行失败
        // printf("Command did not execute successfully. Exit status: %d\n", WEXITSTATUS(result));
      }
      else
      {
        // 命令执行成功
        // printf("Command executed successfully.\n");
      }

      uint8_t frameData_payload_dataJSON1[512] = {0};

      G_version_update.num++;

      g_printer_status_readfd = 0xa;

      G_version_update.DriveCode = 16;

      printf("升级第4个1111----------------\n");
      pthread_mutex_lock(&g_uart_screen_lock);
      utils_uart_send_string(g_uart_screen_fd, "update.dev.val=1", strlen("update.dev.val=1"), 0, TRUE);
      pthread_mutex_unlock(&g_uart_screen_lock);
      sleep(1);
      // sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":507,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"%s\"}}", G_version_update.v_klipper_phrozen, G_ALLUpdatePath);

      sprintf(frameData_payload_dataJSON1, "{\"Cluster_ID\":0,\"Command\":507,\"Data\":{\"ImageName\":\"%s\",\"ImagePath\":\"/tmp/\"}}", G_version_update.v_klipper_phrozen); // G_ALLUpdatePath%s

      // ////printf("G_ALLUpdatePath : %s\n",G_ALLUpdatePath);
      UDSClient_VirtualAppSendJson(strlen(frameData_payload_dataJSON1), frameData_payload_dataJSON1);
    }
  }
  else
  {
    memset(Lo_send, 0, 256);
    strcat(Lo_send, "{\"id\":26508,\"method\":\"machine.services.restart\",\"jsonrpc\":\"2.0\",\"params\":{\"service\":\"klipper\"}}");
    websocket_pthread_client_send(Lo_send);

    printf("升级完成123----------------\n");

    sleep(20);

    // 升级后klipper重启导致UDS连接断开, 需要重新连接
    UDSClient_ReconnectAfterUpgrade();

    utils_uart_send_string(g_uart_screen_fd, "page popup1", strlen("page popup1"), 0, TRUE);
    usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "popup1.p0.pic=344", strlen("popup1.p0.pic=344"), 0, TRUE);
    // usleep(10);
    utils_uart_send_string(g_uart_screen_fd, "popup1.pop_num.val=1", strlen("popup1.pop_num.val=1"), 0, TRUE);
    usleep(10);
    // utils_uart_send_string(g_uart_screen_fd, "popup1.Txt.txt=\"更新成功!!\"", strlen("popup1.Txt.txt=\"更新成功!!\""), 0, TRUE);
    // usleep(10);

    G_version_update.states = 0;
    main_system_save_user_config();

    sleep(1);

    g_updating_process_flag = 0;  //lcg260407: skip_amsupdate升级完成后重置标志, 恢复websocket正常处理;
    g_printer_status_readfd = 1;
  }
}

/***************************************************
 *  函数名称：
 *  输入参数：
 *  返 回 值:
 *  功能描述：
 ***************************************************/
void *UDSClient_unixSocketConnectPollThread(void *arg)
{
  /////  //printf("[UDSClient.c(UDSClient_unixSocketConnectPollThread)]");

  while (1)
  {
    if (unixSocketClientConnectCount > 0)
    {
      unixSocketClientConnectCount--;
      //lcg260408: 连接尝试中, 每10次记录一次避免日志刷屏;
      if (unixSocketClientConnectCount % 10 == 0) {
          utils_uds_log("UDS连接尝试中, 剩余重试=%d, flag10=%d, flag11=%d, flag12=%d",
                        unixSocketClientConnectCount, G_UDSClientConnectFlag10, G_UDSClientConnectFlag11, G_UDSClientConnectFlag12);
      }

      //lcg260408: 每次重试前关闭旧fd并重建socket, 避免connect()在错误状态fd上反复失败;
      if (G_UDSClientFd10 > 0) { close(G_UDSClientFd10); G_UDSClientFd10 = -1; }
      if (G_UDSClientFd11 > 0) { close(G_UDSClientFd11); G_UDSClientFd11 = -1; }
      if (G_UDSClientFd12 > 0) { close(G_UDSClientFd12); G_UDSClientFd12 = -1; }
      UDSClient_InitUDSSocket10();
      UDSClient_InitUDSSocket11();
      UDSClient_InitUDSSocket12();

      UDSClient_Connect10("/tmp/UNIX.domain");
      sleep(1);
      UDSClient_Connect11("/tmp/UNIX.domain");
      sleep(1);
      UDSClient_Connect12("/tmp/UNIX.domain");
      if (G_UDSClientConnectFlag10 >= 0 && G_UDSClientConnectFlag11 >= 0 && G_UDSClientConnectFlag12 >= 0)
      {
        G_UDSClientConnectFlag10 = -1;
        G_UDSClientConnectFlag11 = -1;
        G_UDSClientConnectFlag12 = -1;

        unixSocketClientConnectCount = 0;
        // printf("[UDSClient.c(UDSClient_unixSocketConnectPollThread)]unixSocketClientConnectCount = 0\n");
        unixSocketConnectToServerFlag = 1;
        // printf("[UDSClient.c(UDSClient_unixSocketConnectPollThread)]unixSocketConnectToServerFlag = 1\n");
        //lcg260408: 连接成功记录到uds.log;
        utils_uds_log("UDS连接成功, fd10=%d, fd11=%d, fd12=%d", G_UDSClientFd10, G_UDSClientFd11, G_UDSClientFd12);
        g_unixSocketReconnectFlag = 1;
        // printf("[UDSClient.c(UDSClient_unixSocketConnectPollThread)]g_unixSocketReconnectFlag==1\n");
        // printf("[UDSClient.c(UDSClient_unixSocketConnectPollThread)] connect to server success\n");
        if (pthreadCreateUnixSocketClientPollFlag)
        {
          // printf("[UDSClient.c(UDSClient_unixSocketConnectPollThread)]pthreadCreateUnixSocketClientPollFlag=%d\n", pthreadCreateUnixSocketClientPollFlag);
          //   登录
          UDSClient_unixSocketConnectPollLogin();
        }
        else
        {
          UDSClient_unixSocketConnectPollLogin();
          pthread_create(&unixSocketClientPollid, NULL, UDSClient_unixSocketClientPollThread, NULL);
        }
      }
    }

    // 连接健康检查: 已连接状态下周期性检测连接是否断开
    if (unixSocketClientConnectCount == 0 && unixSocketConnectToServerFlag == 1)
    {
      static int health_check_counter = 0;
      health_check_counter++;
      //lcg260408: 每10秒检查一次(2 * 5秒sleep), 缩短健康检查周期加快断连检测;
      if (health_check_counter >= 2)
      {
        health_check_counter = 0;
        // 使用 getpeername 检测连接是否仍然有效(对端断连时返回ENOTCONN)
        struct sockaddr_un peer_addr;
        socklen_t peer_len = sizeof(peer_addr);
        int connection_lost = 0;
        if (G_UDSClientFd10 < 0 || getpeername(G_UDSClientFd10, (struct sockaddr *)&peer_addr, &peer_len) == -1) {
          connection_lost = 1;
        }
        peer_len = sizeof(peer_addr);
        if (G_UDSClientFd11 < 0 || getpeername(G_UDSClientFd11, (struct sockaddr *)&peer_addr, &peer_len) == -1) {
          connection_lost = 1;
        }
        peer_len = sizeof(peer_addr);
        if (G_UDSClientFd12 < 0 || getpeername(G_UDSClientFd12, (struct sockaddr *)&peer_addr, &peer_len) == -1) {
          connection_lost = 1;
        }
        if (connection_lost)
        {
          //lcg260408: 健康检查检测到断连, 直接调用ReconnectAfterUpgrade快速重连;
          unixSocketConnectToServerFlag = 0;
          utils_uds_log("健康检查检测到UDS断连, 调用ReconnectAfterUpgrade快速重连");
          printf("[UDSClient] 健康检查检测到断连, 调用ReconnectAfterUpgrade快速重连\n");
          UDSClient_ReconnectAfterUpgrade();

          if (unixSocketConnectToServerFlag == 1) {
            utils_uds_log("健康检查断连后快速重连成功");
          } else {
            utils_uds_log("健康检查断连后快速重连失败, 将进入死锁恢复流程");
          }
        }
      }
    }

    //lcg260408: 修复重连死锁: count归零但从未连接成功时, 每60秒自动重试;
    {
      static int uds_dead_state_counter = 0;          //lcg260408: 60秒计时计数器;
      static int uds_deadlock_restart_count = 0;      //lcg260408: 记录死锁恢复次数, 首次只重连, 再次才kill+restart;
      if (unixSocketClientConnectCount == 0 && unixSocketConnectToServerFlag == 0)
      {
        uds_dead_state_counter++;
        if (uds_dead_state_counter >= 12)  // 12 * 5秒 = 60秒
        {
          uds_dead_state_counter = 0;
          uds_deadlock_restart_count++;

          if (uds_deadlock_restart_count == 1)
          {
            //lcg260408: 第1次死锁恢复: 只重置计数器重试连接, 不kill phrozen_master;
            printf("[UDSClient] 检测到连接死锁状态(第1次), 重新尝试连接...\n");
            utils_uds_log("检测到连接死锁状态(第%d次), 重新尝试连接 (count=%d, flag=%d)",
                          uds_deadlock_restart_count, unixSocketClientConnectCount, unixSocketConnectToServerFlag);

            // 关闭旧的fd并重新初始化socket
            if (G_UDSClientFd10 > 0) { close(G_UDSClientFd10); G_UDSClientFd10 = -1; }
            if (G_UDSClientFd11 > 0) { close(G_UDSClientFd11); G_UDSClientFd11 = -1; }
            if (G_UDSClientFd12 > 0) { close(G_UDSClientFd12); G_UDSClientFd12 = -1; }
            UDSClient_InitUDSSocket10();
            UDSClient_InitUDSSocket11();
            UDSClient_InitUDSSocket12();

            // 重置计数器, 重新进入连接尝试模式
            unixSocketClientConnectCount = DEF_UNIXSOCKETCONNECTCNT;
          }
          else
          {
            //lcg260408: 第2次及以后: 重连仍失败, kill并重启phrozen_master后重试;
            printf("[UDSClient] 检测到连接死锁状态(第%d次), UDS重连耗尽, kill并重启phrozen_master\n", uds_deadlock_restart_count);
            utils_uds_log("检测到连接死锁状态(第%d次), UDS重连耗尽, 正在kill并重启phrozen_master...", uds_deadlock_restart_count);

            system("killall -9 phrozen_master 2>/dev/null");
            sleep(2);
            system("/home/mks/klipper/klippy/extras/phrozen_dev/frp-oms/phrozen_master &");
            sleep(3);  //lcg260408: 等待phrozen_master启动并创建socket文件;
            utils_uds_log("phrozen_master已重启(第%d次), 重新尝试UDS连接", uds_deadlock_restart_count);
            printf("[UDSClient] phrozen_master已重启(第%d次), 重新尝试UDS连接\n", uds_deadlock_restart_count);

            // 关闭旧的fd并重新初始化socket
            if (G_UDSClientFd10 > 0) { close(G_UDSClientFd10); G_UDSClientFd10 = -1; }
            if (G_UDSClientFd11 > 0) { close(G_UDSClientFd11); G_UDSClientFd11 = -1; }
            if (G_UDSClientFd12 > 0) { close(G_UDSClientFd12); G_UDSClientFd12 = -1; }
            UDSClient_InitUDSSocket10();
            UDSClient_InitUDSSocket11();
            UDSClient_InitUDSSocket12();

            // 重置计数器, 重新进入连接尝试模式
            unixSocketClientConnectCount = DEF_UNIXSOCKETCONNECTCNT;
          }
        }
      }
      else
      {
        //lcg260408: 连接恢复正常(成功或正在尝试中), 重置死锁恢复计数器;
        uds_dead_state_counter = 0;
        uds_deadlock_restart_count = 0;
      }
    }

    sleep(5);
  }
}