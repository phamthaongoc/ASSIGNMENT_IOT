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
#include "task_core_iot.h"

void setup()
{
  Serial.begin(115200);


Serial.print("Tick rate: ");
Serial.println(configTICK_RATE_HZ);
Serial.print("Tick period (ms): ");
Serial.println(portTICK_PERIOD_MS);


  sensorQueue = xQueueCreate(1, sizeof(SensorData));

  xTempSemaphore = xSemaphoreCreateBinary();
  xHumiditySemaphore = xSemaphoreCreateBinary();
  xLcdSemaphore = xSemaphoreCreateBinary();
  xBinarySemaphoreInternet = xSemaphoreCreateBinary();

  if (sensorQueue == NULL || xTempSemaphore == NULL || 
    xHumiditySemaphore == NULL || xLcdSemaphore == NULL || xBinarySemaphoreInternet == NULL) {
    Serial.println("Failed to create queue/semaphores!");
    while (1);
  }

  check_info_File(0);
#if DEVICE_ROLE == NODE_SENSOR

  xTaskCreate(led_blinky2, "Task LED Blink", 2048, NULL, 2, NULL);
  xTaskCreate(neo_blinky2, "Task NEO Blink", 2048, NULL, 2, NULL);
  xTaskCreate(temp_humi_monitor2, "Task TEMP HUMI Monitor", 2048, NULL, 2, NULL);
  xTaskCreate(lcd_display_task, "LCD Display Task", 2048, NULL, 2, NULL);
  xTaskCreate(tiny_ml_task, "Tiny ML Task", 8192, NULL, 2, NULL);
  xTaskCreate(coreiot_task, "CoreIOT Task", 4096, NULL, 2, NULL);

#elif DEVICE_ROLE == NODE_ACTUATOR

  setupTrafficLight();
  xTaskCreate(coreiot_task, "CoreIOT Task", 4096, NULL, 2, NULL);

#endif

  xTaskCreate(Task_Toogle_BOOT, "Task_Toogle_BOOT", 4096, NULL, 2, NULL);
}

void loop()
{
  if (check_info_File(1))
  {
    if (!Wifi_reconnect())
    {
      Webserver_stop();
    }
    else
    {
      //CORE_IOT_reconnect();
    }
  }
  Webserver_reconnect();
}