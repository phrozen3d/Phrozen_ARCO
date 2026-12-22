
#include"USER.H"
#include "main.h"

unsigned char cmd[300]={0};

//unsigned int time_m1=0;//进料出料时间；
//unsigned int time_resin=0;//查询传感器时间
// 
//unsigned char timetype=0;



//unsigned char cammand_code;


unsigned int RX1len=0;

struct 
{

unsigned message_flag:1;

unsigned CR_flag:1;

unsigned :0; /*空域*/

unsigned b:4 ;/*从下一单元开始存放*/

unsigned c:4;

}bflg;
//  putch(0X01);

//void DispatchMessage(unsigned char *p,unsigned char id)
//{

//		
//	bflg.message_flag=1;
//	*p++;

//	switch(*p)
//	{
//		case INITIAL:					//0x30

//			p++;
//			if(*p==0x30)
//			{


//				unsigned char i=3;
//				
//				cmd[0] = 'P';	// 
//				cmd[i++] = 'P';	// 
//				cmd[i++] = 'R';	// 
//				cmd[i++] = 'Z';	// 
//				cmd[i++] = 'V';	// 
//				cmd[i++] = '1';	// 
//				cmd[i++] = '.';	// 
//				cmd[i++] = '0';	// 
//				cmd[i++] = '0';	// 
//										
//				PostMessage(cmd,i);
//			}
//			else if(*p==0x31)
//			{
//		
//				unsigned char i=3;
//				cmd[0] = 'P';	// 
//				cmd[i++] = 'P';	// 
//				cmd[i++] = 'R';	// 
//				cmd[i++] = 'Z';	// 
//				cmd[i++] = 'V';	// 
//				cmd[i++] = '1';	// 
//				cmd[i++] = '.';	// 
//				cmd[i++] = '0';	// 
//				cmd[i++] = '0';	// 
//										
//				PostMessage(cmd,i);

//				
//			}
//			else
//			{
//				cmd[0] = 'P';	// 
//				cmd[3] = 'S';	// 
//				cmd[4] = '1';	// 
//				PostMessage(cmd,5);
//			}
//			break;

//		case STATUS:					//0x31

//			p++;
//			if(*p==0x30)
//			{

//			}
//			else if(*p==0x31)//读取树脂料盘状态
//			{
//				
//				cmd[0] = 'P';	// 
//				
//				cmd[3] = risingfill;	// 
//				PostMessage(cmd,4);
//			}
//			else if(*p==0x32)//读取树脂料瓶状态
//			{
//				cmd[0] = 'P';	// 
//				cmd[3] = risingpump;	// 
//				PostMessage(cmd,4);		
//			}
//			else
//			{
//				cmd[0] = 'N';	// 
//				PostMessage(cmd,2);
//			}

//									
////			PostMessage(cmd,17);
//			
//			break;

//		case 0x32:					//0x32
//			++p;
//			scan_res(p);

//			break;

//		case 0x34:					//0x34
//			++p;
//			resinprocess(p);
//			break;

//			
//		case 0x35:					//进入IAP更新模式；
//			++p;
//			Goto_UPDAT(*p);
//			break;

//			
//		case 0x36:					//0x36
//		
//			++p;
//			printst(p);
//			break;
//		
//			
//		case 0x37:					//0x32
//		
//			++p;
//			printdynamicPulling(p);
//			break;

//			
//		case 0x33:					//sd

//			cmd[3] = 'Y';	// 
//			PostMessage(cmd,4);
//			break;

//		default:
//			cmd[2] = UNDEFINE_COMMAND;	// 0x00  		//
//			cmd[1] = cmd[0];
//			cmd[0] = 'N';
//			PostMessage(cmd,3);
//			break;
//	}


//}

uint16_t testSetData[4] = {0x0000, 0x0000, 0x0000, 0x0000};
uint32_t writeAddress = FLASH_USER_START_ADDR;
extern void FLASH_WriteMoreData(uint32_t startAddress, uint16_t *writeData, uint16_t countToWrite);
void DispatchMessage2(unsigned char *p,unsigned char id)
{

		
	bflg.message_flag=1;
	*p++;

	switch(*p)
	{		
    case 0x99:	
		  p++;
			if(*p==0x01)//开启检测
			{
				++p;
				G_sensor_test.test_sensor = (*p);
				++p;
				G_sensor_test.test_adcdata =(*p) * 0x50;
				++p;
				G_sensor_test.set_adcdata  =(*p) * 0x50;
				
				cmd[0] = 0x99;
				cmd[1] = 0x88;
				cmd[2] = 0x88;
				cmd[3] = 0x01;
        PostMessage2(cmd,4);
				
				G_sensor_test.test_states = 1;

			}else if(*p==0x02)//关闭检测
			{
				G_sensor_test.test_states = 0;
				
				cmd[0] = 0x99;
				cmd[1] = 0x88;
				cmd[2] = 0x88;
				cmd[3] = 0x02;
        PostMessage2(cmd,4);
			} else if(*p==0x99)  //设置
			{
				++p;
				G_sensor_test.test_sensor = (*p);
				++p;
				G_sensor_test.test_adcdata =(*p) * 0x50;
				++p;
				G_sensor_test.set_adcdata  =(*p) * 0x50;

				G_sensor_data_ADC_DECVALUE[G_sensor_test.test_sensor - 1] = G_sensor_test.set_adcdata;
				FLASH_WriteMoreData(writeAddress, G_sensor_data_ADC_DECVALUE, sizeof(G_sensor_data_ADC_DECVALUE)/sizeof(G_sensor_data_ADC_DECVALUE[0]));
				
				cmd[0] = 0x99;
				cmd[1] = 0x88;
				cmd[2] = 0x88;
				cmd[3] = 0x03;
        PostMessage2(cmd,4);
				
			}
			
			break;
		default:
			cmd[2] = UNDEFINE_COMMAND;	// 0x00  		//
			cmd[1] = cmd[0];
			cmd[0] = 'N';
			PostMessage2(cmd,3);
			break;
	}


}


