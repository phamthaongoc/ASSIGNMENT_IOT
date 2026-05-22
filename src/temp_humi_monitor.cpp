#include "temp_humi_monitor.h"

DHT20 dht20;
LiquidCrystal_I2C lcd(0x21, 16, 2);

void lcd_display_task(void *pvParameters) {
    lcd.begin();
    lcd.backlight();
    lcd.clear();

    SensorData data;

    static bool showForecast = false;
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

                // Line 1: current temperature and humidity
                lcd.setCursor(0, 0);
                lcd.print("T:");
                lcd.print(data.temperature, 1);
                lcd.print("C H:");
                lcd.print(data.humidity, 1);
                lcd.print("%");

                // Switch LCD second line every 3 seconds
                if (millis() - lastSwitch > 3000) {
                    showForecast = !showForecast;
                    lastSwitch = millis();
                }

                lcd.setCursor(0, 1);

                if (showForecast) {
                    // Forecast screen:
                    // Example: P:34.2 H:75
                    lcd.print("P:");
                    lcd.print(predictedTemp1h, 1);
                    lcd.print(" H:");
                    lcd.print(predictedHumi1h, 0);
                }
                else {
                    // Risk/status screen:
                    // Example: R:SAFE / WARNING / DANGER
                    lcd.print("R:");

                    if (forecastRisk == "WARMUP") {
                        lcd.print("COLLECTING");
                    }
                    else if (forecastRisk == "SAFE") {
                        lcd.print("SAFE");
                    }
                    else if (forecastRisk == "WARNING") {
                        lcd.print("WARNING");
                    }
                    else if (forecastRisk == "DANGER") {
                        lcd.print("DANGER");
                    }
                    else if (forecastRisk == "EXTREME") {
                        lcd.print("EXTREME");
                    }
                    else {
                        // Fallback: current rule-based system state
                        switch (currentState) {
                            case NORMAL:
                                lcd.print("NORMAL");
                                break;

                            case WARNING:
                                lcd.print("WARNING");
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

            vTaskDelay(5000 / portTICK_PERIOD_MS);
            continue;
        }

        // Current rule-based system state
        if (data.temperature < 30.0) {
            currentState = NORMAL;
        }
        else if (data.temperature < 60.0) {
            currentState = WARNING;
        }
        else {
            currentState = CRITICAL;
        }

        String json = "{\"page\":\"sensor\"" +
            String(",\"temperature\":") + String(data.temperature, 1) +
            String(",\"humidity\":") + String(data.humidity, 1) +
            String(",\"predictedTemp1h\":") + String(predictedTemp1h, 1) +
            String(",\"predictedHumi1h\":") + String(predictedHumi1h, 1) +
            String(",\"forecastRisk\":\"") + forecastRisk + "\"" +
            String(",\"recommendation\":\"") + recommendation + "\"" +
            String(",\"autoAction\":\"") + autoAction + "\"" +
            String(",\"earlyWarning\":") + String(earlyWarning ? "true" : "false") +
            String("}");

        Webserver_sendata(json);

        xQueueOverwrite(sensorQueue, &data);

        xSemaphoreGive(xTempSemaphore);
        xSemaphoreGive(xHumiditySemaphore);
        xSemaphoreGive(xLcdSemaphore);

        Serial.print("Humidity: ");
        Serial.print(data.humidity);
        Serial.print("%  Temperature: ");
        Serial.print(data.temperature);
        Serial.println("C");

        Serial.print("Predicted Temp 1h: ");
        Serial.print(predictedTemp1h, 1);
        Serial.print("C  Predicted Humi 1h: ");
        Serial.print(predictedHumi1h, 1);
        Serial.println("%");

        Serial.print("Forecast Risk: ");
        Serial.print(forecastRisk);
        Serial.print(" | Recommendation: ");
        Serial.print(recommendation);
        Serial.print(" | Auto Action: ");
        Serial.println(autoAction);

        vTaskDelay(5000 / portTICK_PERIOD_MS);
    }
}