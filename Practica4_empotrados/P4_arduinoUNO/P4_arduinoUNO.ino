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

// mandamos al ESP32 {ACCION} o {ACCION:valor}
// el ESP32 monta el JSON y lo publica por MQTT
void send_esp(const char* action) {
  Serial.print('{');
  Serial.print(action);
  Serial.print('}');
}

void send_esp(const char* action, long value) {
  Serial.print('{');
  Serial.print(action);
  Serial.print(':');
  Serial.print(value);
  Serial.print('}');
}

// para VISIBLE_LINE, porcentaje con 2 decimales -> {VISIBLE_LINE:90.00}
void send_esp_float(const char* action, float value) {
  Serial.print('{');
  Serial.print(action);
  Serial.print(':');
  Serial.print(value, 2);
  Serial.print('}');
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

// true si alguno de los tres sensores ve la linea
bool sees_line(int s_l, int s_m, int s_r) {
  return s_l >= LINE_THRESHOLD || s_m >= LINE_THRESHOLD || s_r >= LINE_THRESHOLD;
}

// el led se pone verde si ve la linea
void update_led(bool line) {
  if (line) {
    detected_green();
  } else {
    not_detected();
  }
}

void loop() {
  switch(my_state) {
    case WAIT_ESP32: {
        String sendBuff;

        // To make this code works, remember that the switch S1 should be set to "CAM"
        while(1) {

          if (Serial.available()) {
            char c = Serial.read();
            sendBuff += c;
            
            if (c == '}')  {
              if (sendBuff == "{START}") {
                send_esp("OK"); // le avisamos para que deje de mandar {START}
                break;
              }
              sendBuff = "";
            }

          }
        }
        delay(500);
        my_state = LINE_FINDING;
      break;
    }
    
    case LINE_FINDING: {
        int s_l = analogRead(PIN_ITR20001_LEFT);
        int s_m = analogRead(PIN_ITR20001_MIDDLE);
        int s_r = analogRead(PIN_ITR20001_RIGHT);
        

        bool line = sees_line(s_l, s_m, s_r);
        update_led(line);

        if (s_m >= 950) {
          send_esp("START_LAP");
          my_state = NAVIGATION;
        } else if (s_r >= 200 && s_m >= 900) {
          my_state = NAVIGATION;
        } else if (s_l >= 200 && s_m >= 900){
          my_state = NAVIGATION;
        }
        
        delay(500);
      break;
      }

    case NAVIGATION: {
      // Bucle para ver hacia qué lado se puede mover
        int s_r = analogRead(PIN_ITR20001_RIGHT);
        int s_l = analogRead(PIN_ITR20001_LEFT);
        int s_m = analogRead(PIN_ITR20001_MIDDLE);

        update_led(sees_line(s_l, s_m, s_r));
      
      break;
    }
  }

}
