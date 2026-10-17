/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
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

/* Includes ------------------------------------------------------------------*/
#include "stm32g4xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define SOS_IN_Pin GPIO_PIN_0
#define SOS_IN_GPIO_Port GPIOA
#define B_TRIGGER_Pin GPIO_PIN_1
#define B_TRIGGER_GPIO_Port GPIOA
#define GECKO_POWER_Pin GPIO_PIN_3
#define GECKO_POWER_GPIO_Port GPIOA
#define MEMS_DAC_CS_Pin GPIO_PIN_4
#define MEMS_DAC_CS_GPIO_Port GPIOA
#define MEMS_SPI_SCK_Pin GPIO_PIN_5
#define MEMS_SPI_SCK_GPIO_Port GPIOA
#define MEMS_SPI_MOSI_Pin GPIO_PIN_7
#define MEMS_SPI_MOSI_GPIO_Port GPIOA
#define BOARD_FLASH_CS_Pin GPIO_PIN_11
#define BOARD_FLASH_CS_GPIO_Port GPIOB
#define GECKO_ENABLE_Pin GPIO_PIN_12
#define GECKO_ENABLE_GPIO_Port GPIOB
#define MEMS_ENABLE_Pin GPIO_PIN_13
#define MEMS_ENABLE_GPIO_Port GPIOB
#define MEMS_PWM_1_Pin GPIO_PIN_6
#define MEMS_PWM_1_GPIO_Port GPIOC
#define GECKO_REF_Pin GPIO_PIN_8
#define GECKO_REF_GPIO_Port GPIOA
#define CONSOLE_TX_Pin GPIO_PIN_9
#define CONSOLE_TX_GPIO_Port GPIOA
#define CONSOLE_RX_Pin GPIO_PIN_10
#define CONSOLE_RX_GPIO_Port GPIOA
#define MEMS_PWM_2_Pin GPIO_PIN_5
#define MEMS_PWM_2_GPIO_Port GPIOB
#define GECKO_AT_SPEED_Pin GPIO_PIN_7
#define GECKO_AT_SPEED_GPIO_Port GPIOB
#define GECKO_AT_SPEED_EXTI_IRQn EXTI9_5_IRQn

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
