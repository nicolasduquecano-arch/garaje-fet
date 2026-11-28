/*
 * PRUEBA 04 - Servo SG90 en NodeMCU 1.0 (ESP-12E)
 * ---------------------------------------------------------------
 * Qué prueba:
 *   - Que la NodeMCU controla el servo SG90 (será la talanquera del garaje).
 *
 * Conexiones (cable del SG90 -> NodeMCU):
 *   - Café / marrón (GND)    -> GND
 *   - Rojo (alimentación 5V) -> VIN (5 V que vienen del USB)
 *   - Naranja (señal)        -> D1 (GPIO5)
 *   ¡No alimentar el servo desde el pin 3V3! El regulador de la placa no
 *   aguanta los picos de corriente del motor y la NodeMCU se reinicia.
 *   Para el proyecto final, usar una fuente externa de 5 V con GND común.
 *
 * Resultado esperado (Monitor serie a 115200 baudios):
 *   - El servo se mueve en ciclo: 0° -> 90° -> 180° -> 90° -> ... con
 *     pausas de 1,5 s, y el Monitor serie imprime cada ángulo.
 *   - Si el servo zumba o vibra en los extremos (0° o 180°), está
 *     forzando el tope: ajustar PULSO_MIN_US / PULSO_MAX_US (p. ej. 544/2400).
 *   - Si la placa se reinicia al moverse el servo, la alimentación es
 *     insuficiente (cable USB delgado o puerto débil).
 */

#include <Servo.h>

const uint8_t PIN_SERVO = D1;   // GPIO5
const int PULSO_MIN_US = 500;   // pulso para 0° en el SG90
const int PULSO_MAX_US = 2400;  // pulso para 180° en el SG90
const unsigned long PAUSA_MS = 1500;

const int ANGULOS[] = {0, 90, 180, 90};
const int NUM_ANGULOS = sizeof(ANGULOS) / sizeof(ANGULOS[0]);

Servo servo;

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println(F("\n\nPrueba 04 - Servo SG90 en D1"));
  servo.attach(PIN_SERVO, PULSO_MIN_US, PULSO_MAX_US);
}

void loop() {
  for (int i = 0; i < NUM_ANGULOS; i++) {
    Serial.printf("Servo -> %d grados\n", ANGULOS[i]);
    servo.write(ANGULOS[i]);
    delay(PAUSA_MS);
  }
}
