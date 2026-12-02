/*
 * PRUEBA 12 - Diagnóstico del HC-SR04 (Arduino Uno)
 * ---------------------------------------------------------------
 * Para cuando el ultrasonido siempre marca 0 (sin eco).
 * Cada segundo prueba las DOS asignaciones posibles y muestra:
 *   - Nivel en reposo de cada pin (ECHO debe estar en 0 en reposo;
 *     si está en 1 todo el tiempo, el pin está en la fila de 5 V o
 *     el sensor está dañado).
 *   - Duración cruda del eco en microsegundos (0 = no llegó eco).
 *   - Distancia calculada.
 * Así se sabe si el problema es de cables (TRIG/ECHO cambiados o sueltos)
 * o del propio sensor, sin tocar el programa final.
 *
 * Conexiones esperadas: TRIG -> D7, ECHO -> D6, VCC 5 V, GND común.
 * Monitor serie a 9600 baudios. Poner la mano a unos 15 cm.
 */

const uint8_t PIN_A = 7;   // TRIG según el plan
const uint8_t PIN_B = 6;   // ECHO según el plan
const unsigned long TIMEOUT_US = 25000UL;

unsigned long medir(uint8_t trig, uint8_t echo) {
  pinMode(trig, OUTPUT);
  pinMode(echo, INPUT);
  digitalWrite(trig, LOW);
  delayMicroseconds(5);
  digitalWrite(trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(trig, LOW);
  return pulseIn(echo, HIGH, TIMEOUT_US);
}

void imprimir(const __FlashStringHelper* nombre, unsigned long us) {
  Serial.print(nombre);
  Serial.print(us);
  Serial.print(F(" us = "));
  if (us == 0) Serial.print(F("sin eco"));
  else { Serial.print(us * 0.0343 / 2.0, 1); Serial.print(F(" cm")); }
}

void setup() {
  Serial.begin(9600);
  Serial.println(F("Prueba 12 - Diagnostico HC-SR04 (D7 y D6)"));
}

void loop() {
  // Nivel de los pines en reposo (como entradas, sin disparar)
  pinMode(PIN_A, INPUT);
  pinMode(PIN_B, INPUT);
  delay(5);
  int reposoA = digitalRead(PIN_A);
  int reposoB = digitalRead(PIN_B);

  unsigned long plan = medir(PIN_A, PIN_B);       // TRIG D7, ECHO D6
  delay(60);
  unsigned long alReves = medir(PIN_B, PIN_A);    // TRIG D6, ECHO D7
  pinMode(PIN_A, OUTPUT);                         // dejar TRIG del plan en LOW
  digitalWrite(PIN_A, LOW);

  Serial.print(F("reposo D7="));
  Serial.print(reposoA);
  Serial.print(F(" D6="));
  Serial.print(reposoB);
  imprimir(F(" | TRIG D7/ECHO D6: "), plan);
  imprimir(F(" | TRIG D6/ECHO D7: "), alReves);
  Serial.println();
  delay(1000);
}
