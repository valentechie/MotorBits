<img width="1116" height="406" alt="mosquito" src="https://github.com/user-attachments/assets/a7f3bc5a-106d-41cb-a6aa-d613109a2ee1" />
# Follow Line 

Robot sigue-líneas con Arduino UNO + ESP32-CAM. El Arduino controla sensores y motores, el ESP32 se encarga del WiFi y de publicar los mensajes por MQTT. Se comunican por puerto serie.


11/12/2026
Pasos para que funcione (por ahora va bien así):
1. Abro una terminal y pongo el siguiente comando para ver los mensajes que publica el coche
mosquitto_sub -v -h 193.147.79.117 -p 21883 -t /SETR/2026/12/
2. Pongo el switch apuntando hacia UPLOAD y subo el P4_arduinoUNO.ino
3. Subo el P4_esp32 y luego abro el monitor serial para ver si me sale "wifi connected"
4. Cambio el switch para que apunte al CAM y pulso reset en Arduino
5. Pongo el coche en la cinta 
---

## Calibración sensores IR
| Posición            | Izq | Medio | Der |
|---------------------|-----|-------|-----|
| Centrado en línea   | 39  | 955   | 40  |
| Línea bajo izq.     | 957 | 43    | 41  |
| Línea bajo der.     | 39  | 41    | 967 |
| Todo blanco         | 40  | 42    | 40  |
Umbral: 500 (mitad entre blanco ~40 y negro ~960)
