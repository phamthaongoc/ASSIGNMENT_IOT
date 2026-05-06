#include "coreiot.h"
#include "led_blinky.h"

// ----------- CONFIGURE THESE! -----------
// const char* coreIOT_Server = "10.235.76.226";  
// const char* coreIOT_Token = "g7drm1amhd3dchr379xu";   // Device Access Token
// const int   mqttPort = 1883;
// ----------------------------------------

WiFiClient espClient;
PubSubClient client(espClient);


void reconnect() {
  // Loop until we're reconnected
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    // Attempt to connect (username=token, password=empty)
    //if (client.connect("ESP32Client", coreIOT_Token, NULL)) {
    String clientId = "ESP32Client-";
    clientId += String(random(0xffff), HEX);

    if (client.connect(clientId.c_str(), CORE_IOT_TOKEN.c_str(), NULL)) {
        
      Serial.println("connected to CoreIOT Server!");
      client.subscribe("v1/devices/me/rpc/request/+");
      Serial.println("Subscribed to v1/devices/me/rpc/request/+");

    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 5 seconds");
      delay(5000);
    }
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

  //Serial.print("Connecting to WiFi...");
  //WiFi.begin(wifi_ssid, wifi_password);
  //while (WiFi.status() != WL_CONNECTED) {
  
  // while (isWifiConnected == false) {
  //   delay(500);
  //   Serial.print(".");
  // }

  while(1){
    if (xSemaphoreTake(xBinarySemaphoreInternet, portMAX_DELAY)) {
      break;
    }
    delay(500);
    Serial.print(".");
  }

  if (CORE_IOT_SERVER.isEmpty() || CORE_IOT_TOKEN.isEmpty() || CORE_IOT_PORT.isEmpty()) {
    Serial.println("CoreIOT config is missing!");
    vTaskDelete(NULL);
  }

  Serial.println(" Connected!");

  client.setServer(CORE_IOT_SERVER.c_str(), CORE_IOT_PORT.toInt());
  client.setCallback(callback);

}

void coreiot_task(void *pvParameters){

    setup_coreiot();
    SensorData data;

    while(1){

        if (!client.connected()) {
            reconnect();
        }
        client.loop();

#if DEVICE_ROLE == NODE_SENSOR

        if (xQueuePeek(sensorQueue, &data, 0) == pdTRUE) {
          String payload = "{\"temperature\":" + String(data.temperature, 1) +
           ",\"humidity\":" + String(data.humidity, 1) +
           ",\"anomalyScore\":" + String(anomalyScore, 3) +
           ",\"anomalyDetected\":" + String(anomalyDetected ? "true" : "false") +
           ",\"nodeRole\":\"sensor\"" +
           "}";

          client.publish("v1/devices/me/telemetry", payload.c_str());
          Serial.println("Published payload: " + payload);
        }

#elif DEVICE_ROLE == NODE_ACTUATOR

        String payload = "{\"nodeRole\":\"actuator\",\"status\":\"online\"}";
        client.publish("v1/devices/me/telemetry", payload.c_str());
        Serial.println("Published actuator status: " + payload);

#endif

        vTaskDelay(10000);
    }
}
