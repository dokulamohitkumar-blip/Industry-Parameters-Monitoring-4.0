#include "vibration.h"
#include <stdio.h>
#include <string.h>

extern UART_HandleTypeDef huart2;

#define VIBRATION_PIN   GPIO_PIN_7
#define VIBRATION_PORT  GPIOA
#define SAMPLE_TIME     1000U
#define MIN_PULSE_MS    10U

/* ════════════════════════════════════════════════════════════════════ */
void Vibration_Init(void)
{
    /*
     * PA7 must be configured as INPUT with PULL-DOWN in MX_GPIO_Init.
     * Without pull-down a floating pin reads random HIGH → false DANGER.
     */
    const char *msg = "Vibration Sensor Initialized\r\n";
    HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), HAL_MAX_DELAY);
}

/* ════════════════════════════════════════════════════════════════════
 * Vibration_Check
 * Counts LOW->HIGH transitions within a 1-second window.
 * A transition is only counted if the pin stays HIGH >= MIN_PULSE_MS.
 * ════════════════════════════════════════════════════════════════════ */
uint32_t Vibration_Check(void)
{
    uint32_t     count       = 0;
    uint32_t     start       = HAL_GetTick();
    GPIO_PinState last_state = GPIO_PIN_RESET;
    uint32_t     pulse_start = 0;

    while ((HAL_GetTick() - start) < SAMPLE_TIME)
    {
        GPIO_PinState current = HAL_GPIO_ReadPin(VIBRATION_PORT, VIBRATION_PIN);

        if (current == GPIO_PIN_SET && last_state == GPIO_PIN_RESET)
        {
            pulse_start = HAL_GetTick();
        }
        else if (current == GPIO_PIN_RESET && last_state == GPIO_PIN_SET)
        {
            if ((HAL_GetTick() - pulse_start) >= MIN_PULSE_MS)
                count++;
        }

        last_state = current;
    }

    return count;
}

/* ════════════════════════════════════════════════════════════════════
 * Vibration_GetStatus
 * ISO 10816 / VDI 2056 severity mapping:
 *   0-2   -> NORMAL  (0-2.8 mm/s)
 *   3-10  -> WARNING (2.8-7.1 mm/s)
 *   11-20 -> ALARM   (7.1-18 mm/s)
 *   >20   -> DANGER  (>18 mm/s)
 * ════════════════════════════════════════════════════════════════════ */
const char *Vibration_GetStatus(uint32_t count)
{
    if (count <= 2)  return "NORMAL";
    if (count <= 10) return "WARNING";
    if (count <= 20) return "ALARM";
    return "DANGER";
}
