/*
 * PRUEBA 08 - Tres sensores, tres LEDs (Arduino Uno)
 * ---------------------------------------------------------------
 * Qué prueba:
 *   Que cada sensor reacciona encendiendo su propio LED, todos a la vez:
 *   - Ultrasonido HC-SR04 -> LED VERDE: se enciende cuando algo (la mano)
 *     pasa a menos de UMBRAL_DISTANCIA_CM. Se mantiene al menos 0,5 s
 *     para que un paso rápido se alcance a ver.
 *   - PIR Parallax 555-28027 -> LED AMARILLO: se enciende cuando el PIR
 *     lleva 3 s SEGUIDOS detectando (mano frente a él, moviéndola un
 *     poco: el PIR detecta movimiento de calor, no una mano inmóvil).
 *   - MQ-2 -> LED ROJO: se enciende cuando la lectura sube
 *     MARGEN_GAS_DETECCION puntos sobre la referencia de aire limpio,
 *     medida durante los primeros 10 s.
 *   El buzzer queda apagado y el servo sin señal en esta prueba.
 *
 * Conexiones (ya cableadas en la protoboard):
 *   - Pin 2: OUT del PIR          - Pin 3: buzzer (no se usa, queda en LOW)
 *   - Pin 4: LED amarillo         - Pin 5: LED verde    - Pin 6: LED rojo
 *   - Pin 7: Trig del HC-SR04     - Pin 8: Echo del HC-SR04
 *   - Pin 9: servo (no se usa)    - A0: AOUT del MQ-2
 *
 * Antes de empezar:
 *   - El MQ-2 debe llevar al menos 5 min encendido y NO debe haber alcohol
 *     cerca durante los primeros 10 s (medición de referencia). Mientras
 *     mide, los tres LEDs quedan encendidos fijos.
 *   - El PIR necesita ~40 s de calentamiento después de conectar el USB.
 *   - Para repetir la referencia del MQ-2: botón RESET del Uno.
 *
 * Resultado esperado (Monitor serie a 9600 baudios):
 *   - Al terminar la referencia, los LEDs se apagan y aparece "Listo".
 *   - Cada vez que un LED se enciende o se apaga, se imprime qué sensor
 *     reaccionó; cada 2 s, una línea de estado con los tres valores.
 */

// ---------------- Pines ----------------
const uint8_t PIN_PIR = 2;
const uint8_t PIN_BUZZER = 3;
const uint8_t PIN_LED_AMARILLO = 4;   // PIR
const uint8_t PIN_LED_VERDE = 5;      // ultrasonido
const uint8_t PIN_LED_ROJO = 6;       // gas
const uint8_t PIN_TRIG = 7;
const uint8_t PIN_ECHO = 8;
const uint8_t PIN_MQ2 = A0;

// ---------------- Ajustes ----------------
// false = PIR desconectado: no se lee el pin 2 (evita lecturas falsas del
// pin al aire) y el LED amarillo queda apagado.
const bool USAR_PIR = false;

const float UMBRAL_DISTANCIA_CM = 20.0;
const unsigned long LED_VERDE_MINIMO_MS = 500;
const unsigned long INTERVALO_ULTRASONIDO_MS = 100;
const unsigned long TIMEOUT_ECO_US = 30000UL;

const unsigned long TIEMPO_CONFIRMACION_PIR_MS = 3000;

const unsigned long TIEMPO_REFERENCIA_MS = 10000;
const unsigned long INTERVALO_GAS_MS = 500;
const int MARGEN_GAS_DETECCION = 150;   // puntos sobre la referencia para encender
const int MARGEN_GAS_LIBERACION = 100;  // puntos sobre la referencia para apagar

const unsigned long INTERVALO_ESTADO_MS = 2000;

// ---------------- Estado ----------------
float ultimaDistancia = -1;
bool verdeEncendido = false;
unsigned long ultimaMedicionDistancia = 0;
unsigned long ultimaDeteccionDistancia = 0;

