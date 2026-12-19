# SmartRobot FollowLine & IoT 
> Por Nerea García Beltrán y Valentina Arminta, equipo 12 (MotorBits)

## Índice

1. [Introducción](#introducción)
2. [Hardware y montaje](#hardware-y-montaje)
3. [Arquitectura del software](#arquitectura-del-software)
   - [Tareas de FreeRTOS](#tareas-de-freertos)
4. [Seguimiento de la línea](#seguimiento-de-la-línea)
   - [Calibración de los sensores IR](#calibración-de-los-sensores-ir)
   - [Pérdida y búsqueda de línea](#pérdida-y-búsqueda-de-línea)
5. [Detección de obstáculos](#detección-de-obstáculos)
6. [Comunicación serie ESP32 y Arduino](#comunicación-serie-esp32-y-arduino)
7. [Comunicación IoT por MQTT](#comunicación-iot-por-mqtt)
8. [Compilación y ejecución](#compilación-y-ejecución)
9. [Resultados](#resultados)
10. [Problemas encontrados y soluciones](#problemas-encontrados-y-soluciones)
11. [Conclusiones](#conclusiones)


## Introducción

El objetivo de la práctica es que un robot con Arduino UNO y ESP32-CAM siga la línea del circuito lo más rápido posible, detecte el obstáculo final y comunique su estado por MQTT.

Nuestra solución reparte el trabajo entre dos placas: el Arduino UNO sigue la línea con un control PD y tres tareas de FreeRTOS, mientras el ESP32 gestiona el WiFi y la publicación por MQTT. El robot recupera la línea si la pierde y se detiene ante el obstáculo final.

## Hardware y montaje

| Componente | Función | Pines |
| --- | --- | --- |
| Arduino UNO | Control de sensores y actuadores | - |
| ESP32-CAM | WiFi y MQTT | Puerto serie |
| Ultrasonido | Detección de obstáculos | TRIG 13, ECHO 12 |
| Infrarrojos (analógicos) | Seguimiento de línea | A2 (izq.), A1 (centro), A0 (dcha.) |
| Motores derechos | Potencia | AIN_1 7, PWMA 5 |
| Motores izquierdos | Potencia | BIN_1 8, PWMB 6 |
| Habilitación de motores | Activar o desactivar | STBY 3 |
| LED RGB | Verde con línea, rojo sin ella | 4 |

(Foto del robot montado)

## Arquitectura del software

A continuación se muestra la estructura de nuestro proyecto:
```
.
├── P4_arduinoUNO/
│   ├── P4_arduinoUNO.ino
│   └── config.h
│   └── tareas.h
│   └── led.h
│   └── motors.h
│   └── sensor_if.h
│   └── ultrasonidos.h
└── P4_esp32/
    └── P4_esp32.ino
    └── credentials.h
```

El Arduino UNO controla los sensores, los motores y el LED. El ESP32 se encarga del WiFi y de MQTT, calcula los tiempos de vuelta y genera los PING. Ambos se comunican por puerto serie.

El comportamiento del robot se organiza en la siguiente máquina de estados:

<p align="center">  
    <img src="esquema.png" width="480" alt="Esquema práctica">
</p>

### Tareas de FreeRTOS

| Tarea | Qué hace | Periodo | Prioridad |
| --- | --- | --- | --- |
| TaskNavigation | Ejecuta la máquina de estados: lee los infrarrojos, aplica el control PD, mueve los motores, actualiza el LED, busca la línea si se pierde y se detiene ante el obstáculo | 16 ms | 2 |
| TaskUltrasonic | Mide la distancia durante la navegación y la búsqueda, la comparte para frenar progresivamente y avisa del obstáculo tras varias lecturas seguidas | 32 ms | 1 |
| TaskCommunication | Gestiona el flujo de comunicación entre el Arduino y el ESP32 | 16 ms | 3 |

Las tareas se comunican mediante dos colas: `eventQueue` lleva los eventos de inicio y obstáculo a la navegación, y `serialQueue` lleva los mensajes hacia la tarea de comunicación, la única que escribe en el puerto serie. La distancia se comparte en la variable `front_cm`, de un solo byte, por lo que su lectura es atómica.

- **TaskNavigation (16 ms, prioridad 2).** Lee los infrarrojos y corrige los motores, por lo que se ejecuta cada tick, el periodo más corto posible con nuestra configuración. Así el coche avanza muy poco entre correcciones y, al ser el periodo fijo, el control PD no necesita calcular dt. Si se retrasara, las correcciones llegarían tarde y el coche podría salirse de la línea.

- **TaskUltrasonic (32 ms, prioridad 1).** La distancia al obstáculo no necesita actualizarse tan a menudo como la posición sobre la línea, así que basta con medir cada dos ticks, incluso exigiendo varias lecturas seguidas para evitar falsos positivos. Tiene la prioridad más baja para que la espera del eco no retrase el control de los motores.

- **TaskCommunication (16 ms, prioridad 3).** A 9600 baudios pueden llegar unos 16 bytes por periodo, muy por debajo de los 64 del búfer de recepción. Tiene la prioridad más alta porque trabaja muy poco tiempo en cada activación, así que apenas retrasa a las demás, y permite que los mensajes salgan pronto. Esto importa porque el ESP32 calcula el tiempo de vuelta cuando los recibe.

## Seguimiento de la línea

Se realiza una lectura de los tres sensores infrarrojos y cada lectura se normaliza entre el valor del suelo y el de la línea, y se limita su rango de 0 a 1.
Con esos valores (L, M, R) se estima la posición de la línea mediante una media ponderada:

`error = (R - L) / (L + M + R)`

El error va de -1 (línea a la izquierda) a 1 (línea a la derecha), y es 0 cuando está centrada.

La corrección se calcula con un control PD:
`corrección = KP * error + KD * (error - error_anterior)`

El término proporcional corrige según lo desviado que está el robot, y el derivativo reacciona a lo rápido que cambia el error, lo que amortigua las oscilaciones. La corrección se suma a la velocidad del lado izquierdo y se resta a la del derecho. Si algún motor supera el PWM máximo (255), ambos se escalan en la misma proporción. La velocidad base es 170 y se reduce al acercarse a un obstáculo.

| Parámetro | Valor final | Motivo |
| --- | --- | --- |
| Velocidad base | 220 | - |
| KP | 170 | - |
| KD | 350 | - |
| Umbral left | - | - |
| Umbral right | - | - |
| Umbral center | - | - |

### Pérdida y búsqueda de línea

En caso de que los sensores dejen de ver la línea, el robot mantiene durante un breve tiempo (`LINE_TOLERANCE = 150 ms`) la corrección máxima hacia el último lado en el que la vio. En caso de que no la recupere, envía `LINE_LOST`e `INIT_LINE_SEARCH` y gira sobre sí mismo hacia ese lado. Al encontrarla, envía `STOP_LINE_SEARCH` y `LINE_FOUND`y prosigue con la navegación. Si pasa el tiempo máximo (`MAX_TIME = 5s`), se detiene.

## Detección de obstáculos

El ultrasonidos mide cada 32 ms. La espera del eco está limitada a 4 ms, lo que da un alcance de unos 69 cm y garantiza que la medida termina dentro del periodo.

A menos de 40 cm, el robot reduce progresivamente la velocidad. Para detenerse, exige dos lecturas seguidas a 10 cm o menos, lo que evita falsos positivos. Una vez parado, vuelve a medir y envía esa distancia en `OBSTACLE_DETECTED`.

## Comunicación serie ESP32 y Arduino

El ESP32 y el Arduino UNO se comunican por puerto serie a 9600 baudios. En el ESP32 se usa `Serial2` (RX 33, TX 4), y `Serial` (115200 baudios) queda para depuración.

Los mensajes tienen el formato `{ACCION}` o `{ACCION:valor}`.

Para que el robot no arranque sin conexión, el ESP32 solo envía `{READY}` cuando ya está conectado a WiFi y MQTT, y el Arduino contesta con `{ACK}`.

| Mensaje serie | Sentido | Significado |
| --- | --- | --- |
| {READY} | ESP32 a Arduino | WiFi y MQTT conectados |
| {ACK} | Arduino a ESP32 | Confirmación de READY |
| {START_LAP} | Arduino a ESP32 | Inicio de vuelta |
| {END_LAP} | Arduino a ESP32 | Fin de vuelta |
| {OBSTACLE_DETECTED:valor} | Arduino a ESP32 | Se ha detectado un obstáculo, distancia en cm |
| {LINE_LOST} | Arduino a ESP32 | Línea perdida |
| {INIT_LINE_SEARCH} | Arduino a ESP32 | Inicio de búsqueda |
| {STOP_LINE_SEARCH} | Arduino a ESP32 | Fin de búsqueda |
| {LINE_FOUND} | Arduino a ESP32 | Línea recuperada |
| {VISIBLE_LINE:valor} | Arduino a ESP32 | % de línea visible |

## Comunicación IoT por MQTT

El ESP32 publica en el servidor `193.147.79.117`, puerto `21883`, en el topic `/SETR/2026/12/`.

| Acción | Cuándo se envía | Campo extra | Implementado |
| --- | --- | --- | --- |
| START_LAP | Justo antes de empezar, una vez | - | sí |
| END_LAP | Tras detectar el obstáculo, una vez | time (ms) | sí |
| OBSTACLE_DETECTED | Al detectar el obstáculo | distance (cm) | sí |
| LINE_LOST | Al salirse de la línea | - | sí |
| PING | Cada 4 s desde 0 | time (ms) | sí |
| INIT_LINE_SEARCH (opcional) | Al empezar la búsqueda | - | sí |
| STOP_LINE_SEARCH (opcional) | Al terminar la búsqueda | - | sí |
| LINE_FOUND (opcional) | Tras un LINE_LOST, al recuperar la línea | - | sí |
| VISIBLE_LINE (opcional) | Al finalizar la vuelta | value (%) | sí |

![mosquito](./docs/mosquito.png)

## Problemas encontrados y soluciones

## Compilación y ejecución

1. Crear `P4_esp32/credentials.h` con las credenciales de eduroam (`EAP_IDENTITY`, `EAP_USERNAME`, `EAP_PASSWORD`). Este archivo está en `.gitignore`.
2. En una terminal, suscribirse al topic para ver los mensajes que publica el coche:
   ```bash
   mosquitto_sub -v -h 193.147.79.117 -p 21883 -t /SETR/2026/12/
   ```
3. Poner el switch de la placa en **UPLOAD** y subir `P4_arduinoUNO.ino` al Arduino UNO.
4. Subir `P4_esp32.ino` al ESP32 y abrir el monitor serie (115200 baudios) para comprobar que aparece `WiFi is connected!`.
5. Poner el switch en **CAM** y pulsar reset en el Arduino.
6. Colocar el coche en la línea.

## Resultados

| Prueba | Tiempo de vuelta (s) | Distancia de parada (cm) | Línea visible (%) | Observaciones |
| --- | --- | --- | --- | --- |
| 1 | [valor] | [valor] | [valor] | [notas] |
| 2 | [valor] | [valor] | [valor] | [notas] |

( Video vuelta completa)

## Conclusiones





## Calibración sensores IR
| Posición            | Izq | Medio | Der |
|---------------------|-----|-------|-----|
| Centrado en línea   | 39  | 955   | 40  |
| Línea bajo izq.     | 957 | 43    | 41  |
| Línea bajo der.     | 39  | 41    | 967 |
| Todo blanco         | 40  | 42    | 40  |
Umbral: 500 (mitad entre blanco ~40 y negro ~960)
