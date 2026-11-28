# Preparación del entorno

Equipo: Windows 11 Home, PowerShell. Fecha de preparación: 2026-11-27.

## Herramientas instaladas

| Herramienta | Versión | Cómo se instaló | Ubicación |
|---|---|---|---|
| arduino-cli | 1.6.0 | `winget install --id ArduinoSA.CLI -e` (MSI, pidió UAC) | `C:\Program Files\Arduino CLI\` (en el PATH del sistema) |
| Arduino IDE | 2.3.11 | `winget install --id ArduinoSA.IDE.stable -e` (ZIP portable, sin UAC) | `%LOCALAPPDATA%\Microsoft\WinGet\Packages\ArduinoSA.IDE.stable_...\Arduino IDE.exe` |
| git | 2.53.0 | ya estaba instalado | — |

Arduino IDE quedó instalado como paquete portable. Se abre escribiendo `Arduino IDE` en una terminal nueva. Si no aparece en el menú Inicio, se puede anclar el `.exe` de la ruta de arriba.

## Configuración de arduino-cli

Archivo: `%LOCALAPPDATA%\Arduino15\arduino-cli.yaml`

```yaml
board_manager:
  additional_urls:
    - http://arduino.esp8266.com/stable/package_esp8266com_index.json
```

Arduino IDE 2 comparte la carpeta `Arduino15`, así que ve los mismos cores y librerías.

## Cores (paquetes de placas)

| Core | Versión |
|---|---|
| esp8266:esp8266 | 3.1.2 |
| arduino:avr | 1.8.8 |

## Librerías

| Librería | Versión | Origen |
|---|---|---|
| ArduinoJson (Benoit Blanchon) | 7.4.3 | instalada con `arduino-cli lib install ArduinoJson` |
| ESP8266WiFi | 1.0 | incluida en el core esp8266 3.1.2 (no se instala aparte) |
| ESP8266WebServer | 1.0 | incluida en el core esp8266 3.1.2 (no se instala aparte) |
| Servo | 1.0.2 | incluida en el core esp8266 3.1.2 (no se instala aparte) — la usa la NodeMCU |
| Servo (Arduino) | 1.3.0 | instalada con `arduino-cli lib install Servo` el 2026-11-28 — la usa el Uno |

Notas:
- El core `arduino:avr` no trae Servo, así que el Uno necesita la librería oficial Servo 1.3.0. Esa librería no es compatible con la arquitectura esp8266, por lo que la NodeMCU sigue usando la Servo de su core. Se comprobó al recompilar `04_servo_nodemcu`: ocupa los mismos 237636 bytes de flash que antes.
- ArduinoJson 7 usa `JsonDocument`. Los ejemplos viejos de internet con `StaticJsonDocument` o `DynamicJsonDocument` son de la versión 6.

## Drivers USB

- **Arduino Uno (original)**: ID USB `VID_2341&PID_0043` (chip ATmega16U2). Usa el driver serie de Windows; **no necesitó driver adicional**. Quedó en **COM3**. (Al principio se pensó que era un clon; el usuario confirmó que es el original.)
- **NodeMCU**: pendiente (ver problemas). Cuando se conecte, hay que revisar el ID con el Administrador de dispositivos:
  - `VID_1A86` → chip CH340 → driver de WCH: https://www.wch-ic.com/downloads/CH341SER_EXE.html
  - `VID_10C4` → chip CP2102 → driver de Silicon Labs: https://www.silabs.com/developer-tools/usb-to-uart-bridge-vcp-drivers

## Compilación de las pruebas

| Prueba | FQBN | Resultado |
|---|---|---|
| 00_placa_uno | arduino:avr:uno | ✅ compila y **cargada en el Uno (COM3)**; Serial verificado, latido cada 1350 ms |
| 01_placa_nodemcu | esp8266:esp8266:nodemcuv2 | ✅ compila sin errores ni advertencias |
| 02_ultrasonido_uno | arduino:avr:uno | ✅ compila y **cargada en el Uno (COM3)**. Cableado de prueba: Trig 7, Echo 8. El LED L se enciende con un objeto a menos de 20 cm; verificado por el usuario |
| 03_mq3_uno | arduino:avr:uno | ✅ compila (3360 B flash, 200 B RAM) |
| 04_servo_nodemcu | esp8266:esp8266:nodemcuv2 | ✅ compila sin errores ni advertencias |
| 05_servo_uno | arduino:avr:uno | ✅ compila y **cargada en el Uno (COM3)**; servo 1 se mueve bien (verificado por el usuario) |
| 06_servo_calibracion | arduino:avr:uno | ✅ compila y **cargada en el Uno (COM3)**; órdenes por Serial verificadas (ángulos, +, -, ?, errores) |

En la NodeMCU el uso de IRAM sale en 92–93 %. Es normal: casi todo lo ocupa el propio core ESP8266.

## Problemas encontrados

1. **El instalador MSI de arduino-cli se canceló** (código 1602) en el primer intento, porque nadie aceptó la ventana UAC. Se repitió y se aceptó.
2. **La NodeMCU se calentó mucho al conectarla y no encendió el LED.** Indica un probable cortocircuito. Se desconectó de inmediato, se limpió y se dejó secar. **No reconectarla hasta que esté completamente seca.** Al reconectarla, ponerla sobre una superficie aislante, sin nada en los pines, y vigilar la temperatura los primeros segundos. Si vuelve a calentarse, la placa probablemente está dañada y hay que reemplazarla.
   - **2026-11-28: segunda prueba.** Se conectó seca, sobre una superficie aislante y sin nada en los pines. Se volvió a calentar mucho y Windows no detectó ningún dispositivo USB. **Diagnóstico: daño interno** (regulador de 3,3 V o chip USB en corto). La placa queda descartada; **no volver a conectarla**. Se va a reemplazar por una NodeMCU nueva (FQBN `nodemcuv2`, recomendada la v2 con CP2102).
3. **Error de descriptor USB** (`VID_0000&PID_0002`, "Dispositivo USB desconocido") al conectar el Arduino Uno en el primer puerto USB. Era una falla física (puerto o cable), no un driver. Se resolvió cambiando de puerto. Conviene revisar si el primer puerto sigue funcionando; pudo afectarse por el corto de la NodeMCU.
4. **`arduino-cli monitor` se cierra al instante** cuando lo ejecuta un programa sin teclado conectado a su entrada (por ejemplo, un asistente o un script). En una terminal normal funciona: se sale con Ctrl+C. Como alternativa se puede leer el puerto con `System.IO.Ports.SerialPort` de .NET.
5. **El segundo servo no se mueve ni zumba.** Con el programa 06, el Uno envió las órdenes 0-90-180 sin reiniciarse, y se reconectaron los cables, pero el servo no respondió. Probablemente está dañado. **Pendiente confirmarlo** conectando el primer servo, que sí funciona, en los mismos cables.
6. **Lecturas raras del HC-SR04** (alternaba entre 7,5 cm y "Sin eco") porque el borde del PC estaba muy cerca del sensor. Se resolvió reacomodándolo.
