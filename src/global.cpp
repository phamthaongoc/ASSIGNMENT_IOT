#include "global.h"
// float glob_temperature = 0;
// float glob_humidity = 0;


String WIFI_SSID = "Meme";
String WIFI_PASS = "00012345";

// CoreIOT config
#if DEVICE_ROLE == NODE_SENSOR
String CORE_IOT_TOKEN = "YMR1QFxHK7WDwEANkj62";
#elif DEVICE_ROLE == NODE_ACTUATOR
String CORE_IOT_TOKEN = "OCwPnFgDwnlMLwzgrJCe";
#endif

String CORE_IOT_SERVER = "app.coreiot.io";
String CORE_IOT_PORT = "1883";

// WiFi AP của ESP
String ssid = "ESP32_123";
String password = "12345678";

// WiFi thật có Internet, ví dụ hotspot 4G
String wifi_ssid = WIFI_SSID;
String wifi_password = WIFI_PASS;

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