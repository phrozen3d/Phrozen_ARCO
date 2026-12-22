


#include"USER.H"
#include "main.h"
#    include "SEGGER_RTT.h"

extern int G_state;

extern ADC_HandleTypeDef hadc1;
extern ADC_HandleTypeDef hadc2;
unsigned int mzcount=0;//压电传感器低计数器；
unsigned char mzfailcount=0;//压电传感器低计数器；

unsigned int mzsigcount[4]={0};//单个压电传感器低计数器；

extern uint32_t adcFilteredValue[4];            //每个通道滤波后的值

extern TIM_HandleTypeDef htim3;
extern TIM_HandleTypeDef htim4;

unsigned char ii1;
unsigned int adcvtemp1[4];
unsigned char indec_1=0;
unsigned char mznosig=0;

void delayms(unsigned int ms)
{
	unsigned char j;
	unsigned int i;
	for(i=0; i<ms; i++)
	{
		for(j=0; j<255; j++);
	}
}







void   swuart_calcCRC(unsigned char* datagram, unsigned char datagramLength)
{
	int i,j;
	unsigned char* crc = datagram + (datagramLength-1); // CRC located in last byte of message
	unsigned char currentByte;
//	*crc = 0;
	for (i=0; i<(datagramLength-1); i++) { // Execute for all bytes of a message
		currentByte = datagram[i]; // Retrieve a byte to be sent from Array
		for (j=0; j<8; j++) {
			if ((*crc >> 7) ^ (currentByte&0x01)) // update CRC based result of XOR operation
			{
				*crc = (*crc << 1) ^ 0x07;
			}
			else
			{
				*crc = (*crc << 1);
			}
			currentByte = currentByte >> 1;
		} // for CRC bit
	} // for message byte
}
/*
05 00 90 00 07 17 03 3B  //调节力度；res 0x10 

05 00 90 00 07 0B 07 8A
05 00 90 00 07 0B 08 54
05 00 90 00 07 0B 09 DD
05 00 90 00 07 0B 0A 93
05 00 90 00 07 0B 0B 1A 
05 00 90 00 07 0B 0C B4 
05 00 90 00 07 0B 0D 3D 

05 00 90 00 07 07 04 3D



05 00 70 62  05 FF 70 C1 0D 00 24 CB  //调节参考电压 等同PWM

05 00 94 00 0F FF FF 7C   --05 00 94 00 01 88 6E 38 
05 00 94 00 0F FF FF 7C     05 00 94 00 00 6A E9 AA 

05 00 6C CA    05 FF 6C 15 00 00 53 AE  斩波器和驱动程序配置




05 FF 00 00 00 00 40 8A

05 00 C0 00 00 00 64 7F //stallGuard2 threshold 100  res 0x40
05 00 C0 00 00 00 FA 17// 250 

05 00 94 00 02 3E E0 F9 //smartEnergy stall velocity 130    ;res 0x14
05 00 94 00 00 92 49 25 //512


05 00 94 00 0F FF FF 7C    05 00 94 00 02 3E E0 F9 //Restart motor: Reset Stall
05 00 94 00 0F FF FF 7C    05 00 94 00 00 92 49 25 //512



发串口命令正转反转不能堵转停
点击发送 14   00 00 02 71就可以
结论是steep与转速匹配； TCOOLTHRS ≥ TSTEP > TPWMTHRS



*/

//unsigned char dir_right[8]=(0x05,0x00,0x80,0x00,0x00,0x00,0x89,0xB7);//正转
 
//unsigned char dir_left[8] =(0x05,0x00,0x80,0x00,0x00,0x00,0x81,0xC7);//反转
//unsigned char readreg[4] =(0x05,0x00,0x00,0x48);// 05 FF 00 00 00 00 89 7A  
//读取通用寄存器后返回的数据

//uart写操作
void UART_MOT_writeInt(unsigned char address, unsigned char * value)
{
	unsigned char i;
	unsigned char  writeData[9];

	writeData[0] = 0x05;                         // Sync byte
	writeData[1] = 0x00;                        // Slave address
	writeData[2] = address | 0x80;      // Register address with write bit set
	writeData[3] = value[0] ;                  // Register Data
	writeData[4] = value[1] ;                  // Register Data
	writeData[5] = value[2];                   // Register Data
	writeData[6] = value[3];                 // Register Data
	writeData[7] = 0;

//	for(i=0; i<8; i++)
//	{
//		putch(writeData[i]);
//		tx3putch(writeData[i]);
//	}

	
	swuart_calcCRC(writeData, 8);	// Cyclic redundancy check

	for(i=0; i<8; i++)
	{
//		putch(writeData[i]);
		tx3putch(writeData[i]);
	}
	
	for(i=0; i<250; i++);
}

#define TMC_WRITE_BIT 0x80
void UART_writeInt(unsigned char  slave, uint8_t address, int32_t value)
{
	uint8_t writeData[8];
	unsigned char i;

	writeData[0] = 0x05;                         // Sync byte
	writeData[1] = slave;                        // Slave address
	writeData[2] = address | TMC_WRITE_BIT;      // Register address with write bit set
	writeData[3] = value >> 24;                  // Register Data
	writeData[4] = value >> 16;                  // Register Data
	writeData[5] = value >> 8;                   // Register Data
	writeData[6] = value & 0xFF;                 // Register Data
	writeData[7] = 0;
	swuart_calcCRC(writeData, 8);    // Cyclic redundancy check

		for(i=0; i<8; i++)
		{
			tx3putch(writeData[i]);
		}

	for(i=0; i<250; i++)
	{
		
	}


}

//uart_read操作
void UART_MOT_readInt(unsigned char address, unsigned char * value)
{
	unsigned char i;
	unsigned char  writeData[9];

	writeData[0] = 0x05;                         // Sync byte
	writeData[1] = address ;      // Register address with write bit set
//	writeData[2] = value[0] & 0xFF;                 // Register Data
	writeData[2] = value[0];                 // Register Data
	writeData[3] = 0;
	swuart_calcCRC(writeData, 4);	// Cyclic redundancy check

	for(i=0; i<4; i++)
	{
		tx3putch(writeData[i]);
//		putch(writeData[i]);
//		put2ch(writeData[i]);
	}
}

//void USER_UART1_TX_DMA( const uint8_t *pData, uint16_t Size)
//{
//	HAL_UART_Transmit_DMA(&huart1,pData,Size);//将收到的数据发送出去
//}

//  	HAL_UART_Transmit(&huart1,"UART1 115200",12,10);
//	HAL_UART_Transmit_DMA(&huart1,"UART1 115200_DMA",16);
//	HAL_UART_Transmit(&huart3,"UART3 115200",12,10);


