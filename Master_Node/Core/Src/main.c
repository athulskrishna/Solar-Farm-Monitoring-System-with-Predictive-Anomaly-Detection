/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Solar Gateway (20W) - High-Speed Receiver & Sync
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"
#include "i2c.h"
#include "spi.h"
#include "usart.h"
#include "gpio.h"
#include "LoRa.h"
#include <string.h>
#include <stdio.h>

/* Private defines -----------------------------------------------------------*/
#define INA260_ADDR (0x40 << 1)
#define WIFI_SSID   "Athul"
#define WIFI_PASS   "12345678"
#define SERVER_IP   "10.252.100.148"
#define PORT        "8080"
#define TOTAL_NODES 2

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */
typedef struct {
    uint8_t  node_id;
    float    voltage;
    float    current;
    float    power;
} __attribute__((packed)) SolarData;

volatile SolarData node_storage[TOTAL_NODES];
volatile float local_voltage = 0.0f;
volatile float local_current = 0.0f;
volatile int lora_is_ready = 0;

// Non-blocking timer for cloud updates
uint32_t last_cloud_update = 0;
const uint32_t cloud_interval = 500; // Update Dashboard every 500ms

LoRa myLoRa;
uint8_t lora_rx_buf[64];
char cloud_frame[256];
/* USER CODE END PV */

/* Function Prototypes -------------------------------------------------------*/
void SystemClock_Config(void);
void Read_INA260(void);
void ESP_Init_WiFi(void);
void Send_To_Cloud(char* payload);

int main(void)
{
  HAL_Init();
  SystemClock_Config();

  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_SPI1_Init();
  MX_USART1_UART_Init();

  /* --- 1. LORA RESET & INIT --- */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
  HAL_Delay(50);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);
  HAL_Delay(100);

  myLoRa = newLoRa();
  myLoRa.hSPIx      = &hspi1;
  myLoRa.CS_port    = GPIOA;     myLoRa.CS_pin     = GPIO_PIN_4;
  myLoRa.reset_port = GPIOB;     myLoRa.reset_pin  = GPIO_PIN_0;
  myLoRa.DIO0_port  = GPIOA;     myLoRa.DIO0_pin   = GPIO_PIN_0;

  if(LoRa_init(&myLoRa) == LORA_OK) {
      lora_is_ready = 1;
      LoRa_startReceiving(&myLoRa);
  }

  /* --- 2. WIFI INIT --- */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_11, GPIO_PIN_SET);
  HAL_Delay(1000);
  ESP_Init_WiFi();

  /* --- 3. MAIN LOOP --- */
  while (1)
  {
    // A. INSTANT READ LOCAL SENSOR (20W Coordinator)
    Read_INA260();
    node_storage[0].node_id = 0;
    node_storage[0].voltage = local_voltage;
    node_storage[0].current = local_current;
    node_storage[0].power   = local_voltage * local_current;

    // B. INSTANT CHECK LORA (Remote 10W Panel)
    if(lora_is_ready)
    {
        // Receive check happens every loop cycle (no delay)
        int packetSize = LoRa_receive(&myLoRa, lora_rx_buf, 64);
        if(packetSize >= sizeof(SolarData))
        {
            SolarData temp;
            memcpy(&temp, (void*)lora_rx_buf, sizeof(SolarData));
            if(temp.node_id == 1) {
                node_storage[1] = temp; // Stores updated 10W data
            }
        }
    }

    // C. NON-BLOCKING DASHBOARD UPDATE (500ms sync)
    if(HAL_GetTick() - last_cloud_update >= cloud_interval)
    {
        sprintf(cloud_frame, "N0_20W:%.2f,%.2f,%.2f|N1_10W:%.2f,%.2f,%.2f\r\n",
                node_storage[0].voltage, node_storage[0].current, node_storage[0].power,
                node_storage[1].voltage, node_storage[1].current, node_storage[1].power);

        Send_To_Cloud(cloud_frame);
        last_cloud_update = HAL_GetTick();
    }

    // No HAL_Delay(2000) anymore.
    // Small delay only for CPU stability.
    HAL_Delay(1);
  }
}

/* --- HELPER FUNCTIONS --- */

void Send_To_Cloud(char* payload) {
    char cmd[128];
    int len = strlen(payload);

    // Optimized timeouts for high-speed transmission
    sprintf(cmd, "AT+CIPSTART=\"TCP\",\"%s\",%s\r\n", SERVER_IP, PORT);
    HAL_UART_Transmit(&huart1, (uint8_t*)cmd, strlen(cmd), 300);
    HAL_Delay(50);

    sprintf(cmd, "AT+CIPSEND=%d\r\n", len);
    HAL_UART_Transmit(&huart1, (uint8_t*)cmd, strlen(cmd), 100);
    HAL_Delay(20);

    HAL_UART_Transmit(&huart1, (uint8_t*)payload, len, 500);
    HAL_Delay(50);

    HAL_UART_Transmit(&huart1, (uint8_t*)"AT+CIPCLOSE\r\n", 13, 100);
}

void ESP_Init_WiFi(void) {
    char wifi_cmd[128];
    HAL_UART_Transmit(&huart1, (uint8_t*)"AT+CWMODE=1\r\n", 13, 500);
    HAL_Delay(500);

    sprintf(wifi_cmd, "AT+CWJAP=\"%s\",\"%s\"\r\n", WIFI_SSID, WIFI_PASS);
    HAL_UART_Transmit(&huart1, (uint8_t*)wifi_cmd, strlen(wifi_cmd), 5000);
    HAL_Delay(1000);
}

void Read_INA260(void) {
    uint8_t data[2];
    int16_t val;
    // Fast I2C read with short timeout
    if(HAL_I2C_Mem_Read(&hi2c1, INA260_ADDR, 0x02, 1, data, 2, 20) == HAL_OK) {
        val = (data[0] << 8) | data[1];
        local_voltage = val * 0.00125f;
    }
    if(HAL_I2C_Mem_Read(&hi2c1, INA260_ADDR, 0x01, 1, data, 2, 20) == HAL_OK) {
        val = (data[0] << 8) | data[1];
        local_current = val * 0.00125f;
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
