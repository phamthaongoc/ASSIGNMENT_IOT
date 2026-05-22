#include "coreiot.h"
#include "led_blinky.h"

// ----------- CONFIGURE THESE! -----------
 //const char* coreIOT_Server = "10.235.76.226";  
 //const char* coreIOT_Token = "g7drm1amhd3dchr379xu";   // Device Access Token
 const int   mqttPort = 1883;
// ----------------------------------------

WiFiClient espClient;
PubSubClient client(espClient);


void reconnect() {
  // Loop until we're reconnected
  int reconnectAttempts = 0;
  const int maxReconnectAttempts = 10;  // Max 10 attempts per call
  
  while (!client.connected() && reconnectAttempts < maxReconnectAttempts) {
    reconnectAttempts++;
    Serial.print("🔗 MQTT Connection attempt #");
    Serial.print(reconnectAttempts);
    Serial.println("...");
    
    // Attempt to connect (username=token, password=empty)
    String clientId = "ESP32Client-";
    clientId += String(random(0xffff), HEX);

    if (client.connect(clientId.c_str(), CORE_IOT_TOKEN.c_str(), NULL)) {
        Serial.println("✅ MQTT Connected to CoreIOT Server!");
        Serial.print("📡 Server: ");
        Serial.print(CORE_IOT_SERVER);
        Serial.print(":");
        Serial.println(CORE_IOT_PORT);
        
        client.subscribe("v1/devices/me/rpc/request/+");
        Serial.println("✅ Subscribed to v1/devices/me/rpc/request/+");
        return;  // Success!

    } else {
      int state = client.state();
      Serial.print("❌ MQTT Connection failed, error code: ");
      Serial.print(state);
      Serial.print(" (");
      
      // Print error description
      switch(state) {
        case -4: Serial.print("CONNECT_TIMEOUT"); break;
        case -3: Serial.print("CONNECT_FAILED"); break;
        case -2: Serial.print("DISCONNECTED"); break;
        case -1: Serial.print("SOCKET_ERROR"); break;
        case 0: Serial.print("Connected"); break;
        case 1: Serial.print("BAD_PROTOCOL"); break;
        case 2: Serial.print("BAD_CLIENT_ID"); break;
        case 3: Serial.print("UNAVAILABLE"); break;
        case 4: Serial.print("BAD_CREDENTIALS"); break;
        case 5: Serial.print("UNAUTHORIZED"); break;
        default: Serial.print("UNKNOWN");
      }
      Serial.println(")");
      
      if (reconnectAttempts < maxReconnectAttempts) {
        Serial.print("⏳ Retrying in 5 seconds...\n");
        delay(5000);
      }
    }
  }
  
  if (!client.connected()) {
    Serial.println("❌ MQTT reconnection exhausted max attempts!");
  }
}


void callback(char* topic, byte* payload, unsigned int length) {
  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.println("] ");

  // Allocate a temporary buffer for the message
  char message[length + 1];
  memcpy(message, payload, length);
  message[length] = '\0';
  Serial.print("Payload: ");
  Serial.println(message);

  // Parse JSON
  StaticJsonDocument<256> doc;
  DeserializationError error = deserializeJson(doc, message);

  if (error) {
    Serial.print("deserializeJson() failed: ");
    Serial.println(error.c_str());
    return;
  }

  const char* method = doc["method"];

  if (method == NULL) {
    Serial.println("RPC method is missing!");
    return;
  }

  if (strcmp(method, "setStateLED") == 0) {
    String state = "";

    if (doc["params"].is<const char*>()) {
      state = doc["params"].as<String>();
    }
    else if (doc["params"]["state"].is<const char*>()) {
      state = doc["params"]["state"].as<String>();
    }

    Serial.print("Received LED state from RuleChain: ");
    Serial.println(state);

#if DEVICE_ROLE == NODE_ACTUATOR
    setTrafficLight(state);
#else
    Serial.println("This is sensor node, ignore LED RPC.");
#endif
}
}