//char putch(char ch)
//{
//    USART1->DR = (unsigned char)ch; // 要发送的字符赋给串口数据寄存器  
//    while((USART1->SR&0X40)==0); //等待发送完成  
//	HAL_UART_Transmit(&huart1,"UART1 115200",12,10);
//	return ch;
//}
//char put2ch(char ch)
//{
//    USART2->DR = (unsigned char)ch; // 要发送的字符赋给串口数据寄存器  
//    while((USART2->SR&0X40)==0); //等待发送完成  
//	HAL_UART_Transmit(&huart1,"UART1 115200",12,10);
//	return ch;
//}


char tx3putch(char ch)
{
    USART3->DR = (unsigned char)ch; // 要发送的字符赋给串口数据寄存器  
    while((USART3->SR&0X40)==0); //等待发送完成  
	return ch;
}
// NUM: 0 为校正时候的调整 约为最大， 1：清洗时的上下 约170cm
//unsigned char MOTYUP_SET(unsigned char dir , int num ) 
//{
//	unsigned char i;

//		
//		UART_writeInt(0,0x10,0x00010B04);           //IHOLD_IRUN: IHOLD=3, IRUN=10, IHOLDDELAY=7	
//		UART_writeInt(0,0x40,0x00000001);			//设置灵敏度；
//		UART_writeInt(0,0x14,0x00000271);			//匹配转速
//		delayms(40);
//		
//		/*
//			MOTOR_DG   PB3
//			MOTOR_EN   PB4
//			MOTOR_DIR  PB5
//			MOTOR_STEP PB6
//		*/



//		



//		
//	
////		HAL_GPIO_WritePin(GPIOB,MOTLOWEN_Pin,GPIO_PIN_RESET);//Mortor1
//		if(dir)
//		{
//			HAL_GPIO_WritePin(GPIOB,GPIO_PIN_5,GPIO_PIN_RESET);			//DIR	1		
//		}
//		else
//		{
//			HAL_GPIO_WritePin(GPIOB,GPIO_PIN_5,GPIO_PIN_SET);			//DIR	0		
//		}


////		for(i=0; i<0XFFFF; i++)
////		{
////			delayms(10);
////			HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_6);
////			
////		}
////		HAL_GPIO_WritePin(GPIOB,MOTLOWEN_Pin,GPIO_PIN_SET);	


//		
//		motor1clk=(unsigned long)(num*10000);
//	//	motor1clk=num*100;
//		TIM4_Base_Start_IT();

//		


//		return 0;
//	
//}

//void Motor_RESET(void )
//{
///*
//设置每个步进马达的锁定电流与工作电流；
//*/
////	unsigned char i;

////	HAL_GPIO_WritePin(M1EN_GPIO_Port,M1EN_Pin,GPIO_PIN_RESET);//Mortor1
////	HAL_GPIO_WritePin(GPIOA,GPIO_PIN_4,GPIO_PIN_RESET);//Mortor2			
////	HAL_GPIO_WritePin(GPIOB,GPIO_PIN_0,GPIO_PIN_RESET);//Mortor3			
////	HAL_GPIO_WritePin(GPIOB,GPIO_PIN_12,GPIO_PIN_RESET);//Mortor4			
////	HAL_GPIO_WritePin(GPIOD,GPIO_PIN_10,GPIO_PIN_RESET);//Mortor5			
////	HAL_GPIO_WritePin(GPIOE,GPIO_PIN_3,GPIO_PIN_RESET);//Mortor6	

////	MOTORIHOLD_IRUN(i,1,1);
////	UART_MOT_writeInt(0X10,motvalue);
//	
////	
////	正确配置-----
//	UART_writeInt(0,0x00,0x00000040);

//    UART_writeInt(0,0x10,0x00011004);           //IHOLD_IRUN: IHOLD=3, IRUN=10, IHOLDDELAY=7	

//	
////	UART_writeInt(0,0x6C,0x15000053);			// 斩波器和驱动程序配置   24-27: 0101 : 16            0001 -1000: 128, 64, 32, 16, 8, 4, 2, FULLSTEP
//	UART_writeInt(0,0x6C,0x15000053);			// 斩波器和驱动程序配置   
//	
//	UART_writeInt(0,0x70,0xC10D0024);			// PWM重置默认值
//	UART_writeInt(0,0x40,0x00000001);			//设置灵敏度；
//	
//	UART_writeInt(0,0x14,0x00000271);			//匹配转速

//	
//	

//	

//	
//	
////    UART_writeInt(0,0x10,0x00071007);           //IHOLD_IRUN: IHOLD=3, IRUN=10, IHOLDDELAY=7	
////	motvalue[0]=0;
////	motvalue[1]=7;
////	motvalue[2]=0x10;
////	motvalue[3]=0x07;
////	UART_MOT_writeInt(0x10,motvalue);

////    UART_writeInt(0,0x6C,0x12010053);	        //64细分
////    UART_writeInt(0,0x70,0xC10D0024);
////	UART_writeInt(0,0x40,0x00000080);
//	
////	for(i=0; i<6; i++)
////	{

////		switch(i)
////		{

////		case 0:
////			HAL_GPIO_WritePin(M1EN_GPIO_Port,M1EN_Pin,GPIO_PIN_SET);//Mortor1
////			break ;

////		default:
////		break ;
////		}
////	}
//		
////	HAL_GPIO_WritePin(M1EN_GPIO_Port,M1EN_Pin,GPIO_PIN_SET);//Mortor1
////	HAL_GPIO_WritePin(GPIOA,GPIO_PIN_4,GPIO_PIN_SET);//Mortor2			
////	HAL_GPIO_WritePin(GPIOB,GPIO_PIN_0,GPIO_PIN_SET);//Mortor3			
////	HAL_GPIO_WritePin(GPIOB,GPIO_PIN_12,GPIO_PIN_SET);//Mortor4			
////	HAL_GPIO_WritePin(GPIOD,GPIO_PIN_10,GPIO_PIN_SET);//Mortor5			
////	HAL_GPIO_WritePin(GPIOE,GPIO_PIN_3,GPIO_PIN_SET);//Mortor6	
//	
//		
//}




//void resinprocess(unsigned char *sd)
//{
//	if(*sd==0X30)//舵机下压到料盘
//	{

//		{//
//			unsigned int i,j;
//			HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//			delayms(10);
//			
//			for(j=0; j<50; j++)
//			{
//				HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_SET); 
//				for(i=0; i<15; i++)
//				{
//					delayms(1);
//				}
//				HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//				for(i=0; i<15; i++)
//				{
//					delayms(10);
//				}
//			}
//		}

//		cmd[0] = 'P';	// 
//		PostMessage(cmd,3);
//	}
//	else if(*sd==0X29)//舵机抬起
//	{

//		{//

