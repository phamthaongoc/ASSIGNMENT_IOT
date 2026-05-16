#include "temp_humi_monitor.h"

DHT20 dht20;
LiquidCrystal_I2C lcd(0x21, 16, 2);

void lcd_display_task(void *pvParameters) {
    lcd.begin();
    lcd.backlight();
    lcd.clear();

    SensorData data;

    static bool showAI = false;
    static unsigned long lastSwitch = 0;

    while (1) {
        if (xSemaphoreTake(xLcdSemaphore, portMAX_DELAY) == pdTRUE) {

            if (xQueuePeek(sensorQueue, &data, 0) == pdTRUE) {
                lcd.clear();

                if (data.temperature < 0 || data.humidity < 0) {
                    lcd.setCursor(0, 0);
                    lcd.print("Sensor Error!");
                    lcd.setCursor(0, 1);
                    lcd.print("Check DHT20");
                    continue;
                }

                lcd.setCursor(0, 0);
                lcd.print("T:");
                lcd.print(data.temperature, 1);
                lcd.print("C H:");
                lcd.print(data.humidity, 1);
                lcd.print("%");

                if (millis() - lastSwitch > 3000) {
                    showAI = !showAI;
                    lastSwitch = millis();
                }

                lcd.setCursor(0, 1);

                if (showAI) {
                    lcd.print("AI:");
                    lcd.print(anomalyDetected ? "ANOMALY " : "NORMAL  ");
                }
                else {
                    lcd.print("S:");
                    switch (currentState) {
                        case NORMAL:
                            lcd.print("NORMAL  ");
                            break;

                        case WARNING:
                            lcd.print("WARNING ");
                            break;

                        case CRITICAL:
                            lcd.print("CRITICAL");
                            break;
                    }
                }
            }
        }
    }
}

void temp_humi_monitor2(void *pvParameters) {
    Serial.begin(115200);

    Wire.begin(11, 12);
    dht20.begin();

    SensorData data;

    while (1) {
        dht20.read();

        data.temperature = dht20.getTemperature();
        data.humidity = dht20.getHumidity();

        if (isnan(data.temperature) || isnan(data.humidity)) {
            Serial.println("Failed to read from DHT sensor!");

            data.temperature = -1;
            data.humidity = -1;

            xQueueOverwrite(sensorQueue, &data);
            xSemaphoreGive(xLcdSemaphore);

            vTaskDelay(5000);
            continue;
        }

        // Determine system state only when sensor data is valid
        if (data.temperature < 30.0) {
            currentState = NORMAL;
        }
        else if (data.temperature < 60.0) {
            currentState = WARNING;
        }
        else {
            currentState = CRITICAL;
        }

        String json = "{\"page\":\"sensor\",\"temperature\":" + String(data.temperature, 1) + 
              ",\"humidity\":" + String(data.humidity, 1) + "}";

        Webserver_sendata(json);

        xQueueOverwrite(sensorQueue, &data);

        xSemaphoreGive(xTempSemaphore);
        xSemaphoreGive(xHumiditySemaphore);
        xSemaphoreGive(xLcdSemaphore);

        Serial.print("Humidity: ");
        Serial.print(data.humidity);
        Serial.print("%  Temperature: ");
        Serial.print(data.temperature);
        Serial.println("°C");

        vTaskDelay(5000);
    }
}