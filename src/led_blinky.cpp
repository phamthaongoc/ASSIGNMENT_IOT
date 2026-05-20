#include "led_blinky.h"

void led_blinky(void *pvParameters){
  pinMode(LED_GPIO, OUTPUT);
  
  while(1) {                        
    digitalWrite(LED_GPIO, HIGH);  // turn the LED ON
    vTaskDelay(1000);
    digitalWrite(LED_GPIO, LOW);  // turn the LED OFF
    vTaskDelay(1000);
  }
}

/**
 * @brief Task to control the warning LED based on system temperature or manual override.
 * BEHAVIOR: 
 * - AUTO MODE: LED blinking frequency indicates system thermal state
 * - MANUAL MODE: LED responds to manual state/blink settings
 */
void led_blinky2(void *pvParameters) {
  pinMode(LED_GPIO, OUTPUT);
  SensorData data;
  unsigned long lastToggleTime = millis();
  bool ledCurrentState = false; // Tracks current LED state for blinking

  while (1) {
    // MANUAL MODE: active loop, do not block on semaphore
    if (manualMode) {
      unsigned long currentTime = millis();
      if (manualLedBlinkMs == 0) {
        // steady
        digitalWrite(LED_GPIO, manualLedState ? HIGH : LOW);
        ledCurrentState = manualLedState;
      } else {
        unsigned long halfCycle = manualLedBlinkMs / 2;
        if (currentTime - lastToggleTime >= halfCycle) {
          ledCurrentState = !ledCurrentState;
          digitalWrite(LED_GPIO, ledCurrentState ? HIGH : LOW);
          lastToggleTime = currentTime;
        }
      }
      vTaskDelay(50 / portTICK_PERIOD_MS);
      continue;
    }

    // AUTO MODE: wait for new temperature data
    if (xSemaphoreTake(xTempSemaphore, portMAX_DELAY) == pdTRUE) {
      xQueuePeek(sensorQueue, &data, 0);

      if (!ledAutoEnabled) {
        digitalWrite(LED_GPIO, LOW);
        continue;
      }

      if (data.temperature < 30.0) {
        digitalWrite(LED_GPIO, HIGH);
        vTaskDelay(5000);
        digitalWrite(LED_GPIO, LOW);
        vTaskDelay(5000);
      } else if (data.temperature < 60.0) {
        digitalWrite(LED_GPIO, HIGH);
        vTaskDelay(2000);
        digitalWrite(LED_GPIO, LOW);
        vTaskDelay(2000);
      } else {
        digitalWrite(LED_GPIO, HIGH);
        vTaskDelay(500);
        digitalWrite(LED_GPIO, LOW);
        vTaskDelay(500);
      }
    }
  }
}

void setupTrafficLight() {
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_RED, OUTPUT);

  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_RED, LOW);
}

void setTrafficLight(String state) {
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_RED, LOW);

  state.toUpperCase();

  if (state == "GREEN") {
    digitalWrite(LED_GREEN, HIGH);
    Serial.println("Traffic light: GREEN");
  }
  else if (state == "YELLOW") {
    digitalWrite(LED_YELLOW, HIGH);
    Serial.println("Traffic light: YELLOW");
  }
  else if (state == "RED") {
    digitalWrite(LED_RED, HIGH);
    Serial.println("Traffic light: RED");
  }
  else {
    Serial.println("Traffic light: OFF");
  }
}