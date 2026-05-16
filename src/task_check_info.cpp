#include "task_check_info.h"

void Load_info_File()
{
  File file = LittleFS.open("/info.dat", "r");
  if (!file)
  {
    Serial.println("❌ /info.dat not found - config not loaded yet");
    return;
  }
  DynamicJsonDocument doc(4096);
  DeserializationError error = deserializeJson(doc, file);
  if (error)
  {
    Serial.print(F("❌ deserializeJson() failed: "));
    Serial.println(error.c_str());
  }
  else
  {
    // FIX: Use .as<String>() instead of strdup() - strdup() returns char* not String!
    WIFI_SSID = doc["WIFI_SSID"].as<String>();
    WIFI_PASS = doc["WIFI_PASS"].as<String>();
    CORE_IOT_TOKEN = doc["CORE_IOT_TOKEN"].as<String>();
    CORE_IOT_SERVER = doc["CORE_IOT_SERVER"].as<String>();
    CORE_IOT_PORT = doc["CORE_IOT_PORT"].as<String>();
    
    // Print debug info after loading
    Serial.println("\n===== CONFIG LOADED FROM /info.dat =====");
    Serial.print("WIFI_SSID: "); Serial.println(WIFI_SSID);
    Serial.print("WIFI_PASS length: "); Serial.println(WIFI_PASS.length());
    Serial.print("CORE_IOT_SERVER: "); Serial.println(CORE_IOT_SERVER);
    Serial.print("CORE_IOT_PORT: "); Serial.println(CORE_IOT_PORT);
    Serial.print("CORE_IOT_TOKEN length: "); Serial.println(CORE_IOT_TOKEN.length());
    Serial.println("========================================\n");
  }
  file.close();
}

void Delete_info_File()
{
  if (LittleFS.exists("/info.dat"))
  {
    LittleFS.remove("/info.dat");
  }
  ESP.restart();
}

void Save_info_File(String wifi_ssid, String wifi_pass, String CORE_IOT_TOKEN, String CORE_IOT_SERVER, String CORE_IOT_PORT)
{
  // Validate input
  if (wifi_ssid.isEmpty() || CORE_IOT_TOKEN.isEmpty() || CORE_IOT_SERVER.isEmpty() || CORE_IOT_PORT.isEmpty())
  {
    Serial.println("❌ ERROR: Cannot save config - missing SSID, Token, Server, or Port!");
    return;
  }

  Serial.println("\n===== SAVING CONFIG TO /info.dat =====");
  Serial.print("WIFI_SSID: "); Serial.println(wifi_ssid);
  Serial.print("WIFI_PASS length: "); Serial.println(wifi_pass.length());
  Serial.print("CORE_IOT_TOKEN length: "); Serial.println(CORE_IOT_TOKEN.length());
  Serial.print("CORE_IOT_SERVER: "); Serial.println(CORE_IOT_SERVER);
  Serial.print("CORE_IOT_PORT: "); Serial.println(CORE_IOT_PORT);
  Serial.println("=======================================");

  DynamicJsonDocument doc(4096);
  doc["WIFI_SSID"] = wifi_ssid;
  doc["WIFI_PASS"] = wifi_pass;
  doc["CORE_IOT_TOKEN"] = CORE_IOT_TOKEN;
  doc["CORE_IOT_SERVER"] = CORE_IOT_SERVER;
  doc["CORE_IOT_PORT"] = CORE_IOT_PORT;

  File configFile = LittleFS.open("/info.dat", "w");
  if (configFile)
  {
    serializeJson(doc, configFile);
    configFile.close();
    Serial.println("✅ Config saved successfully to /info.dat");
    Serial.println("🔄 Restarting ESP32...\n");
    delay(500);
    ESP.restart();
  }
  else
  {
    Serial.println("❌ ERROR: Unable to open /info.dat for writing!");
  }
}

bool check_info_File(bool check)
{
  if (!check)
  {
    Serial.println("\n===== Initializing LittleFS =====");
    if (!LittleFS.begin(true))
    {
      Serial.println("❌ LittleFS init failed!");
      return false;
    }
    Serial.println("✅ LittleFS initialized");
    
    Load_info_File();
  }
  
  if (WIFI_SSID.isEmpty() && WIFI_PASS.isEmpty())
  {
    Serial.println("❌ WiFi config is empty - no SSID/PASS saved");
    if (!check)
    {
      Serial.println("📱 Starting AP mode for initial configuration...\n");
      startAP();
    }
    return false;
  }
  
  Serial.println("✅ Config found - WiFi details available");
  return true;
}