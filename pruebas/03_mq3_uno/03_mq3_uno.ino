/*
 * PRUEBA 03 - Sensor de alcohol MQ-3 en Arduino Uno
 * ---------------------------------------------------------------
 * Qué prueba:
 *   - Que el módulo MQ-3 responde y su salida analógica cambia con
 *     vapor de alcohol.
 *
 * Conexiones (módulo MQ-3 -> Arduino Uno):
 *   - VCC  -> 5V
 *   - GND  -> GND
 *   - AOUT (o A0 del módulo) -> A0
 *   - DOUT -> sin conectar (no se usa en esta prueba)
 *
 * Resultado esperado (Monitor serie a 9600 baudios):
 *   - Cada 500 ms una línea "MQ-3: valor=NNN  voltaje=X.XX V" (0 a 1023).
 *   - Al encender, el calefactor del sensor necesita calentarse: los
 *     valores cambian durante los primeros 1 a 3 minutos. Es normal que
 *     el sensor se ponga tibio y huela un poco la primera vez.
 *   - Ya estable, al acercar alcohol (gel antibacterial, alcohol
 *     antiséptico en un algodón) el valor SUBE claramente y luego baja
 *     poco a poco al retirarlo.
 *   - Los valores exactos varían de un sensor a otro; anota el valor en
 *     aire limpio para calibrar el umbral del proyecto final. Un MQ-3
 *     nuevo da lecturas más estables tras 24-48 h de uso acumulado.
 *
 * Nota para el proyecto final: el A0 de la NodeMCU acepta como máximo
 * aprox. 3,3 V. La salida del MQ-3 alimentado a 5 V puede pasar de ese
 * valor, así que allí habrá que usar un divisor de voltaje.
 */

const uint8_t PIN_MQ3 = A0;
const unsigned long INTERVALO_MS = 500;

void setup() {
  Serial.begin(9600);
  Serial.println(F("Prueba 03 - MQ-3 en A0 (esperar 1-3 min de calentamiento)"));
}

void loop() {
  int valor = analogRead(PIN_MQ3);
  float voltaje = valor * (5.0 / 1023.0);

  Serial.print(F("MQ-3: valor="));
  Serial.print(valor);
  Serial.print(F("  voltaje="));
  Serial.print(voltaje, 2);
  Serial.println(F(" V"));

  delay(INTERVALO_MS);
}
