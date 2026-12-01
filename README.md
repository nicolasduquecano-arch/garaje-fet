# Garaje FET — maqueta de garaje con alcoholímetro

Proyecto universitario de Fundamentos de Electrónica y Telecomunicaciones.

El carro está estacionado **adentro** del garaje y solo puede **salir** si el conductor pasa la prueba de alcohol. El dueño ve el estado y controla la salida desde su **celular**, con una página web que funciona en la red WiFi local, sin internet ni servicios externos.

```
sensores y actuadores  <->  Arduino Uno  <->  USB serial 9600  <->  servidor Python en el PC  <->  WiFi  <->  celular
                           (decide TODO lo                         (FastAPI: página + API,
                            de seguridad)                            solo informa y reenvía)
```

**Regla de seguridad:** el Arduino toma todas las decisiones. Si el PC o la red fallan, sigue funcionando solo en el último modo elegido, y **la puerta nunca se abre por una falla de comunicación**.

## Estructura

```
garaje-fet/
  README.md            este archivo
  SETUP.md             herramientas instaladas, versiones y problemas encontrados
  firmware/garaje/     programa FINAL del Arduino Uno (garaje.ino)
  servidor/            servidor Python: API + página para el celular
    main.py            servidor (FastAPI + uvicorn + pyserial)
    config.json        puerto COM ("auto"), puerto web, historial
    static/index.html  página para el celular (sin internet ni CDNs)
    iniciar.bat        arranca todo con doble clic (Windows)
    requirements.txt   dependencias de Python
  informe/             secciones del informe final y datos de las pruebas
  pruebas/             programas de prueba de cada componente (00 a 11 y diagnostico)
```

## 1. Cómo conectar

| Componente | Pin del Arduino | Notas |
|---|---|---|
| Servo SG90 (puerta), señal | **D12** | Fuente **aparte** de 5 V (máx. 6 V, nunca 9 V directo); su GND unido al GND del Arduino |
| HC-SR04 TRIG | **D7** | VCC y GND desde el MB102 |
| HC-SR04 ECHO | **D6** | |
| Buzzer activo con transistor 2N2222 | **D5** | Resistencia de base de 1 kΩ; HIGH = suena |
| LED verde | **D4** | Con resistencia de 220 Ω |
| Pulsador | **D2** | El otro lado a GND (se usa INPUT_PULLUP) |
| MQ-2, salida **AOUT** (A0 del módulo) | **A0** | D0 del módulo sin conectar |

Alimentación:

- **Módulo MB102:** se alimenta con un adaptador de **9 V** en el conector redondo, porque necesita al menos 6,5 V. Los dos puentes amarillos deben estar en **5 V**. Alimenta el MQ-2 y el HC-SR04.
- **Servo:** fuente aparte de 5 V. Al moverse pide picos de corriente que reiniciaban el Arduino cuando compartía la alimentación.
- **Tierra común:** el GND del Arduino, el del MB102 y el de la fuente del servo van unidos.
- **El pin 5V del Arduino NO se conecta** a la protoboard.

## 2. Cómo arrancar

### 2.1 Cargar el programa en el Arduino (una sola vez)

Con **Arduino IDE 2**: abrir `firmware/garaje/garaje.ino` → Placa **Arduino Uno** → Puerto **COMx** → **Subir (→)**.

Con **arduino-cli**, desde la carpeta `garaje-fet`:

```powershell
arduino-cli board list                                                     # ver el puerto COM
arduino-cli compile --upload -p COM3 --fqbn arduino:avr:uno firmware/garaje
```

Solo usa la librería **Servo** y no usa ArduinoJson, así que también corre en **Tinkercad**.

### 2.2 Arrancar el servidor

1. Cierra el Monitor serie del Arduino IDE, porque ocupa el puerto COM.
2. Doble clic en `servidor/iniciar.bat`. La primera vez crea el entorno de Python e instala las dependencias.
3. La consola muestra algo así:

```
 En el celular (misma red WiFi):   http://192.168.40.5:8000
 Documentación de la API (Swagger): http://localhost:8000/docs
```

