#ifndef ULTRASONIDOS_H
#define ULTRASONIDOS_H

#include "config.h"
#include <Arduino_FreeRTOS.h>

// Devuelve la distancia
float measure_distance() {
  vTaskSuspendAll();

  // Generamos el pulso en el trigger
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration = pulseIn(ECHO_PIN, HIGH, ECHO_TIMEOUT_US);

  xTaskResumeAll();

  return (duration * V_SOUND_AIR) / 2.0;
}

#endif
