#include "global.h"

#include "led_blinky.h"
#include "neo_blinky.h"
#include "temp_humi_monitor.h"
// #include "mainserver.h"
#include "tinyml.h"
#include "coreiot.h"

// include task
#include "task_check_info.h"
#include "task_toogle_boot.h"
#include "task_wifi.h"
#include "task_webserver.h"
// #include "task_core_iot.h"

void setup()
{
  Serial.begin(115200);
  delay(500);

  Serial.println("\n\n");
  Serial.println("╔════════════════════════════════════════╗");
  Serial.println("║  🚀 YOLO UNO IOT Device Starting...    ║");
  Serial.println("║  PlatformIO + ESP32 + CoreIOT          ║");
  Serial.println("╚════════════════════════════════════════╝");
  
  Serial.print("⏱️  Tick rate: ");
  Serial.print(configTICK_RATE_HZ);
  Serial.print(" Hz, Tick period: ");
  Serial.print(portTICK_PERIOD_MS);
  Serial.println(" ms\n");

  sensorQueue = xQueueCreate(1, sizeof(SensorData));

  xTempSemaphore = xSemaphoreCreateBinary();
  xHumiditySemaphore = xSemaphoreCreateBinary();
  xLcdSemaphore = xSemaphoreCreateBinary();
  xBinarySemaphoreInternet = xSemaphoreCreateBinary();

  if (sensorQueue == NULL || xTempSemaphore == NULL || 
    xHumiditySemaphore == NULL || xLcdSemaphore == NULL || xBinarySemaphoreInternet == NULL) {
    Serial.println("❌ Failed to create queue/semaphores!");
    while (1);
  }

  Serial.println("✅ All queues and semaphores created");

  bool configValid = check_info_File(0);

#if DEVICE_ROLE == NODE_SENSOR
  Serial.println("\n🔷 Device Mode: SENSOR NODE");
  Serial.println("📊 Starting sensor tasks (LED, NeoPixel, Temp/Humi, TinyML)...\n");
  
  xTaskCreate(led_blinky2, "Task LED Blink", 2048, NULL, 2, NULL);
  xTaskCreate(neo_blinky2, "Task NEO Blink", 2048, NULL, 2, NULL);
  xTaskCreate(temp_humi_monitor2, "Task TEMP HUMI Monitor", 2048, NULL, 2, NULL);
  xTaskCreate(lcd_display_task, "LCD Display Task", 2048, NULL, 2, NULL);
  xTaskCreate(tiny_ml_task, "Tiny ML Task", 8192, NULL, 2, NULL);

#elif DEVICE_ROLE == NODE_ACTUATOR
  Serial.println("\n🔴 Device Mode: ACTUATOR NODE");
  Serial.println("🚦 Starting traffic light setup...\n");
  
  setupTrafficLight();
#endif

  if (configValid)
  {
    if (Wifi_reconnect())
    {
      Serial.println("Starting CoreIOT/MQTT...");
      xTaskCreate(coreiot_task, "CoreIOT Task", 4096, NULL, 2, NULL);
      Webserver_reconnect();
    }
    else
    {
      Webserver_reconnect();
    }
  }
  else
  {
    startAP();
    Webserver_reconnect();
  }

  xTaskCreate(Task_Toogle_BOOT, "Task_Toogle_BOOT", 4096, NULL, 2, NULL);
  
  Serial.println("✅ All tasks created and running!");
}

void loop()
{
  // Check if config file was modified (for web-based config updates)
  if (check_info_File(1))  // check=1 means "verify config"
  {
    // Config exists and SSID is not empty
    if (!Wifi_reconnect())
    {
      Serial.println("⚠️  WiFi not connected yet, keeping webserver running for manual setup");
      Webserver_reconnect();
    }
    else
    {
      // WiFi is connected, can stop webserver if needed
      // But keep it running so user can change config anytime
      Webserver_reconnect();
    }
  }
  else
  {
    // No config, must keep webserver running for initial setup
    Webserver_reconnect();
  }
  
  delay(5000);  // Check every 5 seconds
}