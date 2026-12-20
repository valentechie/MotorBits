#include <WiFi.h>
#include "Adafruit_MQTT.h"
#include "Adafruit_MQTT_Client.h"
#include "credentials.h"
#include "esp_eap_client.h" // Use esp_eap_client.h instead,esp_wpa2.h

// Pines de Serial2 (comunicación con el Arduino UNO)
#define RXD2 33
#define TXD2 4

const char* ssid = "eduroam"; // para probar en casa: ssid = HOME_SSID y cambiar el WiFi.begin de abajo

const char* MQTT_SERVER = "193.147.79.117";
const int   MQTT_PORT   = 21883;
const char* MQTT_TOPIC  = "/SETR/2026/12/";
const char* CLIENT_ID = "MotorBits-12"; // id único en el broker

const char* TEAM_NAME = "MotorBits";
const char* TEAM_ID   = "12";

// Tiempos
const unsigned long PING_PERIOD = 4000; // ping cada 4s durante la vuelta
const unsigned long KEEPALIVE_PERIOD = 60000; // ping MQTT cuando no hay vuelta

WiFiClient espClient;
Adafruit_MQTT_Client mqtt(&espClient, MQTT_SERVER, MQTT_PORT, CLIENT_ID, "", "");
Adafruit_MQTT_Publish mqtt_pub(&mqtt, MQTT_TOPIC);

String recvBuff; // mensaje que llega del Arduino
bool   inMessage = false; // estamos dentro de un { ... }
bool   arduinoReady = false;
unsigned long lastHandshake = 0;
unsigned long lastKeepAlive = 0;

// Estado de la vuelta
bool lapRunning = false;
unsigned long lapStart = 0;
unsigned long nextPing = 0;
bool lineLost = false; // LINE_FOUND solo si hubo antes el LINE_LOST

void connect_wifi() {
  Serial.print(F("Connecting to network: "));
  Serial.println(ssid);
  WiFi.disconnect(true);

  // eduroam (WPA2-Enterprise). En casa: comentar esta línea y descomentar la de HOME_PASS
  WiFi.begin(ssid, WPA2_AUTH_PEAP, EAP_IDENTITY, EAP_USERNAME, EAP_PASSWORD);
  //WiFi.begin(ssid, HOME_PASS);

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
  while (!mqtt.connected()) {
    Serial.print(F("Connecting to MQTT broker... "));
    int8_t ret = mqtt.connect(); // 0 = conectado

    if (ret == 0) {
      Serial.println(F("connected!"));
    } else {
      Serial.print(F("failed: "));
      Serial.println(mqtt.connectErrorString(ret)); // texto del error
      mqtt.disconnect();
      Serial.println(F(" -> retrying in 2s"));
      delay(2000);
    }
  }
}

// Función que monta la parte común de los mensajes, sin cerrar la llave
// {"team_name":"MotorBits","id":"12","action":"XXX"
String json_header(const String& action) {
  return "{\"team_name\":\"" + String(TEAM_NAME) + "\",\"id\":\"" + String(TEAM_ID) +
         "\",\"action\":\"" + action + "\"";
}

// publica en topic
void publish_json(const String& jsonInfo) {
  if (mqtt_pub.publish(jsonInfo.c_str())) {
    Serial.print(F("MQTT sent: "));
  } else {
    Serial.print(F("MQTT FAILED: "));
  }
  Serial.println(jsonInfo);
}

// Publica un JSON con la acción
void publish_action(const String& action) {
  publish_json(json_header(action) + "}");
}

// Publica un JSON con la acción y un campo entero (time, distance)
void publish_int(const String& action, const String& key, long value) {
  publish_json(json_header(action) + ",\"" + key + "\":" + String(value) + "}");
}

// Publica un JSON con la acción y un campo decimal (VISIBLE_LINE -> 90.00)
void publish_float(const String& action, const String& key, float value) {
  publish_json(json_header(action) + ",\"" + key + "\":" + String(value, 2) + "}");
}

// Procesa un mensaje completo del Arduino, sin las llaves
void handle_arduino_message(const String& msg) {
  String action = msg;
  String value = "";

  // separamos la acción del valor por los ':'
  int sep = msg.indexOf(':');
  if (sep >= 0) {
    action = msg.substring(0, sep);
    value = msg.substring(sep + 1);
  }

  if (action == "ACK") {
    // el Arduino ha contestado al {READY}
    arduinoReady = true;
    Serial.println(F("Arduino ready"));

  } else if (action == "START_LAP") {
    lapRunning = true;
    lapStart = millis();
    nextPing = lapStart; // el primer ping sale con time = 0
    lineLost = false;
    publish_action(action);

  } else if (action == "END_LAP") {
    lapRunning = false; // dejamos de mandar pings
    publish_int(action, "time", millis() - lapStart);

  } else if (action == "OBSTACLE_DETECTED") {
    publish_int(action, "distance", value.toInt());

  } else if (action == "VISIBLE_LINE") {
    publish_float(action, "value", value.toFloat());

  } else if (action == "LINE_LOST") {
    lineLost = true;
    publish_action(action);

  } else if (action == "LINE_FOUND") {
    if (lineLost) { // solo si antes se mandó LINE_LOST
      lineLost = false;
      publish_action(action);
    }

  } else if (action == "INIT_LINE_SEARCH" || action == "STOP_LINE_SEARCH") {
    publish_action(action);

  } else {
    // cualquier otra cosa (ruido, eco...) NO se publica en MQTT
    Serial.print(F("Ignorado del Arduino: "));
    Serial.println(msg);
  }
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

// ping cada 4s empezando en 0 -> time = 0, 4000, 8000...
void send_ping() {
  if (lapRunning && millis() >= nextPing) {
    publish_int("PING", "time", millis() - lapStart);
    nextPing += PING_PERIOD; // sumamos el periodo para no acumular retraso
  }
}

// fuera de la vuelta no publicamos nada, así que hacemos ping al broker
// para que no nos cierre la conexión
void keep_alive() {
  if (!lapRunning && millis() - lastKeepAlive > KEEPALIVE_PERIOD) {
    lastKeepAlive = millis();
    if (!mqtt.ping()) {
      mqtt.disconnect(); // en el siguiente loop connect_mqtt() reconecta
    }
  }
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, RXD2, TXD2);

  connect_wifi();
  connect_mqtt();
}

void loop() {
  // Mantener WiFi y MQTT vivos
  if (WiFi.status() != WL_CONNECTED) {
    connect_wifi();
  }
  if (!mqtt.connected()) {
    connect_mqtt();
  }

  // Mientras no haya vuelta en marcha, mandamos {READY} cada 2 s
  // (si reseteamos el Arduino, vuelve a arrancar sin resetear el ESP32)
  // (solo llegamos aquí con WiFi y MQTT conectados)
  if (!lapRunning && millis() - lastHandshake > 2000) {
    Serial2.print("{READY}");
    Serial.println(F("Start message sent to Arduino"));
    lastHandshake = millis();
  }

  read_arduino();
  send_ping();
  keep_alive();
}