#ifndef LED_H
#define LED_H

#include "config.h"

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

// de esta forma evitamos estar cmabiando constantemente
void set_led(bool seen) {
  if (led_init && seen == led_green) return;   // sin cambios, no tocamos el LED
  led_init = true;
  led_green = seen;

  if (seen) {
    detected_green();
  } else {
    not_detected();
  }
}

#endif