//			unsigned int i,j;
//			HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//			delayms(10);
//			
//			for(j=0; j<50; j++)
//			{
//				HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_SET); 
//				for(i=0; i<29; i++)
//				{
//					delayms(1);
//				}
//				HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//				for(i=0; i<29; i++)
//				{
//					delayms(10);
//				}
//			}
//		}
//		cmd[0] = 'P';	// 
//		cmd[3] = '0';	// 
//		PostMessage(cmd,4);
//		PostMessage2(cmd,4);
//	}
//	else if(*sd==0X31)//强制进料；
//	{
//		{//
//		
//					unsigned int i,j;
//					HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//					delayms(10);
//					
//					for(j=0; j<50; j++)
//					{
//						HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_SET); 
//						for(i=0; i<15; i++)
//						{
//							delayms(1);
//						}
//						HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//						for(i=0; i<15; i++)
//						{
//							delayms(10);
//						}
//					}
//				}

//	
//		MOTYUP_SET(01,10);
//		timetype=RESIN_INTIME;

////		modeset=FULL_IN1;
//		cmd[0] = 'P';	// 
//		cmd[3] = '0';	// 
//		PostMessage(cmd,4);
//		PostMessage2(cmd,4);

//	}
//	else if((*sd==0X32)||(*sd==0X39))//退料由满到不满
//	{
//		{//

//			unsigned int i,j;
//			HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//			delayms(10);
//			
//			for(j=0; j<50; j++)
//			{
//				HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_SET); 
//				for(i=0; i<15; i++)
//				{
//					delayms(1);
//				}
//				HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//				for(i=0; i<15; i++)
//				{
//					delayms(10);
//				}
//			}
//		}
//		MOTYUP_SET(00,10);
//		timetype=RESIN_OUTTIME;
//		

////		modeset=FULL_IN1;
//		cmd[0] = 'P';	// 
//		cmd[3] = '0';	// 
//		PostMessage(cmd,4);
//		PostMessage2(cmd,4);

//	}
//	else if(*sd==0X40)//停止电机；
//	{

//		timetype=0;
//		modeset=0;
//		motor1clk=0;
//		cmd[0] = 'P';	// 
//		cmd[3] = '0';	// 
//		PostMessage(cmd,4);
//		PostMessage2(cmd,4);

//	}
//		else if(*sd==0X38)//自动退料到空
//		{
//	
//	//		modeset=FULL_IN1;
//			cmd[0] = 'P';	// 
//			cmd[3] = '0';	// 
//			PostMessage(cmd,4);
//			PostMessage2(cmd,4);
//	
//		}

//	

//	else
//	{
//		cmd[2] = UNDEFINE_CMD_PARAM;	// 0x00 		//
//		cmd[0] = 'N';
//		PostMessage2(cmd,3);
//		
//	}
//}

//unsigned char adc1continue=0;

//#define adccontnuecount 300
//void printst(unsigned char *sd)
//{
//	unsigned int count=0;
//	if(*sd==0X30)
//	{
//		adc1continue=1;
//		mzcount=0;
//		HAL_ADC_Start(&hadc1);
//		while(1)
//		{
//			if(gadcflaglowio==GADCOK)
//			{
//				gadcflaglowio=0;
//				indec_1=0;
//				for(ii1=0; ii1<3; ii1++)
//				{
//					adcvtemp1[ii1]=(unsigned int )adcvalue[ii1]&0XFFF;
//			
//				}
//				HAL_ADC_Start(&hadc1);
//				for(ii1=0; ii1<3; ii1++)
//				{
//					if(adcvtemp1[ii1]<0x430||adcvtemp1[ii1]>0xA00)
//					{
//						mzcount++;
//					}
//				}
//				if(mzcount>1)
//				{
//					break;
//				}
//						
//				if(count++>0X7FFF)
//				{
//						break;
//				}
//				
//			}
//			
//		}
//		
//		cmd[0] = 'P';	// 
//		cmd[3] = '1';	// 
//		if(mzcount>1)
//		{
//			mzfailcount=0;
//		}
//		else
//		{
//			if(mzfailcount++>20)
//			{
//				mzfailcount=0;
//				cmd[3] = '0';	// 
//			}
//		}

//		
//		adc1continue=0;
//		PostMessage(cmd,4);
//		cmd[4]=mzfailcount;
//		
//		cmd[5]=(unsigned char)(count>>8);
//		cmd[6]=(unsigned char)(count&0XFF);

//		
//		PostMessage2(cmd,7);
//	}
//	
//	else
//	{
//		cmd[2] = UNDEFINE_CMD_PARAM;	// 0x00 		//
//		cmd[0] = 'N';
//		PostMessage(cmd,3);
//		
//		PostMessage2(cmd,3);
//		
//	}
//}


//void printdynamicPulling(unsigned char *sd)
//{
//	
//	unsigned char count=0;
//	if(*sd==0X30)
//	{
//		cmd[0] = 'P';	// 
//		cmd[3] = '0';	// 
//		PostMessage(cmd,4);
//		PostMessage2(cmd,4);
//	}
//	else if(*sd==0X31)
//	{
//		HAL_ADC_Start(&hadc1);
//		
//		while(1)
//		{
//			if(gadcflaglowio==GADCOK)
//			{
//				
//				count++;
//				gadcflaglowio=0;
//				indec_1=0;
//				for(ii1=0; ii1<3; ii1++)
//				{
//					adcvtemp1[ii1]=(unsigned int )adcvalue[ii1]&0XFFF;
//			
//				}
//				HAL_ADC_Start(&hadc1);
//				for(ii1=0; ii1<3; ii1++)
//				{
//					if(adcvtemp1[ii1]<330||adcvtemp1[ii1]>0xE00)
//					{
//						indec_1=1;
//						mznosig=0;
//						mzcount++;
//					}
//					if(indec_1==0)
//					{
//						if(mznosig++>80)
//						{
//							mzcount=0;		
//							mznosig=0;
//						}
//					}
//				}
//				if(count>35)
//				{
//					break;
//				}
//			}
//		}
//		gadcflaglowio=0;
//		if(mzcount>1)
//		{
//			cmd[3] = '1';	// 
//		}
//		else
//		{
//			cmd[3] = '0';	// 
//		}
//		cmd[2] = cmd[1];	// 
//			cmd[1] = cmd[0];	// 
//			cmd[0] = 'P';	// 
//			PostMessage(cmd,4);
//	}
//	else
//	{
//		cmd[2] = UNDEFINE_CMD_PARAM;	// 0x00 		//
//		cmd[1] = cmd[0];
//		cmd[0] = 'N';
//		PostMessage2(cmd,3);
//		
//	}
//}


//unsigned char motorrisingpump;


