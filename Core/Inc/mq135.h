#ifndef __MQ135_H__
#define __MQ135_H__

#include "stm32f4xx_hal.h"

/* ADC Handle */
extern ADC_HandleTypeDef hadc1;

/* Public Variables */
extern float R0;

/* Function Prototypes */
void MQ135_Init(void);
uint32_t MQ135_ReadADC(void);
float MQ135_GetResistance(uint32_t adc);
float MQ135_GetRatio(float rs);

float MQ135_GetCO2(float ratio);
float MQ135_GetNH3(float ratio);
float MQ135_GetNOx(float ratio);
float MQ135_GetAlcohol(float ratio);
float MQ135_GetBenzene(float ratio);
float MQ135_GetSmoke(float ratio);

float MQ135_CalculateAirQuality(float co2, float nh3, float nox,
                                float alcohol, float benzene, float smoke);

const char* MQ135_GetAirQualityLevel(float aq);

void MQ135_Calibrate(void);

#endif
