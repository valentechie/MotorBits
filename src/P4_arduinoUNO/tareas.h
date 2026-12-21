#ifndef TAREAS_H
#define TAREAS_H

#include <Arduino_FreeRTOS.h>
#include <queue.h>
#include <string.h>

#define NAVIGATION_PERIOD_MS 16 // 1 tick
#define ULTRASONIC_PERIOD_MS 32 // 2 ticks
#define COMMS_PERIOD_MS 16 // 1 tick

states my_state = WAIT_ESP32;
// true desde que mandamos LINE_LOST hasta que mandamos LINE_FOUND.
// El LED rojo depende SOLO de esto, así siempre coincide con los mensajes
bool line_lost_sent = false;

// controlador
bool pid_reset = false;
float controller = 0;

// datos linea detectada
unsigned long total_detections = 0;
unsigned long line_detections = 0;

// velocidad base
float v = 255;

// Eventos que recibe la tarea de navegación
enum EventType {
    EVENT_START,
    EVENT_OBSTACLE
};

struct TaskEvent {
    uint8_t type;
};

// Mensajes que enviaremos al ESP32
enum MsgType {
    MSG_START_LAP,
    MSG_END_LAP,
    MSG_OBSTACLE_DETECTED,
    MSG_LINE_LOST,
    MSG_LINE_FOUND,
    MSG_INIT_LINE_SEARCH,
    MSG_STOP_LINE_SEARCH,
    MSG_VISIBLE_LINE
};

struct SerialMessage {
    uint8_t type;
    int16_t value; // distancia en VISIBLE_LINE
};

// Nombres de los mensajes guardados en FLASH (PROGMEM) para no gastar RAM
const char name0[] PROGMEM = "START_LAP";
const char name1[] PROGMEM = "END_LAP";
const char name2[] PROGMEM = "OBSTACLE_DETECTED";
const char name3[] PROGMEM = "LINE_LOST";
const char name4[] PROGMEM = "LINE_FOUND";
const char name5[] PROGMEM = "INIT_LINE_SEARCH";
const char name6[] PROGMEM = "STOP_LINE_SEARCH";
const char name7[] PROGMEM = "VISIBLE_LINE";
const char* const msg_names[] PROGMEM = {name0, name1, name2, name3, name4, name5, name6, name7};

// Colas de comunicación entre tareas
QueueHandle_t eventQueue;
QueueHandle_t serialQueue;

// Indicamos si la tarea de ultrasonidos debe medir
// (bool y uint8_t son accesos atómicos en el AVR: 1 byte)
volatile bool ultrasonic_enabled = false;
// Última distancia medida delante (cm), NO_OBSTACLE si no hay nada
volatile uint8_t front_cm = NO_OBSTACLE;

// Enviamos mensajes a la cola, no directamente por Serial
void send_esp(uint8_t type, int16_t value = 0) {
    SerialMessage msg;
    msg.type = type;
    msg.value = value;
    xQueueSend(serialQueue, &msg, 0);
}

