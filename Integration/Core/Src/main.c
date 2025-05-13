/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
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
#include <math.h>

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "gyro.h"
#include "serial.h"
#include "timer.h"
#include "ptu_control.h"
#include <stdlib.h>  // For abs()
#include <stdio.h>   // For sprintf()

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

SPI_HandleTypeDef hspi1;

TIM_HandleTypeDef htim1;

PCD_HandleTypeDef hpcd_USB_FS;

/* USER CODE BEGIN PV */
// Removed duplicate htim1 declaration
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_SPI1_Init(void);
static void MX_USB_PCD_Init(void);
static void MX_TIM1_Init(void);
void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim); // Added missing prototype

/* USER CODE BEGIN PFP */
// Removed duplicate MX_TIM1_Init prototype
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
uint8_t txData[] = {0x01, 0x02, 0x03}; // Example data to transmit
uint8_t rxData[3]; // Buffer for received data
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
/* USER CODE BEGIN Includes */
#include "gyro.h"
#include "serial.h"
#include <math.h>
/* USER CODE END Includes */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;
SPI_HandleTypeDef hspi1;
TIM_HandleTypeDef htim2;  // Changed from htim1 to htim2
PCD_HandleTypeDef hpcd_USB_FS;

/* USER CODE BEGIN PV */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_SPI1_Init(void);
static void MX_USB_PCD_Init(void);
static void MX_TIM2_Init(void);  // Changed from MX_TIM1_Init
void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

/* USER CODE BEGIN PFP */
/* USER CODE END PFP */

/**
  * @brief  The application entry point.
  * @retval int
  */
/**
  * @brief  The application entry point.
  * @retval int
  */
/**
  * @brief  The application entry point.
  * @retval int
  */



/**
  * @brief  The application entry point.
  * @retval int
  */
