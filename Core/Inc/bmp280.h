#ifndef BME280_H
#define BME280_H

#include "stm32f4xx_hal.h"

/* I2C Handle (defined in main.c) */
extern I2C_HandleTypeDef hi2c2;

/*
 * Device 7-bit address = 0x76 when SDO pin is GND.
 * Shifted left by 1 for STM32 HAL (8-bit format).
 */
#define BME280_ADDR  (0x76 << 1)   /* SDO=GND -> 0x76, HAL needs 8-bit form */

/* Sensor output data */
typedef struct
{
    float temperature;   /* degrees Celsius          */
    float pressure;      /* Pascals                  */
    float altitude;      /* metres above sea level   */
} BME280_Data;

/*
 * BME280_Init  - configure sensor and load calibration.
 *   Returns 1 on success, 0 if I2C communication fails or chip ID mismatch.
 */
uint8_t BME280_Init(void);

/*
 * BME280_ReadData - read and compensate one measurement.
 *   data  : pointer to BME280_Data struct (must not be NULL).
 *   Returns 1 on success, 0 on I2C error or unready data.
 */
uint8_t BME280_ReadData(BME280_Data *data);

#endif /* BME280_H */
