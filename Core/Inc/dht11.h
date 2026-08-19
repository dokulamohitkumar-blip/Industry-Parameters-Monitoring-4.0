
#ifndef DHT11_H
#define DHT11_H

#include "stm32f4xx_hal.h"

/* ================= CONFIG ================= */
#define DHT11_PORT GPIOA
#define DHT11_PIN  GPIO_PIN_6

/* ================= GLOBAL ================= */
extern TIM_HandleTypeDef htim1;

/* ================= FUNCTIONS ================= */
void DHT11_Init(void);
uint8_t DHT11_Read(void);
uint8_t DHT11_GetHumidity(void);

#endif
