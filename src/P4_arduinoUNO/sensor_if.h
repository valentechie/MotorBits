#ifndef SENSOR_IF_H
#define SENSOR_IF_H

#include "config.h"
// Leemos el infra.rojo
void read_ir() {
  s_l = analogRead(PIN_ITR20001_LEFT);
  s_m = analogRead(PIN_ITR20001_MIDDLE);
  s_r = analogRead(PIN_ITR20001_RIGHT);
}

// Observamos si está detectando la linea o no
bool line_detected() {
  read_ir();
  return s_l > LINE_THRESHOLD || s_m > LINE_THRESHOLD || s_r > LINE_THRESHOLD;
}

#endif
