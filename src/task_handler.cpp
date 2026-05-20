#include <task_handler.h>
#include "global.h"
#include "led_blinky.h"

// Forward declaration in case header include paths are not resolved by analyzer
void setTrafficLight(String state);

void handleWebSocketMessage(String message)
{
    Serial.println(message);
    StaticJsonDocument<1024> doc;

    DeserializationError error = deserializeJson(doc, message);
    if (error)
    {
        Serial.println("❌ Lỗi parse JSON!");
        return;
    }
    JsonObject value = doc["value"];
    if (doc["page"] == "device")
    {
        if (!value.containsKey("name") || !value.containsKey("status"))
            {
                Serial.println("⚠️ JSON thiếu name hoặc status");
                return;
            }

            String name = value["name"].as<String>();
            String status = value["status"].as<String>();

            bool isOn = status.equalsIgnoreCase("ON");

            Serial.printf("⚙️ Điều khiển %s → %s\n", name.c_str(), status.c_str());

            // LED Auto Mode
            if (name == "Single LED Auto Mode")
            {
                ledAutoEnabled = isOn;
                xSemaphoreGive(xTempSemaphore);
                Serial.print("LED Auto Mode: ");
                Serial.println(ledAutoEnabled ? "ON" : "OFF");
            }

            // NeoPixel Auto Mode
            else if (name == "NeoPixel Auto Mode")
            {
                neoAutoEnabled = isOn;
                xSemaphoreGive(xHumiditySemaphore);
                Serial.print("NeoPixel Auto Mode: ");
                Serial.println(neoAutoEnabled ? "ON" : "OFF");
            }
    }
    else if (doc["page"] == "control")
    {
        String device = doc["device"].as<String>();
        
        // Mode switching
        if (device == "mode")
        {
            String state = doc["state"].as<String>();
            if (state == "MANUAL")
            {
                manualMode = true;
                Serial.println("⚙️ Mode changed: MANUAL");
                xSemaphoreGive(xTempSemaphore);
                xSemaphoreGive(xHumiditySemaphore);
            }
            else if (state == "AUTO")
            {
                manualMode = false;
                Serial.println("⚙️ Mode changed: AUTO");
                Serial.println("LED follows temperature");
                Serial.println("NeoPixel follows humidity");
                xSemaphoreGive(xTempSemaphore);
                xSemaphoreGive(xHumiditySemaphore);
            }
        }
        // Traffic light command
        else if (device == "traffic_light")
        {
            String state = doc["state"].as<String>();
            setTrafficLight(state);
            Serial.printf("Traffic light command: %s\n", state.c_str());
        }
        // Manual LED control
        else if (device == "led")
        {
            // Read state if present
            bool hasState = doc.containsKey("state");
            bool hasBlink = doc.containsKey("blinkMs");
            unsigned long blinkMs = hasBlink ? doc["blinkMs"].as<unsigned long>() : 0;
            if (hasState) {
                String state = doc["state"].as<String>();
                manualLedState = state.equalsIgnoreCase("ON");
            }
            manualLedBlinkMs = blinkMs;
            Serial.printf("Manual LED state=%s blinkMs=%lu\n", manualLedState ? "ON" : "OFF", manualLedBlinkMs);
            xSemaphoreGive(xTempSemaphore);
        }
        // Manual NeoPixel control
        else if (device == "neopixel")
        {
            bool hasColor = doc.containsKey("color");
            bool hasBrightness = doc.containsKey("brightness");
            bool hasBlink = doc.containsKey("blinkMs");
            unsigned long blinkMs = hasBlink ? doc["blinkMs"].as<unsigned long>() : 0;

            if (hasColor) {
                manualNeoColor = doc["color"].as<String>();
            }
            if (hasBrightness) {
                manualNeoBrightness = doc["brightness"].as<uint8_t>();
            }
            manualNeoBlinkMs = blinkMs;
            Serial.printf("Manual Neo color=%s brightness=%d blinkMs=%lu\n", manualNeoColor.c_str(), manualNeoBrightness, manualNeoBlinkMs);
            xSemaphoreGive(xHumiditySemaphore);
        }
    }
    else if (doc["page"] == "setting")
    {
        WIFI_SSID = doc["value"]["ssid"].as<String>();
        WIFI_PASS = doc["value"]["password"].as<String>();
        CORE_IOT_TOKEN = doc["value"]["token"].as<String>();
        CORE_IOT_SERVER = doc["value"]["server"].as<String>();
        CORE_IOT_PORT = doc["value"]["port"].as<String>();

        Serial.println("CONFIG RECEIVED FROM WEBFORM");
        Serial.print("SSID: "); Serial.println(WIFI_SSID);
        Serial.print("PASS length: "); Serial.println(WIFI_PASS.length());
        Serial.print("TOKEN length: "); Serial.println(CORE_IOT_TOKEN.length());
        Serial.print("SERVER: "); Serial.println(CORE_IOT_SERVER);
        Serial.print("PORT: "); Serial.println(CORE_IOT_PORT);

        Save_info_File(WIFI_SSID, WIFI_PASS, CORE_IOT_TOKEN, CORE_IOT_SERVER, CORE_IOT_PORT);

        String msg = "{\"status\":\"ok\",\"page\":\"setting_saved\"}";
        ws.textAll(msg);
    }
}
