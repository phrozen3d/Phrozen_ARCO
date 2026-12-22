


#ifndef __USER_H
#define __USER_H




#define 		STX				0x02	//The start of context
#define 		ETX				0x03	//The end of context
#define 		ENQ				0x05	//The responsion of request
#define 		ACK_RES			0x06	//The right response
#define 		NAK				0x15	//The false response
#define 		DLE				0x10	//Delete
#define 		EOT				0x04	//
#define 		ENTER			0x0D	//
	
#define 		UNCMD			0x00	//undefine command
#define 		UNPRM			0x01	//undefine parameter
#define 		CMDFA			0x02	//The command can't carry out
#define 		CMDERR			0x04	//command dara error
#define 		POWERR			0x05	//power voltage range error
#define 		CARDLERR		0x06	//card length error


//										错误字E  	描叙
#define 	UNDEFINE_COMMAND			0x00  		//未定义的命令
#define 	UNDEFINE_CMD_PARAM			0x01  		//未定义的命令参数
#define 	CMD_DATA_ERROR				0x02  		//命令数据错误
#define 	CMD_NO_EXECUTE				0x03  		//命令执行失败
#define 	CMD_EXECUTE_FAIL			0x04  		//命令数据错误
#define 	VOLTAGE_OVERFLOW			0x05  		//输入电源电压不在卡机工作范围内

#define 	CMD_FAIL	      		    	       0x4E  		//执行命令失败




    /* exact-width signed integer types */
#if defined(__CC_ARM)
typedef   signed          char int8_t;
typedef   signed short     int int16_t;
typedef   signed           int int32_t;


    /* exact-width unsigned integer types */
typedef unsigned          char uint8_t;
typedef unsigned short     int uint16_t;
typedef unsigned           int uint32_t;
#else
#include <stdint.h>
#endif




//Command Parameter
#define 	SET_STOP_POSITION			0x2E		
#define 	SET_ENTER_CONTROL			0x2F		
#define 	INITIAL						0x30		
#define 	INITIAL_WBE			    	0x2D		
		
#define 	STATUS						0x31		
#define 	MOVING_CARD					0x32		
#define 	POWER_CONTROL				0x33		
#define 	SET_BAUD					0x34		


#define 	GDLEEOT					1		
#define 	GADCOK					2		

//料时间；
#define 	RESIN_INTIME			1		//进料到料盘；
#define 	RESIN_OUTTIME			2		//进料到料瓶；



//模式；
#define 	MOTZDOWN				1   //载台操作		
#define 	CHECK_IN			    2   //异物检测

#define 	FULL_IN1			    3   //进出料；


extern unsigned char cmd[300];

extern unsigned long motor1clk;

extern unsigned int dmarx1revlen;
extern unsigned int dmarx2revlen;

extern unsigned char DMARX1BUF[300];
extern unsigned char DMARX2BUF[300];

extern unsigned char DMARX1_BUF[300];
extern unsigned char DMARX2_BUF[300];

extern unsigned char DMARX3_BUF[300];

extern unsigned char modeset;

extern unsigned char globalflagu8;
extern unsigned char gadcflag;

extern unsigned char gadcflaglowio;
extern unsigned int time_m1;
extern unsigned int time_resin;

extern unsigned char risingfill;//填充料；
extern unsigned char risingpump;//抽料；

extern unsigned char adcrisingpump;

extern unsigned int time10S;
extern unsigned char  timetype;
extern uint32_t adcvalue[20];

extern uint32_t iapaddr;


extern void delayms(unsigned int ms);

extern void TIM4_Base_Start_IT(void);
extern void MotorunZ(unsigned int num);

extern void USER_UART1_TX_DMA( const uint8_t *pData, uint16_t Size);

extern void USERMAIN(void) ;
extern char putch(char ch);

extern char putch2(char ch);

extern void PostMessage(unsigned char *p, unsigned int len);
extern void PostMessage2(unsigned char *p, unsigned int len);

extern unsigned char TranslateMessage(unsigned char *p);
extern unsigned char TranslateMessage2(unsigned char *p);

extern void scan_res(unsigned char *sd);
extern void scan_res2(unsigned char *sd);

extern void printst(unsigned char *sd);
extern void printdynamicPulling(unsigned char *sd);
extern void resinprocess(unsigned char *sd);


extern char tx3putch(char ch);
extern unsigned char MOTYUP_SET(unsigned char dir , int num ) ;
extern void Motor_RESET(void );
extern void UART_writeInt(unsigned char  slave, uint8_t address, int32_t value);

extern void ProcessDe(void);

extern void Goto_UPDAT(unsigned char );

extern void mootr1stop(void);

extern void jumptoapp(void);
extern unsigned char adc1continue;

#endif