//void scan_res(unsigned char *sd)
//{
//	
//	if(*sd==1)
//	{
//		sd++;
//		switch(*sd)
//		{

//		case 0:
//			sd++;
//			if(*sd==0)
//			{
//				
//				HAL_GPIO_WritePin(opepower_GPIO_Port,opepower_Pin,GPIO_PIN_RESET);	
//			}
//			else
//			{
//				HAL_GPIO_WritePin(opepower_GPIO_Port,opepower_Pin,GPIO_PIN_SET);	
//			}
//			break ;

//		case 1:
//			sd++;
//			if(*sd==0)
//			{//料瓶空有效为低电平；

////				HAL_GPIO_WritePin(MateBotEmpty_GPIO_Port,MateBotEmpty_Pin,GPIO_PIN_RESET);	
//				HAL_GPIO_WritePin(MateBotFull_GPIO_Port,MateBotFull_Pin,GPIO_PIN_SET);	
//				
//			}
//			else if(*sd==1)
//			{//料瓶满有效为低电平；

////				HAL_GPIO_WritePin(MateBotEmpty_GPIO_Port,MateBotEmpty_Pin,GPIO_PIN_SET );	
//				HAL_GPIO_WritePin(MateBotFull_GPIO_Port,MateBotFull_Pin,GPIO_PIN_RESET);	
//				
//			}
//			
//			else if(*sd==2)
//			{//是否链接
//				
//				HAL_GPIO_WritePin(MateBotFull_GPIO_Port,MateBotFull_Pin,GPIO_PIN_SET );	
////				HAL_GPIO_WritePin(MateBotEmpty_GPIO_Port,MateBotEmpty_Pin,GPIO_PIN_SET);	
//			}
//			else if(*sd==3)
//			{//读出传感器AD值
////				adcvalue
//	
//			}
//			break ;
//		
//		case 2:


//		/*
//		
//			MOTOR_DG   PB3
//			MOTOR_EN   PB4
//			MOTOR_DIR  PB5
//			MOTOR_STEP PB6
//		*/
//		
//				sd++;
//				if(*sd==0)
//				{//

////					unsigned int i;
//					HAL_GPIO_WritePin(GPIOB,GPIO_PIN_4,GPIO_PIN_RESET);	
//					HAL_GPIO_WritePin(GPIOB,GPIO_PIN_5,GPIO_PIN_SET);	
////					motorrisingpump=1;
//					
//					HAL_TIM_Base_Start_IT(&htim4);//

////					for(i=0; i<0XFFFF; i++)
////					{
////						HAL_GPIO_WritePin(GPIOB,GPIO_PIN_6,GPIO_PIN_RESET); 
////						delayms(10);
//						
////						HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_6);
////						HAL_GPIO_WritePin(GPIOB,GPIO_PIN_6,GPIO_PIN_SET);	
////						delayms(30);
//						
////					}
//					
////					HAL_GPIO_WritePin(GPIOB,GPIO_PIN_4,GPIO_PIN_SET);	

//					
//				}
//				else if(*sd==1)
//				{
//			
//					MOTYUP_SET(*sd++,*sd++);
//				}
//				
//				else if(*sd==2)
//				{
//					
//				}
//				break ;

//		case 3:
//			sd++;
//			break ;		
//		
//		case 0X30:
//			sd++;
//			break ;	



//			
//		default:
//		break ;
//		}
//		
//		cmd[3] = 'Y';	// 
//		PostMessage(cmd,4);
//	}	
//	else
//	{
//		if(*sd==0X30)//移动载台到限位传感器位置
//		{
//			cmd[3] = 'Y';	// 
//			PostMessage2(cmd,4);
//		}
//		
//		else if(*sd==0X31)//手动调平移动载台固定的步数
//		{


//			cmd[3] = 'Y';	// 
//			PostMessage2(cmd,4);
//		}
//		else if(*sd==0X32)//手动调平移动载台固定的步数
//		{
////			if(modeset)
////			{
////				cmd[3] = 'Y';	// 
////				cmd[4] = '1';	// 
////				PostMessage(cmd,5);
////				
////			}
////			else
//			{
//				cmd[3] = 'Y';	// 
//				cmd[4] = '0';	// 
//				PostMessage(cmd,5);
//				
//				modeset=MOTZDOWN;
//				mzcount=0;
//				HAL_ADC_Start(&hadc1);
//			}

//			return ;


//			
//		}
//		else if(*sd==0X33)//第一层打印；
//		{
//			cmd[3] = 'Y';	// 
//			PostMessage2(cmd,4);
//			HAL_ADC_Start(&hadc1);
//			modeset=CHECK_IN;

//#if 0

//			{
//				
//			while(1)
//			{
//				{
//					if(gadcflaglowio==GADCOK)
//					{
//						gadcflaglowio=0;
//						indec_1=0;
//						for(ii1=0; ii1<3; ii1++)
//						{
//							adcvtemp1=(unsigned int )adcvalue[ii1]&0XFFF;
////							if(adcvtemp1<330||adcvtemp1>0xE00)
//							if(adcvtemp1>0xF00)
//							{
//								indec_1=1;
//								mznosig=0;
//								mzcount++;
//							}
//						}
//						if(indec_1==0)
//						{
//							
////							if(mznosig++>60)
//							if(mznosig++>60)
//							{
//								mzcount=0;		
//								mznosig=0;
//							}
//							
//						}
//						HAL_ADC_Start(&hadc1);
//					}
//					
//					if(mzcount>200)
//					{
////						HAL_GPIO_WritePin(GPIOB,GPIO_PIN_13,GPIO_PIN_RESET);
////						delayms(8000);
////						HAL_GPIO_WritePin(GPIOB,GPIO_PIN_13,GPIO_PIN_SET);
////						mzcount=0;
//						break;
//				////		modeset=0;
//					}
//					if((globalflagu8==GDLEEOT))
//					{
//						globalflagu8=0;
//						modeset=0;
//						break;
//					}
//				}
//			}
//			}
//#endif /* 0 */
//				
//		}



//		else
//		{
//			cmd[2] = UNDEFINE_CMD_PARAM;	// 0x00 		//
//			cmd[1] = cmd[0];
//			cmd[0] = 'N';
//			PostMessage2(cmd,3);
//			
//		}


//	
//	}
//}



//void scan_res2(unsigned char *sd)
//{
//	unsigned int i;
////	unsigned int value;

//	 if(*sd==1)
//	{
//		sd++;
//		switch(*sd)
//		{

