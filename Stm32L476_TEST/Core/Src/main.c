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


/* STM32L476 UART Communication with FIFO Buffer
 * Generated with STM32CubeMX, add this code to main.c
 *
 * Configuration in CubeMX:
 * - Enable USART1 (or your choice)
 * - Baud Rate: 115200 (to match ESP8266 SoftwareSerial)
 * - Word Length: 8 Bits
 * - Stop Bits: 1
 * - Parity: None
 * - Enable USART2 global interrupt
 *
 * Connections:
 * - STM32 TX (PA2) -> ESP8266 RX (D7/GPIO13)
 * - STM32 RX (PA3) -> ESP8266 TX (D8/GPIO15)
 * - GND -> GND
 */



/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <string.h>
#include <stdbool.h>
#include <stdio.h>
#include "lm75.h"
#include "eeprom_at24c64.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
#define u8	uint8_t
#define s8	int8_t
#define u16	uint16_t
#define s16	int16_t

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* ===================== ===================== */
/* USER CODE BEGIN PD */
#define FIFO_SIZE 256
/* USER CODE END PD */

/* USER CODE BEGIN PV */
// FIFO Structure
typedef struct {
  uint8_t buffer[FIFO_SIZE];
  volatile uint16_t head;
  volatile uint16_t tail;
  volatile uint16_t count;
} FIFO_t;

FIFO_t rxFifo = {0};
FIFO_t txFifo = {0};

uint8_t rxByte;
volatile uint8_t txBusy = 0;

// Command buffer
char cmdBuffer[64];
uint8_t cmdIndex = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
uint8_t FIFO_Push(FIFO_t *fifo, uint8_t data);
uint8_t FIFO_Pop(FIFO_t *fifo, uint8_t *data);
uint16_t FIFO_Available(FIFO_t *fifo);
void UART_SendFromFIFO(void);

void ProcessCommand(char *cmd);
void SendResponse(const char *msg);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
// FIFO Push
uint8_t FIFO_Push(FIFO_t *fifo, uint8_t data) {
  if (fifo->count >= FIFO_SIZE) return 0;

  fifo->buffer[fifo->head] = data;
  fifo->head = (fifo->head + 1) % FIFO_SIZE;
  fifo->count++;
  return 1;
}

// FIFO Pop
uint8_t FIFO_Pop(FIFO_t *fifo, uint8_t *data) {
  if (fifo->count == 0) return 0;

  *data = fifo->buffer[fifo->tail];
  fifo->tail = (fifo->tail + 1) % FIFO_SIZE;
  fifo->count--;
  return 1;
}

// Get FIFO available count
uint16_t FIFO_Available(FIFO_t *fifo) {
  return fifo->count;
}

// Start TX from FIFO
void UART_SendFromFIFO(void) {
  if (!txBusy && txFifo.count > 0) {
    uint8_t data;
    if (FIFO_Pop(&txFifo, &data)) {
      txBusy = 1;
      HAL_UART_Transmit_IT(&huart1, &data, 1);
    }
  }
}

// UART RX Complete Callback
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
  if (huart->Instance == USART1) {
    FIFO_Push(&rxFifo, rxByte);
    // Restart RX interrupt
    HAL_UART_Receive_IT(&huart1, &rxByte, 1);
  }
}

// UART TX Complete Callback
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart) {
  if (huart->Instance == USART1) {
    txBusy = 0;
    UART_SendFromFIFO();
  }
}

// Send response message
void SendResponse(const char *msg) {
  for (int i = 0; i < strlen(msg); i++) {
    FIFO_Push(&txFifo, msg[i]);
  }
  UART_SendFromFIFO();
}

// Process received command
void ProcessCommand(char *cmd) {
  char response[64];

  if (strcmp(cmd, "LED_ON") == 0) {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET); // LED on PA5
    SendResponse("OK: LED ON\r\n");
  }
  else if (strcmp(cmd, "LED_OFF") == 0) {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
    SendResponse("OK: LED OFF\r\n");
  }
  else if (strcmp(cmd, "STATUS") == 0) {
    sprintf(response, "STM32 OK | RX FIFO: %d | TX FIFO: %d\r\n",
            FIFO_Available(&rxFifo), FIFO_Available(&txFifo));
    SendResponse(response);
  }
  else if (strcmp(cmd, "PING") == 0) {
    SendResponse("PONG\r\n");
  }
  else if (strcmp(cmd, "TEMP") == 0) {
    sprintf(response, "Temperature: 25.5C\r\n"); // Example
    SendResponse(response);
  }
  else {
    sprintf(response, "Unknown command: %s\r\n", cmd);
    SendResponse(response);
  }
}

