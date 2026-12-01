/*
 * PRUEBA 03 - Sensor de alcohol MQ-3 en Arduino Uno
 * ---------------------------------------------------------------
 * Qué prueba:
 *   - Que el módulo MQ-3 responde y su salida analógica cambia con
 *     vapor de alcohol.
 *   - Detección: el LED "L" (pin 13) titila mientras hay alcohol.
 *
 * Conexiones (módulo MQ-3 -> Arduino Uno):
 *   - VCC  -> 5V
 *   - GND  -> GND
 *   - AOUT (o A0 del módulo) -> A0
 *   - DOUT -> sin conectar (no se usa en esta prueba)
 *   - LED externo opcional: pin 13 -> resistencia 220 ohm -> pata larga
 *     del LED; pata corta -> GND. Titila junto con el LED L.
 *
 * Cómo funciona la detección:
 *   - Al arrancar mide la REFERENCIA durante 10 s (el LED L queda
 *     encendido fijo mientras tanto). En ese tiempo NO debe haber
 *     alcohol cerca. Para volver a medir la referencia: botón RESET.
 *   - Luego, si la lectura supera referencia + MARGEN_DETECCION, el LED
 *     titila y la línea termina en "<- ALCOHOL". Se apaga cuando la
 *     lectura baja de referencia + MARGEN_LIBERACION (histéresis, para
 *     que no parpadee en el límite).
 *
 * Resultado esperado (Monitor serie a 9600 baudios):
 *   - "Referencia: NNN" tras 10 s y luego cada 500 ms una línea
 *     "MQ-3: valor=NNN  voltaje=X.XX V".
 *   - Con el sensor ya caliente (1 a 3 min después de conectarlo), al
 *     acercar un algodón con alcohol a 3-5 cm el valor SUBE y el LED
 *     titila; al retirarlo baja poco a poco (puede tardar 1-2 min) y el
 *     LED se apaga.
 *   - Si la referencia sale muy alta (> 900), probablemente quedaba
 *     alcohol en el aire o el sensor estaba frío: esperar y presionar RESET.
 *
 * Nota para el proyecto final: el A0 de la NodeMCU acepta como máximo
 * aprox. 3,3 V. La salida del MQ-3 alimentado a 5 V puede pasar de ese
 * valor, así que allí habrá que usar un divisor de voltaje.
 */

const uint8_t PIN_MQ3 = A0;
const uint8_t PIN_LED = LED_BUILTIN;   // pin 13, LED "L"

const unsigned long INTERVALO_LECTURA_MS = 500;
const unsigned long INTERVALO_TITILEO_MS = 150;
const unsigned long TIEMPO_REFERENCIA_MS = 10000;

const int MARGEN_DETECCION = 150;   // puntos sobre la referencia para detectar
const int MARGEN_LIBERACION = 100;  // puntos sobre la referencia para dejar de detectar

int referencia = 0;
bool alcoholDetectado = false;
bool estadoLed = false;
unsigned long ultimaLectura = 0;
unsigned long ultimoTitileo = 0;

void medirReferencia() {
  Serial.println(F("Midiendo referencia en aire limpio (10 s), no acercar alcohol..."));
  digitalWrite(PIN_LED, HIGH);
  long suma = 0;
  int n = 0;
  unsigned long inicio = millis();
  while (millis() - inicio < TIEMPO_REFERENCIA_MS) {
    suma += analogRead(PIN_MQ3);
    n++;
    delay(100);
  }
  referencia = suma / n;
  digitalWrite(PIN_LED, LOW);

  Serial.print(F("Referencia: "));
  Serial.print(referencia);
  Serial.print(F("  (deteccion desde "));
  Serial.print(referencia + MARGEN_DETECCION);
  Serial.println(F(")"));
  if (referencia > 900) {
    Serial.println(F("AVISO: referencia muy alta. Esperar aire limpio y presionar RESET."));
  }
}

void setup() {
  Serial.begin(9600);
  pinMode(PIN_LED, OUTPUT);
  Serial.println(F("Prueba 03 - MQ-3 en A0 con LED de deteccion"));
  medirReferencia();
}

void loop() {
  unsigned long ahora = millis();

  if (ahora - ultimaLectura >= INTERVALO_LECTURA_MS) {
    ultimaLectura = ahora;
    int valor = analogRead(PIN_MQ3);
    float voltaje = valor * (5.0 / 1023.0);

    if (!alcoholDetectado && valor >= referencia + MARGEN_DETECCION) {
      alcoholDetectado = true;
    } else if (alcoholDetectado && valor < referencia + MARGEN_LIBERACION) {
      alcoholDetectado = false;
    }

    Serial.print(F("MQ-3: valor="));
    Serial.print(valor);
    Serial.print(F("  voltaje="));
    Serial.print(voltaje, 2);
    Serial.println(alcoholDetectado ? F(" V  <- ALCOHOL") : F(" V"));
  }

  if (alcoholDetectado) {
    if (ahora - ultimoTitileo >= INTERVALO_TITILEO_MS) {
      ultimoTitileo = ahora;
      estadoLed = !estadoLed;
      digitalWrite(PIN_LED, estadoLed ? HIGH : LOW);
    }
  } else if (estadoLed) {
    estadoLed = false;
    digitalWrite(PIN_LED, LOW);
  }
}
