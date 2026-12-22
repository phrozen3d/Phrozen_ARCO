/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    stm32f1xx_it.c
  * @brief   Interrupt Service Routines.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2023 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "stm32f1xx_it.h"
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include"USER.H"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN TD */
extern ADC_HandleTypeDef hadc1;

/* USER CODE END TD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/* External variables --------------------------------------------------------*/
extern DMA_HandleTypeDef hdma_adc1;
extern TIM_HandleTypeDef htim3;
extern TIM_HandleTypeDef htim4;
extern UART_HandleTypeDef huart1;
extern UART_HandleTypeDef huart2;
extern UART_HandleTypeDef huart3;
/* USER CODE BEGIN EV */

/* USER CODE END EV */

/******************************************************************************/
/*           Cortex-M3 Processor Interruption and Exception Handlers          */
/******************************************************************************/
/**
  * @brief This function handles Non maskable interrupt.
  */
void NMI_Handler(void)
{
  /* USER CODE BEGIN NonMaskableInt_IRQn 0 */

  /* USER CODE END NonMaskableInt_IRQn 0 */
  /* USER CODE BEGIN NonMaskableInt_IRQn 1 */
  while (1)
  {
  }
  /* USER CODE END NonMaskableInt_IRQn 1 */
}

/**
  * @brief This function handles Hard fault interrupt.
  */
void HardFault_Handler(void)
{
  /* USER CODE BEGIN HardFault_IRQn 0 */

  /* USER CODE END HardFault_IRQn 0 */
  while (1)
  {
    /* USER CODE BEGIN W1_HardFault_IRQn 0 */
    /* USER CODE END W1_HardFault_IRQn 0 */
  }
}

/**
  * @brief This function handles Memory management fault.
  */
void MemManage_Handler(void)
{
  /* USER CODE BEGIN MemoryManagement_IRQn 0 */

  /* USER CODE END MemoryManagement_IRQn 0 */
  while (1)
  {
    /* USER CODE BEGIN W1_MemoryManagement_IRQn 0 */
    /* USER CODE END W1_MemoryManagement_IRQn 0 */
  }
}

/**
  * @brief This function handles Prefetch fault, memory access fault.
  */
void BusFault_Handler(void)
{
  /* USER CODE BEGIN BusFault_IRQn 0 */

  /* USER CODE END BusFault_IRQn 0 */
  while (1)
  {
    /* USER CODE BEGIN W1_BusFault_IRQn 0 */
    /* USER CODE END W1_BusFault_IRQn 0 */
  }
}

/**
  * @brief This function handles Undefined instruction or illegal state.
  */
void UsageFault_Handler(void)
{
  /* USER CODE BEGIN UsageFault_IRQn 0 */

  /* USER CODE END UsageFault_IRQn 0 */
  while (1)
  {
    /* USER CODE BEGIN W1_UsageFault_IRQn 0 */
    /* USER CODE END W1_UsageFault_IRQn 0 */
  }
}

/**
  * @brief This function handles System service call via SWI instruction.
  */
void SVC_Handler(void)
{
  /* USER CODE BEGIN SVCall_IRQn 0 */

  /* USER CODE END SVCall_IRQn 0 */
  /* USER CODE BEGIN SVCall_IRQn 1 */

  /* USER CODE END SVCall_IRQn 1 */
}

/**
  * @brief This function handles Debug monitor.
  */
void DebugMon_Handler(void)
{
  /* USER CODE BEGIN DebugMonitor_IRQn 0 */

  /* USER CODE END DebugMonitor_IRQn 0 */
  /* USER CODE BEGIN DebugMonitor_IRQn 1 */

  /* USER CODE END DebugMonitor_IRQn 1 */
}

/**
  * @brief This function handles Pendable request for system service.
  */
void PendSV_Handler(void)
{
  /* USER CODE BEGIN PendSV_IRQn 0 */

  /* USER CODE END PendSV_IRQn 0 */
  /* USER CODE BEGIN PendSV_IRQn 1 */

  /* USER CODE END PendSV_IRQn 1 */
}

/**
  * @brief This function handles System tick timer.
  */
