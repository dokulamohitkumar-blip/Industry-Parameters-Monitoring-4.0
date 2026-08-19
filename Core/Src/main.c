/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Smart Industrial Parameters Measurement
  *                   Sensors: BME280, DHT11, MQ135, Flame KY-026,
  *                             SW-420 Vibration, 16x2 LCD, Buzzer, WE10 WiFi
  ******************************************************************************
  * Copyright (c) 2026 STMicroelectronics. All rights reserved.
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */
#include "buzzer.h"
#include "we10.h"
#include "lcd.h"
#include "vibration.h"
#include "flame.h"
#include "mq135.h"
#include "bmp280.h"
#include "dht11.h"
#include <stdio.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define FLAME_NO_FIRE_ADC   1200
#define FLAME_FIRE_ADC      500
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;
I2C_HandleTypeDef hi2c1;
I2C_HandleTypeDef hi2c2;
TIM_HandleTypeDef htim1;
UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
BME280_Data bme_data;
char        lcd_line1[17];
char        lcd_line2[17];
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_ADC1_Init(void);
static void MX_I2C1_Init(void);
static void MX_I2C2_Init(void);
static void MX_TIM1_Init(void);
static void MX_USART1_UART_Init(void);

/* USER CODE BEGIN PFP */
static void ADC_SelectChannel(uint32_t channel);
static void LCD_ShowScreen(uint8_t screen,
                           uint8_t humidity,
                           BME280_Data *bme,
                           float aq,
                           float flame_pct,
                           const char *flame_str,
                           uint32_t vib,
                           const char *vib_str,
                           uint8_t buzzer);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* ============================================================
 * HELPER: Switch ADC1 channel at runtime
 *   MQ135 -> ADC_CHANNEL_1 (PA1)
 *   Flame -> ADC_CHANNEL_0 (PA0)
 * ============================================================ */
static void ADC_SelectChannel(uint32_t channel)
{
    ADC_ChannelConfTypeDef sConfig = {0};
    sConfig.Channel      = channel;
    sConfig.Rank         = 1;
    sConfig.SamplingTime = ADC_SAMPLETIME_84CYCLES;
    HAL_ADC_ConfigChannel(&hadc1, &sConfig);
}

/* ============================================================
 * HELPER: LCD rotating display
 *   Screen 0 -> Humidity / Temp
 *   Screen 1 -> Pressure / Altitude
 *   Screen 2 -> Air Quality
 *   Screen 3 -> Flame (detailed level on LCD; YES/NO goes to cloud)
 *   Screen 4 -> Vibration / Buzzer
 * ============================================================ */
static void LCD_ShowScreen(uint8_t      screen,
                           uint8_t      humidity,
                           BME280_Data *bme,
                           float        aq,
                           float        flame_pct,
                           const char  *flame_str,
                           uint32_t     vib,
                           const char  *vib_str,
                           uint8_t      buzzer)
{
    lcd_clear();

    switch (screen)
    {
        case 0:
            snprintf(lcd_line1, 17, "Humidity: %d %%",  humidity);
            snprintf(lcd_line2, 17, "Temp: %.1f C",      bme->temperature);
            break;

        case 1:
            snprintf(lcd_line1, 17, "Pres:%.0fPa",       bme->pressure);
            snprintf(lcd_line2, 17, "Alt: %.1f m",        bme->altitude);
            break;

        case 2:
            snprintf(lcd_line1, 17, "Air Quality");
            snprintf(lcd_line2, 17, "AQ: %.1f %%",        aq);
            break;

        case 3:
            snprintf(lcd_line1, 17, "Flame: %.1f%%",      flame_pct);
            snprintf(lcd_line2, 17, "%.12s",              flame_str);
            break;

        case 4:
            snprintf(lcd_line1, 17, "Vib:%lu %.8s",       vib, vib_str);
            snprintf(lcd_line2, 17, "Buzzer: %s",         buzzer ? "ON" : "OFF");
            break;

        default:
            break;
    }

    lcd_set_cursor(0, 0);
    lcd_send_string(lcd_line1);
    lcd_set_cursor(1, 0);
    lcd_send_string(lcd_line2);
}

