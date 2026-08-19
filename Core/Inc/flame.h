#ifndef FLAME_H
#define FLAME_H


#include "stm32f4xx_hal.h"

/* Extern Handles */
extern ADC_HandleTypeDef hadc1;

/* Function Prototypes */
void Flame_Init(void);
uint32_t Flame_ReadADC(void);
float Flame_GetPercentage(uint32_t adc);
const char* Flame_GetLevel(float percent);
void Flame_HandleAction(float percent);

#endif