void SysTick_Handler(void)
{
  /* USER CODE BEGIN SysTick_IRQn 0 */

  /* USER CODE END SysTick_IRQn 0 */
  HAL_IncTick();
  /* USER CODE BEGIN SysTick_IRQn 1 */

  /* USER CODE END SysTick_IRQn 1 */
}





#define FILTER_LENGTH 8
#define NUM_CHANNELS 4

uint32_t adcBuffer[NUM_CHANNELS][FILTER_LENGTH];    //存放原始缓冲区
uint32_t adcFilteredValue[4];                     //每个通道滤波后的值
uint32_t adcSum[NUM_CHANNELS] = {0};                 //每个通道累加
uint32_t ADCindex[NUM_CHANNELS] = {0};               //每个通道所索引
//滤波
void filterADCValues(uint32_t* adcvalue)
{
    for (int i = 0; i < NUM_CHANNELS; i++)
    {
        // 
        adcSum[i] -= adcBuffer[i][ADCindex[i]];
        adcBuffer[i][ADCindex[i]] = adcvalue[i];
        adcSum[i] += adcvalue[i];
        
        // 
        adcFilteredValue[i] = adcSum[i] / FILTER_LENGTH;
        
        // 
        if (++ADCindex[i] >= FILTER_LENGTH)
        {
            ADCindex[i] = 0;
        }
    }
}


#define FFT_SIZE 256
float32_t fftInput[FFT_SIZE];
float32_t fftOutput[FFT_SIZE * 2]; // 复数输出需2倍空间
float32_t samplingRate = 214286.0f; // 采样频率  

uint32_t FFT_adcBuffer[NUM_CHANNELS][FFT_SIZE];    //存放原始缓冲区
uint32_t FFT_ADCindex[NUM_CHANNELS] = {0};               //每个通道所索引

void ADCValues_256(uint32_t* adcvalue)
{
    for (int i = 0; i < NUM_CHANNELS; i++)
    {
        uint32_t adcData = adcvalue[i] & 0xFFF;
        FFT_adcBuffer[i][FFT_ADCindex[i]] = adcData;

        // ??????
        //SEGGER_RTT_printf(0, "Channel %d, Index %d, ADC Data: 0x%03X\n", i + 1, FFT_ADCindex[i], adcData);

        if (++FFT_ADCindex[i] >= FFT_SIZE)
        {
            FFT_ADCindex[i] = 0;
        }
    }
}



/******************************************************************************/
/* STM32F1xx Peripheral Interrupt Handlers                                    */
/* Add here the Interrupt Handlers for the used peripherals.                  */
/* For the available peripheral interrupt handler names,                      */
/* please refer to the startup file (startup_stm32f1xx.s).                    */
/******************************************************************************/

/**
  * @brief This function handles DMA1 channel1 global interrupt.
  */
void DMA1_Channel1_IRQHandler(void)
{
  /* USER CODE BEGIN DMA1_Channel1_IRQn 0 */

//	__HAL_DMA_CLEAR_FLAG(&hdma_adc1, DMA1_Channel1);
//  HAL_ADC_Start_DMA(&hadc1, (uint32_t*)adcvalue, 4);
//  HAL_ADC_Stop_IT(&hdma_adc1);
  
	
	
	
//	HAL_DMA_IR
  /* USER CODE END DMA1_Channel1_IRQn 0 */
  HAL_DMA_IRQHandler(&hdma_adc1);
  /* USER CODE BEGIN DMA1_Channel1_IRQn 1 */
//  HAL_ADC_Stop_DMA(&hadc1);
//	__HAL_ADC_CLEAR_FLAG(&hdma_adc1, ADC_FLAG_STRT | ADC_FLAG_EOC);

//	__HAL_ADC_CLEAR_FLAG(&hdma_adc1, ADC_FLAG_STRT | ADC_FLAG_EOC)
//  __HAL_ADC_CLEAR_FLAG(&hdma_adc1, ADC_FLAG_EOC);
	filterADCValues(adcvalue);
	
	//ADCValues_256(adcvalue); //adcFilteredValue
	
	

  gadcflag=GADCOK;
  gadcflaglowio=GADCOK;


  /* USER CODE END DMA1_Channel1_IRQn 1 */
}

/**
  * @brief This function handles TIM3 global interrupt.
  */
