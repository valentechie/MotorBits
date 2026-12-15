#include "config.h"
#include "ultrasonidos.h"
#include "sensor_if.h"
#include "motors.h"
#include "led.h"   // aquí están Color(), detected_green() y not_detected()

states my_state = WAIT_ESP32;

// controlador
bool pid_reset = false;
float controller = 0;
unsigned long last_time = 0;
unsigned long now = 0;

// datos linea detectada
unsigned long total_detections = 0;
unsigned long line_detections = 0;

// velocidad base: con 50 los motores no tienen fuerza para arrancar
float v = 100;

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

// para VISIBLE_LINE, porcentaje con 2 decimales
void send_esp_float(const char* action, float value) {
  Serial.print('{');
  Serial.print(action);
  Serial.print(':');
  Serial.print(value, 2);
  Serial.print('}');
}

void loop() {
  switch(my_state) {
    case WAIT_ESP32: {
        set_motors(0,0);
        String sendBuff;

        // To make this code works, remember that the switch S1 should be set to "CAM"
        while(true) {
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
      // en este estado simplemente damos inicio a la vuelta y nos aseguramos de haber detectado la linea desde el inicio
        if (line_detected()) {
          lineLostSent = false; // hemos detectado la linea, por tanto ponemos que no ha sido perdida
          line_missing = false;
          detected_green();

          line_detections = 0;
          total_detections = 0;

          // obstáculo: empezamos sin lecturas previas
          obstacle_hits = 0;
          last_obstacle_check = millis();

          // Actualizamos
          integral = 0.0;
          last_time = micros();
          pid_reset = true;

          send_esp("START_LAP");
          my_state = NAVIGATION;
        } else {
          // esperamos a que detecte la linea
          not_detected();
        }
      break;
    }

    case NAVIGATION: {
        // Actualizamos
        now = micros();

        // Comprobamos si hemos detectado un obstáculo
        if (obstacle_detected()) {
          // pasamos a frenado
          set_motors(0, 0);
          stop_time = millis();
          my_state = OBSTACLE_STOP;
          break;
        }

        // Leemos los sensores UNA sola vez por vuelta
        bool seen = line_detected();
        total_detections++;
        float error;

        // Comprobamos si hemos detectado la linea
        if (seen) {
          line_detections += 1; // aumentamos el numero de detecciones de linea
          line_missing = false;
          // encendemos el led verde
          detected_green();

          // realizamos el calculo proporcional para el avance
          float L = (s_l - floor_l) / (line_l - floor_l);
          float M = (s_m - floor_m) / (line_m - floor_m);
          float R = (s_r - floor_r) / (line_r - floor_r);
          // limitamos los valores para poder hacer el calculo del error
          L = constrain(L, 0.0, 1.0);
          M = constrain(M, 0.0, 1.0);
          R = constrain(R, 0.0, 1.0);

          // calculamos la posición de la linea
          // -1 izquierda, 0 centro, 1 derecha
           float sum = L + M + R;
          if (sum > 0.0) {
            error = (-1*L + 0*M + 1*R) / sum;
          } else {
            error = last_error; // protección: no dividir entre 0
          }
          last_error = error;
        }else {
          // Perdemos la linea
          // pasamos el led a color rojo
          not_detected();

          if (!line_missing) {
            // primer fallo detectado inicia el contador
            line_missing = true;
            lostSince = millis();
          }

          if (millis()-lostSince >= LINE_TOLERANCE) {
            // ha pasado el tiempo máximo de espera, pasamos a busacar la linea
            send_esp("LINE_LOST");
            send_esp("INIT_LINE_SEARCH");
            lineLostSent = true;
            search_start = millis();
            my_state = LINE_SEARCH;
            // salimos inmediatamnete del estado
            break;
          }

          // si todavía no ha pasado el tiempo límite mantenemos el error máximo anterior
          if (last_error >= 0) {
            error = 1.0;
          } else {
            error = -1.0;
          }
        }

        // controlador
        float derivative = 0.0;
        if (!pid_reset) {
          dt = (now - last_time) / 1000000.0; // lo pasamos a segundos
          if (dt > 0.0) {
            derivative = (error - error_before) / dt;
            integral = constrain(integral + error * dt, -INTEGRAL_LIMIT, INTEGRAL_LIMIT);
          }
        }
        // (en la primera vuelta tras un reinicio no hay derivada: evita el tirón)
        controller = KP*error + KI*integral + KD*derivative;

        float left = v + controller;
        float right = v - controller;

        // hacemos que el coche navegue
        set_motors(left, right);

        // actualizamos parámetros
        error_before = error;
        last_time = now;
        pid_reset = false;

      break;
    }

    case LINE_SEARCH: {
        // leemos los sensores infra rojos
        bool seen = line_detected();
        total_detections++;

        if (seen) {
          line_detections += 1;
          detected_green();
          // mandamos un mensaje de que hemos encontrado la linea si es que estabamos perdidos
          send_esp("STOP_LINE_SEARCH");
          if (lineLostSent) {
            send_esp("LINE_FOUND");
          }
          lineLostSent = false;
          line_missing = false;

          // Actualizamos
          integral = 0.0;
          last_time = micros();
          pid_reset = true;
          // seguimos navegando
          my_state = NAVIGATION;

          break;
        }
        // si no encontramos la linea mantenemos el led en rojo y buscamos
        not_detected();

        if (millis() - lostSince >= MAX_TIME) {
          // paramos motores lleva perdido demasiado tiempo
          set_motors(0,0);
          my_state = FINISHED;
          break;
        }

        // giramos de forma activa buscando la linea
        // giramos hacia el lado de lastError
        int dir = 0;
        unsigned long t = millis() - search_start;
        if (last_error >= 0) {
          dir = 1;
        }else {
          dir = -1;
        }

        if (t >= SEARCH_T1 && t < 3UL * SEARCH_T1) {
          dir = -dir;
        }
        // dir = 1, gira a la derecha (izquierda adelante, derecha atrás)
        set_motors(dir * SEARCH_SPEED, -dir * SEARCH_SPEED);

      break;
    }

    case OBSTACLE_STOP: {
        // paramos motores inmediatamnete
        set_motors(0,0);

        // dejamos que el coche termine de frenar antes de medir
        if (millis() - stop_time < STOP_SETTLE) {
          break;
        }

        // medimos la distancia final
        float distance = measure_distance();
        if (distance == 0) {
          // en este caso usamos la sitancia con la que paramos
          distance = obstacle_distance;
        }

        // el ESP32 espera OBSTACLE_DETECTED (no OBSTACLE)
        send_esp("OBSTACLE_DETECTED", (long)round(distance));

        // END_LAP antes que VISIBLE_LINE, el ESP32 calcula el tiempo al recibirlo
        send_esp("END_LAP");

        float percentage = 0.0;
        if (total_detections > 0) {
          percentage = 100.0 * line_detections / total_detections;
        }
        send_esp_float("VISIBLE_LINE", percentage);

        my_state = FINISHED;

      break;
    }

    case FINISHED: {
        // paramos motores
        set_motors(0,0);

      break;
    }
  }
}
