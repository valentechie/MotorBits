#include <WiFi.h>
#include <PubSubClient.h>   // Gestor de librerías: "PubSubClient" (Nick O'Leary)
#include <ArduinoJson.h>    // Gestor de librerías: "ArduinoJson" (Benoit Blanchon), v7
#include "credentials.h"
#include "esp_wpa2.h"

// Pines de Serial2 (comunicación con el Arduino UNO)
#define RXD2 33
#define TXD2 4

// ---------- WiFi ----------
const char* ssid = "eduroam";

// ---------- MQTT (CAMBIAR por los datos que os den) ----------
const char* MQTT_SERVER = "193.147.79.117";
const int   MQTT_PORT   = 21883;
const char* MQTT_TOPIC  = "/SETR/2026/$ID_EQUIPO/";

// ---------- Datos del equipo (CAMBIAR según vuestro JSON) ----------
const char* TEAM_NAME = "MotorBits";
const char* TEAM_ID   = "12";

WiFiClient espClient;
PubSubClient client(espClient);

String recvBuff;            // mensaje que llega del Arduino
bool   inMessage = false;   // estamos dentro de un { ... }
bool   arduinoReady = false;
unsigned long lastHandshake = 0;

// ------------------------------------------------------------
void connect_wifi() {
  Serial.print(F("Connecting to network: "));
  Serial.println(ssid);
  WiFi.disconnect(true);

  WiFi.begin(ssid, WPA2_AUTH_PEAP, EAP_IDENTITY, EAP_USERNAME, EAP_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(F("."));
  }
  Serial.println("");
  Serial.println(F("WiFi is connected!"));
  Serial.print(F("IP address set: "));
  Serial.println(WiFi.localIP());
}

void connect_mqtt() {
  while (!client.connected()) {
    Serial.print(F("Connecting to MQTT broker... "));
    // ID único para que no choque con el de otros equipos
    String clientId = String(TEAM_NAME) + "-" + String((uint32_t)ESP.getEfuseMac(), HEX);

    if (client.connect(clientId.c_str())) {
      Serial.println(F("connected!"));
    } else {
      Serial.print(F("failed, rc="));
      Serial.print(client.state());
      Serial.println(F(" -> retrying in 2s"));
      delay(2000);
    }
  }
}

// Publica un JSON con la acción (y un valor opcional)
void publish_action(const String& action, const String& value) {
  JsonDocument doc;
  doc["team_name"] = TEAM_NAME;
  doc["id"]        = TEAM_ID;
  doc["action"]    = action;
  if (value.length() > 0) {
    doc["value"] = value;   // CAMBIAR el nombre del campo según vuestro JSON
  }

  char buffer[256];
  serializeJson(doc, buffer);

  if (client.publish(MQTT_TOPIC, buffer)) {
    Serial.print(F("MQTT sent: "));
  } else {
    Serial.print(F("MQTT FAILED: "));
  }
  Serial.println(buffer);
}

// Procesa un mensaje completo del Arduino, sin las llaves.
// Formato esperado: "ACCION" o "ACCION:valor"  (ej: "START_LAP", "OBSTACLE:15")
void handle_arduino_message(String msg) {
  String json = "{" + msg + "}";   // read_arduino() quita las llaves; se las devolvemos
  client.publish(MQTT_TOPIC, json.c_str());
}

// Lee Serial2 y solo guarda lo que va entre { y }
void read_arduino() {
  while (Serial2.available()) {
    char c = Serial2.read();

    if (c == '{') {
      inMessage = true;
      recvBuff = "";
    } else if (c == '}' && inMessage) {
      inMessage = false;
      handle_arduino_message(recvBuff);
      recvBuff = "";
    } else if (inMessage) {
      recvBuff += c;
      if (recvBuff.length() > 100) {   // evita que crezca sin límite
        inMessage = false;
        recvBuff = "";
      }
    }
  }
}

// ------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, RXD2, TXD2);

  connect_wifi();

  client.setServer(MQTT_SERVER, MQTT_PORT);
  connect_mqtt();
}

void loop() {
  // Mantener WiFi y MQTT vivos
  if (WiFi.status() != WL_CONNECTED) {
    connect_wifi();
  }
  if (!client.connected()) {
    connect_mqtt();
  }
  client.loop();

  // Hasta que el Arduino conteste, le mandamos la señal de arranque cada 2 s
  if (!arduinoReady && millis() - lastHandshake > 2000) {
    Serial2.print("{START}");
    Serial.println(F("Start message sent to Arduino"));
    lastHandshake = millis();
  }

  read_arduino();
}