void TIM3_IRQHandler(void)
{
  /* USER CODE BEGIN TIM3_IRQn 0 */

  /* USER CODE END TIM3_IRQn 0 */
  HAL_TIM_IRQHandler(&htim3);
  /* USER CODE BEGIN TIM3_IRQn 1 */

  /* USER CODE END TIM3_IRQn 1 */
}

/**
  * @brief This function handles TIM4 global interrupt.
  */
void TIM4_IRQHandler(void)
{
  /* USER CODE BEGIN TIM4_IRQn 0 */

  /* USER CODE END TIM4_IRQn 0 */
  HAL_TIM_IRQHandler(&htim4);
  /* USER CODE BEGIN TIM4_IRQn 1 */

  /* USER CODE END TIM4_IRQn 1 */
}

/**
  * @brief This function handles USART1 global interrupt.
  */
void USART1_IRQHandler(void)
{
  /* USER CODE BEGIN USART1_IRQn 0 */
   if(__HAL_UART_GET_FLAG(&huart1,UART_FLAG_IDLE ) != RESET)// 通过IDLE标志位判新接收是否结束
  {
  	unsigned int len;
	__HAL_UART_CLEAR_IDLEFLAG(&huart1);//清除标志位	
	len=300-huart1.RxXferCount;
	if(dmarx1revlen==0)
	{
		for(dmarx1revlen=0; dmarx1revlen<len; dmarx1revlen++)
		{
			DMARX1BUF[dmarx1revlen]=DMARX1_BUF[dmarx1revlen];
		}
	}

		if(DMARX1_BUF[0]==0X10)
		{
			if(DMARX1_BUF[1]==0X04)
			{
				globalflagu8=0X01;
				
				putch(ACK_RES);
			}
			
		}
	

	HAL_UART_Abort_IT(&huart1);
	HAL_UART_Receive_IT(&huart1, &DMARX1_BUF[0],300);//开启接收，方便下一次接收数据
	return ;
  }

  /* USER CODE END USART1_IRQn 0 */
  HAL_UART_IRQHandler(&huart1);
  /* USER CODE BEGIN USART1_IRQn 1 */

  /* USER CODE END USART1_IRQn 1 */
}

/**
  * @brief This function handles USART2 global interrupt.
  */
void USART2_IRQHandler(void)
{
  /* USER CODE BEGIN USART2_IRQn 0 */
   if(__HAL_UART_GET_FLAG(&huart2,UART_FLAG_IDLE ) != RESET)// 通过IDLE标志位判新接收是否结束
  {
  	unsigned int len;
	__HAL_UART_CLEAR_IDLEFLAG(&huart2);//清除标志位	
	len=300-huart2.RxXferCount;
	if(dmarx2revlen==0)
	{
		for(dmarx2revlen=0; dmarx2revlen<len; dmarx2revlen++)
		{
			DMARX2BUF[dmarx2revlen]=DMARX2_BUF[dmarx2revlen];
		}
	}


		if(DMARX2_BUF[0]==0X10)
		{
			if(DMARX2_BUF[1]==0X04)
			{
				globalflagu8=0X01;
				
				putch2(ACK_RES);
//				HAL_GPIO_WritePin(GPIOA,GPIO_PIN_15,GPIO_PIN_RESET);
//					delayms(1000);
//				HAL_GPIO_WritePin(GPIOA,GPIO_PIN_15,GPIO_PIN_SET);
			}
			
		}


	HAL_UART_Abort_IT(&huart2);
	HAL_UART_Receive_IT(&huart2, &DMARX2_BUF[0],300);//开启接收，方便下一次接收数据
	return ;
  }

  /* USER CODE END USART2_IRQn 0 */
  HAL_UART_IRQHandler(&huart2);
  /* USER CODE BEGIN USART2_IRQn 1 */

  /* USER CODE END USART2_IRQn 1 */
}

/**
  * @brief This function handles USART3 global interrupt.
  */
void USART3_IRQHandler(void)
{
  /* USER CODE BEGIN USART3_IRQn 0 */
  __HAL_UART_CLEAR_IDLEFLAG(&huart3);//清除标志位	  

  /* USER CODE END USART3_IRQn 0 */
  HAL_UART_IRQHandler(&huart3);
  /* USER CODE BEGIN USART3_IRQn 1 */

  /* USER CODE END USART3_IRQn 1 */
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */
