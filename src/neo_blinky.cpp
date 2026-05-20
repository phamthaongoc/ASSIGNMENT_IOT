#include "neo_blinky.h"

// Helper function to convert hex color string to RGB
void hexToRGB(String hexColor, uint8_t &r, uint8_t &g, uint8_t &b) {
  // Remove '#' if present
  if (hexColor[0] == '#') {
    hexColor = hexColor.substring(1);
  }
  
  // Parse hex string
  if (hexColor.length() != 6) {
    r = 0; g = 0; b = 0;
    return;
  }
  
  char hexStr[3];
  
  // Red
  hexStr[0] = hexColor[0];
  hexStr[1] = hexColor[1];
  hexStr[2] = '\0';
  r = (uint8_t)strtol(hexStr, NULL, 16);
  
  // Green
  hexStr[0] = hexColor[2];
  hexStr[1] = hexColor[3];
  hexStr[2] = '\0';
  g = (uint8_t)strtol(hexStr, NULL, 16);
  
  // Blue
  hexStr[0] = hexColor[4];
  hexStr[1] = hexColor[5];
  hexStr[2] = '\0';
  b = (uint8_t)strtol(hexStr, NULL, 16);
}

// Helper function to apply brightness scaling
void applyBrightness(uint8_t &r, uint8_t &g, uint8_t &b, uint8_t brightness) {
  r = (uint16_t)r * brightness / 255;
  g = (uint16_t)g * brightness / 255;
  b = (uint16_t)b * brightness / 255;
}

/**
 * @brief Task to control a NeoPixel LED as a visual humidity indicator or manual control.
 * BEHAVIOR:
 * - AUTO MODE: LED color transitions linearly from Pure Blue (0% humidity) to Pure Red (100% humidity)
 * - MANUAL MODE: LED responds to manual color, brightness, and blink settings
 */
void neo_blinky2(void *pvParameters) {
    Adafruit_NeoPixel strip(LED_COUNT, NEO_PIN, NEO_GRB + NEO_KHZ800);
    strip.begin();
    strip.clear();
    strip.show();
    SensorData data;
    unsigned long lastToggleTime = millis();
    bool neoCurrentState = true; // Tracks if NeoPixel should be on or off (for blinking)

    while (1) {
        // MANUAL MODE: active loop without waiting on semaphore
        if (manualMode) {
            unsigned long currentTime = millis();
            uint8_t r, g, b;
            hexToRGB(manualNeoColor, r, g, b);
            applyBrightness(r, g, b, manualNeoBrightness);

            if (manualNeoBlinkMs == 0) {
                strip.setPixelColor(0, strip.Color(r, g, b));
                strip.show();
            } else {
                unsigned long halfCycle = manualNeoBlinkMs / 2;
                if (currentTime - lastToggleTime >= halfCycle) {
                    neoCurrentState = !neoCurrentState;
                    if (neoCurrentState) {
                        strip.setPixelColor(0, strip.Color(r, g, b));
                    } else {
                        strip.setPixelColor(0, strip.Color(0, 0, 0));
                    }
                    strip.show();
                    lastToggleTime = currentTime;
                }
            }
            vTaskDelay(50 / portTICK_PERIOD_MS);
            continue;
        }

        // AUTO MODE: wait for humidity events
        if (xSemaphoreTake(xHumiditySemaphore, portMAX_DELAY) == pdTRUE) {
            xQueuePeek(sensorQueue, &data, 0);

            if (!neoAutoEnabled) {
                strip.setPixelColor(0, strip.Color(0, 0, 0));
                strip.show();
                continue;
            }

            float ratio = data.humidity / 100.0;
            if (ratio < 0.0) ratio = 0.0;
            if (ratio > 1.0) ratio = 1.0;

            uint8_t redVal  = (uint8_t)(255 * ratio);
            uint8_t blueVal = (uint8_t)(255 * (1.0 - ratio));
            uint8_t greenVal = 0;

            strip.setPixelColor(0, strip.Color(redVal, greenVal, blueVal));
            strip.show();
            vTaskDelay(1000);

            strip.setPixelColor(0, strip.Color(0, 0, 0));
            strip.show();
            vTaskDelay(1000);
        }
    }
}