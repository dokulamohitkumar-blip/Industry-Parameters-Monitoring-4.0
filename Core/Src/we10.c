#include "we10.h"
#include "main.h"
#include <string.h>
#include <stdio.h>

static UART_HandleTypeDef *_huart_wifi  = NULL;
static UART_HandleTypeDef *_huart_debug = NULL;

static char _buf[WE10_BUF_SIZE];
static char _rx_buf[WE10_BUF_SIZE]; /* separate buffer for MQTT_CheckIncoming */

/* ════════════════════════════════════════════════════════════════════
 * WE10_SendCmd
 *
 * Sends an AT command to the WE10 and reads the response.
 * Returns 1 if response contains "RSP=00" (WE10 success code).
 *
 * FIX: Changed strstr check from "OK" to "RSP=00".
 *      The WE10 module never replies with "OK" — it uses "RSP=00"
 *      for success and "RSP=<nonzero>" for errors (e.g. RSP=73
 *      means broker connection refused).
 *
 * FIX: Added HAL_Delay(200) guard before HAL_UART_Receive.
 *      Without it the receive window opens before the module has
 *      started sending, causing empty or truncated responses.
 * ════════════════════════════════════════════════════════════════════ */
static uint8_t WE10_SendCmd(const char *cmd, uint32_t wait_ms)
{
    HAL_UART_Transmit(_huart_wifi,  (uint8_t *)cmd, strlen(cmd), 1000);

    HAL_UART_Transmit(_huart_debug, (uint8_t *)"CMD: ", 5, 100);
    HAL_UART_Transmit(_huart_debug, (uint8_t *)cmd,    strlen(cmd), 1000);

    HAL_Delay(200); /* guard: give module time to begin responding */

    memset(_buf, 0, sizeof(_buf));
    HAL_UART_Receive(_huart_wifi, (uint8_t *)_buf,
                     sizeof(_buf) - 1, wait_ms);
    _buf[sizeof(_buf) - 1] = '\0';

    if (strlen(_buf) > 0)
    {
        HAL_UART_Transmit(_huart_debug, (uint8_t *)"RSP: ", 5, 100);
        HAL_UART_Transmit(_huart_debug, (uint8_t *)_buf, strlen(_buf), 1000);
        HAL_UART_Transmit(_huart_debug, (uint8_t *)"\r\n", 2, 100);
    }

    /* WE10 uses RSP=00 for success, not "OK" */
    return (strstr(_buf, "RSP=00") != NULL) ? 1 : 0;
}

/* ════════════════════════════════════════════════════════════════════ */
void WE10_Init(UART_HandleTypeDef *huart_wifi,
               UART_HandleTypeDef *huart_debug)
{
    _huart_wifi  = huart_wifi;
    _huart_debug = huart_debug;
}

/* ════════════════════════════════════════════════════════════════════
 * WE10_Connect
 *
 * Returns 1 on success, 0 on failure.
 *
 * FIX: WE10 confirms WiFi join with EVT+CONTOAP=<ip>, not RSP=00.
 *      The event arrives after DHCP completes, so the success check
 *      looks for EVT+CONTOAP in _buf instead of RSP=00.
 *
 * FIX: Timeout increased from 5000 to 8000 ms to give DHCP enough
 *      time to complete before the receive window closes.
 *
 * FIX: 2000 ms delay added after connect before returning, to allow
 *      the module's TCP/IP stack to stabilize before MQTT starts.
 * ════════════════════════════════════════════════════════════════════ */
uint8_t WE10_Connect(const char *ssid, const char *password)
{
    char cmd[WE10_BUF_SIZE];

    WE10_SendCmd("CMD+RESET\r\n",      5000);
    WE10_SendCmd("CMD+WIFIMODE=1\r\n", 2000);

    snprintf(cmd, sizeof(cmd), "CMD+CONTOAP=%s,%s\r\n", ssid, password);

    /* Long timeout: EVT+CONTOAP arrives only after DHCP completes */
    WE10_SendCmd(cmd, 8000);

    /*
     * WE10 signals successful WiFi join with EVT+CONTOAP=<ip>.
     * RSP=00 is accepted as fallback for older firmware variants.
     */
    if (strstr(_buf, "EVT+CONTOAP") == NULL &&
        strstr(_buf, "RSP=00")      == NULL)
    {
        const char *warn = "WARN: WiFi connect failed\r\n";
        HAL_UART_Transmit(_huart_debug, (uint8_t *)warn, strlen(warn), 1000);
        return 0;
    }

    const char *info = "INFO: WiFi connected\r\n";
    HAL_UART_Transmit(_huart_debug, (uint8_t *)info, strlen(info), 1000);

    WE10_SendCmd("CMD?WIFI\r\n", 2000);

    /* Allow TCP/IP stack to stabilize before MQTT starts */
    HAL_Delay(2000);

    return 1;
}