int estadoPirAnterior = LOW;
unsigned long inicioPir = 0;
bool amarilloEncendido = false;

int referenciaGas = 0;
int ultimoGas = 0;
bool rojoEncendido = false;
unsigned long ultimaMedicionGas = 0;

unsigned long ultimoEstado = 0;

void imprimirTiempo() {
  Serial.print(millis() / 1000.0, 1);
  Serial.print(F(" s  "));
}

// Dispara el HC-SR04 y devuelve la distancia en cm, o -1 si no hubo eco.
float medirDistanciaCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long duracion = pulseIn(PIN_ECHO, HIGH, TIMEOUT_ECO_US);
  if (duracion == 0) return -1.0;
  return duracion * 0.0343 / 2.0;
}

// Promedia el MQ-2 durante 10 s en aire limpio (LEDs encendidos mientras tanto).
void medirReferenciaGas() {
  Serial.println(F("Midiendo referencia del MQ-2 (10 s): NO acercar alcohol. Los tres LEDs quedan encendidos."));
  digitalWrite(PIN_LED_AMARILLO, HIGH);
  digitalWrite(PIN_LED_VERDE, HIGH);
  digitalWrite(PIN_LED_ROJO, HIGH);

  long suma = 0;
  int n = 0;
  unsigned long inicio = millis();
  while (millis() - inicio < TIEMPO_REFERENCIA_MS) {
    suma += analogRead(PIN_MQ2);
    n++;
    delay(100);
  }
  referenciaGas = suma / n;

  digitalWrite(PIN_LED_AMARILLO, LOW);
  digitalWrite(PIN_LED_VERDE, LOW);
  digitalWrite(PIN_LED_ROJO, LOW);

  Serial.print(F("Referencia MQ-2: "));
  Serial.print(referenciaGas);
  Serial.print(F("  (LED rojo desde "));
  Serial.print(referenciaGas + MARGEN_GAS_DETECCION);
  Serial.println(F(")"));
  if (referenciaGas > 900) {
    Serial.println(F("AVISO: referencia muy alta. Esperar aire limpio y presionar RESET."));
  }
}

// ---------- Ultrasonido -> LED verde ----------
void revisarUltrasonido(unsigned long ahora) {
  if (ahora - ultimaMedicionDistancia < INTERVALO_ULTRASONIDO_MS) return;
  ultimaMedicionDistancia = ahora;

  ultimaDistancia = medirDistanciaCm();
  bool cerca = ultimaDistancia > 0 && ultimaDistancia < UMBRAL_DISTANCIA_CM;
  if (cerca) ultimaDeteccionDistancia = ahora;

  if (cerca && !verdeEncendido) {
    verdeEncendido = true;
    digitalWrite(PIN_LED_VERDE, HIGH);
    imprimirTiempo();
    Serial.print(F("VERDE ON   - ultrasonido: mano a "));
    Serial.print(ultimaDistancia, 1);
    Serial.println(F(" cm"));
  } else if (!cerca && verdeEncendido && ahora - ultimaDeteccionDistancia >= LED_VERDE_MINIMO_MS) {
    verdeEncendido = false;
    digitalWrite(PIN_LED_VERDE, LOW);
    imprimirTiempo();
    Serial.println(F("verde off  - ultrasonido: nada cerca"));
  }
}