//		case 0:
//			{
//						ADC_ChannelConfTypeDef sConfig;
//						unsigned  long adc=0;
//						sd++;
//						
//						sConfig.SamplingTime = ADC_SAMPLETIME_13CYCLES_5;
//						sConfig.Channel = ADC_CHANNEL_1;
//						sConfig.Rank = ADC_REGULAR_RANK_1;
//						// 选择采样通道
//						HAL_ADC_ConfigChannel(&hadc2, &sConfig);
//			
//						if(*sd==0)
//						{//拉低公共端；
//						
////							HAL_GPIO_WritePin(C_MaterPlate_GPIO_Port,C_MaterPlate_Pin,GPIO_PIN_SET);	
//						}
//						else if(*sd==1)
//						{//公共端高电平
////							HAL_GPIO_WritePin(C_MaterPlate_GPIO_Port,C_MaterPlate_Pin,GPIO_PIN_RESET);	
//						}
//						
//						else if(*sd==2)
//						{//先低后高；
//////							HAL_GPIO_WritePin(C_MaterPlate_GPIO_Port,C_MaterPlate_Pin,GPIO_PIN_SET);	
//							delayms(100);
//////							HAL_GPIO_WritePin(C_MaterPlate_GPIO_Port,C_MaterPlate_Pin,GPIO_PIN_RESET);	
//						}
//						else if(*sd==3)
//						{//读出传感器AD值
//				
//						}
//			
//						HAL_ADC_Start(&hadc2);
//						// 等待转换完成
//						HAL_ADC_PollForConversion(&hadc2, HAL_MAX_DELAY);
//			
//						// 读取转换结果
//						adc = HAL_ADC_GetValue(&hadc2);
//						HAL_ADC_Stop(&hadc2);
//			
//			
//						cmd[3] = 'Y';	// 
//						cmd[4] = adc&0XFF;	// 
//						adc>>=8;
//						cmd[5] = adc&0XFF;	// 
//						adc>>=8;
//						cmd[6] = adc&0XFF;	// 
//						adc>>=8;
//						cmd[7] = adc&0XFF;	// 
//						PostMessage2(cmd,8);
//			}
//			break ;


//		case 1:
//		{
//			
//			ADC_ChannelConfTypeDef sConfig;
//			unsigned  long adc;
//			sd++;
//			
//			sConfig.SamplingTime = ADC_SAMPLETIME_13CYCLES_5;
//			sConfig.Channel = ADC_CHANNEL_7;
//			sConfig.Rank = ADC_REGULAR_RANK_1;
//			// 选择采样通道
//			HAL_ADC_ConfigChannel(&hadc2, &sConfig);

//			if(*sd==0)
//			{//料瓶空有效为低电平；

////				HAL_GPIO_WritePin(C_MaterPlate_GPIO_Port,GPIO_PIN_14,GPIO_PIN_RESET);	
////				HAL_GPIO_WritePin(C_MaterPlate_GPIO_Port,GPIO_PIN_15,GPIO_PIN_SET);	
//			
//			}
//			else if(*sd==1)
//			{//料瓶满有效为低电平；

////				HAL_GPIO_WritePin(C_MaterPlate_GPIO_Port,GPIO_PIN_14,GPIO_PIN_SET); 
////				HAL_GPIO_WritePin(C_MaterPlate_GPIO_Port,GPIO_PIN_15,GPIO_PIN_RESET); 
//			}
//			
//			else if(*sd==2)
//			{//是否链接

////				HAL_GPIO_WritePin(C_MaterPlate_GPIO_Port,GPIO_PIN_14,GPIO_PIN_RESET); 
////				HAL_GPIO_WritePin(C_MaterPlate_GPIO_Port,GPIO_PIN_15,GPIO_PIN_RESET); 
//			}
//			else if(*sd==3)
//			{//读出传感器AD值
////				adcvalue
//	
//			}

//			HAL_ADC_Start(&hadc2);
//			// 等待转换完成
//			HAL_ADC_PollForConversion(&hadc2, HAL_MAX_DELAY);

//			// 读取转换结果
//			adc = HAL_ADC_GetValue(&hadc2);
//			HAL_ADC_Stop(&hadc2);



//			cmd[3] = 'Y';	// 
//			cmd[4] = adc&0XFF;	// 
//			adc>>=8;
//			cmd[5] = adc&0XFF;	// 
//			adc>>=8;
//			cmd[6] = adc&0XFF;	// 
//			adc>>=8;
//			cmd[7] = adc&0XFF;	// 
//			PostMessage2(cmd,8);
//			}
//			break ;
//		
//		case 2:


//		/*
//		
//			MOTOR_DG   PB3
//			MOTOR_EN   PB9
//			MOTOR_DIR  PB5
//			MOTOR_STEP PB6
//		*/
//		
//				sd++;
//				if(*sd==0)
//				{//

//					unsigned int i;
////					HAL_GPIO_WritePin(GPIOB,MOTLOWEN_Pin,GPIO_PIN_RESET);	
//					
//					sd++;
//					if(*sd==0)
//					{
//						HAL_GPIO_WritePin(GPIOB,GPIO_PIN_5,GPIO_PIN_SET);	
//						cmd[0] = 'P';	// 
//						cmd[3] = '0';	// 
//						PostMessage2(cmd,4);
//					}
//					else if(*sd==1)
//					{
//						HAL_GPIO_WritePin(GPIOB,GPIO_PIN_5,GPIO_PIN_RESET);	
//						
//						cmd[0] = 'P';	// 
//						cmd[3] = '0';	// 
//						PostMessage2(cmd,4);
//					}
//					else if(*sd==2)//
//					{
//						HAL_GPIO_WritePin(GPIOB,GPIO_PIN_5,GPIO_PIN_RESET);	
//						cmd[0] = 'P';	// 
//						cmd[3] = '0';	// 
//						PostMessage2(cmd,4);
//						break;
//					}
//					else if(*sd==3)//
//					{
//						HAL_GPIO_WritePin(GPIOB,GPIO_PIN_5,GPIO_PIN_RESET);	
//						cmd[0] = 'P';	// 
//						cmd[3] = '0';	// 
//						PostMessage2(cmd,4);
//						break;
//					}
//					
//					sd++;

//					for(i=0; i<0XFFFF; i++)
//					{
//					//	delayms(*sd);
//						HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_6);
//						
//					}
////					HAL_GPIO_WritePin(GPIOB,MOTLOWEN_Pin,GPIO_PIN_SET);	

//					
//				}
//				else if(*sd==1)
//				{
//					*sd++;
//					MOTYUP_SET(*sd++,*sd++);
//					cmd[0] = 'P';	// 
//					cmd[3] = '0';	// 
//					PostMessage2(cmd,4);
//				}
//				
//				else if(*sd==2)
//				{
//					mootr1stop();
//				}
//				
//				break ;

//		case 3://舵机控制；
//		



///*================================================================
////【创 建 者】Administrator
////【创建日期】2023年10月26日(星期四) 11:51:00
////【功    能】舵机控制一般需要20ms左右的时基脉冲，
//              高电平部分一般为0.5ms-2.5ms范围内的角度控制脉冲部分。
//              总间隔为2ms。（此数据是0-180°的舵机）