4. Abre esa dirección en el celular, conectado a **la misma red WiFi** que el PC.
5. Toca una vez el botón amarillo de la página para activar el sonido y la vibración de los avisos.

**Firewall de Windows:** la primera vez puede aparecer una ventana preguntando si Python puede usar la red. Marca **Redes privadas** y pulsa **Permitir acceso**.

## 3. Cómo se usa

**Modos de salida** (se eligen en la página):

| Modo | Después de una prueba SIN alcohol |
|---|---|
| Automático | Cuenta de 10 s; si el dueño no **bloquea**, la puerta se abre |
| Supervisado | Espera 30 s; solo abre si el dueño **permite**; si no responde, el carro queda retenido |
| Bloqueo | El carro no sale |

**El conductor**, con el carro estacionado:

- **Mantener el pulsador 3 s** → pitido y prueba de alcohol: soplar cerca del MQ-2 durante **5 s**.
  - Sin alcohol: LED verde fijo y sigue el modo elegido.
  - Con alcohol: alarma del buzzer, la puerta no se abre y el dueño recibe el aviso.
- **Presionar el pulsador 3 veces seguidas** → emergencia: alarma y aviso al dueño. La puerta solo se abre si el dueño da PERMITIR.

**El dueño**, desde el celular:

- **Abrir entrada**, con el garaje vacío: la puerta se abre y se cierra sola cuando el carro queda estacionado.
- **Permitir / Bloquear**: se activan solo cuando hay algo que decidir.
- **Reiniciar**: cierra la puerta y vuelve al estado según el ultrasonido.

**Qué indica el LED y el buzzer:**

| Estado | LED | Buzzer |
|---|---|---|
| Calentando el MQ-2 (60 s al encender) | parpadeo muy lento | — |
| Garaje vacío / carro estacionado | destello corto cada 3 s | — |
| Midiendo | apagado | pitido al inicio y al final |
| Sin alcohol (cuenta o espera al dueño) | encendido fijo | — |
| Puerta abierta (entrando, saliendo o cerrando) | encendido fijo | — |
| Alcohol detectado | parpadeo rapidísimo | alarma intermitente (máx. 20 s) |
| Emergencia | parpadeo largo | alarma larga (máx. 20 s) |
| Retenido | dos destellos y pausa | — |

## 4. API

Documentación interactiva en **`/docs`** (Swagger). Las rutas principales son:

| Método | Ruta | Qué hace |
|---|---|---|
| GET | `/api/estado` | Estado completo del garaje (lo usa la página) |
| GET | `/api/historial` | Eventos, cambios de estado y órdenes, con hora |
| POST | `/api/modo` | `{"modo": "AUTOMATICO"}`, `"SUPERVISADO"` o `"BLOQUEO"` |
| POST | `/api/permitir`, `/api/bloquear` | Decisión del dueño |
| POST | `/api/abrir-entrada`, `/api/reiniciar` | Puerta |
| GET | `/api/lecturas`, `/api/lecturas/ultima` | Resultados de las pruebas de alcohol |
| GET | `/api/puerta` | Puerta abierta o cerrada |
| POST | `/api/puerta/comando` | `{"accion": "abrir"}` o `"cerrar"`. El Arduino solo la acepta si su estado lo permite |

Si el Arduino rechaza una orden, la API responde **409**. Si el Arduino no está conectado, responde **503**.

Esta API fusiona el servidor del garaje con las rutas del prototipo *alcosensor-web*. La diferencia de seguridad es que en la versión fusionada "abrir" nunca se salta la prueba de alcohol.

## 5. Cómo calibrar

Todas las constantes están al inicio de `firmware/garaje/garaje.ino`, en el bloque **CONSTANTES CALIBRABLES**. Después de cambiar una, hay que volver a cargar el programa.

Para ver los valores, abre el Monitor serie a **9600 baudios**. Cada 0,5 s llega una línea como esta:

```
{"estado":"ESTACIONADO","modo":"AUTOMATICO","alcohol":226,"promedio":-1,"umbral":400,"distancia":4.2,"puerta":"CERRADA","restante":0,"sim":false}
```

