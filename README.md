# Garaje FET — maqueta de garaje con alcoholímetro

Proyecto universitario con una **NodeMCU ESP8266**. La placa mide el alcohol en el aliento del conductor con un sensor **MQ-3** y detecta el carro con un **HC-SR04**. Con eso decide si abre la talanquera (servo **SG90**) y avisa con **3 LEDs** y un **buzzer**. También expone un **API web (HTTP + JSON)** desde el que el dueño recibe alertas en el celular y permite o bloquea la salida del carro. El botón **FLASH** de la placa (GPIO0) se usa como entrada local.

## Estructura

```
garaje-fet/
  README.md          este archivo
  SETUP.md           herramientas instaladas, versiones y problemas encontrados
  pruebas/
    00_placa_uno/       LED "L" en latido + mensajes Serial (Arduino Uno, 9600)
    01_placa_nodemcu/   LED integrado + escaneo WiFi + botón FLASH (NodeMCU, 115200)
    02_ultrasonido_uno/ HC-SR04 en Arduino Uno, Trig 9 / Echo 10 (9600)
    03_mq3_uno/         MQ-3 en A0 del Arduino Uno (9600)
    04_servo_nodemcu/   Servo SG90 en D1 (NodeMCU, 115200)
    05_servo_uno/       Servo SG90 en pin 9, ciclo 0-90-180 (Arduino Uno, 9600)
    06_servo_calibracion/ Ángulo del servo desde el Monitor serie (Arduino Uno, 9600)
    diagnostico/        Menú para probar todos los componentes juntos (Arduino Uno, 9600)
                        + RESULTADOS.md para anotar lo medido
  firmware/          programa final (pendiente)
```

Cada programa de prueba explica al inicio qué prueba, cómo conectarlo pin por pin y qué resultado esperar.

## Placas

| Placa | FQBN | Uso |
|---|---|---|
| NodeMCU 1.0 (ESP-12E) | `esp8266:esp8266:nodemcuv2` | placa del proyecto |
| Arduino Uno (original) | `arduino:avr:uno` | pruebas de sensores y del servo a 5 V |

## Compilar y cargar desde la terminal (arduino-cli)

Desde la carpeta `garaje-fet`:

```powershell
# Ver en qué puerto COM está cada placa
arduino-cli board list

# Compilar
arduino-cli compile --fqbn esp8266:esp8266:nodemcuv2 pruebas/01_placa_nodemcu
arduino-cli compile --fqbn arduino:avr:uno          pruebas/02_ultrasonido_uno

# Compilar y cargar (cambia COMx por el puerto que mostró board list)
arduino-cli compile --upload -p COMx --fqbn esp8266:esp8266:nodemcuv2 pruebas/01_placa_nodemcu

# Monitor serie (115200 para NodeMCU, 9600 para el Uno). Salir: Ctrl+C
arduino-cli monitor -p COMx --config baudrate=115200
```

## Con Arduino IDE 2

1. Abrir el `.ino` de la prueba (Archivo → Abrir).
2. Herramientas → Placa → **NodeMCU 1.0 (ESP-12E Module)** o **Arduino Uno**.
3. Herramientas → Puerto → el COM de la placa.
4. Subir (→) y abrir el Monitor serie con la velocidad indicada en el programa.

## Precauciones eléctricas

- La NodeMCU trabaja a **3,3 V**. Antes de conectar a sus pines el Echo del HC-SR04 o la salida analógica del MQ-3 (ambos a 5 V), hay que bajarlos con un divisor de voltaje.
- El servo no se alimenta desde el pin **3V3**: se usa VIN o una fuente de 5 V externa con GND común.
- No mantengas presionado FLASH (GPIO0) al encender la placa, porque entra en modo de carga.

## Credenciales

Las credenciales del WiFi **no se guardan en el repositorio**. Cuando el firmware las necesite irán en un archivo `secrets.h` local, que ya está incluido en `.gitignore`.
