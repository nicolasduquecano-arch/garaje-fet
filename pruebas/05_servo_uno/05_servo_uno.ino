/*
 * PRUEBA 05 - Servo SG90 en Arduino Uno
 * ---------------------------------------------------------------
 * Qué prueba:
 *   - Que el Uno controla el servo SG90 (la talanquera del garaje)
 *     y que el servo recorre todo su rango.
 *
 * Conexiones (cable del SG90 -> Arduino Uno):
 *   - Café / marrón (GND) -> GND
 *   - Rojo (alimentación) -> 5V
 *   - Naranja (señal)     -> pin digital 9
 *   Sin carga, el 5V del Uno por USB alcanza para el SG90. Si el Uno se
 *   reinicia cuando el servo se mueve, usar una fuente externa de 5 V
 *   (con GND común con el Uno).
 *
 * Resultado esperado (Monitor serie a 9600 baudios):
 *   - El servo se mueve en ciclo 0° -> 90° -> 180° -> 90° -> ... con
 *     pausas de 1,5 s, y cada ángulo se imprime en el Monitor serie.
 *   - Si el servo zumba o vibra en 0° o 180°, está forzando su tope
 *     mecánico: ese ángulo no se usará en la maqueta (ver prueba 06).
 */

#include <Servo.h>

const uint8_t PIN_SERVO = 9;
const unsigned long PAUSA_MS = 1500;

const int ANGULOS[] = {0, 90, 180, 90};
const int NUM_ANGULOS = sizeof(ANGULOS) / sizeof(ANGULOS[0]);

Servo servo;

void setup() {
  Serial.begin(9600);
  Serial.println(F("Prueba 05 - Servo SG90 en pin 9"));
  servo.attach(PIN_SERVO);
}

void loop() {
  for (int i = 0; i < NUM_ANGULOS; i++) {
    Serial.print(F("Servo -> "));
    Serial.print(ANGULOS[i]);
    Serial.println(F(" grados"));
    servo.write(ANGULOS[i]);
    delay(PAUSA_MS);
  }
}