| Qué calibrar | Constante | Cómo medirlo |
|---|---|---|
| Umbral de alcohol | `UMBRAL_ALCOHOL` (400) | Anota `alcohol` en aire limpio, con el sensor ya caliente, y con un algodón con alcohol a 3–5 cm. Pon el umbral entre los dos valores; por ejemplo, el de aire limpio + 150 |
| Carro estacionado | `DIST_ESTACIONADO_CM` (5) | Pon el carro en su lugar y anota `distancia`; usa ese valor + 1 o 2 cm |
| Garaje vacío | `DIST_AFUERA_CM` (8) | Saca el carro, cierra la puerta y anota `distancia`; usa un valor un poco **menor** |
| Ángulos de la puerta | `ANGULO_CERRADO` (0), `ANGULO_ABIERTO` (90) | Carga `pruebas/06_servo_calibracion`, escribe ángulos en el Monitor serie y anota los que sirven |
| Tiempos | `T_MEDICION`, `T_AUTOMATICO`, `T_SUPERVISADO`, `T_PULSAR_PRUEBA`, `T_PUERTA_ABIERTA` | En milisegundos |
| Calentamiento | `T_CALENTAMIENTO_S` (60) | En segundos; con más tiempo, la lectura es más estable |

### Probar sin hardware (comandos SIM)

En el Monitor serie, o en Tinkercad, escribe:

```
SIM ON              salta el calentamiento y activa la simulación
SIM ALC 800         valor del MQ-2 simulado (0-1023)
SIM DIST 4          distancia simulada en cm
SIM BOTON LARGO     = mantener el pulsador 3 s (prueba de alcohol)
SIM BOTON TRIPLE    = tres presiones (emergencia)
SIM OFF             vuelve a los sensores reales
```

El Arduino responde `OK <comando>` o `ERR <comando>`. Las órdenes del dueño también se pueden escribir a mano: `ABRIR_ENTRADA`, `PERMITIR`, `BLOQUEAR`, `MODO SUPERVISADO`, `REINICIAR` y `ESTADO`.

## 6. Solución de problemas

| Problema | Causa probable | Solución |
|---|---|---|
| El Arduino se reinicia cuando se mueve el servo | Caída de voltaje por los picos del servo | Servo con fuente aparte de 5 V y **tierra común**; opcional: condensador de 470–1000 µF cerca del servo |
| La distancia siempre es 0 o 0,1 cm | Sensor sin alimentación o cables flojos | Mide 5 V en los pines VCC y GND del HC-SR04; revisa TRIG en D7 y ECHO en D6; si siguen bien y falla, intercambia `PIN_TRIG` y `PIN_ECHO` en el código |
| El valor del MQ-2 salta mucho, por ejemplo de 40 a 400 | A0 desconectado o alimentación débil | Revisa el cable AOUT → A0 y que el MB102 reciba 9 V |
| El MQ-2 marca alto al encender | Sensor frío | Espera 3 a 5 minutos |
| Entra en emergencia sin tocar nada | El pulsador está pegado a GND (girado 90° en la protoboard) | Gira el pulsador o usa dos patas en diagonal |
| `Acceso denegado` al cargar o al arrancar el servidor | Otro programa usa el puerto COM | Cierra el Monitor serie del IDE o el servidor |
| La página dice "Arduino desconectado" | Cable USB o puerto incorrecto | Reconecta; el servidor se reconecta solo. Si hay varios puertos, pon `"puerto_serial": "COM3"` en `config.json` |
| El celular no abre la página | Otra red WiFi o el firewall | Celular y PC en la misma red; permite Python en el firewall |
| La página no suena ni vibra | El navegador exige un toque primero | Toca el botón amarillo; la vibración solo funciona en Android |

## Precauciones eléctricas

- Nunca conectes 9 V a la línea de la protoboard ni al pin 5V del Arduino: los 9 V solo van al conector redondo del MB102.
- No unas el pin 5V del Arduino con la línea + del MB102; solo se unen los GND.
- El MQ-2 se calienta al funcionar; es normal. No lo toques.

## Créditos

Grupo de 5 estudiantes — Fundamentos de Electrónica y Telecomunicaciones.
