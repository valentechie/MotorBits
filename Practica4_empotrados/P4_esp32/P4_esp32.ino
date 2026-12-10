#include <WiFi.h>
#include "credentials.h"

// Define specific pins for Serial2.
#define RXD2 33
#define TXD2 4

//SSID NAME
const char* ssid = "eduroam"; // eduroam SSID

String sendBuff;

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

void setup() {
  Serial.begin(115200);

  // Serial port to communicate with Arduino UNO
  Serial2.begin(9600, SERIAL_8N1, RXD2, TXD2);

  connect_wifi();

  Serial2.print("{ 'test': " + String(millis()) + " }");
  Serial.println("Message sent to Arduino!");
}

void loop() {
  // We always check if there is data in the serial buffer (max: 64 bytes)
  if (Serial2.available()) {
    char c = Serial2.read();
    sendBuff += c;

    if (c == '}') {
      Serial.print("Received data in serial port from Arduino: ");
      Serial.println(sendBuff);
      sendBuff = "";
    }
  }
}