static void TaskNavigation(void* pvParameters) {
    TickType_t xLastWakeTime;
    // Guardamos el instante inicial
    xLastWakeTime = xTaskGetTickCount();
    TaskEvent event;

    while(1) {
        // COMPROBAMOS LOS EVENTOS RECIBIDOS
        while (xQueueReceive(eventQueue, &event, 0) == pdPASS) {
            if (event.type == EVENT_START && my_state == WAIT_ESP32) {
              my_state = LINE_FINDING;
            }

            if (event.type == EVENT_OBSTACLE && (my_state == NAVIGATION || my_state == LINE_SEARCH)) {
              set_motors(0, 0);
              stop_time = millis();
              my_state = OBSTACLE_STOP;
            }
        }

        // Indicamos a la tarea de ultrasonidos cuándo debe trabajar
        ultrasonic_enabled = (my_state == NAVIGATION || my_state == LINE_SEARCH);

        // ejecutamos la máquina de estados
        switch(my_state) {
          case WAIT_ESP32: {
              set_motors(0,0);
            break;
          }
          case LINE_FINDING: {
            bool seen = line_detected();

            // encendemos el led en base a si detectamos linea o no
            set_led(seen);

            // en este estado simplemente damos inicio a la vuelta y nos aseguramos de haber detectado la linea desde el inicio
            if (seen) {
                line_missing = false;

                line_detections = 0;
                total_detections = 0;

                // la primera vuelta del PD no calcula la derivada
                pid_reset = true;


                send_esp(MSG_START_LAP);
                line_lost_sent = false;

                my_state = NAVIGATION;
            }

            break;
          }

          case NAVIGATION: {
              // Leemos los sensores UNA sola vez por vuelta
              bool seen = line_detected();
              total_detections++;
              float error;
              // encendemos el led en base a si detectamos linea o no
              set_led(!line_lost_sent);

              // Comprobamos si hemos detectado la linea
              if (seen) {
                line_detections += 1; // aumentamos el numero de detecciones de linea
                line_missing = false;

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

                // ÚNICO CAMBIO EN EL CONTROL: last_error solo guarda hacia qué
                // lado se fue la línea. Si la línea está centrada (error ~0) NO
                // lo tocamos. Antes, yendo centrado last_error = 0 y al perder la
                // línea giraba SIEMPRE a la derecha, aunque la curva fuera a la izquierda
                if (error > 0.1 || error < -0.1) {
                  last_error = error;
                }

              } else {
                // Perdemos la linea
                if (!line_missing) {
                  // primer fallo detectado inicia el contador
                  line_missing = true;
                  lostSince = millis();
                }

                if (millis()-lostSince >= LINE_TOLERANCE) {
                  // ha pasado el tiempo máximo de espera, pasamos a busacar la linea
                  send_esp(MSG_LINE_LOST);
                  send_esp(MSG_INIT_LINE_SEARCH);
                  line_lost_sent = true;
                  set_led(false); // rojo justo al mandar LINE_LOST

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

              // en recta no corregimos errores pequeños: ruedas iguales = máxima velocidad
              //if (error > -0.12 && error < 0.12) error = 0.0;

              // controlador PD (periodo fijo de 16 ms, no hace falta dt)
              float derivative = 0.0;
              if (!pid_reset) {
                derivative = error - error_before; // cambio del error en un periodo
              }
              controller = KP*error + KD*derivative;

              // guardamos para la siguiente vuelta
              error_before = error;
              pid_reset = false;

              float v_now = v;

              // en curva bajamos la velocidad: cuanto más lejos está la línea del centro, más lento
              //v_now = v - V_CURVE * fabs(error);
              // en curva frenamos de golpe, pero al salir aceleramos poco a poco
              float v_target = v - V_CURVE * fabs(error);
              if (v_target < v_filtered) {
                v_filtered = v_target;
              } else {
                v_filtered = min(v_filtered + V_RECOVER, v_target);
              }
              v_now = v_filtered;

              // Si hay un obstáculo cerca bajamos la velocidad poco a poco,
              // así al llegar a STOP_DISTANCE el coche frena en pocos cm
              uint8_t d = front_cm; // lectura atómica (1 byte)
              if (d < SLOW_DISTANCE) {
                float v_obst = V_MIN + (v - V_MIN) * (float)(d - STOP_DISTANCE) / (SLOW_DISTANCE - STOP_DISTANCE);
                v_obst = constrain(v_obst, V_MIN, v);
                v_now = min(v_now, v_obst);
              }

              float left = v_now + controller;
              float right = v_now - controller;

              // Limitamos proporcionalmente para no superar PWM 255
              float max_motor = max(abs(left), abs(right));

              if (max_motor > 255) {
                  float scale = 255.0 / max_motor;
                  left *= scale;
                  right *= scale;
              }

              // hacemos que el coche navegue
              set_motors(left, right);


            break;
          }

          case LINE_SEARCH: {
            // leemos los sensores infra rojos
            bool seen = line_detected();
            total_detections++;
            // encendemos el led en base a si detectamos linea o no
            //set_led(seen);

            if (seen) {
              line_detections += 1;
              // la hemos encontrado: paramos la búsqueda
              send_esp(MSG_STOP_LINE_SEARCH);
              send_esp(MSG_LINE_FOUND);
              line_lost_sent = false;
              set_led(true); // verde justo al mandar LINE_FOUND
              line_missing = false;

              // al volver a la línea, sin derivada en la primera vuelta (evita el tirón)
              pid_reset = true;

              // seguimos navegando
              my_state = NAVIGATION;

              break;
            }

            if (millis() - lostSince >= MAX_TIME) {
              // paramos motores lleva perdido demasiado tiempo
              set_motors(0,0);
              my_state = FINISHED;
              break;
            }

            // giramos sobre nosotros mismos hacia el último lado donde vimos la línea
            // dir = 1 -> derecha (izquierda adelante, derecha atrás)
            int dir = (last_error >= 0) ? 1 : -1;
            set_motors(dir * SEARCH_SPEED, -dir * SEARCH_SPEED);

            break;
          }

          case OBSTACLE_STOP: {
            // paramos motores inmediatamnete
            set_motors(0,0);

            // el LED sigue indicando si vemos la línea
            //set_led(line_detected());
            set_led(!line_lost_sent);

            // dejamos que el coche termine de frenar antes de medir
            if (millis() - stop_time < STOP_SETTLE) {
              break;
            }

            // Medimos la distancia final con el coche ya parado
            // (la tarea de ultrasonidos ya no mide en este estado, no hay conflicto)
            float distance = 0;
            for (uint8_t i = 0; i < 3 && distance <= 0; i++) {
              distance = measure_distance();
            }

            send_esp(MSG_OBSTACLE_DETECTED, (int16_t)round(distance));

            // END_LAP antes que VISIBLE_LINE, el ESP32 calcula el tiempo al recibirlo
            send_esp(MSG_END_LAP);

            float percentage = 0.0;

            if (total_detections > 0) {
              percentage = 100.0 * line_detections / total_detections;
            }

            // lo mandamos multiplicado por 100 (90.25 % -> 9025)
            send_esp(MSG_VISIBLE_LINE, (int16_t)round(percentage * 100.0));
            my_state = FINISHED;

            break;
          }

          case FINISHED: {
            // paramos motores
            set_motors(0,0);

            // el LED sigue indicando si vemos la línea
            set_led(line_detected());

            break;
          }
        }

        // esperamos hasta la siguiente ejecución
        xTaskDelayUntil(&xLastWakeTime, (NAVIGATION_PERIOD_MS / portTICK_PERIOD_MS));
    }
}

static void TaskUltrasonic(void *pvParameters) {
    TickType_t xLastWakeTime = xTaskGetTickCount();
    uint8_t hits = 0;
    bool obstacleSent = false;

    while (1) {
        if (ultrasonic_enabled) {
            float distance = measure_distance();

            // distance == 0 significa "sin eco": no hay nada delante
            if (distance > 0) {
                front_cm = (distance >= NO_OBSTACLE) ? NO_OBSTACLE - 1 : (uint8_t)distance;
            } else {
                front_cm = NO_OBSTACLE;
            }

            // confirmamos con varias lecturas seguidas para evitar falsos positivos
            if (distance > 0 && distance <= STOP_DISTANCE) {
                if (hits < 255) hits++;
            } else {
                hits = 0;
            }

            if (hits >= OBSTACLE_CONFIRM && !obstacleSent) {
                TaskEvent event;
                event.type = EVENT_OBSTACLE;
                if (xQueueSend(eventQueue, &event, 0) == pdPASS) {
                    obstacleSent = true;
                }
            }

        } else {
            hits = 0;
            obstacleSent = false;
            front_cm = NO_OBSTACLE;
        }

        xTaskDelayUntil(&xLastWakeTime, (ULTRASONIC_PERIOD_MS / portTICK_PERIOD_MS));
    }
}

static void TaskCommunication(void *pvParameters) {
    TickType_t xLastWakeTime = xTaskGetTickCount();

    // buffers 'static': viven en RAM global, no en la pila de la tarea
    static char receiveBuffer[16];     // "{READY}" ocupa 7 + '\0'
    static SerialMessage outgoingMessage;
    uint8_t index = 0;

    while (1) {
        // RECIBIMOS mensajes del ESP32
        // IMPORTANTE: no devolvemos (eco) lo que llega, el ESP32 lo leería como
        // un mensaje más y publicaría basura en MQTT
        while (Serial.available() > 0) {
            char c = Serial.read();
            if (c == '{') {
                index = 0;
                receiveBuffer[index++] = c;
            } else if (c == '}' && index > 0) {
                receiveBuffer[index++] = c;
                receiveBuffer[index] = '\0';
                // el ESP32 manda {READY} cuando tiene WiFi y MQTT
                if (strcmp(receiveBuffer, "{READY}") == 0) {
                    // esta tarea es la ÚNICA que escribe en Serial
                    Serial.print(F("{ACK}\n"));

                    TaskEvent event;
                    event.type = EVENT_START;
                    xQueueSend(eventQueue, &event, 0);
                }

                index = 0;

            } else if (index > 0 && index < sizeof(receiveBuffer) - 1) {
                receiveBuffer[index++] = c;
            } else if (index >= sizeof(receiveBuffer) - 1) {
                index = 0;
            }
        }

        // ENVIAMOS mensajes pendientes al ESP32: {ACCION} o {ACCION:valor}
        while (xQueueReceive(serialQueue, &outgoingMessage, 0) == pdPASS) {
            Serial.print('{');
            switch (outgoingMessage.type) {
                case MSG_START_LAP:         Serial.print(F("START_LAP")); break;
                case MSG_END_LAP:           Serial.print(F("END_LAP")); break;
                case MSG_OBSTACLE_DETECTED: Serial.print(F("OBSTACLE_DETECTED")); break;
                case MSG_LINE_LOST:         Serial.print(F("LINE_LOST")); break;
                case MSG_LINE_FOUND:        Serial.print(F("LINE_FOUND")); break;
                case MSG_INIT_LINE_SEARCH:  Serial.print(F("INIT_LINE_SEARCH")); break;
                case MSG_STOP_LINE_SEARCH:  Serial.print(F("STOP_LINE_SEARCH")); break;
                case MSG_VISIBLE_LINE:      Serial.print(F("VISIBLE_LINE")); break;
            }

            if (outgoingMessage.type == MSG_OBSTACLE_DETECTED) {
                Serial.print(':');
                Serial.print(outgoingMessage.value);
            } else if (outgoingMessage.type == MSG_VISIBLE_LINE) {
                Serial.print(':');
                Serial.print(outgoingMessage.value / 100.0, 2);
            }

            Serial.print(F("}\n"));
        }

        xTaskDelayUntil(&xLastWakeTime, (COMMS_PERIOD_MS / portTICK_PERIOD_MS));
    }
}

#endif