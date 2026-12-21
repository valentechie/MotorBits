# SmartRobot FollowLine
Por **Nerea García Beltrán** y **Valentina Arminta**, equipo 12 - **MotorBits**

[![Vídeo del coche siguiendo la línea](./docs/video.jpeg)](https://youtu.be/EWbpt0KigFE)
> Haz clic en la imagen para ver el vídeo

## Índice

- [Introducción](#introducción)
- [Hardware y montaje](#hardware-y-montaje)
- [Arquitectura del software](#arquitectura-del-software)
   - [Tareas de FreeRTOS](#tareas-de-freertos)
- [Seguimiento de la línea](#seguimiento-de-la-línea)
   - [Pérdida y búsqueda de línea](#pérdida-y-búsqueda-de-línea)
- [Detección de obstáculos](#detección-de-obstáculos)
- [Comunicación serie ESP32 y Arduino](#comunicación-serie-esp32-y-arduino)
- [Comunicación IoT por MQTT](#comunicación-iot-por-mqtt)
- [Compilación y ejecución](#compilación-y-ejecución)
- [Problemas encontrados y soluciones](#problemas-encontrados-y-soluciones)
- [Herramienta extra: MotorBits pitwall](#herramienta-extra-motorbits-pitwall)

## Introducción

El objetivo de la práctica es que un robot con Arduino UNO y ESP32-CAM siga la línea del circuito lo más rápido posible, detecte el obstáculo final y comunique su estado por MQTT.

Nuestra solución reparte el trabajo entre dos placas: el Arduino UNO sigue la línea con un control PD y tres tareas de FreeRTOS, mientras el ESP32 gestiona el WiFi y la publicación por MQTT. El robot recupera la línea si la pierde y se detiene ante el obstáculo final.

## Hardware y montaje

| Antes | Al quitarle la parte de arriba |
| :---: | :---: |
| <img src="./docs/robot_before.jpeg" height="300" alt="Robot con la cámara"> | <img src="./docs/robot_after.jpeg" height="300" alt="Robot sin la cámara"> |

> [!NOTE]
> Le hemos quitado la parte de la cámara, que no usábamos, porque solo nos añadía peso. Además, tuvimos que sujetarla con dos cables porque se le salieron los tornillos, más info en [Problemas encontrados y soluciones](#problemas-encontrados-y-soluciones)

| Componente | Función | Pines |
| --- | --- | --- |
| Arduino UNO | Control de sensores y actuadores | - |
| ESP32-CAM | WiFi y MQTT | Puerto serie |
| Ultrasonido | Detección de obstáculos | TRIG 13, ECHO 12 |
| Infrarrojos (analógicos) | Seguimiento de línea | A2 (izquierda), A1 (centro), A0 (derecha) |
| Motores derechos | Potencia | AIN_1 7, PWMA 5 |
| Motores izquierdos | Potencia | BIN_1 8, PWMB 6 |
| Habilitación de motores | Activar o desactivar | STBY 3 |
| LED RGB | Verde con línea, rojo sin ella | 4 |

## Arquitectura del software

A continuación se muestra la estructura de nuestro proyecto:

```
.
├── P4_arduinoUNO/
│   ├── P4_arduinoUNO.ino   # inicializa pines, crea las colas y las tareas
│   ├── config.h            # pines, estados, parámetros del PD y calibración IR
│   ├── tareas.h            # tareas de FreeRTOS y máquina de estados
│   ├── led.h               # control del LED RGB
│   ├── motors.h            # velocidad y sentido de los motores
│   ├── sensor_if.h         # lectura y normalización de los infrarrojos
│   └── ultrasonidos.h      # medida de distancia con el ultrasonidos
└── P4_esp32/
    ├── P4_esp32.ino        # WiFi, MQTT, mensajes serie, tiempo de vuelta y PING
    └── credentials.h       # credenciales WiFi (guardado en .gitignore)
```

El Arduino UNO controla los sensores, los motores y el LED. El ESP32 se encarga del WiFi y de MQTT, calcula los tiempos de vuelta y genera los PING. Ambos se comunican por puerto serie.

El comportamiento del robot se organiza en la siguiente **máquina de estados**:

![diagrama_FSM](./docs/esquema.png)

### Tareas de FreeRTOS

Las tareas se comunican mediante dos colas: `eventQueue` lleva los eventos de inicio y obstáculo a la navegación, y `serialQueue` lleva los mensajes hacia la tarea de comunicación, la única que escribe en el puerto serie. La distancia se comparte en la variable `front_cm`, de un solo byte, por lo que su lectura es atómica.

- **TaskNavigation (16 ms, prioridad 2).** Ejecuta la máquina de estados: infrarrojos, control PD, motores, LED, búsqueda de línea y parada. Se ejecuta cada tick, el periodo más corto posible, para que el coche avance muy poco entre correcciones. Al ser fijo, el PD no necesita calcular dt. Si se retrasara, el coche podría salirse de la línea.

- **TaskUltrasonic (32 ms, prioridad 1).** Mide la distancia durante la navegación y la búsqueda para frenar progresivamente. Basta con medir cada dos ticks, porque la distancia cambia más despacio que la posición sobre la línea, y solo avisa del obstáculo tras varias lecturas seguidas para evitar falsos positivos. Tiene la prioridad más baja para medir cuando las demás ya han terminado. Durante la medida se suspende el planificador para no falsear el tiempo del eco, pero la espera está limitada a 12 ms (unos 205 cm), menos que el periodo de 16 ms de la navegación.

- **TaskCommunication (16 ms, prioridad 3).** Gestiona la comunicación con el ESP32. A 9600 baudios llegan unos 16 bytes por periodo, muy por debajo de los 64 del búfer de recepción. Tiene la prioridad más alta porque trabaja muy poco en cada activación, así que apenas retrasa a las demás, y los mensajes salen pronto, lo que importa porque el ESP32 calcula el tiempo de vuelta al recibirlos.

## Seguimiento de la línea

Se realiza una lectura de los tres sensores infrarrojos y cada lectura se normaliza entre el valor del suelo y el de la línea, y se limita su rango de 0 a 1.
Con esos valores (L, M, R) se estima la posición de la línea mediante una media ponderada:

```text
error = (R - L) / (L + M + R)
```

El error va de **-1 (línea a la izquierda)** a **1 (línea a la derecha)**, y es **0 cuando está centrada**.

La corrección se calcula con un **control PD**:
```text
corrección = KP * error + KD * (error - error_anterior)
```

El término proporcional corrige según lo desviado que está el robot, y el derivativo reacciona a lo rápido que cambia el error, lo que amortigua las oscilaciones. La corrección se suma a la velocidad del lado izquierdo y se resta a la del derecho. Si algún motor supera el PWM máximo (255), ambos se escalan en la misma proporción. La velocidad base es 255. En las curvas se le resta hasta 60 (`V_CURVE`) según el error, y al salir se recupera poco a poco (`V_RECOVER`, 6 por periodo). También se reduce al acercarse a un obstáculo.

| Parámetro | Valor final | Motivo |
| --- | --- | --- |
| Velocidad base | 255 | Es el PWM máximo. El margen para corregir viene de frenar en curva y de escalar ambos motores si alguno supera 255 |
| KP | 180 | Con un KP mayor la corrección saturaba los motores y el coche temblaba |
| KD | 400 | Con un KD más bajo, el coche se salía en las curvas |
| Umbral | 500 | En las pruebas daba 40 sin línea y 955 con línea, así que elegimos un valor intermedio. |

> Con estos valores (vuelta segura) el coche completa el circuito en menos de 10 s, se para a 5-8 cm y toma bien las curvas.

### Pérdida y búsqueda de línea

En caso de que los sensores dejen de ver la línea, el robot mantiene durante un breve tiempo (`LINE_TOLERANCE = 300 ms`) la corrección máxima hacia el último lado en el que la vio. Si no la recupera, envía `LINE_LOST` e `INIT_LINE_SEARCH` y gira sobre sí mismo hacia ese lado. Al encontrarla, envía `STOP_LINE_SEARCH` y `LINE_FOUND` y prosigue con la navegación. Si pasa el tiempo máximo (`MAX_TIME = 5s`) desde que perdió la línea, se detiene.

## Detección de obstáculos

El ultrasonido mide cada 32 ms. La espera del eco está limitada a 12 ms, lo que da un alcance de unos 205 cm y permite que la medida termine dentro del periodo. Con 4 ms no detectaba el obstáculo a tiempo.

A menos de 43 cm, el robot reduce progresivamente la velocidad. Para detenerse, exige dos lecturas seguidas a 12 cm o menos, lo que evita falsos positivos. Una vez parado, vuelve a medir y envía esa distancia en `OBSTACLE_DETECTED`.

## Comunicación serie ESP32 y Arduino

El ESP32 y el Arduino UNO se comunican por puerto serie a 9600 baudios. En el ESP32 se usa `Serial2` (RX 33, TX 4), y `Serial` (115200 baudios) queda para depuración.

Los mensajes tienen el formato `{ACCION}` o `{ACCION:valor}`.

Para que el robot no arranque sin conexión, el ESP32 solo envía `{READY}` cuando ya está conectado a WiFi y MQTT, y el Arduino contesta con `{ACK}`.

| Mensaje serie | Sentido | Significado |
| --- | --- | --- |
| `{READY}` | ESP32 a Arduino | WiFi y MQTT conectados |
| `{ACK}` | Arduino a ESP32 | Confirmación de READY |
| `{START_LAP}` | Arduino a ESP32 | Inicio de vuelta |
| `{END_LAP}` | Arduino a ESP32 | Fin de vuelta |
| `{OBSTACLE_DETECTED:valor}` | Arduino a ESP32 | Se ha detectado un obstáculo, distancia en cm |
| `{LINE_LOST}` | Arduino a ESP32 | Línea perdida |
| `{INIT_LINE_SEARCH}` | Arduino a ESP32 | Inicio de búsqueda |
| `{STOP_LINE_SEARCH}` | Arduino a ESP32 | Fin de búsqueda |
| `{LINE_FOUND}` | Arduino a ESP32 | Línea recuperada |
| `{VISIBLE_LINE:valor}` | Arduino a ESP32 | % de línea visible |

![ESP y Arduino](./docs/serial.png)

## Comunicación IoT por MQTT

El ESP32 publica en el servidor `193.147.79.117`, puerto `21883`, en el topic `/SETR/2026/12/`.

| Acción | Cuándo se envía | Campo extra | Hecho |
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

![mosquitto](./docs/mosquitto.png)

## Compilación y ejecución

Librerías necesarias: `FastLED` y `Arduino_FreeRTOS` en el Arduino UNO, y `Adafruit MQTT Library` en el ESP32.

1. Crear `P4_esp32/credentials.h` con las credenciales de eduroam (`EAP_IDENTITY`, `EAP_USERNAME`, `EAP_PASSWORD`). Este archivo está en [gitignore](.gitignore)

2. En una terminal, suscribirse al topic para ver los mensajes que publica el coche:
   ```bash
   mosquitto_sub -v -h 193.147.79.117 -p 21883 -t /SETR/2026/12/
   ```

3. Poner el switch de la placa en **UPLOAD** y subir [P4_arduinoUNO.ino](./src/P4_arduinoUNO/P4_arduinoUNO.ino) al Arduino UNO

4. Subir [P4_esp32.ino](./src/P4_esp32/P4_esp32.ino) al ESP32 y abrir el monitor serie (115200 baudios) para comprobar que aparece `WiFi is connected!`

5. Poner el switch en **CAM** y pulsar reset en el Arduino

6. Colocar el coche en la línea

## Problemas encontrados y soluciones

- **Implementación de FreeRTOS:** Al principio FreeRTOS no llegaba a arrancar porque el UNO se quedaba sin RAM. Lo arreglamos haciendo más pequeños los mensajes de las colas. Como el tick es de 16 ms, todos los periodos de las tareas son múltiplos de 16. Después de migrar, el coche temblaba. Lo solucionamos pasando del PID a un PD con periodo fijo y añadiendo una tolerancia de 300 ms antes de dar la línea por perdida.

- **Caída de tornillos:** Los tornillos que sujetaban la placa ESP32-CAM (AI Thinker) al soporte de la cámara se soltaron. Primero la atamos con cables, pero eso añadía peso arriba del coche, así que al final la quitamos de ahí y la colocamos en otra posición.

- **Puerto de carga:** Al tratar de cargar la batería del robot nos dimos cuenta que el puerto de carga estaba dañado, y que requería que lo colocásemos de cierta manera o lo agarrásemos durante la carga para que fuese efectiva.

- **Conectarlo desde casa:** El ESP32 no se conectaba a la WiFi de casa porque solo funciona en 2,4 GHz y la red era de 5 GHz. Para las pruebas en casa usamos el hotspot del móvil en 2,4 GHz. La versión final se conecta a eduroam.

## Herramienta extra: MotorBits pitwall

Durante las pruebas necesitábamos guardar los datos de cada vuelta y saber con qué valores de KP y KD la habíamos hecho, para poder comparar y seguir ajustando el coche. Por eso decidimos crear **[MotorBits pitwall](https://github.com/valentechie/motorbits-pitwall)**, un panel que se ejecuta en local, recibe los mensajes MQTT del coche y guarda cada vuelta con su KP y KD.

Estas son algunas de las pruebas que hicimos:

![Historial de pruebas en MotorBits pitwall](./docs/herramienta.png)

Más información en su [repositorio](https://github.com/valentechie/motorbits-pitwall).
