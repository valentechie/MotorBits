# Follow Line 

Robot sigue-líneas con Arduino UNO + ESP32-CAM. El Arduino controla sensores y motores, el ESP32 se encarga del WiFi y de publicar los mensajes por MQTT. Se comunican por puerto serie.


Medio 959
izquierdo 956
derecho 947

drercho y medio = 200 y 959


11/12/2026
Pasos para que funcione (por ahora va bien así):
1. Abro una terminal y pongo el siguiente comando para ver los mensajes que publica el coche
mosquitto_sub -v -h 193.147.79.117 -p 21883 -t /SETR/2026/12/

2. Pongo el switch apuntando hacia UPLOAD y subo el P4_arduinoUNO.ino

3. Subo el P4_esp32 y luego abro el monitor serial para ver si me sale "wifi connected"

4. Cambio el switch para que apunte al CAM y pulso reset en Arduino

5. Pongo el coche en la cinta 
