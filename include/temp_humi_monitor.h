#ifndef __TEMP_HUMI_MONITOR__
#define __TEMP_HUMI_MONITOR__
#include <Arduino.h>
#include "LiquidCrystal_I2C.h"
#include "DHT20.h"
#include "global.h"
#include "task_webserver.h"

//void temp_humi_monitor(void *pvParameters);
void temp_humi_monitor2(void *pvParameters);
void lcd_display_task(void *pvParameters);

#endif