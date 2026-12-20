#include "config.h"
#include "ultrasonidos.h"
#include "sensor_if.h"
#include "motors.h"
#include "led.h"   // aquí están Color(), detected_green() y not_detected()
// Para FreeRTOS
#include "tareas.h"

// Tamaño de pila de cada tarea. En el AVR va en BYTES (StackType_t = uint8_t)
#define NAVIGATION_STACK 192
#define ULTRASONIC_STACK 128
#define COMMS_STACK 160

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
  set_motors(0, 0);

  // Creamos las colas ANTES que las tareas
  eventQueue  = xQueueCreate(4, sizeof(TaskEvent));
  serialQueue = xQueueCreate(8, sizeof(SerialMessage));

  // Creamos las tareas (comunicación > navegación > ultrasonidos)
  BaseType_t ok = (eventQueue != NULL) && (serialQueue != NULL);
  ok = ok && xTaskCreate(TaskNavigation, "Nav", NAVIGATION_STACK, NULL, 2, NULL) == pdPASS;
  ok = ok && xTaskCreate(TaskUltrasonic, "Ultra", ULTRASONIC_STACK, NULL, 1, NULL) == pdPASS;
  ok = ok && xTaskCreate(TaskCommunication, "Comms", COMMS_STACK, NULL, 3, NULL) == pdPASS;

  if (!ok) {
    while (1) {}
  }
}

void loop() {
  
}