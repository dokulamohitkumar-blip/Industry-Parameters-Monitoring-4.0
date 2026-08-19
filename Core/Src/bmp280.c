#include "bmp280.h"
#include <math.h>

/* Calibration Data */
static uint16_t dig_T1, dig_P1;
static int16_t  dig_T2, dig_T3;
static int16_t  dig_P2, dig_P3, dig_P4, dig_P5,
                dig_P6, dig_P7, dig_P8, dig_P9;

static int32_t t_fine;

/* ----------------------------------------------------------------
 * LOW LEVEL I2C
 * Returns HAL_OK (0) on success, non-zero on failure.
 * ---------------------------------------------------------------- */
static HAL_StatusTypeDef BME280_Write(uint8_t reg, uint8_t data)
{
    uint8_t buf[2] = {reg, data};
    return HAL_I2C_Master_Transmit(&hi2c2, BME280_ADDR, buf, 2, 100);
}

static HAL_StatusTypeDef BME280_Read(uint8_t reg, uint8_t *buf, uint8_t len)
{
    HAL_StatusTypeDef st;
    st = HAL_I2C_Master_Transmit(&hi2c2, BME280_ADDR, &reg, 1, 100);
    if (st != HAL_OK) return st;
    return HAL_I2C_Master_Receive(&hi2c2, BME280_ADDR | 0x01, buf, len, 100);
}

/* ----------------------------------------------------------------
 * BME280_Init
 * Returns 1 on success, 0 on I2C failure.
 * ---------------------------------------------------------------- */
uint8_t BME280_Init(void)
{
    uint8_t calib[24];
    uint8_t chip_id = 0;

    /* Verify chip ID (0x60 for BME280) */
    if (BME280_Read(0xD0, &chip_id, 1) != HAL_OK) return 0;
    if (chip_id != 0x60) return 0;

    /* Read calibration block 1 (0x88 .. 0x9F = 24 bytes) */
    if (BME280_Read(0x88, calib, 24) != HAL_OK) return 0;

    dig_T1 = (uint16_t)((calib[1] << 8) | calib[0]);
    dig_T2 = (int16_t) ((calib[3] << 8) | calib[2]);
    dig_T3 = (int16_t) ((calib[5] << 8) | calib[4]);

    dig_P1 = (uint16_t)((calib[7]  << 8) | calib[6]);
    dig_P2 = (int16_t) ((calib[9]  << 8) | calib[8]);
    dig_P3 = (int16_t) ((calib[11] << 8) | calib[10]);
    dig_P4 = (int16_t) ((calib[13] << 8) | calib[12]);
    dig_P5 = (int16_t) ((calib[15] << 8) | calib[14]);
    dig_P6 = (int16_t) ((calib[17] << 8) | calib[16]);
    dig_P7 = (int16_t) ((calib[19] << 8) | calib[18]);
    dig_P8 = (int16_t) ((calib[21] << 8) | calib[20]);
    dig_P9 = (int16_t) ((calib[23] << 8) | calib[22]);

    /* Configure:
     *   ctrl_meas (0xF4): osrs_t=001 (x1), osrs_p=001 (x1), mode=11 (normal)
     *   config    (0xF5): t_sb=101 (1000 ms), filter=000 (off)
     */
    if (BME280_Write(0xF4, 0x27) != HAL_OK) return 0;
    if (BME280_Write(0xF5, 0xA0) != HAL_OK) return 0;

    HAL_Delay(100); /* let first measurement complete */
    return 1;
}

/* ----------------------------------------------------------------
 * BME280_ReadData
 * Returns 1 on success, 0 on I2C failure or invalid data.
 * ---------------------------------------------------------------- */
uint8_t BME280_ReadData(BME280_Data *data)
{
    if (data == NULL) return 0;

    uint8_t buf[6];
    if (BME280_Read(0xF7, buf, 6) != HAL_OK) return 0;

    /* Raw ADC values (20-bit) */
    int32_t adc_p = (int32_t)(((uint32_t)buf[0] << 12) |
                               ((uint32_t)buf[1] << 4)  |
                               ((uint32_t)buf[2] >> 4));

    int32_t adc_t = (int32_t)(((uint32_t)buf[3] << 12) |
                               ((uint32_t)buf[4] << 4)  |
                               ((uint32_t)buf[5] >> 4));

    /* Guard against sensor not ready (0x80000) */
    if (adc_t == 0x80000 || adc_p == 0x80000) return 0;

    /* -------- TEMPERATURE (Bosch compensation, floating-point) -------- */
    float var1 = (((float)adc_t / 16384.0f) -
                  ((float)dig_T1 / 1024.0f)) * (float)dig_T2;

    float var2 = ((((float)adc_t / 131072.0f) -
                   ((float)dig_T1 / 8192.0f)) *
                  (((float)adc_t / 131072.0f) -
                   ((float)dig_T1 / 8192.0f))) * (float)dig_T3;

    t_fine = (int32_t)(var1 + var2);
    data->temperature = (var1 + var2) / 5120.0f;

    /* -------- PRESSURE (Bosch compensation, floating-point) -------- */
    float pvar1 = ((float)t_fine / 2.0f) - 64000.0f;
    float pvar2 = pvar1 * pvar1 * (float)dig_P6 / 32768.0f;
    pvar2 = pvar2 + pvar1 * (float)dig_P5 * 2.0f;
    pvar2 = (pvar2 / 4.0f) + ((float)dig_P4 * 65536.0f);
    pvar1 = ((float)dig_P3 * pvar1 * pvar1 / 524288.0f +
              (float)dig_P2 * pvar1) / 524288.0f;
    pvar1 = (1.0f + pvar1 / 32768.0f) * (float)dig_P1;

    float pressure = 0.0f;
    if (pvar1 != 0.0f)
    {
        pressure = 1048576.0f - (float)adc_p;
        pressure = (pressure - (pvar2 / 4096.0f)) * 6250.0f / pvar1;
        pvar1 = (float)dig_P9 * pressure * pressure / 2147483648.0f;
        pvar2 = pressure * (float)dig_P8 / 32768.0f;
        pressure = pressure + (pvar1 + pvar2 + (float)dig_P7) / 16.0f;
    }
    data->pressure = pressure;

    /* -------- ALTITUDE (barometric formula, sea-level = 101325 Pa) -------- */
    if (pressure > 0.0f)
        data->altitude = 44330.0f *
            (1.0f - powf(pressure / 101325.0f, 0.1903f));
    else
        data->altitude = 0.0f;

    return 1; /* success */
}
