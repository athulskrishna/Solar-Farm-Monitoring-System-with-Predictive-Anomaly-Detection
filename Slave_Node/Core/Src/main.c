/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Solar Node 1 (10W) - High-Speed Transmitter
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"
#include "i2c.h"
#include "spi.h"
#include "gpio.h"
#include "LoRa.h"
#include <stdio.h>
#include <string.h>

/* Private defines -----------------------------------------------------------*/
#define INA260_ADDR (0x40 << 1)
#define REG_CONFIG  0x00
#define REG_CURRENT 0x01
#define REG_VOLTAGE 0x02

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */
volatile float voltage_V = 0.0f;
volatile float current_A = 0.0f;
volatile uint32_t tx_counter = 0;

// Non-blocking timer variables
uint32_t last_tx_time = 0;
const uint32_t tx_interval = 500; // Transmit every 500ms (0.5 seconds)

LoRa myLoRa;
volatile int lora_is_ready = 0;

// EXACT MATCH with Receiver Struct
typedef struct {
    uint8_t  node_id;
    float    voltage;
    float    current;
    float    power;
} __attribute__((packed)) SolarData;

SolarData myData;
/* USER CODE END PV */

/* Function Prototypes */
void SystemClock_Config(void);
void Read_INA260(void);

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* MCU Configuration--------------------------------------------------------*/
  HAL_Init();
  SystemClock_Config();

  /* 1. Reset I2C Bus to prevent hangs and "0.00" issues */
  __HAL_RCC_I2C1_FORCE_RESET();
  HAL_Delay(10);
  __HAL_RCC_I2C1_RELEASE_RESET();

  /* 2. Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_SPI1_Init();

  /* USER CODE BEGIN 2 */
  // --- A. INA260 INITIALIZATION ---
  uint8_t init_cmd[] = {0x61, 0x27};
  HAL_I2C_Mem_Write(&hi2c1, INA260_ADDR, REG_CONFIG, 1, init_cmd, 2, 100);
  HAL_Delay(50);

  // --- B. LORA PIN CONFIGURATION ---
  myLoRa = newLoRa();
  myLoRa.hSPIx      = &hspi1;
  myLoRa.CS_port    = GPIOA;     myLoRa.CS_pin     = GPIO_PIN_4;
  myLoRa.reset_port = GPIOB;     myLoRa.reset_pin  = GPIO_PIN_0;
  myLoRa.DIO0_port  = GPIOA;     myLoRa.DIO0_pin   = GPIO_PIN_0;

  // Manual Reset of LoRa chip before Init
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
  HAL_Delay(10);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);
  HAL_Delay(50);

  if (LoRa_init(&myLoRa) == LORA_OK) {
      lora_is_ready = 1;
  }
  /* USER CODE END 2 */

  /* Infinite loop */
  while (1)
  {
      // 1. READ SENSOR CONSTANTLY (Instant updates for Live Expressions)
      Read_INA260();

      // 2. NON-BLOCKING TRANSMISSION TIMER
      if (HAL_GetTick() - last_tx_time >= tx_interval)
      {
          if (lora_is_ready) {
              myData.node_id = 1; // Correct ID for the 10W Remote Panel
              myData.voltage = voltage_V;
              myData.current = current_A;
              myData.power   = voltage_V * current_A;

              // Use a shorter timeout for higher frequency
              if(LoRa_transmit(&myLoRa, (uint8_t*)&myData, sizeof(SolarData), 100) == 1) {
                  tx_counter++;
              }
          }
          last_tx_time = HAL_GetTick();
      }

      // NO HAL_DELAY HERE. This allows the CPU to process
      // internal tasks and sense values without lag.
  }
}

/* --- Helper Functions --- */

void Read_INA260(void) {
    uint8_t v_buf[2], i_buf[2];
    int16_t v_raw, i_raw;

    // Read Voltage - Use short timeout to avoid blocking
    if (HAL_I2C_Mem_Read(&hi2c1, INA260_ADDR, REG_VOLTAGE, 1, v_buf, 2, 50) == HAL_OK) {
        v_raw = (v_buf[0] << 8) | v_buf[1];
        voltage_V = v_raw * 0.00125f;
    }

    // Read Current - Use short timeout to avoid blocking
    if (HAL_I2C_Mem_Read(&hi2c1, INA260_ADDR, REG_CURRENT, 1, i_buf, 2, 50) == HAL_OK) {
        i_raw = (i_buf[0] << 8) | i_buf[1];
        current_A = i_raw * 0.00125f;
    }
}

void SystemClock_Config(void) {
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI48;
  RCC_OscInitStruct.HSI48State = RCC_HSI48_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  HAL_RCC_OscConfig(&RCC_OscInitStruct);

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI48;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1);

  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_USART1|RCC_PERIPHCLK_I2C1;
  PeriphClkInit.Usart1ClockSelection = RCC_USART1CLKSOURCE_PCLK1;
  PeriphClkInit.I2c1ClockSelection = RCC_I2C1CLKSOURCE_SYSCLK;
  HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit);
}

void Error_Handler(void) {
  __disable_irq();
  while (1) {}
}
