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

// Ultrasonidos
#define TRIG_PIN 13
#define ECHO_PIN 12
#define STOP_DISTANCE 15
const float V_SOUND_AIR = 0.0343;

// obstáculo
float obstacle_distance = 0; // distancia con la que detectamos el obstáculo (respaldo)
unsigned long last_obstacle_check = 0;
uint8_t obstacle_hits = 0;
unsigned long stop_time = 0;
#define OBSTACLE_PERIOD 40 // ms entre medidas del ultrasonido mientras navegamos
#define OBSTACLE_CONFIRM 2 // lecturas seguidas por debajo de STOP_DISTANCE para confirmar el obstáculo
#define STOP_SETTLE 100 // ms que esperamos tras frenar antes de medir la distancia final

// Sensor infra-rojo
#define PIN_ITR20001_LEFT   A2
#define PIN_ITR20001_MIDDLE A1
#define PIN_ITR20001_RIGHT  A0

// Motores
// Enable/Disable motor control.
//  HIGH: motor control enabled
//  LOW: motor control disabled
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

#define KP 50
#define KI 0
#define KD 1
#define INTEGRAL_LIMIT 1.0 // límite de la integral (anti-windup)
float integral = 0.0;
float error_before = 0;
float last_error = 0; // lo usamos para saber el ultimo giro
float dt = 0.0;

// sensor IR
// Pérdida de línea
bool lineLostSent = false;
bool line_missing = false;
unsigned long lostSince = 0;
unsigned long search_start = 0;
// estos parámetros hay que calibrarlos
#define MAX_TIME 5000 // ms máximos para recuperar la línea (cuentan desde el primer fallo)
#define LINE_TOLERANCE 200 // ms sin ver la línea antes de declarar LINE_LOST (AJUSTAR con pruebas)
#define SEARCH_SPEED 80 // PWM del giro de búsqueda (mínimo que mueva el coche + margen)
#define SEARCH_T1 700 // ms girando hacia el último lado; luego 2*T1 hacia el contrario 

#define LINE_THRESHOLD 250
int floor_l = 40;
int line_l = 500;
int floor_m = 40;
int line_m = 500;
int floor_r = 40;
int line_r = 500;

#endif