// En este .h inicializaremos todos los elementos del circuito y sus variables relacionadas
#ifndef CONFIG_H
#define CONFIG_H

// includes
#include "Arduino.h"
#include "FastLED.h"

enum states {
    WAIT_ESP32,
    LINE_FINDING,
    NAVIGATION,
    LINE_SEARCH,
    OBSTACLE_STOP,
    FINISHED
};

// Led RGB
#define PIN_RGBLED 4
#define NUM_LEDS 1
CRGB leds[NUM_LEDS];

static bool led_green = false;
static bool led_init = false;

// Ultrasonidos
#define TRIG_PIN 13
#define ECHO_PIN 12
#define ECHO_TIMEOUT_US 12000 // espera max de pulseIn, con 4000 no veía el obstáculo a tiempo
const float V_SOUND_AIR = 0.0343;

#define SLOW_DISTANCE 43 // empieza a frenar
#define STOP_DISTANCE 12 // a esta distancia mandamos parar
#define V_MIN 80 // velocidad mínima al frenar
#define OBSTACLE_CONFIRM 2 // lecturas seguidas para confirmar obstáculo
#define STOP_SETTLE 100 // ms que esperamos tras frenar antes de medir la distancia final
#define NO_OBSTACLE 255 // valor de front_cm cuando no hay nada delante

float obstacle_distance = 0; // distancia final medida con el coche parado
unsigned long stop_time = 0;

// Sensor infra-rojo
#define PIN_ITR20001_LEFT   A2
#define PIN_ITR20001_MIDDLE A1
#define PIN_ITR20001_RIGHT  A0

// Motores
#define PIN_Motor_STBY 3

// Group A Motors (Right Side)
// PIN_Motor_AIN_1: Digital output. HIGH: Forward, LOW: Backward
#define PIN_Motor_AIN_1 7
// PIN_Motor_PWMA: Analog output [0-255]. It provides speed.
#define PIN_Motor_PWMA 5

// Group B Motors (Left Side)
// PIN_Motor_BIN_1: Digital output. HIGH: Forward, LOW: Backward
#define PIN_Motor_BIN_1 8
// PIN_Motor_PWMB: Analog output [0-255]. It provides speed.
#define PIN_Motor_PWMB 6

float s_l, s_m, s_r; // valores del sensor infra-rojo

#define KP 180.0
#define KD 400.0
float error_before = 0;
float last_error = 0; // lo usamos para saber el ultimo giro

// sensor IR
// pérdida de línea
bool line_missing = false;
unsigned long lostSince = 0;
#define LINE_TOLERANCE 300 // ms sin línea antes de LINE_LOST
#define MAX_TIME 5000 // ms máximos buscando, luego paramos
#define SEARCH_SPEED 110 // velocidad del giro de búsqueda

#define V_CURVE 60 // velocidad que restamos con el error máximo

#define V_RECOVER 6 // PWM que recupera cada 16 ms al salir de una curva
float v_filtered = 255; // velocidad con la rampa de salida de curva


#define LINE_THRESHOLD 500
int floor_l = 40;
int line_l = 957;
int floor_m = 40;
int line_m = 955;
int floor_r = 40;
int line_r = 967;

#endif
