/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#define ARM_MATH_CM3	
	
/* Includes ------------------------------------------------------------------*/
#include "stm32f1xx_hal.h"
#include "arm_math.h"
/* arm_const_structs.h not needed: no CMSIS-DSP functions are called */
#    include "SEGGER_RTT.h"
	
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */
	
extern unsigned char DMARX1_BUF[300];	
	

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */
char putch(char ch);
/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define C_LED_Pin GPIO_PIN_13
#define C_LED_GPIO_Port GPIOC
#define MateBotFull_Pin GPIO_PIN_0
#define MateBotFull_GPIO_Port GPIOA
#define MG90SMOT_Pin GPIO_PIN_12
#define MG90SMOT_GPIO_Port GPIOB
#define opepower_Pin GPIO_PIN_15
#define opepower_GPIO_Port GPIOB
#define ZMOTLOWEN_Pin GPIO_PIN_15
#define ZMOTLOWEN_GPIO_Port GPIOA
#define TRILOW_Pin GPIO_PIN_9
#define TRILOW_GPIO_Port GPIOB



//
extern uint16_t G_sensor_data_ADC_DECVALUE[4];
#define ADC_INITDATA  0x0300;
#define FLASH_USER_START_ADDR   0x0800FC00 


typedef struct
{
	int test_states;  //0不检测 1检测
	int test_sensor;  //1-4个传感器
	uint32_t test_adcdata;    //测试的灵敏度值
	uint32_t set_adcdata;     //设置的值
} G_SENSOR_TEST;
extern G_SENSOR_TEST G_sensor_test;
extern void ProcessDe_test(void);

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
