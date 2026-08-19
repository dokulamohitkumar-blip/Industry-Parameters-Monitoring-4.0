#ifndef WE10_H
#define WE10_H

#include "stm32f4xx_hal.h"
#include <stdint.h>

/* ── WiFi credentials ─────────────────────────────────────────────────
 * WARNING: Move these to a secrets.h excluded from version control.
 * ──────────────────────────────────────────────────────────────────── */
#define WIFI_SSID        "Nothing"
#define WIFI_PASS        "123456789"

//#define WIFI_SSID        "M"
//#define WIFI_PASS        "mohit2005"

/* ── MQTT broker ──────────────────────────────────────────────────────*/
#define MQTT_BROKER      "dev.rightech.io"
#define MQTT_PORT        "1883"
#define MQTT_CLIENT_ID   "mqtt-mohankumardoddi96-wex8ff"

/* ── MQTT topics ──────────────────────────────────────────────────────
 * NOTE: Double-underscore topic names like __atmos__ and __vib__ are
 *       NOT valid MQTT topic strings. Removed underscores below.
 * ──────────────────────────────────────────────────────────────────── */
#define TOPIC_TEMPERATURE   "base/state/temperature"
#define TOPIC_HUMIDITY      "base/state/humidity"
#define TOPIC_AIR_QUALITY   "base/state/atmos"
#define TOPIC_FLAME         "base/state/flame"
#define TOPIC_VIBRATION     "base/state/vib"
#define TOPIC_PRESSURE      "base/state/pressure"
#define TOPIC_CO2           "base/state/co2"
#define TOPIC_NH3           "base/state/nh3"
#define TOPIC_SMOKE         "base/state/smoke"
#define TOPIC_LED_SUB       "base/relay/led1"

/* ── Buffer size ──────────────────────────────────────────────────────*/
#define WE10_BUF_SIZE    256

/* ── Public API ───────────────────────────────────────────────────────*/
void    WE10_Init(UART_HandleTypeDef *huart_wifi,
                  UART_HandleTypeDef *huart_debug);

uint8_t WE10_Connect(const char *ssid, const char *password);
uint8_t MQTT_Connect(void);
void    MQTT_Publish(const char *topic, const char *value);
void    MQTT_CheckIncoming(void);

/*
 * flame    : "YES" or "NO"
 * vib      : raw pulse count from Vibration_Check()
 */
void MQTT_Publish_All_Params(float        temp,
                             float        hum,
                             int          airq,
                             const char  *flame,
                             uint32_t     vib,
                             int          pressure,
                             float        co2,
                             float        nh3,
                             float        smoke);

#endif /* WE10_H */