/* USER CODE END 0 */

/* ============================================================
 * MAIN
 * ============================================================ */
int main(void)
{
    /* USER CODE BEGIN 1 */
    /* USER CODE END 1 */

    /* MCU Configuration ---------------------------------------------------- */
    HAL_Init();

    /* USER CODE BEGIN Init */
    /* USER CODE END Init */

    SystemClock_Config();

    /* USER CODE BEGIN SysInit */
    /* USER CODE END SysInit */

    MX_GPIO_Init();
    MX_USART2_UART_Init();
    MX_ADC1_Init();
    MX_I2C1_Init();
    MX_I2C2_Init();
    MX_TIM1_Init();
    MX_USART1_UART_Init();

    /* USER CODE BEGIN 2 */

    /* Start microsecond timer for DHT11 */
    HAL_TIM_Base_Start(&htim1);

    /* Sensor Init */
    DHT11_Init();
    BME280_Init();

    {
        const char *s = "MQ135 warming up (60s)...\r\n";
        HAL_UART_Transmit(&huart2, (uint8_t *)s, strlen(s), HAL_MAX_DELAY);
    }

    /*
     * Switch ADC to MQ135 channel (PA1 / CH1) before MQ135_Init
     * so that the 60-second calibration reads the correct pin.
     */
    ADC_SelectChannel(ADC_CHANNEL_1);
    MQ135_Init();   /* blocks 60 s internally, then calibrates */

    Flame_Init();
    Vibration_Init();
    Buzzer_Init();

    lcd_init();
    HAL_Delay(100);
    lcd_clear();

    WE10_Init(&huart1, &huart2);
    WE10_Connect(WIFI_SSID, WIFI_PASS);
    MQTT_Connect();

    {
        const char *s = "Boot complete. Starting loop.\r\n";
        HAL_UART_Transmit(&huart2, (uint8_t *)s, strlen(s), HAL_MAX_DELAY);
    }

    HAL_Delay(1000);

    /* USER CODE END 2 */

    /* ============================================================
     * MAIN LOOP
     * ============================================================ */
    /* USER CODE BEGIN WHILE */
    uint8_t lcd_screen = 0;

    while (1)
    {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

        char msg[512];  /* 512 bytes: safe for full sensor data snprintf */

        /* =============================================================
         * 1. DHT11
         *    Try up to 3 times; fall back to last known good value.
         * ============================================================= */
        static uint8_t last_humidity = 0; /* persists across iterations */
        uint8_t humidity = last_humidity;
        uint8_t dht_ok   = 0;

        for (uint8_t i = 0; i < 3; i++)
        {
            if (DHT11_Read() == 1)
            {
                humidity      = DHT11_GetHumidity();
                last_humidity = humidity;
                dht_ok        = 1;
                break;
            }
            HAL_Delay(1000);
        }

        if (!dht_ok)
        {
            const char *warn = "WARN: DHT11 failed, using last value\r\n";
            HAL_UART_Transmit(&huart2, (uint8_t *)warn, strlen(warn), HAL_MAX_DELAY);
        }

        /* =============================================================
         * 2. BME280
         *    Fall back to last known good value on read failure.
         * ============================================================= */
        static BME280_Data last_bme = {0}; /* persists across iterations */

        if (BME280_ReadData(&bme_data))
        {
            last_bme = bme_data;
        }
        else
        {
            bme_data = last_bme;
            const char *warn = "WARN: BME280 failed, using last value\r\n";
            HAL_UART_Transmit(&huart2, (uint8_t *)warn, strlen(warn), HAL_MAX_DELAY);
        }

        /* =============================================================
         * 3. MQ135 — Air Quality
         * ============================================================= */
        ADC_SelectChannel(ADC_CHANNEL_1);
        HAL_Delay(10);

        uint32_t mq_adc  = MQ135_ReadADC();
        float    mq_rs   = MQ135_GetResistance(mq_adc);
        float    aq      = 100.0f;
        float    co2     = 0.0f, nh3     = 0.0f, nox     = 0.0f;
        float    alcohol = 0.0f, benzene = 0.0f, smoke   = 0.0f;

        if (mq_rs > 0.0f)
        {
            float ratio = MQ135_GetRatio(mq_rs);
            co2     = MQ135_GetCO2(ratio);
            nh3     = MQ135_GetNH3(ratio);
            nox     = MQ135_GetNOx(ratio);
            alcohol = MQ135_GetAlcohol(ratio);
            benzene = MQ135_GetBenzene(ratio);
            smoke   = MQ135_GetSmoke(ratio);
            aq      = MQ135_CalculateAirQuality(co2, nh3, nox,
                                                alcohol, benzene, smoke);
        }

        /* =============================================================
         * 4. FLAME (KY-026)
         *
         *    ADC channel switched to PA0 (CH0) before reading.
         *    flame_pct    : proportional 0-100 % (shown on LCD)
         *    flame_str    : detailed label      (shown on LCD)
         *    flame_detected: "YES" / "NO"       (published to cloud)
         * ============================================================= */
        ADC_SelectChannel(ADC_CHANNEL_0);
        HAL_Delay(100);

        uint32_t flame_adc = Flame_ReadADC();

        /* Clamp out-of-range ADC noise */
        if (flame_adc > 3000) flame_adc = 3000;
        if (flame_adc < 300)  flame_adc = 300;

        float flame_pct = 0.0f; /* initialised: avoids undefined behaviour */

        if (flame_adc >= FLAME_NO_FIRE_ADC)
        {
            flame_pct = 0.0f;
        }
        else if (flame_adc <= FLAME_FIRE_ADC)
        {
            flame_pct = 100.0f;
        }
        else
        {
            /* Proportional mapping — reachable between the two thresholds */
            flame_pct = (100.0f * (FLAME_NO_FIRE_ADC - flame_adc)) /
                        (float)(FLAME_NO_FIRE_ADC - FLAME_FIRE_ADC);
        }

        const char *flame_str;
        const char *flame_detected;

        if (flame_pct < 10.0f)
        {
            flame_str      = "NO FIRE";
            flame_detected = "NO";
        }
        else if (flame_pct < 50.0f)
        {
            flame_str      = "LOW";
            flame_detected = "YES";
        }
        else if (flame_pct < 80.0f)
        {
            flame_str      = "MEDIUM";
            flame_detected = "YES";
        }
        else
        {
            flame_str      = "HIGH";
            flame_detected = "YES";
        }

        snprintf(msg, sizeof(msg), "Flame: %.2f%% (%s) -> Cloud: %s | ADC: %lu\r\n",
                 flame_pct, flame_str, flame_detected, flame_adc);
        HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), HAL_MAX_DELAY);

        /* =============================================================
         * 5. VIBRATION (SW-420)
         *    Counts LOW->HIGH pulses in a 1-second window.
         *    vib_str maps count to ISO 10816 severity.
         * ============================================================= */
        uint32_t    vib     = Vibration_Check();
        const char *vib_str = Vibration_GetStatus(vib);

        /* =============================================================
         * 6. BUZZER — industrial alert logic
         * ============================================================= */
        uint8_t buzzer = 0;

        if (bme_data.temperature > 35.0f) buzzer = 1;  /* over-temperature */
        if (vib > 15)                     buzzer = 1;  /* ALARM/DANGER level */
        if (flame_pct >= 45.0f)           buzzer = 1;  /* flame detected     */

        if (buzzer) Buzzer_ON();
        else        Buzzer_OFF();

        /* =============================================================
         * 7. UART — full sensor data log
         * ============================================================= */
        snprintf(msg, sizeof(msg),
            "\r\n====== SENSOR DATA ======\r\n"
            "Humidity : %d %%\r\n"
            "Temp     : %.2f C\r\n"
            "Pressure : %.2f Pa\r\n"
            "Altitude : %.2f m\r\n"
            "Air Qual : %.2f %%\r\n"
            "  CO2    : %.2f ppm\r\n"
            "  NH3    : %.2f ppm\r\n"
            "  NOx    : %.2f ppm\r\n"
            "  Alcohol: %.2f ppm\r\n"
            "  Benzene: %.2f ppm\r\n"
            "  Smoke  : %.2f ppm\r\n"
            "Flame    : %.2f%% (%s) -> Cloud: %s\r\n"
            "Vibration: %lu (%s)\r\n"
            "Buzzer   : %s\r\n"
            "=========================\r\n",
            humidity,
            bme_data.temperature,
            bme_data.pressure,
            bme_data.altitude,
            aq, co2, nh3, nox, alcohol, benzene, smoke,
            flame_pct, flame_str, flame_detected,
            vib, vib_str,
            buzzer ? "ON" : "OFF");

        HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), HAL_MAX_DELAY);

        /* =============================================================
         * 8. LCD ROTATION — cycles through 5 screens every iteration
         * ============================================================= */
        LCD_ShowScreen(lcd_screen,
                       humidity, &bme_data,
                       aq,
                       flame_pct, flame_str,
                       vib, vib_str,
                       buzzer);

        lcd_screen = (lcd_screen + 1) % 5;
        HAL_Delay(1000);

        /* =============================================================
         * 9. MQTT PUBLISH
         *   flame_detected : "YES" or "NO"
         *   vib            : uint32_t pulse count (vibration to cloud)
         * ============================================================= */
        MQTT_Publish_All_Params(
            bme_data.temperature,   /* float  temp     */
            (float)humidity,        /* float  hum      */
            (int)aq,                /* int    airq     */
            flame_detected,         /* "YES"/"NO"      */
            vib,                    /* uint32_t vib    */
            (int)bme_data.pressure, /* int    pressure */
            co2,                    /* float  co2      */
            nh3,                    /* float  nh3      */
            smoke                   /* float  smoke    */
        );

        HAL_Delay(500);

    /* USER CODE END 3 */
    }
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

    RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
    RCC_OscInitStruct.HSIState            = RCC_HSI_ON;
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource       = RCC_PLLSOURCE_HSI;
    RCC_OscInitStruct.PLL.PLLM            = 16;
    RCC_OscInitStruct.PLL.PLLN            = 336;
    RCC_OscInitStruct.PLL.PLLP            = RCC_PLLP_DIV4;
    RCC_OscInitStruct.PLL.PLLQ            = 2;
    RCC_OscInitStruct.PLL.PLLR            = 2;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
        Error_Handler();

    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                     | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
        Error_Handler();
}

