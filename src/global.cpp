#include "global.h"
// float glob_temperature = 0;
// float glob_humidity = 0;


String WIFI_SSID = "";
String WIFI_PASS = "";

// CoreIOT config
String CORE_IOT_TOKEN = "";
String CORE_IOT_SERVER = "";
String CORE_IOT_PORT = "";

// WiFi AP của ESP
String ssid = "ESP32 LOCAL";
String password = "12345678";

// WiFi thật có Internet, ví dụ hotspot 4G
String wifi_ssid = "";
String wifi_password = "";

boolean isWifiConnected = false;
SemaphoreHandle_t xBinarySemaphoreInternet = NULL;

SemaphoreHandle_t xTempSemaphore = NULL;
SemaphoreHandle_t xHumiditySemaphore = NULL;
SemaphoreHandle_t xLcdSemaphore = NULL;

QueueHandle_t sensorQueue = NULL;

SystemState currentState = NORMAL;

bool ledAutoEnabled = true;
bool neoAutoEnabled = true;

// Manual Mode Control Variables
bool manualMode = false;
bool manualLedState = false;
unsigned long manualLedBlinkMs = 0;
String manualNeoColor = "#00aaff";
uint8_t manualNeoBrightness = 120;
unsigned long manualNeoBlinkMs = 0;

bool anomalyDetected = false;
float anomalyScore = 0.0;


float predictedTemp1h = 0.0;
float predictedHumi1h = 0.0;
bool earlyWarning = false;

String forecastRisk = "SAFE";
String recommendation = "No action needed";
String autoAction = "NONE";