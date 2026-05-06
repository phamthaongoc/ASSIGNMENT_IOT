#include "global.h"
// float glob_temperature = 0;
// float glob_humidity = 0;

String WIFI_SSID;
String WIFI_PASS;
String CORE_IOT_TOKEN;
String CORE_IOT_SERVER;
String CORE_IOT_PORT;

String ssid = "ESP32-YOUR NETWORK HERE!!!";
String password = "12345678";
String wifi_ssid = "abcde";
String wifi_password = "123456789";
boolean isWifiConnected = false;
SemaphoreHandle_t xBinarySemaphoreInternet = NULL;

SemaphoreHandle_t xTempSemaphore = NULL;
SemaphoreHandle_t xHumiditySemaphore = NULL;
SemaphoreHandle_t xLcdSemaphore = NULL;

QueueHandle_t sensorQueue = NULL;

SystemState currentState = NORMAL;

bool ledAutoEnabled = true;
bool neoAutoEnabled = true;

bool anomalyDetected = false;
float anomalyScore = 0.0;