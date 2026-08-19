#include "mq135.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* ================= CONFIG ================= */
#define RL       10.0f   /* Load resistance in kΩ */
#define ADC_MAX  4095.0f
#define VREF     3.3f

/*
 * R0: sensor resistance in clean air (calibrated at startup).
 * Initial value 10 kΩ is the typical factory default.
 */
float R0 = 10.0f;

/* UART for debug */
extern UART_HandleTypeDef huart2;

/* ===============================================================
 * MQ135_ReadADC
 *   Averages 20 samples for a stable reading.
 *   Caller must pre-select ADC_CHANNEL_1 (PA1) before calling.
 * =============================================================== */
uint32_t MQ135_ReadADC(void)
{
    uint32_t sum = 0;

    for (int i = 0; i < 20; i++)
    {
        HAL_ADC_Start(&hadc1);
        HAL_ADC_PollForConversion(&hadc1, 100);
        sum += HAL_ADC_GetValue(&hadc1);
        HAL_ADC_Stop(&hadc1);
        HAL_Delay(5);
    }

    return sum / 20;
}

/* ===============================================================
 * MQ135_GetResistance
 *   Rs = (VREF - Vout) * RL / Vout
 *   Returns -1 on invalid ADC (saturated or near-zero voltage).
 * =============================================================== */
float MQ135_GetResistance(uint32_t adc)
{
    if (adc < 50) return -1.0f;   /* ADC too low -> near short */

    float voltage = ((float)adc / ADC_MAX) * VREF;
    if (voltage <= 0.01f) return -1.0f;

    /* Prevent divide-by-zero / negative resistance */
    if (voltage >= VREF) return -1.0f;

    return (VREF - voltage) * RL / voltage;
}

/* ===============================================================
 * MQ135_GetRatio  (Rs / R0)
 * =============================================================== */
float MQ135_GetRatio(float rs)
{
    if (rs <= 0.0f || R0 <= 0.0f) return -1.0f;
    return rs / R0;
}

/* ===============================================================
 * Gas concentration functions (power-law curve fit)
 * Approximate - calibrate against certified reference gas for
 * production use.
 * =============================================================== */
static float safeLog(float x)
{
    return (x > 0.0f) ? log10f(x) : 0.0f;
}

float MQ135_GetCO2    (float r) { return (r<=0)?0:powf(10,(safeLog(r)-0.42f)/-0.36f); }
float MQ135_GetNH3    (float r) { return (r<=0)?0:powf(10,(safeLog(r)-0.30f)/-0.45f); }
float MQ135_GetNOx    (float r) { return (r<=0)?0:powf(10,(safeLog(r)-0.25f)/-0.35f); }
float MQ135_GetAlcohol(float r) { return (r<=0)?0:powf(10,(safeLog(r)-0.50f)/-0.40f); }
float MQ135_GetBenzene(float r) { return (r<=0)?0:powf(10,(safeLog(r)-0.60f)/-0.38f); }
float MQ135_GetSmoke  (float r) { return (r<=0)?0:powf(10,(safeLog(r)-0.20f)/-0.30f); }

/* ===============================================================
 * MQ135_CalculateAirQuality
 *
 * Weighted composite score 0-100 (100 = cleanest).
 * Weights: CO2=25%, NH3=15%, NOx=15%, Alcohol=15%,
 *          Benzene=15%, Smoke=15%  => total = 100%
 * =============================================================== */
static float normalize(float value, float clean, float polluted)
{
    if (value <= clean)    return 100.0f;
    if (value >= polluted) return 0.0f;
    return 100.0f * (polluted - value) / (polluted - clean);
}

float MQ135_CalculateAirQuality(float co2,     float nh3,
                                float nox,     float alcohol,
                                float benzene, float smoke)
{
    return normalize(co2,     400.0f,  2000.0f) * 0.25f
         + normalize(nh3,     5.0f,    100.0f)  * 0.15f
         + normalize(nox,     0.05f,   5.0f)    * 0.15f
         + normalize(alcohol, 0.1f,    10.0f)   * 0.15f
         + normalize(benzene, 0.05f,   5.0f)    * 0.15f
         + normalize(smoke,   0.1f,    10.0f)   * 0.15f;
}

/* ===============================================================
 * MQ135_GetAirQualityLevel
 * =============================================================== */
const char* MQ135_GetAirQualityLevel(float aq)
{
    if      (aq >= 90.0f) return "EXCELLENT";
    else if (aq >= 75.0f) return "GOOD";
    else if (aq >= 50.0f) return "MODERATE";
    else if (aq >= 25.0f) return "POOR";
    else                  return "VERY BAD";
}

/* ===============================================================
 * MQ135_Calibrate
 *   Measures Rs over 50 samples and derives R0 assuming clean air
 *   (Rs_clean / R0 = 3.6 for MQ-135 in clean air).
 *   Caller must switch ADC to CHANNEL_1 before calling.
 * =============================================================== */
void MQ135_Calibrate(void)
{
    float    rs_sum = 0.0f;
    int      valid  = 0;
    char     buf[80];

    for (int i = 0; i < 50; i++)
    {
        uint32_t adc = MQ135_ReadADC();
        float    r   = MQ135_GetResistance(adc);

        if (r > 0.0f)
        {
            rs_sum += r;
            valid++;
        }
        HAL_Delay(100);
    }

    if (valid > 0)
    {
        float rs_avg = rs_sum / (float)valid;
        R0 = rs_avg / 3.6f;
    }

    snprintf(buf, sizeof(buf), "MQ135 Calibrated R0=%.2f kOhm\r\n", R0);
    HAL_UART_Transmit(&huart2, (uint8_t*)buf, strlen(buf), HAL_MAX_DELAY);
}

/* ===============================================================
 * MQ135_Init
 *   60-second warm-up then calibrate.
 *   Call this BEFORE the main loop. ADC must be on CHANNEL_1.
 * =============================================================== */
void MQ135_Init(void)
{
    /* Warm-up delay: 60 seconds (datasheet requirement) */
    /*for (int i = 60; i > 0; i--)
    {
        char buf[40];
        snprintf(buf, sizeof(buf), "MQ135 warm-up: %2d s remaining\r\n", i);
        HAL_UART_Transmit(&huart2, (uint8_t*)buf, strlen(buf), HAL_MAX_DELAY);
        HAL_Delay(1000);
    }*/
	HAL_Delay(1000);
    MQ135_Calibrate();
}
