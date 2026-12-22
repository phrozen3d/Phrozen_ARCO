#ifndef Utils__h
#define Utils__h

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <termios.h>
#include <pthread.h>
#include <unistd.h>
#include <iconv.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>	

int utils_pic_new(const char *filename);

int utils_extractFilename(const char input[], char output[], size_t outputSize);
int utils_Filename(const char input[], char outputBuffer[],size_t outputSize);
void utils_bubbleSort(int arr[], int n);

char* utils_get_pic_name(char name[]);
int utils_get_usbsater();
int utils_get_usbmount(char path[]);

void Utils_sendstring(int Uartfd,char str[], int length,uint16_t addr, int isend);
int utils_findbt(char bt1[], char bt2[]);
char* utils_get_local_ip();
int utils_get_local_mac(const char *eth_inf, char *mac);

int utils_Update_fddir(char path[]);
int utils_FirstUpdate_fddir(char path[]);
int utils_usb_fddir(char path[]);
int utils_local_fddir(char path[]);

int Utils_pic_send(char path[]);

int Utils_Data_Analysis(char data);
int Utils_Data_Analysis_Int(int data);
int utils_uart_setup(int fd);
int utils_uart_setup_115200(int fd);
int utils_uart_setup_921600(int fd);

int utils_code_convert(char *from_charset, char *to_charset, char *inbuf, size_t inlen,char *outbuf, size_t outlen);
int utils_u2g(char *inbuf, size_t inlen, char *outbuf, size_t outlen);
int utils_g2u(char *inbuf, size_t inlen, char *outbuf, size_t outlen);

int utils_hex2num(char c);
int utils_hex2byte(const char *hex);
size_t utils_printf_decode(unsigned char *buf, size_t maxlen, const char *str);


void utils_Global_Control(char name[],int namestrlen,int usb,int wifi);
 
#endif