unsigned int dmarx1revlen=0;
unsigned int dmarx2revlen=0;
unsigned long motor1clk;

unsigned char DMARX1BUF[300]={0};
unsigned char DMARX2BUF[300]={0};

unsigned char DMARX1_BUF[300]={0};
unsigned char DMARX2_BUF[300]={0};

unsigned char DMARX3_BUF[300]={0};
unsigned char globalflagu8 =0;
unsigned char modeset =0;
unsigned char gadcflag =0;

unsigned char gadcflaglowio =0;


uint32_t adcvalue[20]={0};


void Analysis_prz(void)
{
	
//	if(dmarx1revlen)
//	{
//		if(TranslateMessage(DMARX1BUF)==1)
//		{
//			//DispatchMessage(cmd,0);
//		}
//		dmarx1revlen=0;
//	}
//	else
//	{
		if(dmarx2revlen)
		{
			if(TranslateMessage2(DMARX2BUF)==1)
			{
				DispatchMessage2(cmd,2);
			}
			dmarx2revlen=0;
		}
		
//	}
}




void printstr(char *str)
{
	while(*str)
	{
		putch(*str++);
	}
}


void PostMessage(unsigned char *p, unsigned int len)
{
	unsigned char ch,crc = 0;
	unsigned int i;
	putch(STX);	// 0x02;
	crc = STX;
	putch(len >> 8);
	crc ^= len >>8;
	putch(len );
	crc ^= len ;
	for(i=0;i<len;i++)
	{
		crc ^= ch = p[i];
		putch(ch);
	}
	putch(ETX); 	// 0x03
	crc ^= ETX;
	putch(crc);
	
	return;

}

void PostMessage2(unsigned char *p, unsigned int len)
{
	unsigned char ch,crc = 0;
	unsigned int i;
	putch2(STX);	// 0x02;
	crc = STX;
	putch2(len >> 8);
	crc ^= len >>8;
	putch2(len );
	crc ^= len ;
	for(i=0;i<len;i++)
	{
		crc ^= ch = p[i];
		putch2(ch);
	}
	putch2(ETX); 	// 0x03
	crc ^= ETX;
	putch2(crc);
	return;

}

//STX DATAPACK  EXT BCC
//DATAPACK  :  LENH LENL CMD PARAM DATAN
//DATAN: MAXLEN 264 ,MIN 0;
unsigned char TranslateMessage(unsigned char *p)
{
	unsigned char c,bcc = 0;
	unsigned int i;
	unsigned int len;
	switch(*p)
	{
		case ENQ:	 	//05
			if(bflg.message_flag)
			{
				bflg.message_flag=0;
				return 1;
			}
			return 0;

		case STX:		//02
			bcc = *p++;
			len = (*p << 8);
			bcc ^= *p++;
			len += *p;
			bcc ^= *p++;
			i = 1;

			for (; len>0&&len<300; len--)
			{
				c = *p++;
				bcc ^= c;
				cmd[i++] = c;
			}
			if(*p == ETX)	// 0x03
			{
				bcc ^= *p++;
				bcc ^= *p++;
//				if(bcc == 0)
				{
//					putch(ACK_RES);
//					cammand_code = cmd[0] * 256 + cmd[1];
//					bflg.message_flag=1;
					return 1;
				}
//				else
//				{
//					putch(NAK);
//					putch(bcc);
//					return 1;
//				}
//				return 0;
			}
			putch(NAK);
			return 0;
		default :
			putch(NAK);
			if(bflg.CR_flag)	putch(ENTER);
			return 0;
	}
}



//DATAN: MAXLEN 264 ,MIN 0;
unsigned char TranslateMessage2(unsigned char *p)
{
	unsigned char c,bcc = 0;
	unsigned int i;
	unsigned int len;
	switch(*p)
	{
		case 0x99:		//
			
			putch2(0x99);
		  return 0;
	
		case ENQ:	 	//05
			if(bflg.message_flag)
			{
				bflg.message_flag=0;
				return 1;
			}
			return 0;

		case STX:		//02
			bcc = *p++;
			len = (*p << 8);
			bcc ^= *p++;
			len += *p;
			bcc ^= *p++;
			i = 1;

			for (; len>0&&len<300; len--)
			{
				c = *p++;
				bcc ^= c;
				cmd[i++] = c;
			}
			if(*p == ETX)	// 0x03
			{
				bcc ^= *p++;
				bcc ^= *p++;
				if(bcc == 0)
				{
//					putch2(ACK_RES);
//					cammand_code = cmd[0] * 256 + cmd[1];
//					bflg.message_flag=1;
					return 1;
				}
				else
				{
					putch2(NAK);
					putch2(bcc);
					return 1;
				}
//				return 0;
			}
			putch2(NAK);
			return 0;
		default :
			putch2(NAK);
			if(bflg.CR_flag)	putch2(ENTER);
			return 0;
	}
}



	

void USERMAIN(void) 
{
	Analysis_prz();
	ProcessDe();
	
}






