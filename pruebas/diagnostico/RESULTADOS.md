# Resultados del diagnóstico

Programa: `pruebas/diagnostico/diagnostico.ino` (Arduino Uno, Monitor serie a 9600 baudios).

- Fecha:
- Quién probó:
- Puerto COM:

## Componentes

| Componente | Pin(es) | ¿Funcionó? (s/n) | Observaciones |
|---|---|---|---|
| LED amarillo | 4 | | |
| LED verde | 5 | | |
| LED rojo | 6 | | |
| Buzzer activo (con transistor) | 3 | | |
| Servo SG90 | 9 | | |
| Ultrasonido HC-SR04 | Trig 7, Echo 8 | | |
| Sensor de gas MQ-2 | A0 | | |
| PIR Parallax 555-28027 | 2 | | |

## Valores medidos

### Ultrasonido (opción 4)

| Situación | Mínimo (cm) | Máximo (cm) | Promedio (cm) |
|---|---|---|---|
| Carro estacionado | | | |
| Carro afuera (garaje vacío) | | | |

### MQ-2 (opción 5)

El sensor debe llevar al menos 5 minutos encendido antes de medir.

| Situación | Valor |
|---|---|
| Aire normal | |
| Máximo con algodón con alcohol (a 3–5 cm, sin tocar el sensor) | |

### Servo (calibración con `pruebas/06_servo_calibracion`)

| Posición | Ángulo (°) |
|---|---|
| Puerta cerrada | |
| Puerta abierta | |

## Notas
