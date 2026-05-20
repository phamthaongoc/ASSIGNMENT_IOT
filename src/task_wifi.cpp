#include "task_wifi.h"

void startAP()
{
    Serial.println("Starting AP mode");
    Serial.println("SSID: " SSID_AP);
    Serial.print("Password: ");
    Serial.println(PASS_AP);
    

    WiFi.mode(WIFI_AP);
    WiFi.softAP(String(SSID_AP), String(PASS_AP));

    IPAddress apIP = WiFi.softAPIP();
    Serial.print("AP IP: ");
    Serial.println(apIP);
}

void startSTA()
{
    if (WIFI_SSID.isEmpty())
    {
        Serial.println("❌ ERROR: WIFI_SSID is empty! Cannot connect.");
        return;
    }

    Serial.println("Connecting WiFi STA...");
    Serial.print("SSID: "); Serial.println(WIFI_SSID);
    Serial.print("PASS length: "); Serial.println(WIFI_PASS.length());

    WiFi.mode(WIFI_STA);
    if (WIFI_PASS.isEmpty())
    {
        WiFi.begin(WIFI_SSID.c_str());
        Serial.println("⏳ Connecting (no password)...");
    }
    else
    {
        WiFi.begin(WIFI_SSID.c_str(), WIFI_PASS.c_str());
        Serial.println("⏳ Connecting (with password)...");
    }

    int maxAttempts = 200;
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < maxAttempts)
    {
        attempts++;
        delay(100);
        if (attempts % 10 == 0)
        {
            Serial.print(".");
        }
    }

    if (WiFi.status() == WL_CONNECTED)
    {
        Serial.println("\nWiFi Connected");
        Serial.print("Local IP: ");
        Serial.println(WiFi.localIP());
        Serial.print("RSSI: ");
        Serial.println(WiFi.RSSI());
        xSemaphoreGive(xBinarySemaphoreInternet);
    }
    else
    {
        Serial.println("\n❌ WiFi Connection FAILED!");
        Serial.print("Status code: ");
        Serial.println(WiFi.status());
        startAP();
    }
}

bool Wifi_reconnect()
{
    const wl_status_t status = WiFi.status();
    if (status == WL_CONNECTED)
    {
        return true;
    }
    
    Serial.println("⚠️  WiFi disconnected, attempting to reconnect...");
    startSTA();
    
    if (WiFi.status() == WL_CONNECTED)
    {
        Serial.println("✅ WiFi reconnected successfully!");
        return true;
    }
    else
    {
        Serial.println("❌ WiFi reconnection failed!");
        return false;
    }
}
