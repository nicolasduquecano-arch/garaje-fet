/*
 * PRUEBA 00 - Placa Arduino Uno (clon)
 * ---------------------------------------------------------------
 * Qué prueba:
 *   - Que el computador PROGRAMA la placa (no solo que la reconoce).
 *   - El LED "L" integrado y la comunicación por Serial.
 *
 * Conexiones:
 *   - Solo el cable USB. No conectar nada a los pines.
 *   - LED "L": pin digital 13, ya viene en la placa.
 *
 * Resultado esperado:
 *   - El LED "L" late como un corazón: dos destellos cortos (100 ms)
 *     y una pausa larga (~1 s). Es distinto del parpadeo de fábrica
 *     (1 s encendido / 1 s apagado), así se nota que el programa nuevo
 *     quedó cargado.
 *   - Monitor serie a 9600 baudios: un saludo al arrancar y luego una
 *     línea por latido: "Latido #N - t=XXXX ms".
 */

const uint8_t PIN_LED = LED_BUILTIN;  // pin 13, LED "L"
const unsigned int DESTELLO_MS = 100;
const unsigned int PAUSA_CORTA_MS = 150;
const unsigned int PAUSA_LARGA_MS = 1000;

unsigned long latidos = 0;

void destello() {
  digitalWrite(PIN_LED, HIGH);
  delay(DESTELLO_MS);
  digitalWrite(PIN_LED, LOW);
}

void setup() {
  Serial.begin(9600);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  Serial.println(F("Prueba 00 - Arduino Uno programado desde garaje-fet"));
  Serial.println(F("El LED L debe latir: dos destellos y una pausa."));
}

void loop() {
  destello();
  delay(PAUSA_CORTA_MS);
  destello();

  latidos++;
  Serial.print(F("Latido #"));
  Serial.print(latidos);
  Serial.print(F(" - t="));
  Serial.print(millis());
  Serial.println(F(" ms"));

  delay(PAUSA_LARGA_MS);
}