/**
  * @brief ADC1 Initialization Function
  * @retval None
  */
static void MX_ADC1_Init(void)
{
    /* USER CODE BEGIN ADC1_Init 0 */
    /* USER CODE END ADC1_Init 0 */

    ADC_ChannelConfTypeDef sConfig = {0};

    /* USER CODE BEGIN ADC1_Init 1 */
    /* USER CODE END ADC1_Init 1 */

    hadc1.Instance                   = ADC1;
    hadc1.Init.ClockPrescaler        = ADC_CLOCK_SYNC_PCLK_DIV4;
    hadc1.Init.Resolution            = ADC_RESOLUTION_12B;
    hadc1.Init.ScanConvMode          = DISABLE;
    hadc1.Init.ContinuousConvMode    = DISABLE;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConvEdge  = ADC_EXTERNALTRIGCONVEDGE_NONE;
    hadc1.Init.ExternalTrigConv      = ADC_SOFTWARE_START;
    hadc1.Init.DataAlign             = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion       = 1;
    hadc1.Init.DMAContinuousRequests = DISABLE;
    hadc1.Init.EOCSelection          = ADC_EOC_SINGLE_CONV;
    if (HAL_ADC_Init(&hadc1) != HAL_OK)
        Error_Handler();

    /*
     * Default channel: CH1 (PA1) for MQ135.
     * ADC_SelectChannel() switches to CH0 (PA0) before each flame read
     * and back to CH1 before each MQ135 read.
     */
    sConfig.Channel      = ADC_CHANNEL_1;
    sConfig.Rank         = 1;
    sConfig.SamplingTime = ADC_SAMPLETIME_3CYCLES;
    if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
        Error_Handler();

    /* USER CODE BEGIN ADC1_Init 2 */
    /* USER CODE END ADC1_Init 2 */
}

