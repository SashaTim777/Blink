/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "fatfs.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define SD_CS_GPIO_Port GPIOB
#define SD_CS_Pin GPIO_PIN_0

#define SD_R1_READY            0x00  // Успех, ошибок нет (0b00000000)
#define SD_R1_IDLE_STATE       0x01  // Карта в режиме Idle (0b00000001)
#define SD_R1_ERASE_RESET      0x02  // Сброс стирания (0b00000010)
#define SD_R1_ILLEGAL_COMMAND  0x04  // Неверная команда (0b00000100)
#define SD_R1_COM_CRC_ERROR    0x08  // Ошибка CRC (0b00001000)
#define SD_R1_ERASE_SEQ_ERROR  0x10  // Ошибка последовательности стирания (0b00010000)
#define SD_R1_ADDRESS_ERROR    0x20  // Ошибка адреса (0b00100000)
#define SD_R1_PARAMETER_ERROR  0x40  // Ошибка параметра (0b01000000)
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi1;

/* USER CODE BEGIN PV */
// CMD0: Сброс карты (аргумент 0, CRC 0x95)
uint8_t CMD0[] = {0x40, 0x00, 0x00, 0x00, 0x00, 0x95};

// CMD8: Проверка интерфейса (аргумент 0x1AA - 3.3V, CRC 0x87)
// Обязательна для SDHC/SDXC карт
uint8_t CMD8[] = {0x48, 0x00, 0x00, 0x01, 0xAA, 0x87};

// CMD55: Префикс перед ACMD (аргумент 0, CRC не важен, но поставим заглушку)
uint8_t CMD55[] = {0x77, 0x00, 0x00, 0x00, 0x00, 0x01};

// ACMD41: Инициализация (аргумент 0x40000000 - поддержка High Capacity)
uint8_t ACMD41[] = {0x69, 0x40, 0x00, 0x00, 0x00, 0x01};

// CMD17: Чтение блока (аргумент - адрес блока/байта, здесь для примера 0)
uint8_t CMD17[] = {0x51, 0x00, 0x00, 0x00, 0x00, 0x01};

// CMD24: Запись блока (аргумент - адрес блока/байта)
uint8_t CMD24[] = {0x58, 0x00, 0x00, 0x00, 0x00, 0x01};

// CMD58: Чтение регистра OCR (узнать тип карты и готовность)
uint8_t CMD58[] = {0x7A, 0x00, 0x00, 0x00, 0x00, 0xFD};

uint8_t CMD16[] = {0x50, 0x00, 0x00, 0x02, 0x00, 0xFF};
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_SPI1_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */


void cs_set()
{
  HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);
}

void cs_reset()
{
  HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_RESET);
}

uint8_t SPI_TransmitReceive(uint8_t b)
{
  uint8_t res;
  HAL_SPI_TransmitReceive(&hspi1, &b, &res, 1, HAL_MAX_DELAY);
  return res;
}
uint8_t sd_wait_r1()
{
  uint8_t response;
  uint32_t retry = 0;
    do {
      response = SPI_TransmitReceive(0xFF);
      retry++;
    } while (response == 0xFF && retry < 10);

    return response;
}

void sd_get_r7(uint8_t* r7)
{
  HAL_SPI_TransmitReceive(&hspi1, (uint8_t[]){0xFF, 0xFF, 0xFF, 0xFF}, r7, 4, HAL_MAX_DELAY);
}

void sd_wait()
{ 
  SPI_TransmitReceive(0xFF);
  uint8_t response;

  do {
    response = SPI_TransmitReceive(0xFF);
  } while (response != 0xFF);
}

uint8_t sd_cmd(uint8_t* cmdx)
{
  volatile uint8_t response;
  uint8_t cmd[6];

  memcpy(cmd, cmdx, 6);

  HAL_Delay(10);

  cs_reset();
  HAL_SPI_Transmit(&hspi1, cmd, 6, HAL_MAX_DELAY);
  
 uint32_t retry = 0;
    do {
        response = SPI_TransmitReceive(0xFF);
        retry++;
    } while (response == 0xFF && retry < 10);

    cs_set();

    return response;
}


uint8_t sd_cmd(uint8_t cmdx, uint32_t arg)
{
  volatile uint8_t response;
  uint8_t cmd[6];

  cmd[0] = 0x40 | cmdx;
  cmd[1] = arg >> 24;
  cmd[2] = arg >> 16;
  cmd[3] = arg >> 8;
  cmd[4] = arg & 0xFF;
  cmd[5] = 0xFF;
  
  return sd_cmd(cmd);
}


uint8_t sd_acmd(uint8_t* аcmdx)
{
  uint8_t resp = sd_cmd(CMD55);
  if(resp > 1)
    return 0x00;

  resp = sd_cmd(аcmdx);
  return resp;
}


// Отправка команды CMD0
uint8_t SD_GoIdleState(void) {
    volatile uint8_t response;
    uint8_t cmd0[] = {0x40, 0x00, 0x00, 0x00, 0x00, 0x95};

    HAL_Delay(10);
    // 1. Снимаем CS и даем 10 байт (80 тактов) для инициализации чипа
    HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);
    for(uint8_t i = 0; i < 100; i++) {
        SPI_TransmitReceive(0xFF);
    }

    response = sd_cmd(cmd0);

    return response;
}

uint8_t sd_cmd8(void)
{
uint8_t cmd8[] = {0x48, 0x00, 0x00, 0x01, 0xAA, 0x87};
uint8_t r1;
uint8_t r7[4]; // Дополнительные 4 байта ответа

// 1. Активируем карту
HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_RESET);

// 2. Отправляем команду
HAL_SPI_Transmit(&hspi1, cmd8, 6, HAL_MAX_DELAY);

// 3. Ждем первый байт ответа (R1)
uint8_t retry = 0;
do {
    r1 = SPI_TransmitReceive(0xFF);
    retry++;
} while (r1 == 0xFF && retry < 10);

// 4. Если ответ 0x01, считываем остальные 4 байта (Response R7)
if (r1 == 0x01) 
    sd_get_r7(r7);

// 5. Деактивируем карту
HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);
SPI_TransmitReceive(0xFF); // Завершающие такты

return r7[3];
}

void sd_init()
{
  uint8_t r1;
  uint8_t r7[4];

  if(SD_GoIdleState() != SD_R1_IDLE_STATE)
  {
    return;
  }
  SPI_TransmitReceive(0xFF);

  if(sd_cmd8() != 0xAA)
  {
    return;
  }
  SPI_TransmitReceive(0xFF);

  do
  {
    r1 = sd_acmd(ACMD41);
  } while( r1 == 0x01);
  if(r1 > 0x00)
  {
    return;
  }
  SPI_TransmitReceive(0xFF);

  r1 = sd_cmd(CMD58);
  if(r1 > 1)
    return;
  sd_get_r7(r7);
  SPI_TransmitReceive(0xFF);

  if((r7[0] >> 6) & 0x01) {
    // Карта SDHC или SDXC (блочная адресация)
  } else {
    // Карта SDSC (байтовая адресация)
    r1 = sd_cmd(CMD16);
    SPI_TransmitReceive(0xFF);
    if (r1 & 0x80) return;
  }


}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_SPI1_Init();
  MX_FATFS_Init();
  /* USER CODE BEGIN 2 */

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  sd_init();

  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL2;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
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
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_128;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);

  /*Configure GPIO pin : PB0 */
  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

}

/* USER CODE BEGIN 4 */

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