//0.5ms	0°
//1ms	45°
//1.5ms	90°
//2ms	135 °
//2.5ms	180°

//              
////【备       注】
////【输入 参数】
////【返    回 值】
//// ※修    改人※
//// ※修改时间※
//// ※修改说明※
////===============================================================*/

//		
//		
//			sd++;
//				if(*sd==0)
//				{//
//				
//					unsigned int i,j;
//					HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//					delayms(10);
//					sd++;
//					for(j=0; j<50; j++)
//					{
//						HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_SET); 
//						for(i=0; i<*sd; i++)
//						{
//							delayms(1);
//						}
//						HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//						for(i=0; i<*sd; i++)
//						{
//							delayms(10);
//						}
//					}
//				}
//				else if(*sd==1)
//				{
//					unsigned int i,j;
//					HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//					delayms(10);
//					sd++;
//					for(j=0; j<50; j++)
//					{
//						HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_SET); 
//						for(i=0; i<*sd; i++)
//						{
//							delayms(1);
//						}
//						HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//						
//						sd++;
//						for(i=0; i<*sd; i++)
//						{
//							delayms(10);
//						}
//					}
//				}
//				
//				else if(*sd==2)
//				{
//					
//				}
//				cmd[3] = 'Y';	// 
//				PostMessage2(cmd,4);
//				break ;


//		case 0x05:

//		{
//		
//				if(!((modeset==MOTZDOWN)||(modeset==CHECK_IN)))
//				{
//					HAL_ADC_Start(&hadc1);
//					for(i=0; i<0XFFFFF; i++)
//					{
//						if(gadcflag==GADCOK)
//						{
//							gadcflag=0;
//							break;					
//						}
//					}
//				}

//				for(i=0; i<4; i++)
//				{
//					cmd[4+i]=(unsigned char )(unsigned int) ((adcvalue[i]&0XFFF)>>4);	
//				}
////				cmd[4+i++]=0XFF;
////				cmd[4+i++]=adcrisingpump;
////				cmd[4+i++]=risingfill;
//				cmd[0] = 'P';	// 
//				PostMessage2(cmd,4+i);
//			}

//			break;

//			case 0X06:
//				sd++;
//	 if(*sd==0X36)//强制进料；
//	{
//		{//

//			unsigned int i,j;
//			HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//			delayms(10);
//			
//			for(j=0; j<50; j++)
//			{
//				HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_SET); 
//				for(i=0; i<15; i++)
//				{
//					delayms(1);
//				}
//				HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//				for(i=0; i<15; i++)
//				{
//					delayms(10);
//				}
//			}
//		}
//		timetype=RESIN_INTIME;
//		MOTYUP_SET(01,1);

////		modeset=FULL_IN1;
//		cmd[0] = 'P';	// 
//		cmd[3] = '0';	// 
//		PostMessage(cmd,4);
//		PostMessage2(cmd,4);

//	}
//	else if(*sd==0X37)//退料由满到不满
//	{
//		{//

//			unsigned int i,j;
//			HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//			delayms(10);
//			
//			for(j=0; j<50; j++)
//			{
//				HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_SET); 
//				for(i=0; i<15; i++)
//				{
//					delayms(1);
//				}
//				HAL_GPIO_WritePin(GPIOB,MG90SMOT_Pin,GPIO_PIN_RESET);
//				for(i=0; i<15; i++)
//				{
//					delayms(10);
//				}
//			}
//		}
//		timetype=RESIN_OUTTIME;
//		
//		MOTYUP_SET(00,1);

////		modeset=FULL_IN1;
//		cmd[0] = 'P';	// 
//		cmd[3] = '0';	// 
//		PostMessage(cmd,4);
//		PostMessage2(cmd,4);

//	}
//				break ;

//			
//		default:
//			
//			cmd[2] = UNDEFINE_CMD_PARAM;	// 0x00 		//
//			cmd[1] = cmd[0];
//			cmd[0] = 'N';
//			PostMessage2(cmd,3);

//		break ;
//		}
//	}	




//	 
//		else if(*sd==0X30)//移动载台到限位传感器位置
//		{

//			cmd[3] = 'Y';	// 
//			PostMessage2(cmd,4);
//		}
//		
//		else if(*sd==0X31)//手动调平移动载台固定的步数
//		{
////			HAL_GPIO_WritePin(GPIOB,GPIO_PIN_13,GPIO_PIN_RESET);
////			delayms(8000);
////			HAL_GPIO_WritePin(GPIOB,GPIO_PIN_13,GPIO_PIN_SET);
////			mzcount=0;


//			cmd[3] = 'Y';	// 
//			PostMessage2(cmd,4);
//		}
//		else if(*sd==0X32)//手动调平移动载台固定的步数
//		{
//			cmd[3] = 'Y';	// 
//			cmd[4] = '0';	// 
//			PostMessage2(cmd,5);
//			
//			HAL_ADC_Start(&hadc1);
//			modeset=MOTZDOWN;
//			mzcount=0;

//			
//		}

//		else
//		{
//			cmd[2] = UNDEFINE_CMD_PARAM;	// 0x00 		//
//			cmd[1] = cmd[0];
//			cmd[0] = 'N';
//			PostMessage2(cmd,3);
//		}

//}

void showLowpause(void)
{
	mzcount=0;
	mzcount=0;
	mzsigcount[0]=0;
	mzsigcount[1]=0;
	mzsigcount[2]=0;
	mzsigcount[3]=0;
	modeset=0;
	delayms(1000);
	HAL_GPIO_WritePin(GPIOB,GPIO_PIN_9,GPIO_PIN_SET);
}








unsigned char u8adcvtemp1[4];
unsigned char u8adc;
//#define ADC_DECVALUE  0x630
//#define ADC_DECVALUE  0x300 较稳定
#define ADC_DECVALUE  0x100 //0x100
#define ADC_DECVALUE02  0x100  //0x100
#define ADC_DECVALUE2  0x130
unsigned int ticdown =0;
unsigned int countticdown =0;

//取测试值用的
//unsigned int Lo_i =0 ; 
//unsigned	int Lo_j =0;
extern uint16_t G_sensor_data_ADC_DECVALUE[4];