/**
  * @brief I2C1 Initialization Function
  * @retval None
  */
static void MX_I2C1_Init(void)
{
    /* USER CODE BEGIN I2C1_Init 0 */
    /* USER CODE END I2C1_Init 0 */

    /* USER CODE BEGIN I2C1_Init 1 */
    /* USER CODE END I2C1_Init 1 */

    hi2c1.Instance             = I2C1;
    hi2c1.Init.ClockSpeed      = 100000;
    hi2c1.Init.DutyCycle       = I2C_DUTYCYCLE_2;
    hi2c1.Init.OwnAddress1     = 0;
    hi2c1.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.OwnAddress2     = 0;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode   = I2C_NOSTRETCH_DISABLE;
    if (HAL_I2C_Init(&hi2c1) != HAL_OK)
        Error_Handler();

    /* USER CODE BEGIN I2C1_Init 2 */
    /* USER CODE END I2C1_Init 2 */
}

/**
  * @brief I2C2 Initialization Function
  * @retval None
  */
static void MX_I2C2_Init(void)
{
    /* USER CODE BEGIN I2C2_Init 0 */
    /* USER CODE END I2C2_Init 0 */

    /* USER CODE BEGIN I2C2_Init 1 */
    /* USER CODE END I2C2_Init 1 */

    hi2c2.Instance             = I2C2;
    hi2c2.Init.ClockSpeed      = 100000;
    hi2c2.Init.DutyCycle       = I2C_DUTYCYCLE_2;
    hi2c2.Init.OwnAddress1     = 0;
    hi2c2.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
    hi2c2.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c2.Init.OwnAddress2     = 0;
    hi2c2.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c2.Init.NoStretchMode   = I2C_NOSTRETCH_DISABLE;
    if (HAL_I2C_Init(&hi2c2) != HAL_OK)
        Error_Handler();

    /* USER CODE BEGIN I2C2_Init 2 */
    /* USER CODE END I2C2_Init 2 */
}

