#ifndef MOTORS_H
#define MOTORS_H

#include "config.h"

void set_motors(float left, float right) {
  if (left < 0) {
    digitalWrite(PIN_Motor_BIN_1, LOW);
    // Calculamos la potencia de la rueda
    analogWrite (PIN_Motor_PWMB, constrain(abs(left),  0, 255));
  } else {
    digitalWrite(PIN_Motor_BIN_1, HIGH);
    // Calculamos la potencia de la rueda
    analogWrite (PIN_Motor_PWMB, constrain(abs(left),  0, 255));
  }
  if (right < 0) {
    digitalWrite(PIN_Motor_AIN_1, LOW);
    // Calculamos la potencia de la rueda
    analogWrite (PIN_Motor_PWMA, constrain(abs(right), 0, 255));
  } else {
    digitalWrite(PIN_Motor_AIN_1, HIGH);
    // Calculamos la potencia de la rueda
    analogWrite (PIN_Motor_PWMA, constrain(abs(right), 0, 255));
  }

}

#endif
