#include "task_wifi.h"

void startAP()
{
    Serial.println("\n===== WiFi AP MODE STARTING =====");
    Serial.println("📶 No WiFi credentials found in config.");
    Serial.println("   Starting Access Point mode for initial setup...\n");
    
    WiFi.mode(WIFI_AP);
    WiFi.softAP(String(SSID_AP), String(PASS_AP));
    
    IPAddress apIP = WiFi.softAPIP();
    Serial.println("✅ AP Mode Activated!");
    Serial.print("📱 SSID: "); Serial.println(SSID_AP);
    Serial.print("🔐 Password: "); Serial.println(PASS_AP);
    Serial.print("📍 AP IP: "); Serial.println(apIP);
    Serial.println("\n⚠️  Connect to this AP and go to http://192.168.4.1 to configure WiFi!");
    Serial.println("==================================\n");
}

void startSTA()
{
    if (WIFI_SSID.isEmpty())
    {
        Serial.println("❌ ERROR: WIFI_SSID is empty! Cannot connect.");
        vTaskDelete(NULL);
    }

    Serial.println("\n===== WiFi STA MODE CONNECTING =====");
    Serial.print("SSID: "); Serial.println(WIFI_SSID);
    Serial.print("PASS length: "); Serial.println(WIFI_PASS.length());
    Serial.println("=====================================");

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

    // Add timeout: max 20 seconds to connect
    int maxAttempts = 200;  // 200 * 100ms = 20 seconds
    int attempts = 0;
    
    while (WiFi.status() != WL_CONNECTED && attempts < maxAttempts)
    {
        attempts++;
        delay(100);
        if (attempts % 10 == 0)  // Print every 1 second
        {
            Serial.print(".");
        }
    }

    if (WiFi.status() == WL_CONNECTED)
    {
        Serial.println("\n✅ WiFi Connected!");
        Serial.print("📍 Local IP: ");
        Serial.println(WiFi.localIP());
        Serial.print("📶 RSSI: ");
        Serial.println(WiFi.RSSI());
        Serial.println("");
        
        // Give semaphore to indicate WiFi is ready
        xSemaphoreGive(xBinarySemaphoreInternet);
    }
    else
    {
        Serial.println("\n❌ WiFi Connection FAILED!");
        Serial.print("Status code: ");
        Serial.println(WiFi.status());
        // Don't give semaphore, task will be deleted by caller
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