/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick */
  HAL_Init(); // Keep HAL_Init which sets up SysTick for us

  /* Initialize serial communication */
  SerialInitialise(BAUD_115200, &USART1_PORT, '\n', NULL);

  /* Configure the system clock */
  SystemClock_Config();

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_SPI1_Init();
  MX_USB_PCD_Init();
  MX_TIM2_Init();

  /* Initialize PTU control system */
  PTU_Init();

  /* Permanently enable PTU movement */
  PTU_EnableMovement();

  /* Initialize gyroscope and variables */
  uint8_t gyro_status = Gyro_Init();

  /* Set filter strength - higher value = smoother but more lag */
  Gyro_SetFilterStrength(0.85f);  /* 0.85 is a good balance between smoothing and responsiveness */

  /* Calibrate gyroscope - use 200 samples for good accuracy */
  Gyro_Calibrate(200);

  /* Let the user know calibration is complete */
  uint8_t cal_message[64];
  sprintf((char*)cal_message, "Gyroscope calibration complete\r\n");
  SerialOutputString(cal_message, &USART1_PORT);

  float gyroData[3] = {0}; // Array to hold current angular rates (X,Y,Z) in degrees/second
  float angle[3] = {0}; // Array to hold accumulated angles (X,Y,Z) in degrees
  uint32_t lastTime = Custom_GetTick();
  float deltaTime;

  /* Start the PWM channels */
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);

  /* Center the servos initially */
  __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, 1500);
  __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, 1500);

  /* Infinite loop */
  while (1)
  {
      /* Time management */
      deltaTime = Custom_ElapsedTime_s(lastTime);
      lastTime = Custom_GetTick();

      /* Read gyroscope data */
      Gyro_ReadXYZ(gyroData);

      /* Check button and update movement status */
      PTU_CheckButton();

      /* Process gyro data and control servos only if movement is active */
      if (PTU_IsMovementActive()) {
          /* Add noise to gyroscope readings based on current gain */
          float noise_amplitude = Timer_GetNoiseAmplitude();

          /* Generate random noise for each axis */
          float noise_x = Timer_GetRandomNoise() * noise_amplitude;
          float noise_y = Timer_GetRandomNoise() * noise_amplitude;
          float noise_z = Timer_GetRandomNoise() * noise_amplitude;

          /* Apply noise to gyroscope readings */
          gyroData[0] += noise_x;
          gyroData[1] += noise_y;
          gyroData[2] += noise_z;

          /* Update angle by integrating rotation rate */
          angle[0] += gyroData[0] * deltaTime;
          angle[1] += gyroData[1] * deltaTime;
          angle[2] += gyroData[2] * deltaTime;

          /* Apply deadzone to prevent minor drift */
          if (fabsf(angle[1]) < 0.5f) angle[1] = 0.0f;
          if (fabsf(angle[2]) < 0.5f) angle[2] = 0.0f;

          /* Get the current dynamic gain based on cycle and elapsed time */
          float current_gain = Timer_GetCurrentGain();

          /* Apply gain - convert to percentage for better scaling (multiply by 1.0 + gain) */
          float gain_multiplier = 1.0f + current_gain;

          /* Map gyro angles to servo positions with variable gain */
          uint32_t pan_pulse = 1500 + (int)(angle[2] * 10.0f * gain_multiplier);
          uint32_t tilt_pulse = 1500 - (int)(angle[1] * 10.0f * gain_multiplier);

          /* Limit values to safe range */
          if (pan_pulse < 1000) pan_pulse = 1000;
          if (pan_pulse > 2000) pan_pulse = 2000;
          if (tilt_pulse < 1000) tilt_pulse = 1000;
          if (tilt_pulse > 2000) tilt_pulse = 2000;

          /* Update PWM values */
          __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, pan_pulse);
          __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, tilt_pulse);

          /* Output data via serial for debugging - include gain and noise info */
          uint8_t string_to_send[64];

          /* Convert float angles to fixed-point integers */
          int16_t angle0_fixed = (int16_t)(angle[0] * 100);
          int16_t angle1_fixed = (int16_t)(angle[1] * 100);
          int16_t angle2_fixed = (int16_t)(angle[2] * 100);

          /* Handle negative values correctly */
          int16_t angle0_whole = abs(angle0_fixed) / 100;
          int16_t angle0_frac = abs(angle0_fixed) % 100;
          char angle0_sign = (angle0_fixed < 0) ? '-' : ' ';

          int16_t angle1_whole = abs(angle1_fixed) / 100;
          int16_t angle1_frac = abs(angle1_fixed) % 100;
          char angle1_sign = (angle1_fixed < 0) ? '-' : ' ';

          int16_t angle2_whole = abs(angle2_fixed) / 100;
          int16_t angle2_frac = abs(angle2_fixed) % 100;
          char angle2_sign = (angle2_fixed < 0) ? '-' : ' ';

          /* Convert gain and noise to percentage for display */
          int16_t gain_pct = (int16_t)(current_gain * 100);
          int16_t noise_pct = (int16_t)((noise_amplitude / 3.0f) * 100);

          /* Format without using float formats - include gain and noise info */
          sprintf((char*)string_to_send, "Cyc:%d G:%d%% N:%d%% P:%lu T:%lu\r\n",
                  Timer_GetCycleCount() + 1, gain_pct, noise_pct, pan_pulse, tilt_pulse);

          SerialOutputString(string_to_send, &USART1_PORT);

          /* Reset angles if movement stops */
          if (!PTU_IsMovementActive()) {
              angle[0] = 0.0f;
              angle[1] = 0.0f;
              angle[2] = 0.0f;
          }
      } else {
          /* When movement is not active, keep servos centered */
          __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, 1500);
          __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, 1500);

          /* Reset angles when inactive */
          angle[0] = 0.0f;
          angle[1] = 0.0f;
          angle[2] = 0.0f;

          /* Check for completion */
          if (drink_tray_complete) {
              /* Periodic status message to indicate completion */
              if ((Custom_GetTick() % 1000) == 0) {
                  uint8_t string_to_send[64];
                  sprintf((char*)string_to_send, "DRINK TRAY COMPLETE! All %d cycles finished.\r\n",
                          Timer_GetCycleCount());
                  SerialOutputString(string_to_send, &USART1_PORT);
              }
          } else {
              /* Periodic status message during inactive periods */
              if ((Custom_GetTick() % 1000) == 0) {
                  uint8_t string_to_send[64];

                  /* Get next cycle's gain range for display */
                  uint8_t next_cycle = Timer_GetCycleCount();


                  if (next_cycle < 3) {
                      /* Get gain values for this cycle */
                      float start_gain = Timer_GetCycleStartGain(next_cycle);
                      float end_gain = Timer_GetCycleEndGain(next_cycle);

                      /* Convert gain to percentage for display */
                      int16_t start_pct = (int16_t)(start_gain * 100);
                      int16_t end_pct = (int16_t)(end_gain * 100);

                      /* Calculate noise level for this cycle */
                      float noise_level = ((start_gain + end_gain) / 2.0f);
                      noise_level = noise_level * noise_level / 0.36f * 100.0f; /* Convert to percentage */
                      int16_t noise_pct = (int16_t)noise_level;

                  }
              }
          }
      }

      /* Small delay for loop timing */
      Custom_Delay(20);
  }
}
/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI|RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_BYPASS;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL6;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_USB|RCC_PERIPHCLK_I2C1
                              |RCC_PERIPHCLK_TIM1;
  PeriphClkInit.I2c1ClockSelection = RCC_I2C1CLKSOURCE_HSI;
  PeriphClkInit.USBClockSelection = RCC_USBCLKSOURCE_PLL;
  PeriphClkInit.Tim1ClockSelection = RCC_TIM1CLK_HCLK;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.Timing = 0x00201D2B;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c1, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c1, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 7;
  hspi1.Init.CRCLength = SPI_CRC_LENGTH_DATASIZE;
  hspi1.Init.NSSPMode = SPI_NSS_PULSE_ENABLE;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 48-1;          // Assuming 48MHz system clock
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 20000;            // 20ms period for servo PWM
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;

  if (HAL_TIM_PWM_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }

  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;

  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }

  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 1500;               // Initial pulse width (center position)
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;

  if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }

  if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }

  HAL_TIM_MspPostInit(&htim2);
}
/**
  * @brief USB Initialization Function
  * @param None
  * @retval None
  */
