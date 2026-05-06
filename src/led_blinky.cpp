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
 * @brief Task to control the warning LED based on system temperature.
 * * BEHAVIOR: 
 * The LED blinking frequency provides visual telemetry of the system's thermal state.
 * As the temperature increases, the blinking interval decreases to grab attention.
 */
void led_blinky2(void *pvParameters) {
  // Initialize the LED GPIO pin as an output
  pinMode(LED_GPIO, OUTPUT);
  SensorData data;
  while(1) {
    //xQueuePeek(sensorQueue, &data, 0); // Read the latest sensor data from the queue
    // CASE 1: Normal operating temperature (Below 30°C)
    if (xSemaphoreTake(xTempSemaphore, portMAX_DELAY) == pdTRUE) {
      xQueuePeek(sensorQueue, &data, 0);

      if (!ledAutoEnabled) {
        digitalWrite(LED_GPIO, LOW);
        continue;
      }

      if(data.temperature < 30.0) {
        digitalWrite(LED_GPIO, HIGH);  
        vTaskDelay(5000); // LED ON for 5 seconds
        digitalWrite(LED_GPIO, LOW);  
        vTaskDelay(5000); // LED OFF for 5 seconds
      }
      
      // CASE 2: Elevated temperature (Between 30°C and 60°C)
      else if(data.temperature < 60.0) {
        digitalWrite(LED_GPIO, HIGH);  
        vTaskDelay(2000); // LED ON for 2 seconds
        digitalWrite(LED_GPIO, LOW);  
        vTaskDelay(2000); // LED OFF for 2 seconds
      }
      
      // CASE 3: Critical/High temperature (Above 60°C)
      else {
        digitalWrite(LED_GPIO, HIGH);  
        vTaskDelay(500);  // LED ON for 0.5 seconds
        digitalWrite(LED_GPIO, LOW);  
        vTaskDelay(500);  // LED OFF for 0.5 seconds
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