void ProcessDe(void)
{
	
	if(HAL_GPIO_ReadPin(GPIOB,GPIO_PIN_14)==GPIO_PIN_RESET)
	{
		HAL_GPIO_WritePin(GPIOC,C_LED_Pin,GPIO_PIN_RESET);
	}
	else
	{
		countticdown=0;
		HAL_GPIO_WritePin(GPIOC,C_LED_Pin,GPIO_PIN_SET);
	}

	while(HAL_GPIO_ReadPin(GPIOB,GPIO_PIN_14)==GPIO_PIN_RESET )//&& G_state == 1
	{
//		if(ticdown==0)
//		{
//			ticdown=100;
//		}
//		if(ticdown<0xA8CB || ticdown>0xCFFF)  //
//		{
//			ticdown=0xA8CB;
//		}
		//ticdown=0xA8CB;
		  ticdown=0x26665;
		
		
//	 if(countticdown > 0x26665)
//	{
//		HAL_GPIO_WritePin(GPIOC,C_LED_Pin,GPIO_PIN_RESET);
//	}
//	if(countticdown < 0x26665)//   0x1FFFF * 4  1
//	{
//		HAL_GPIO_WritePin(GPIOC,C_LED_Pin,GPIO_PIN_SET);
//	}
//	
//	countticdown++;
//	if(countticdown > 0x26665 * 2)
//	{
//		countticdown=0;
//	}

		if(countticdown++>(ticdown))
		{
			gadcflaglowio=0;
			HAL_ADC_Start(&hadc1);
			unsigned char ist=0;
			unsigned char i;
			while(HAL_GPIO_ReadPin(GPIOB,GPIO_PIN_14)==GPIO_PIN_RESET)
			{
				countticdown++;
				if(gadcflaglowio==GADCOK)
				{
					
					gadcflaglowio=0;
					for(i=0; i<4; i++)
					{
						 
															//SEGGER_RTT_printf(0, "aaaaaaaaaaaaa&xfff=%d : %u %x ;\r\n", i,(adcFilteredValue[i]&0xfff), (adcFilteredValue[i]&0xfff));

						    if((adcFilteredValue[i]&0xfff)<(G_sensor_data_ADC_DECVALUE[i])  || (adcFilteredValue[i]&0xfff)>(0xFFF - (G_sensor_data_ADC_DECVALUE[i])) )
								{
									SEGGER_RTT_printf(0, "adcFilteredValueadcFilteredValueadcFilteredValue&xfff=%d : %u %x ;\r\n", i,(adcFilteredValue[i]&0xfff), (adcFilteredValue[i]&0xfff));
									ist++;
								}
						
						
						
						
//						//if((adcvalue[i]&0xfff)<(ADC_DECVALUE))
//						if(i == 0)
//						{
//								if((adcFilteredValue[i]&0xfff)<(0x32))
//								//if((adcvalue[i]&0xfff)<(ADC_DECVALUE))
//								{
//									SEGGER_RTT_printf(0, "adcFilteredValue&xfff=%d : %u %x ;\r\n", i,(adcFilteredValue[i]&0xfff), (adcFilteredValue[i]&0xfff));
//									//SEGGER_RTT_printf(0, "adcFilteredValue&xfff=%d : %u %x ;\r\n", i,(adcvalue[i]&0xfff), (adcvalue[i]&0xfff));
//									ist++;
//								}
//						}else if(i == 1)
//						{
//								if((adcFilteredValue[i]&0xfff)<(0x32))
//								//if((adcvalue[i]&0xfff)<(ADC_DECVALUE))
//								{
//									SEGGER_RTT_printf(0, "adcFilteredValue&xfff=%d : %u %x ;\r\n", i,(adcFilteredValue[i]&0xfff), (adcFilteredValue[i]&0xfff));
//									//SEGGER_RTT_printf(0, "adcFilteredValue&xfff=%d : %u %x ;\r\n", i,(adcvalue[i]&0xfff), (adcvalue[i]&0xfff));
//									ist++;
//								}
//						}else if(i == 2)
//						{
//								if((adcFilteredValue[i]&0xfff)<(0x32))
//								//if((adcvalue[i]&0xfff)<(ADC_DECVALUE))
//								{
//									SEGGER_RTT_printf(0, "adcFilteredValue&xfff=%d : %u %x ;\r\n", i,(adcFilteredValue[i]&0xfff), (adcFilteredValue[i]&0xfff));
//									//SEGGER_RTT_printf(0, "adcFilteredValue&xfff=%d : %u %x ;\r\n", i,(adcvalue[i]&0xfff), (adcvalue[i]&0xfff));
//									ist++;
//								}
//						}else {
//								if((adcFilteredValue[i]&0xfff)<(0x32))
//								//if((adcvalue[i]&0xfff)<(ADC_DECVALUE))
//								{
//									SEGGER_RTT_printf(0, "adcFilteredValue&xfff=%d : %u %x ;\r\n", i,(adcFilteredValue[i]&0xfff), (adcFilteredValue[i]&0xfff));
//									//SEGGER_RTT_printf(0, "adcFilteredValue&xfff=%d : %u %x ;\r\n", i,(adcvalue[i]&0xfff), (adcvalue[i]&0xfff));
//									ist++;
//								}
//						}
									
										

						


					}
					if(ist>0)//检测输出
					{
						HAL_GPIO_WritePin(GPIOB,GPIO_PIN_9,GPIO_PIN_RESET);
						showLowpause();
						ticdown=countticdown;
						ticdown=ticdown-(ticdown/2);

						countticdown=0;
						gadcflaglowio=0;
						return ;
						
					}
					HAL_ADC_Start(&hadc1);
				}
				
			}
		
		}

	}

	
	HAL_ADC_Start(&hadc1);
	if(gadcflaglowio==GADCOK)
	{
		unsigned char i=0;
		if((adcvalue[0]&0xfff)<(ADC_DECVALUE2))
		{
			i++;
			gadcflaglowio=0;
		}
		else if((adcvalue[1]&0xfff)<(ADC_DECVALUE2))
		{
			i++;
			gadcflaglowio=0;
		}
		else if((adcvalue[2]&0xfff)<(ADC_DECVALUE2))
		{
			
			i++;
			gadcflaglowio=0;
		}
		else if((adcvalue[3]&0xfff)<(ADC_DECVALUE2))
		{
			i++;

		}
//		if(i>2)
//		{
//			HAL_GPIO_WritePin(GPIOB,GPIO_PIN_9,GPIO_PIN_RESET);
//			showLowpause();
//			gadcflaglowio=0;
//		}
		gadcflaglowio=0;
		HAL_ADC_Start(&hadc1);
	}

	
	
	
	
}


int G_data=0;

