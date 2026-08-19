#include "flame.h"
#include <stdio.h>
#include "main.h"
#include <string.h>

/* External UART for debug */
extern UART_HandleTypeDef huart2;

/* ===============================================================
 * Flame_Init
 * =============================================================== */
void Flame_Init(void)
{
    char *msg = "Flame Sensor (KY-026) Initialized\r\n";
    HAL_UART_Transmit(&huart2, (uint8_t*)msg, strlen(msg), HAL_MAX_DELAY);
}

/* ===============================================================
 * Flame_ReadADC
 *   Reads a single sample from hadc1 (must be pre-selected to
 *   the flame channel ADC_CHANNEL_0 by the caller).
 * =============================================================== */
uint32_t Flame_ReadADC(void)
{
    HAL_ADC_Start(&hadc1);
    HAL_ADC_PollForConversion(&hadc1, 100);
    uint32_t value = HAL_ADC_GetValue(&hadc1);
    HAL_ADC_Stop(&hadc1);
    return value;
}

/* ===============================================================
 * Flame_GetPercentage
 *
 * KY-026 analog output:
 *   ADC HIGH (~4095) = NO flame  (sensor output voltage near VREF)
 *   ADC LOW  (~0)    = FLAME     (sensor output voltage drops)
 *
 * Formula: (4095 - adc) / 4095 * 100
 *   -> 0 %   = no flame
 *   -> 100 % = maximum flame
 *
 * NOTE: Do NOT invert this value again in main.c.
 * =============================================================== */
float Flame_GetPercentage(uint32_t adc)
{
    if (adc > 4095) adc = 4095;
    return (100.0f * (4095U - adc)) / 4095.0f;
}

/* ===============================================================
 * Flame_GetLevel  (industrial standard thresholds)
 *
 *   < 10 %  : NO FLAME
 *   10-29 % : WEAK FLAME
 *   30-59 % : NORMAL FLAME
 *   60-79 % : HIGH FLAME      <- Buzzer threshold
 *   >= 80 % : CRITICAL FIRE   <- Buzzer threshold
 * =============================================================== */
const char* Flame_GetLevel(float percent)
{
    if      (percent < 10.0f) return "NO FLAME";
    else if (percent < 30.0f) return "WEAK FLAME";
    else if (percent < 60.0f) return "NORMAL FLAME";
    else if (percent < 80.0f) return "HIGH FLAME";
    else                      return "CRITICAL FIRE";
}

/* ===============================================================
 * Flame_HandleAction  (kept for standalone use / legacy)
 *   Buzzer is controlled centrally in main.c.
 *   This function only drives the LD2 debug LED.
 * =============================================================== */
void Flame_HandleAction(float percent)
{
    if (percent >= 60.0f)
    {
        HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_SET);

        const char *lvl = (percent >= 80.0f)
                          ? "CRITICAL FIRE ALERT\r\n"
                          : "HIGH FLAME WARNING\r\n";
        HAL_UART_Transmit(&huart2, (uint8_t*)lvl, strlen(lvl), HAL_MAX_DELAY);
    }
    else
    {
        HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);
    }
}