static void MX_USB_PCD_Init(void)
{

  /* USER CODE BEGIN USB_Init 0 */

  /* USER CODE END USB_Init 0 */

  /* USER CODE BEGIN USB_Init 1 */

  /* USER CODE END USB_Init 1 */
  hpcd_USB_FS.Instance = USB;
  hpcd_USB_FS.Init.dev_endpoints = 8;
  hpcd_USB_FS.Init.speed = PCD_SPEED_FULL;
  hpcd_USB_FS.Init.phy_itface = PCD_PHY_EMBEDDED;
  hpcd_USB_FS.Init.low_power_enable = DISABLE;
  hpcd_USB_FS.Init.battery_charging_enable = DISABLE;
  if (HAL_PCD_Init(&hpcd_USB_FS) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USB_Init 2 */

  /* USER CODE END USB_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin|LD4_Pin|LD3_Pin|LD5_Pin
                          |LD7_Pin|LD9_Pin|LD10_Pin|LD8_Pin
                          |LD6_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : DRDY_Pin MEMS_INT3_Pin MEMS_INT4_Pin MEMS_INT1_Pin
                           MEMS_INT2_Pin */
  GPIO_InitStruct.Pin = DRDY_Pin|MEMS_INT3_Pin|MEMS_INT4_Pin|MEMS_INT1_Pin
                          |MEMS_INT2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_EVT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pins : CS_I2C_SPI_Pin LD4_Pin LD3_Pin LD5_Pin
                           LD7_Pin LD9_Pin LD10_Pin LD8_Pin
                           LD6_Pin */
  GPIO_InitStruct.Pin = CS_I2C_SPI_Pin|LD4_Pin|LD3_Pin|LD5_Pin
                          |LD7_Pin|LD9_Pin|LD10_Pin|LD8_Pin
                          |LD6_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */
  // Removed redundant GPIO configuration for PA8/PA9 as it's now handled by HAL_TIM_MspPostInit
  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */



/* Serial Transmit Callback */
//void sendstring(unsigned char* gdata, unsigned char* prefix) {
//	SerialOutputString(prefix,&USART1_PORT);
//	SerialOutputString(gdata,&USART1_PORT);
//}

// Function to process buffer contents - always processes the inactive buffer
void processBuffer(unsigned char* buffer, int size) {
    buffer[size] = '\0';
    uint8_t* lights = ((uint8_t*)&(GPIOE->ODR)) + 1;
    *lights = !(*lights);


}

/* SPI Transmission Complete Callback */
void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *hspi)
{
  if (hspi->Instance == SPI1)
  {
    // Handle the completion of SPI transmission
    // For example, notify the main loop that transmission is done
  }
}

/* SPI Reception Complete Callback */
void HAL_SPI_RxCpltCallback(SPI_HandleTypeDef *hspi)
{
  if (hspi->Instance == SPI1)
  {
    // Handle the reception of data via SPI
    // For example, process the received data
  }
}

/* Check for button press to reset angles if needed */
void checkResetButton(float* angles) {
  /* Check if reset button is pressed */
  if (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET) {
    /* Reset all angles */
    angles[0] = 0.0f;
    angles[1] = 0.0f;
    angles[2] = 0.0f;

    HAL_Delay(300); // Debounce delay
  }
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */

void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