/* ════════════════════════════════════════════════════════════════════
 * MQTT_Connect
 *
 * Returns 1 on success, 0 on failure.
 *
 * FIX: MQTT broker timeout increased from 5000 to 8000 ms.
 *      RSP=73 (broker refused) was appearing because the receive
 *      window closed before the broker handshake completed.
 *
 * FIX: Subscribe only called after confirming MQTTSTART succeeded.
 * ════════════════════════════════════════════════════════════════════ */
uint8_t MQTT_Connect(void)
{
    char    cmd[WE10_BUF_SIZE];
    uint8_t ok;

    snprintf(cmd, sizeof(cmd),
             "CMD+MQTTNETCFG=%s,%s\r\n", MQTT_BROKER, MQTT_PORT);
    WE10_SendCmd(cmd, 2000);

    snprintf(cmd, sizeof(cmd),
             "CMD+MQTTCONCFG=3,%s,,,,,,,,,\r\n", MQTT_CLIENT_ID);
    WE10_SendCmd(cmd, 2000);

    /* Increased to 8000 ms: broker TCP handshake can take several seconds */
    ok = WE10_SendCmd("CMD+MQTTSTART=1\r\n", 8000);

    if (!ok)
    {
        const char *warn = "WARN: MQTT connect failed\r\n";
        HAL_UART_Transmit(_huart_debug, (uint8_t *)warn, strlen(warn), 1000);
        return 0;
    }

    const char *info = "INFO: MQTT connected to Rightech\r\n";
    HAL_UART_Transmit(_huart_debug, (uint8_t *)info, strlen(info), 1000);

    /* Subscribe only after confirmed connection */
    snprintf(cmd, sizeof(cmd), "CMD+MQTTSUB=%s\r\n", TOPIC_LED_SUB);
    WE10_SendCmd(cmd, 2000);

    return 1;
}

/* ════════════════════════════════════════════════════════════════════
 * MQTT_Publish
 *
 * Routed through WE10_SendCmd so the response is read and logged.
 * ════════════════════════════════════════════════════════════════════ */
void MQTT_Publish(const char *topic, const char *value)
{
    char cmd[WE10_BUF_SIZE];
    snprintf(cmd, sizeof(cmd), "CMD+MQTTPUB=%s,%s\r\n", topic, value);
    WE10_SendCmd(cmd, 500);
    HAL_Delay(100); /* inter-publish stability gap */
}

/* ════════════════════════════════════════════════════════════════════
 * MQTT_Publish_All_Params
 *   flame    : "YES" or "NO"
 *   vib      : uint32_t pulse count from Vibration_Check()
 * ════════════════════════════════════════════════════════════════════ */
void MQTT_Publish_All_Params(float        temp,
                             float        hum,
                             int          airq,
                             const char  *flame,
                             uint32_t     vib,
                             int          pressure,
                             float        co2,
                             float        nh3,
                             float        smoke)
{
    char value[32];

    snprintf(value, sizeof(value), "%.2f", temp);
    MQTT_Publish(TOPIC_TEMPERATURE, value);

    snprintf(value, sizeof(value), "%.2f", hum);
    MQTT_Publish(TOPIC_HUMIDITY, value);

    snprintf(value, sizeof(value), "%d", airq);
    MQTT_Publish(TOPIC_AIR_QUALITY, value);

    /* flame is already "YES"/"NO" — publish directly */
    MQTT_Publish(TOPIC_FLAME, flame);

    snprintf(value, sizeof(value), "%lu", vib);
    MQTT_Publish(TOPIC_VIBRATION, value);

    snprintf(value, sizeof(value), "%d", pressure);
    MQTT_Publish(TOPIC_PRESSURE, value);

    snprintf(value, sizeof(value), "%.2f", co2);
    MQTT_Publish(TOPIC_CO2, value);

    snprintf(value, sizeof(value), "%.2f", nh3);
    MQTT_Publish(TOPIC_NH3, value);

    snprintf(value, sizeof(value), "%.2f", smoke);
    MQTT_Publish(TOPIC_SMOKE, value);
}

/* ════════════════════════════════════════════════════════════════════
 * MQTT_CheckIncoming
 * Uses its own _rx_buf — does not touch the shared _buf.
 * ════════════════════════════════════════════════════════════════════ */
void MQTT_CheckIncoming(void)
{
    memset(_rx_buf, 0, sizeof(_rx_buf));

    HAL_StatusTypeDef status = HAL_UART_Receive(
        _huart_wifi, (uint8_t *)_rx_buf, sizeof(_rx_buf) - 1, 100);

    if (status == HAL_OK && strlen(_rx_buf) > 0)
    {
        HAL_UART_Transmit(_huart_debug, (uint8_t *)_rx_buf,
                          strlen(_rx_buf), 1000);

        if (strstr(_rx_buf, "ON"))
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
        else if (strstr(_rx_buf, "OFF"))
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
    }
}