void setup_coreiot(){
  Serial.println("\n===== CoreIOT Task Starting =====");
  
  // Wait for WiFi connection with timeout
  Serial.println("⏳ Waiting for WiFi to connect (max 30 seconds)...");
  
  if (xSemaphoreTake(xBinarySemaphoreInternet, pdMS_TO_TICKS(30000)) == pdFALSE) {
    Serial.println("❌ WiFi semaphore timeout! CoreIOT cannot proceed.");
    Serial.println("   Check WiFi credentials in config.");
    vTaskDelete(NULL);
  }

  // Validate CoreIOT config
  if (CORE_IOT_SERVER.isEmpty() || CORE_IOT_TOKEN.isEmpty() || CORE_IOT_PORT.isEmpty()) {
    Serial.println("❌ CoreIOT config is missing!");
    Serial.print("   SERVER: "); Serial.println(CORE_IOT_SERVER.isEmpty() ? "❌ EMPTY" : CORE_IOT_SERVER);
    Serial.print("   TOKEN: "); Serial.println(CORE_IOT_TOKEN.isEmpty() ? "❌ EMPTY" : "✅ Present");
    Serial.print("   PORT: "); Serial.println(CORE_IOT_PORT.isEmpty() ? "❌ EMPTY" : CORE_IOT_PORT);
    vTaskDelete(NULL);
  }

  Serial.println("✅ WiFi Connected! Starting MQTT...");
  Serial.println("\n===== CoreIOT Config =====");
  Serial.print("SERVER: "); Serial.println(CORE_IOT_SERVER);
  Serial.print("PORT: "); Serial.println(CORE_IOT_PORT);
  Serial.print("TOKEN length: "); Serial.println(CORE_IOT_TOKEN.length());
#if DEVICE_ROLE == NODE_SENSOR
  Serial.println("MODE: 🔷 SENSOR NODE");
#elif DEVICE_ROLE == NODE_ACTUATOR
  Serial.println("MODE: 🔴 ACTUATOR NODE");
#endif
  Serial.println("==========================\n");

  // Setup MQTT client
  client.setServer(CORE_IOT_SERVER.c_str(), CORE_IOT_PORT.toInt());
  client.setCallback(callback);
}

void coreiot_task(void *pvParameters){
    setup_coreiot();
    SensorData data;
    int publishCount = 0;

    while(1){
        if (!client.connected()) {
            Serial.println("🔄 MQTT disconnected, attempting reconnect...");
            reconnect();
        }
        
        client.loop();

#if DEVICE_ROLE == NODE_SENSOR

        if (xQueuePeek(sensorQueue, &data, 0) == pdTRUE) {
          String payload = "{\"temperature\":" + String(data.temperature, 1) +
          ",\"humidity\":" + String(data.humidity, 1) +
          ",\"predictedTemp1h\":" + String(predictedTemp1h, 1) +
          ",\"predictedHumi1h\":" + String(predictedHumi1h, 1) +
          ",\"forecastRisk\":\"" + forecastRisk + "\"" +
          ",\"recommendation\":\"" + recommendation + "\"" +
          ",\"autoAction\":\"" + autoAction + "\"" +
          ",\"earlyWarning\":" + String(earlyWarning ? "true" : "false") +
          ",\"nodeRole\":\"sensor\"" +
          "}";

          if (client.publish("v1/devices/me/telemetry", payload.c_str())) {
            publishCount++;
            if (publishCount % 6 == 0) {  // Print every 60 seconds (10s interval * 6)
              Serial.print("📊 Published sensor data #");
              Serial.print(publishCount);
              Serial.print(" - Temp: ");
              Serial.print(data.temperature, 1);
              Serial.print("°C, Humi: ");
              Serial.print(data.humidity, 1);
              Serial.print("%, Anomaly: ");
              Serial.println(anomalyDetected ? "YES" : "NO");
            }
          } else {
            Serial.println("❌ Failed to publish sensor data!");
          }
        }

#elif DEVICE_ROLE == NODE_ACTUATOR

        String payload = "{\"nodeRole\":\"actuator\",\"status\":\"online\"}";
        if (client.publish("v1/devices/me/telemetry", payload.c_str())) {
          publishCount++;
          if (publishCount % 6 == 0) {  // Print every 60 seconds
            Serial.print("📡 Published actuator status #");
            Serial.println(publishCount);
          }
        } else {
          Serial.println("❌ Failed to publish actuator status!");
        }

#endif

        vTaskDelay(10000 / portTICK_PERIOD_MS);
    }
}