// ---------- PIR -> LED amarillo (3 s seguidos) ----------
void revisarPir(unsigned long ahora) {
  if (!USAR_PIR) return;
  int estado = digitalRead(PIN_PIR);

  if (estado != estadoPirAnterior) {
    estadoPirAnterior = estado;
    imprimirTiempo();
    if (estado == HIGH) {
      inicioPir = ahora;
      Serial.println(F("PIR: movimiento (esperando 3 s seguidos...)"));
    } else {
      Serial.println(F("PIR: quieto"));
      if (amarilloEncendido) {
        amarilloEncendido = false;
        digitalWrite(PIN_LED_AMARILLO, LOW);
        imprimirTiempo();
        Serial.println(F("amarillo off - PIR dejó de detectar"));
      }
    }
  }

  if (estado == HIGH && !amarilloEncendido && ahora - inicioPir >= TIEMPO_CONFIRMACION_PIR_MS) {
    amarilloEncendido = true;
    digitalWrite(PIN_LED_AMARILLO, HIGH);
    imprimirTiempo();
    Serial.println(F("AMARILLO ON - PIR: mano detectada 3 s"));
  }
}

// ---------- MQ-2 -> LED rojo (con histéresis) ----------
void revisarGas(unsigned long ahora) {
  if (ahora - ultimaMedicionGas < INTERVALO_GAS_MS) return;
  ultimaMedicionGas = ahora;

  ultimoGas = analogRead(PIN_MQ2);
  if (!rojoEncendido && ultimoGas >= referenciaGas + MARGEN_GAS_DETECCION) {
    rojoEncendido = true;
    digitalWrite(PIN_LED_ROJO, HIGH);
    imprimirTiempo();
    Serial.print(F("ROJO ON    - MQ-2: alcohol/gas, valor="));
    Serial.println(ultimoGas);
  } else if (rojoEncendido && ultimoGas < referenciaGas + MARGEN_GAS_LIBERACION) {
    rojoEncendido = false;
    digitalWrite(PIN_LED_ROJO, LOW);
    imprimirTiempo();
    Serial.print(F("rojo off   - MQ-2 volvió a normal, valor="));
    Serial.println(ultimoGas);
  }
}

void imprimirEstado(unsigned long ahora) {
  if (ahora - ultimoEstado < INTERVALO_ESTADO_MS) return;
  ultimoEstado = ahora;
  imprimirTiempo();
  Serial.print(F("[estado] distancia="));
  if (ultimaDistancia < 0) Serial.print(F("sin eco"));
  else { Serial.print(ultimaDistancia, 1); Serial.print(F(" cm")); }
  Serial.print(F("  PIR="));
  if (!USAR_PIR) Serial.print(F("desactivado"));
  else Serial.print(estadoPirAnterior == HIGH ? F("movimiento") : F("quieto"));
  Serial.print(F("  MQ-2="));
  Serial.print(ultimoGas);
  Serial.print(F(" (ref "));
  Serial.print(referenciaGas);
  Serial.println(F(")"));
}

void setup() {
  // Salidas en LOW antes de activarlas
  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_LED_AMARILLO, LOW);
  digitalWrite(PIN_LED_VERDE, LOW);
  digitalWrite(PIN_LED_ROJO, LOW);
  digitalWrite(PIN_TRIG, LOW);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED_AMARILLO, OUTPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  // Con el PIR desconectado, la resistencia interna fija el pin en HIGH
  pinMode(PIN_PIR, USAR_PIR ? INPUT : INPUT_PULLUP);

  Serial.begin(9600);
  Serial.println(F("Prueba 08 - Sensores y LEDs: verde=ultrasonido, amarillo=PIR (3 s), rojo=MQ-2"));
  medirReferenciaGas();
  if (USAR_PIR) estadoPirAnterior = digitalRead(PIN_PIR);
  else Serial.println(F("PIR desactivado en el código (USAR_PIR = false): el LED amarillo queda apagado."));
  Serial.println(F("Listo: pasa la mano frente al ultrasonido, deja la mano 3 s frente al PIR,"));
  Serial.println(F("y acerca el algodón con alcohol al MQ-2 (a 3-5 cm, sin tocarlo)."));
}

void loop() {
  unsigned long ahora = millis();
  revisarUltrasonido(ahora);
  revisarPir(ahora);
  revisarGas(ahora);
  imprimirEstado(ahora);
}