/**
  * @brief TIM1 Initialization Function
  * @retval None
  *
  * Prescaler = 63 (from CubeMX).
  * APB2 timer clock = 84 MHz → 84 MHz / 64 = 1.3125 MHz per tick.
  * NOTE: If DHT11 timing is inaccurate, adjust prescaler to 83
  *       to achieve exactly 1 MHz (1 us per tick) on an 84 MHz core.
  */
static void MX_TIM1_Init(void)
{
    /* USER CODE BEGIN TIM1_Init 0 */
    /* USER CODE END TIM1_Init 0 */

    TIM_ClockConfigTypeDef  sClockSourceConfig = {0};
    TIM_MasterConfigTypeDef sMasterConfig      = {0};

    /* USER CODE BEGIN TIM1_Init 1 */
    /* USER CODE END TIM1_Init 1 */

    htim1.Instance               = TIM1;
    htim1.Init.Prescaler         = 83;          /* as set in CubeMX */
    htim1.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim1.Init.Period             = 65535;
    htim1.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim1.Init.RepetitionCounter = 0;
    htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
        Error_Handler();

    sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
        Error_Handler();

    sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
    sMasterConfig.MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
        Error_Handler();

    /* USER CODE BEGIN TIM1_Init 2 */
    /* USER CODE END TIM1_Init 2 */
}

