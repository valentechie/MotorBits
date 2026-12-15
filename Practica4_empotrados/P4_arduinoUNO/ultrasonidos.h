#ifndef ULTRASONIDOS_H
#define ULTRASONIDOS_H

#include "config.h"

float measure_distance() {
  // Generamos el pulso en el trigger
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  float duration = pulseIn(ECHO_PIN, HIGH, 3000);  // timeout: unos 50 cm
  return (duration * V_SOUND_AIR) / 2.0;
}

// Mide cada OBSTACLE_PERIOD ms y confirma con varias lecturas seguidas
bool obstacle_detected() {
  if (millis() - last_obstacle_check < OBSTACLE_PERIOD) {
    return false;
  }
  last_obstacle_check = millis();

  float distance = measure_distance();

  // distance == 0 significa "sin eco": no es un obstáculo
  if (distance > 0 && distance <= STOP_DISTANCE) {
    obstacle_hits++;
    obstacle_distance = distance;
  } else {
    obstacle_hits = 0;
  }

  return obstacle_hits >= OBSTACLE_CONFIRM;
}

#endif