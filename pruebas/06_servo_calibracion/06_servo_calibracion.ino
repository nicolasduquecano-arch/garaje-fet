/*
 * PRUEBA 06 - Calibración del servo SG90 (Arduino Uno)
 * ---------------------------------------------------------------
 * Qué prueba:
 *   - Mueve el servo al ángulo que escribas en el Monitor serie, para
 *     encontrar los ángulos de PUERTA CERRADA y PUERTA ABIERTA de la
 *     talanquera de la maqueta.
 *
 * Conexiones (cable del SG90 -> Arduino Uno):
 *   - Café / marrón (GND) -> GND
 *   - Rojo (alimentación) -> 5V
 *   - Naranja (señal)     -> pin digital 9
 *
 * Uso (Monitor serie a 9600 baudios):
 *   - Escribe un número de 0 a 180 y presiona Enter: el servo va a ese ángulo.
 *   - Escribe "+" o "-" y Enter para ajustar de a 1 grado.
 *   - Escribe "?" y Enter para ver el ángulo actual.
 *   Funciona con cualquier ajuste de fin de línea del Monitor serie.
 *
 * Resultado esperado:
 *   - Al arrancar, el servo va a 90° y se imprimen las instrucciones.
 *   - Cada orden válida responde "Servo -> N grados"; un valor fuera de
 *     rango responde con un error y el servo no se mueve.
 *   - Anota los dos ángulos que encuentres: se usarán como constantes
 *     ANGULO_CERRADO y ANGULO_ABIERTO en el firmware final.
 *   - Evita dejar el servo en un ángulo donde zumbe: está forzando el
 *     tope o el mecanismo de la maqueta.
 */

#include <Servo.h>

const uint8_t PIN_SERVO = 9;
const int ANGULO_INICIAL = 90;
const unsigned long FIN_ORDEN_MS = 300;  // sin fin de línea: orden lista tras 300 ms sin teclear

Servo servo;
int anguloActual = ANGULO_INICIAL;

char buffer[8];
uint8_t largo = 0;
unsigned long ultimoCaracter = 0;
bool descartando = false;

void moverA(int angulo) {
  anguloActual = angulo;
  servo.write(anguloActual);
  Serial.print(F("Servo -> "));
  Serial.print(anguloActual);
  Serial.println(F(" grados"));
}

void procesarOrden() {
  buffer[largo] = '\0';

  if (strcmp(buffer, "+") == 0) {
    if (anguloActual < 180) moverA(anguloActual + 1);
    else Serial.println(F("Ya esta en 180 (maximo)"));
  } else if (strcmp(buffer, "-") == 0) {
    if (anguloActual > 0) moverA(anguloActual - 1);
    else Serial.println(F("Ya esta en 0 (minimo)"));
  } else if (strcmp(buffer, "?") == 0) {
    Serial.print(F("Angulo actual: "));
    Serial.println(anguloActual);
  } else {
    // Debe ser un número entero de 0 a 180
    bool valido = largo > 0;
    for (uint8_t i = 0; i < largo; i++) {
      if (buffer[i] < '0' || buffer[i] > '9') valido = false;
    }
    int angulo = valido ? atoi(buffer) : -1;
    if (valido && angulo >= 0 && angulo <= 180) {
      moverA(angulo);
    } else {
      Serial.print(F("Orden no valida: \""));
      Serial.print(buffer);
      Serial.println(F("\". Escribe un numero de 0 a 180, + , - o ?"));
    }
  }
  largo = 0;
}

void setup() {
  Serial.begin(9600);
  servo.attach(PIN_SERVO);
  Serial.println(F("Prueba 06 - Calibracion del servo (pin 9)"));
  Serial.println(F("Escribe un angulo de 0 a 180, o + / - para ajustar 1 grado, ? para ver el actual."));
  moverA(ANGULO_INICIAL);
}

void loop() {
  while (Serial.available() > 0) {
    char c = Serial.read();
    ultimoCaracter = millis();

    if (c == '\n' || c == '\r') {
      if (largo > 0) procesarOrden();
      descartando = false;
    } else if (descartando) {
      // ignorar el resto de una orden demasiado larga
    } else if (c != ' ') {
      if (largo < sizeof(buffer) - 1) {
        buffer[largo++] = c;
      } else {
        largo = 0;
        descartando = true;
        Serial.println(F("Orden demasiado larga, se descarta."));
      }
    }
  }

  // Monitor sin fin de línea: procesar cuando el usuario deja de escribir
  if (millis() - ultimoCaracter >= FIN_ORDEN_MS) {
    if (largo > 0) procesarOrden();
    descartando = false;
  }
}
