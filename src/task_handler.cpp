#include <task_handler.h>
#include "global.h"

void handleWebSocketMessage(String message)
{
    Serial.println(message);
    StaticJsonDocument<256> doc;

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
    else if (doc["page"] == "setting")
    {
        WIFI_SSID = doc["value"]["ssid"].as<String>();
        WIFI_PASS = doc["value"]["password"].as<String>();
        CORE_IOT_TOKEN = doc["value"]["token"].as<String>();
        CORE_IOT_SERVER = doc["value"]["server"].as<String>();
        CORE_IOT_PORT = doc["value"]["port"].as<String>();

        Serial.println("📥 Nhận cấu hình từ WebSocket:");
        Serial.println("SSID: " + WIFI_SSID);
        Serial.println("PASS: " + WIFI_PASS);
        Serial.println("TOKEN: " + CORE_IOT_TOKEN);
        Serial.println("SERVER: " + CORE_IOT_SERVER);
        Serial.println("PORT: " + CORE_IOT_PORT);

        // 👉 Gọi hàm lưu cấu hình
        Save_info_File(WIFI_SSID, WIFI_PASS, CORE_IOT_TOKEN, CORE_IOT_SERVER, CORE_IOT_PORT);

        // Phản hồi lại client (tùy chọn)
        String msg = "{\"status\":\"ok\",\"page\":\"setting_saved\"}";
        ws.textAll(msg);
    }
}