void ProcessDe_test(void)
{

    char test_cmd[10];
	  uint32_t test_data;


		
			gadcflaglowio=0;
			HAL_ADC_Start(&hadc1);
			unsigned char ist=0;
			unsigned char i;
				countticdown++;
	      G_data--;
				if(gadcflaglowio==GADCOK && G_data < 0)
				{
					
					gadcflaglowio=0;
//					for(i=0; i<4; i++)
//					{		     
						i=G_sensor_test.test_sensor - 1;

						test_data=(adcFilteredValue[i]&0xfff);
						SEGGER_RTT_printf(0, "%d %u\r\n", i,  (adcFilteredValue[i]&0xfff));
			
						if(test_data < G_sensor_test.test_adcdata)
						{
							SEGGER_RTT_printf(0, "adcFilteredValue&xfff=%d : %u %x ;\r\n", i,test_data, test_data);	
							
							cmd[0] = 0x99;
							cmd[1] = 0x88;
							cmd[2] = 0x88;
							cmd[3] = 0x88;
							PostMessage2(cmd,4);
							G_data = 0xFFF;
							//SEGGER_RTT_printf(0, "test_data=%d : %u %x ;\r\n", i,test_data, test_data);
							
//						}
						
					   }
					HAL_ADC_Start(&hadc1);
				}
				



}









#if defined(__CC_ARM)
__asm void INTX_DISABLE(void)
{
	CPSID   I
	BX      LR	  
}
#else
void INTX_DISABLE(void)
{
	__disable_irq();
}
#endif



///*
//*********************************************************************************************************
//*	函 数 名: JumpToBootloader
//*	功能说明: 跳转到系统BootLoader
//*	形    参: 无
//*	返 回 值: 无
//*********************************************************************************************************
//*/
//void JumpToBootloader(void)
//{
//	uint32_t i = 0;
//	void (*SysMemBootJump)(void);		 /* 声明一个函数指针 */
//	__IO uint32_t BootAddr = 0x1FFFF000; // STM32F1系列内置bootloader地址

//	/* 关闭全局中断 */
//	__set_PRIMASK(1);

//	/* 关闭滴答定时器，复位到默认值 */
//	SysTick->CTRL = 0;
//	SysTick->LOAD = 0;
//	SysTick->VAL = 0;

//	/* 设置所有时钟到默认状态，使用HSI时钟 */
//	HAL_RCC_DeInit();

//	/* 关闭所有中断，清除所有中断挂起标志 */
//	for (i = 0; i < 8; i++)
//	{
//		NVIC->ICER[i] = 0xFFFFFFFF;
//		NVIC->ICPR[i] = 0xFFFFFFFF;
//	}

//	/* 使能全局中断 */
//	__set_PRIMASK(0);

//	/* 跳转到系统BootLoader，首地址是MSP，地址+4是复位中断服务程序地址 */
//	SysMemBootJump = (void (*)(void))(*((uint32_t *)(BootAddr + 4)));

//	/* 设置主堆栈指针 */
//	__set_MSP(*(uint32_t *)BootAddr);

//	/* 在RTOS工程，这条语句很重要，设置为特权级模式，使用MSP指针 */
//	__set_CONTROL(0);

//	/* 跳转到系统BootLoader */
//	SysMemBootJump();

//	/* 跳转成功的话，不会执行到这里，用户可以在这里添加代码 */
//	while (1)
//	{
//	}
//}

//void JumpToBootloader2(void)
//{
//	uint32_t i = 0;
//	void (*SysMemBootJump)(void);		 /* 声明一个函数指针 */
//	__IO uint32_t BootAddr = 0x8000000; // STM32F1系列地址

//	
//	
//	/* 关闭全局中断 */
//	__set_PRIMASK(1);
//#if 0
//	/* 关闭滴答定时器，复位到默认值 */
//	SysTick->CTRL = 0;
//	SysTick->LOAD = 0;
//	SysTick->VAL = 0;

//	/* 设置所有时钟到默认状态，使用HSI时钟 */
//	HAL_RCC_DeInit();

//	/* 关闭所有中断，清除所有中断挂起标志 */
//	for (i = 0; i < 8; i++)
//	{
//		NVIC->ICER[i] = 0xFFFFFFFF;
//		NVIC->ICPR[i] = 0xFFFFFFFF;
//	}
//#endif
//	/* 使能全局中断 */
//	__set_PRIMASK(0);

//	/* 跳转到系统BootLoader，首地址是MSP，地址+4是复位中断服务程序地址 */
//	SysMemBootJump = (void (*)(void))(*((uint32_t *)(BootAddr + 4)));

//	/* 设置主堆栈指针 */
//	__set_MSP(*(uint32_t *)BootAddr);

//	/* 在RTOS工程，这条语句很重要，设置为特权级模式，使用MSP指针 */
//	__set_CONTROL(0);

//	/* 跳转到系统BootLoader */
//	SysMemBootJump();

//	/* 跳转成功的话，不会执行到这里，用户可以在这里添加代码 */
//	while (1)
//	{
//		putch2(4);
//		//SysMemBootJump();
//	}
//}




//typedef  void (*pFunction)(void);

//pFunction Jump_To_Application;
//uint32_t JumpAddress;

//#define ApplicationAddress	  0x8000000
//unsigned char iapflg;
//void jumptoapp2(void)
//{
//	
////		putch2(0x37);
//		
//	/* 关闭全局中断 */
//	/* 在RTOS工程，这条语句很重要，设置为特权级模式，使用MSP指针 */
//	__set_CONTROL(0);
//        /* Test if user code is programmed starting from address "ApplicationAddress" */
//      if(((*(volatile uint32_t*)ApplicationAddress) & 0x2FFE0000) == 0x20000000)//检查栈顶地址是否合法.
//		{
//            /* Jump to user application */
//            JumpAddress = *(volatile uint32_t*)(ApplicationAddress + 4);//用户代码区第二个字为程序开始地址(复位地址)	
//            Jump_To_Application = (pFunction) JumpAddress;
//            /* Initialize user application's Stack Pointer */
//            __set_MSP(*(volatile uint32_t*) ApplicationAddress);//初始化APP堆栈指针(用户代码区的第一个字用于存放栈顶地址)
//            Jump_To_Application();//跳转到APP.
//					
//        }
//}

//void Goto_UPDAT(unsigned char pm)
//{

//		if(pm==0X30)
//		{
//			
//			cmd[0] = 'P';	// 
//			cmd[3] = '0';	// 
//			
//			PostMessage(cmd,4);
//			PostMessage2(cmd,4);
//			
//			__set_FAULTMASK(1); //STM32程序软件复位
//			NVIC_SystemReset();
//			//JumpToBootloader2();
//			//jumptoapp2();
//		
//		}
//		else if(pm==0X37)
//		{
//			cmd[0] = 'P';	// 
//			cmd[3] = '0';	// 
//			
//			PostMessage2(cmd,4);
//			JumpToBootloader();
//			
//		}
//			else
//			{
//				cmd[2] = UNDEFINE_COMMAND;	// 0x00  		//
//				cmd[1] = cmd[0];
//				cmd[0] = 'N';
//				PostMessage(cmd,3);
//			}
//}