/**
  * @brief USART1 Initialization Function (WE10 WiFi module — 38400 baud)
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{
    /* USER CODE BEGIN USART1_Init 0 */
    /* USER CODE END USART1_Init 0 */

    /* USER CODE BEGIN USART1_Init 1 */
    /* USER CODE END USART1_Init 1 */

    huart1.Instance          = USART1;
    huart1.Init.BaudRate     = 38400;
    huart1.Init.WordLength   = UART_WORDLENGTH_8B;
    huart1.Init.StopBits     = UART_STOPBITS_1;
    huart1.Init.Parity       = UART_PARITY_NONE;
    huart1.Init.Mode         = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart1) != HAL_OK)
        Error_Handler();

    /* USER CODE BEGIN USART1_Init 2 */
    /* USER CODE END USART1_Init 2 */
}

/**
  * @brief USART2 Initialization Function (debug UART — 115200 baud)
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{
    /* USER CODE BEGIN USART2_Init 0 */
    /* USER CODE END USART2_Init 0 */

    /* USER CODE BEGIN USART2_Init 1 */
    /* USER CODE END USART2_Init 1 */

    huart2.Instance          = USART2;
    huart2.Init.BaudRate     = 115200;
    huart2.Init.WordLength   = UART_WORDLENGTH_8B;
    huart2.Init.StopBits     = UART_STOPBITS_1;
    huart2.Init.Parity       = UART_PARITY_NONE;
    huart2.Init.Mode         = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart2) != HAL_OK)
        Error_Handler();

    /* USER CODE BEGIN USART2_Init 2 */
    /* USER CODE END USART2_Init 2 */
}

/**
  * @brief GPIO Initialization Function
  * @retval None
  */
static void MX_GPIO_Init(void)
{
    /* USER CODE BEGIN MX_GPIO_Init_1 */
    /* USER CODE END MX_GPIO_Init_1 */

    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOH_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* Default output levels — LD2 (PA5), PA8 (Buzzer) LOW */
    HAL_GPIO_WritePin(GPIOA, LD2_Pin | GPIO_PIN_8, GPIO_PIN_RESET);

    /* PC13 — user button, falling-edge interrupt */
    GPIO_InitStruct.Pin  = B1_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

    /* PA5 — debug LED (LD2), PA8 — Buzzer output */
    GPIO_InitStruct.Pin   = LD2_Pin | GPIO_PIN_8;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /*
     * PA6 — DHT11 data pin.
     * Must be Open-Drain + Pull-Up for the 1-wire DHT11 protocol.
     * The DHT11 driver reconfigures direction (IN/OUT) at runtime.
     * CubeMX generated OUTPUT_PP here — corrected below.
     */
    GPIO_InitStruct.Pin   = GPIO_PIN_6;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_OD;  /* Open-Drain */
    GPIO_InitStruct.Pull  = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /*
     * PA7 — SW-420 vibration sensor input.
     * Pull-Down: without it a floating pin reads random HIGH → false DANGER.
     * CubeMX generated GPIO_NOPULL here — corrected below.
     */
    GPIO_InitStruct.Pin  = GPIO_PIN_7;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLDOWN;          /* Pull-Down */
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* USER CODE BEGIN MX_GPIO_Init_2 */
    /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
/* USER CODE END 4 */

/**
  * @brief  Error Handler
  * @retval None
  */
void Error_Handler(void)
{
    /* USER CODE BEGIN Error_Handler_Debug */
    __disable_irq();
    while (1) {}
    /* USER CODE END Error_Handler_Debug */
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
    /* USER CODE BEGIN 6 */
    (void)file; (void)line;
    /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
