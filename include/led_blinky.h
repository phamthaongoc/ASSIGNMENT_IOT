#ifndef __LED_BLINKY__
#define __LED_BLINKY__
#include <Arduino.h>
#include "global.h"

#define LED_GPIO 48

#define LED_GREEN  5
#define LED_YELLOW 6
#define LED_RED    7

void led_blinky(void *pvParameters);
void led_blinky2(void *pvParameters);

void setupTrafficLight();
void setTrafficLight(String state);

#endif