// En este .h inicializaremos todos los elementos del circuito y sus variables relacionadas
#ifndef CONFIG_H
#define CONFIG_H

// includes
#include "Arduino.h"
#include "FastLED.h"

enum states {
    WAIT_ESP32,
    LINE_FINDING,
    NAVIGATION
};

// Led RGB
#define PIN_RGBLED 4
#define NUM_LEDS 1
CRGB leds[NUM_LEDS];

// Ultrasonidos
#define TRIG_PIN 13
#define ECHO_PIN 12
const float V_SOUND_AIR = 0.0343;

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

// sensor IR
#define LINE_THRESHOLD 500

#endif