// Redirect printf() → UART2
int __io_putchar(int ch)
{
    uint8_t c = ch;
    HAL_UART_Transmit(&huart2, &c, 1, HAL_MAX_DELAY);
    return ch;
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
  MX_USART2_UART_Init();
  MX_USART1_UART_Init();
  MX_I2C1_Init();
  MX_I2C2_Init();
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */
  // Timer2
  HAL_TIM_Base_Start_IT(&htim2);   // <— WICHTIG
  //==========i2c=============================
  LM75_Handle lm75;
  LM75_Init(&lm75, &hi2c1, 0x48);


  // test für lm75==============================
  // Probe:
  if (HAL_I2C_IsDeviceReady(&hi2c1, (0x48<<1), 3, 100) == HAL_OK) {
      printf("✅ LM75 (0x48) bereit\r\n");
  } else {
      printf("❌ LM75 (0x48) NICHT bereit\r\n");
  }

  // test für EEPROM==============================
  // Prüfen, ob EEPROM antwortet
  if (HAL_I2C_IsDeviceReady(&hi2c2, EEPROM_ADDR_8B, 3, 100) == HAL_OK) {
      printf("✅ EEPROM (0x50) antwortet!\r\n");
  } else {
      printf("❌ EEPROM antwortet NICHT!\r\n");
  }

  // (Optional) Teststring schreiben
  EEPROM_WriteText(0x0100, "Hello from STM32 via I2C2!");

  // Gelesene Daten an PuTTY ausgeben:
  printf("Dump ab 0x0100 (64 Bytes):\r\n");
  EEPROM_PrintBlock(0x0100, 64);

  //
  uint8_t testdata[4] = {1, 2, 3, 4};
  HAL_StatusTypeDef st = HAL_I2C_Mem_Write(
      &hi2c2, 0x50 << 1,
      0x0000, I2C_MEMADD_SIZE_16BIT,
      testdata, 4, HAL_MAX_DELAY);

  printf("Write status: %d\r\n", st);

  // --- Dein Code ---
  AT24C64_Demo();          // Test
  // ------------------

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */


//====UART=================================
//  char msg[64];
//  uint32_t lastSend = 0;
//  uint32_t lastStatus = 0;


  // Start UART RX interrupt
  HAL_UART_Receive_IT(&huart1, &rxByte, 1);

  SendResponse("STM32L476 Ready\r\n");
  SendResponse("Commands: LED_ON, LED_OFF, STATUS, PING, TEMP\r\n");

  while (1)
  {
   /* USER CODE BEGIN WHILE */
	//==============================================
	 // Process received data from RX FIFO
	 uint8_t rxData;
	 if (FIFO_Pop(&rxFifo, &rxData)) {
	   // Build command string until newline or carriage return
	   if (rxData == '\n' || rxData == '\r') {
		 if (cmdIndex > 0) {
		   cmdBuffer[cmdIndex] = '\0'; // Null terminate
		   ProcessCommand(cmdBuffer);
		   cmdIndex = 0; // Reset buffer
		 }
	   }
	   else if (cmdIndex < sizeof(cmdBuffer) - 1) {
		 cmdBuffer[cmdIndex++] = rxData;
	   }
	 }

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */


	  HAL_Delay(20000);

	  // Tell LM75 need to read from the Temperature register
	  float tC;
	  if (LM75_ReadTemperatureC(&lm75, &tC) == HAL_OK) {
		  u8 tC8= (u8)tC;
	     // printf("T = %.3f C\r\n", tC);     // fester Format-String!
	      printf("T = %d C\r\n", tC8);     // fester Format-String!
	  } else {
	      printf("LM75: I2C Read Error! ISR=0x%08lX Err=0x%lX\r\n",
	             hi2c1.Instance->ISR, hi2c1.ErrorCode);
	  }

	  // Timer2 aller 3 Sekunden Toggle den Led
	  // no need durch Interrupt

  }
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

  /** Configure the main internal regulator output voltage
  */
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 10;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV7;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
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

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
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
#ifdef USE_FULL_ASSERT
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
