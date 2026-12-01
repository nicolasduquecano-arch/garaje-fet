/*
 * PRUEBA 07 - Sensor de movimiento PIR HC-SR501 en Arduino Uno
 * ---------------------------------------------------------------
 * Qué prueba:
 *   - Que el HC-SR501 (cúpula blanca) detecta movimiento de personas.
 *   - El LED "L" (pin 13) se enciende cuando el sensor lleva 3 s SEGUIDOS
 *     detectando (por ejemplo, la mano frente a él moviéndose un poco), y
 *     se apaga cuando deja de detectar.
 *   - Ojo: un PIR detecta MOVIMIENTO de calor, no presencia; una mano
 *     totalmente quieta puede dejar de detectarse.
 *
 * Conexiones (HC-SR501 -> Arduino Uno). Los nombres de los pines están
 * impresos en la placa, debajo de la cúpula (se puede retirar con cuidado):
 *   - VCC -> 5V
 *   - OUT -> pin digital 2   (en el HC-SR501 suele ser el pin del medio)
 *   - GND -> GND
 *   ¡No invertir VCC y GND!
 *
 * Ajustes del propio sensor (tornillitos naranjas y puente amarillo):
 *   - "Sx" / sensibilidad: alcance de detección (aprox. 3 a 7 m).
 *   - "Tx" / tiempo: cuánto se mantiene OUT en HIGH tras detectar
 *     (aprox. 3 s a 5 min). Para esta prueba, girarlo al MÍNIMO
 *     (todo a la izquierda, antihorario).
 *   - Puente H = repetición (sigue en HIGH mientras haya movimiento);
 *     L = un solo disparo. Para la prueba se recomienda H.
 *   - Las versiones mini sin tornillitos (HC-SR505, AM312) traen estos
 *     valores fijos: OUT queda en HIGH unos 8 s (HC-SR505) o 2 s (AM312).
 *
 * Resultado esperado (Monitor serie a 9600 baudios):
 *   - Al encender, el sensor necesita 30-60 s de estabilización; en ese
 *     tiempo puede dar detecciones falsas. El programa lo anuncia.
 *   - Luego, al poner la mano frente a él: aparece "MOVIMIENTO detectado";
 *     si sigue detectando 3 s, el LED L se enciende y aparece
 *     "MANO DETECTADA (3 s)". Al retirarla, tras el tiempo de retención
 *     del sensor, el LED se apaga y aparece "Sin movimiento (duró X.X s)".
 *   - Tras apagarse, el sensor ignora movimiento unos 2-3 s (normal).
 */

const uint8_t PIN_PIR = 2;
const uint8_t PIN_LED = LED_BUILTIN;   // pin 13, LED "L"
const unsigned long ESTABILIZACION_MS = 60000;
const unsigned long TIEMPO_CONFIRMACION_MS = 3000;  // detección continua para encender el LED

int estadoAnterior = LOW;
unsigned long inicioDeteccion = 0;
bool avisoListo = false;
bool manoConfirmada = false;

void setup() {
  Serial.begin(9600);
  pinMode(PIN_PIR, INPUT);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  Serial.println(F("Prueba 07 - PIR HC-SR501 (OUT en pin 2)"));
  Serial.println(F("Estabilizando el sensor (60 s); puede haber detecciones falsas..."));
}

void loop() {
  unsigned long ahora = millis();
  int estado = digitalRead(PIN_PIR);

  if (!avisoListo && ahora >= ESTABILIZACION_MS) {
    avisoListo = true;
    Serial.println(F("Sensor listo: muevete frente a el."));
  }

  if (estado != estadoAnterior) {
    estadoAnterior = estado;
    Serial.print(ahora / 1000.0, 1);
    Serial.print(F(" s  "));
    if (estado == HIGH) {
      inicioDeteccion = ahora;
      Serial.println(F("MOVIMIENTO detectado"));
    } else {
      manoConfirmada = false;
      digitalWrite(PIN_LED, LOW);
      Serial.print(F("Sin movimiento (duro "));
      Serial.print((ahora - inicioDeteccion) / 1000.0, 1);
      Serial.println(F(" s)"));
    }
  }

  // Encender el LED solo tras 3 s seguidos de detección
  if (estado == HIGH && !manoConfirmada && ahora - inicioDeteccion >= TIEMPO_CONFIRMACION_MS) {
    manoConfirmada = true;
    digitalWrite(PIN_LED, HIGH);
    Serial.print(ahora / 1000.0, 1);
    Serial.println(F(" s  MANO DETECTADA (3 s)"));
  }

  delay(20);
}
