#include "dht11.h"
#include "main.h"

/* ================= EXTERN ================= */
extern TIM_HandleTypeDef htim1;

/* ================= PRIVATE STATE ================= */
static uint8_t last_humidity = 0;

/* ===============================================================
 * delay_us (FIXED VERSION)
 * =============================================================== */
void delay_us(uint16_t us)
{
    __HAL_TIM_SET_COUNTER(&htim1, 0);
    while (__HAL_TIM_GET_COUNTER(&htim1) < us);
}

/* ===============================================================
 * Set DHT11 pin as OPEN-DRAIN OUTPUT  ✅ FIXED
 * =============================================================== */
static void DHT11_SetOutput(void)
{
    GPIO_InitTypeDef g = {0};
    g.Pin   = DHT11_PIN;
    g.Mode  = GPIO_MODE_OUTPUT_OD;   // ✅ IMPORTANT FIX
    g.Pull  = GPIO_PULLUP;           // ✅ REQUIRED
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(DHT11_PORT, &g);
}

/* ===============================================================
 * Set DHT11 pin as INPUT (Pull-up)
 * =============================================================== */
static void DHT11_SetInput(void)
{
    GPIO_InitTypeDef g = {0};
    g.Pin  = DHT11_PIN;
    g.Mode = GPIO_MODE_INPUT;
    g.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(DHT11_PORT, &g);
}

/* ===============================================================
 * INIT
 * =============================================================== */
void DHT11_Init(void)
{
    DHT11_SetOutput();
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
    HAL_Delay(1000);   // sensor stabilize
}

/* ===============================================================
 * READ FUNCTION (FULL FIXED)
 * =============================================================== */
uint8_t DHT11_Read(void)
{
    uint8_t data[5] = {0};
    uint32_t timeout;

    /* ===== START SIGNAL ===== */
    DHT11_SetOutput();
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_RESET);
    HAL_Delay(20);                      // ≥18 ms

    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
    delay_us(30);

    /* ===== SWITCH TO INPUT ===== */
    DHT11_SetInput();

    /* ===== WAIT FOR RESPONSE ===== */
    timeout = 200;
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET)
    {
        delay_us(1);
        if (--timeout == 0) return 0;
    }

    timeout = 200;
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_RESET)
    {
        delay_us(1);
        if (--timeout == 0) return 0;
    }

    timeout = 200;
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET)
    {
        delay_us(1);
        if (--timeout == 0) return 0;
    }

    /* ===== READ 40 BITS ===== */
    for (uint8_t i = 0; i < 5; i++)
    {
        for (uint8_t j = 0; j < 8; j++)
        {
            /* wait LOW */
            timeout = 100;
            while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_RESET)
            {
                delay_us(1);
                if (--timeout == 0) return 0;
            }

            /* wait 40us */
            delay_us(40);

            data[i] <<= 1;

            if (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET)
            	data[i] |= 1;

            /* wait HIGH end */
            timeout = 100;
            while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET)
            {
                delay_us(1);
                if (--timeout == 0) return 0;
            }
        }
    }

    /* ===== CHECKSUM ===== */
    if ((data[0] + data[1] + data[2] + data[3]) != data[4])
        return 0;

    /* ===== VALID DATA ===== */
    last_humidity = data[0];

    return 1;
}

/* =============================================================== */
uint8_t DHT11_GetHumidity(void)
{
    return last_humidity;
}
