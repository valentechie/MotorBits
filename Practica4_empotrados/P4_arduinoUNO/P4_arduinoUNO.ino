#include "config.h"

states my_state = WAIT_ESP32;

void setup() {
  Serial.begin(9600);

  // led RGB
  FastLED.addLeds<NEOPIXEL, PIN_RGBLED>(leds, NUM_LEDS);
  FastLED.setBrightness(20);

  // sensor infra-rojo
  pinMode(PIN_ITR20001_RIGHT, INPUT);
  pinMode(PIN_ITR20001_LEFT, INPUT);
  pinMode(PIN_ITR20001_MIDDLE, INPUT);

  // ultrasonidos
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  // inciamos el trigger low
  digitalWrite(TRIG_PIN, LOW);

  // motores
  pinMode(PIN_Motor_STBY, OUTPUT);
  digitalWrite(PIN_Motor_STBY, HIGH); // controlable
  // derecha
  pinMode(PIN_Motor_AIN_1, OUTPUT); // dirección HIGH = frente, LOW = atras
  pinMode(PIN_Motor_PWMA, OUTPUT); // vel 0-255
  //izquierda
  pinMode(PIN_Motor_BIN_1, OUTPUT); // dirección HIGH = frente, LOW = atras
  pinMode(PIN_Motor_PWMB, OUTPUT); // vel 0-255

}

uint32_t Color(uint8_t r, uint8_t g, uint8_t b) {
  return (((uint32_t)r << 16) | ((uint32_t)g << 8) | b);
}

void detected_green() {
  // Mostramos el led en verde
  int r=0,g=255,b=0;
  FastLED.showColor(Color(r, g, b));
}

void not_detected() {
  // mostramos rojo en el led cuando la linea no es detectada
  int r=255,g=0,b=0;
  FastLED.showColor(Color(r, g, b));
}

void loop() {
  switch(my_state) {
    case WAIT_ESP32:
        String sendBuff;

        // To make this code works, remember that the switch S1 should be set to "CAM"
        while(1) {

          if (Serial.available()) {
            char c = Serial.read();
            sendBuff += c;
            
            if (c == '}')  {
              Serial.print("Received data in serial port from ESP32: ");
              Serial.println(sendBuff);

              sendBuff = "";
              break;
            } 

          }
        }
        Serial.print("Starting the race");
        my_state = LINE_FINDING;
      break;
    
    case LINE_FINDING:
        int s_r = analogRead(PIN_ITR20001_RIGHT);
        int s_l = analogRead(PIN_ITR20001_LEFT);
        int s_m = analogRead(PIN_ITR20001_MIDDLE);

        Serial.print("L:");
        Serial.print(s_l);
        Serial.print("\tM:");
        Serial.print(s_m);
        Serial.print("\tR:");
        Serial.println(s_r);
      break;

    case NAVIGATION:
      // Bucle para ver hacia qué lado se puede mover
      
      break;
  }

}
