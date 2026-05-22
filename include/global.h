#ifndef __GLOBAL_H__
#define __GLOBAL_H__

#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#define NODE_SENSOR   1
#define NODE_ACTUATOR 2

#define DEVICE_ROLE NODE_SENSOR

struct SensorData {
    float temperature;
    float humidity;
};

enum SystemState {
    NORMAL,
    WARNING,
    CRITICAL
};

extern SystemState currentState;
// extern float glob_temperature;
// extern float glob_humidity;

extern String WIFI_SSID;
extern String WIFI_PASS;
extern String CORE_IOT_TOKEN;
extern String CORE_IOT_SERVER;
extern String CORE_IOT_PORT;

extern boolean isWifiConnected;

extern SemaphoreHandle_t xBinarySemaphoreInternet;

extern SemaphoreHandle_t xTempSemaphore;      // báo LED task có temperature mới
extern SemaphoreHandle_t xHumiditySemaphore;  // báo NeoPixel task có humidity mới
extern SemaphoreHandle_t xLcdSemaphore;       // báo LCD có dữ liệu/state mới

extern QueueHandle_t sensorQueue;

extern bool ledAutoEnabled;
extern bool neoAutoEnabled;

// Manual Mode Control Variables
extern bool manualMode;
extern bool manualLedState;
extern unsigned long manualLedBlinkMs;
extern String manualNeoColor;
extern uint8_t manualNeoBrightness;
extern unsigned long manualNeoBlinkMs;

extern bool anomalyDetected;
extern float anomalyScore;

extern float predictedTemp1h;
extern float predictedHumi1h;
extern bool earlyWarning;

extern String forecastRisk;
extern String recommendation;
extern String autoAction;

#endif