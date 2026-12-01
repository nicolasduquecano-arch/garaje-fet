/*
 * PRUEBA 09 - Montaje final: sensores, LED, buzzer y servo (Arduino Uno)
 * ---------------------------------------------------------------
 * Qué prueba (con los MISMOS pines que usará el programa final):
 *   - Al encender: el LED parpadea 3 veces, el buzzer da 1 pitido y el
 *     servo va a 0° -> 90° -> 0° (autoprueba de los actuadores).
 *   - Luego mide la referencia del MQ-2 durante 10 s (LED encendido fijo,
 *     NO acercar alcohol).
 *   - Después, cada componente reacciona por su cuenta:
 *       * Ultrasonido -> LED: se enciende si algo está a menos de 20 cm.
 *       * Pulsador    -> pitido corto y el servo cambia entre 0° y 90°.
 *       * MQ-2        -> el buzzer pita intermitente si la lectura sube
 *                        150 puntos sobre la referencia (alcohol).
 *   - Cada segundo imprime una línea con todos los valores.
 *
 * Conexiones:
 *   - Servo SG90, señal ......... D12  (rojo 5V, café GND)
 *   - HC-SR04: TRIG D7, ECHO D6. Si la distancia SIEMPRE dice "sin eco"
 *     o 0, intercambiar los números de PIN_TRIG y PIN_ECHO.
 *   - Buzzer activo con transistor 2N2222 (base con 1 kΩ) ... D5
 *   - LED verde con 220 Ω ....... D4
 *   - Pulsador .................. D2 y el otro lado a GND (INPUT_PULLUP)
 *   - MQ-2 AOUT ................. A0
 *   Alimentación: módulo MB102 a 5 V; GND del Arduino unido a la protoboard.
 *
 * Monitor serie a 9600 baudios. Para repetir todo: botón RESET del Uno.
 */

#include <Servo.h>

// ---------------- Pines ----------------
const uint8_t PIN_BOTON  = 2;
const uint8_t PIN_LED    = 4;
const uint8_t PIN_BUZZER = 5;
const uint8_t PIN_ECHO   = 6;
const uint8_t PIN_TRIG   = 7;
const uint8_t PIN_SERVO  = 12;
const uint8_t PIN_MQ2    = A0;

// ---------------- Ajustes ----------------
const int ANGULO_A = 0;
const int ANGULO_B = 90;
const float UMBRAL_DISTANCIA_CM = 20.0;
const unsigned long TIMEOUT_ECO_US = 25000UL;
const unsigned long INTERVALO_ULTRASONIDO_MS = 60;
const unsigned long TIEMPO_REFERENCIA_MS = 10000;
const int MARGEN_GAS = 150;
const unsigned long ANTIRREBOTE_MS = 30;
const unsigned long INTERVALO_ESTADO_MS = 1000;

// ---------------- Estado ----------------
Servo servo;
int anguloServo = ANGULO_A;

float distancia = 0;           // 0 = sin eco
unsigned long tUltrasonido = 0;

int referenciaGas = 0;
int gas = 0;
bool alcohol = false;

bool botonLectura = HIGH, botonEstable = HIGH;
unsigned long tCambioBoton = 0;
unsigned long pulsaciones = 0;

unsigned long tFinPitido = 0;
unsigned long tEstado = 0;

float medirDistanciaCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long d = pulseIn(PIN_ECHO, HIGH, TIMEOUT_ECO_US);
  return d == 0 ? 0 : d * 0.0343 / 2.0;
}

void pitar(unsigned long ms) { tFinPitido = millis() + ms; }

// Autoprueba al encender (aquí sí se usa delay: es solo la prueba inicial).
void autoprueba() {
  Serial.println(F("Autoprueba: LED 3 parpadeos, 1 pitido, servo 0 -> 90 -> 0"));
  for (int i = 0; i < 3; i++) {
    digitalWrite(PIN_LED, HIGH); delay(250);
    digitalWrite(PIN_LED, LOW);  delay(250);
  }
  digitalWrite(PIN_BUZZER, HIGH); delay(200);
  digitalWrite(PIN_BUZZER, LOW);
  servo.write(ANGULO_B); delay(1000);
  servo.write(ANGULO_A); delay(1000);
  anguloServo = ANGULO_A;
}

void medirReferenciaGas() {
  Serial.println(F("Midiendo referencia del MQ-2 (10 s): NO acercar alcohol. LED encendido."));
  digitalWrite(PIN_LED, HIGH);
  long suma = 0;
  int n = 0;
  unsigned long inicio = millis();
  while (millis() - inicio < TIEMPO_REFERENCIA_MS) {
    suma += analogRead(PIN_MQ2);
    n++;
    delay(100);
  }
  referenciaGas = suma / n;
  digitalWrite(PIN_LED, LOW);
  Serial.print(F("Referencia MQ-2: "));
  Serial.print(referenciaGas);
  Serial.print(F("  (alarma desde "));
  Serial.print(referenciaGas + MARGEN_GAS);
  Serial.println(F(")"));
  if (referenciaGas < 20) Serial.println(F("AVISO: referencia casi 0 -> revisar AOUT en A0, VCC y GND del MQ-2."));
  if (referenciaGas > 900) Serial.println(F("AVISO: referencia muy alta -> esperar aire limpio y RESET."));
}

void setup() {
  digitalWrite(PIN_LED, LOW);
  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_TRIG, LOW);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_BOTON, INPUT_PULLUP);
  servo.write(ANGULO_A);
  servo.attach(PIN_SERVO);

  Serial.begin(9600);
  Serial.println(F("Prueba 09 - Montaje final (servo D12, TRIG D7, ECHO D6, buzzer D5, LED D4, pulsador D2, MQ-2 A0)"));
  autoprueba();
  medirReferenciaGas();
  Serial.println(F("Listo: mano frente al ultrasonido -> LED; pulsador -> pitido + servo; alcohol -> alarma."));
}

void loop() {
  unsigned long ahora = millis();

  // Ultrasonido -> LED
  if (ahora - tUltrasonido >= INTERVALO_ULTRASONIDO_MS) {
    tUltrasonido = ahora;
    distancia = medirDistanciaCm();
    digitalWrite(PIN_LED, (distancia > 0 && distancia < UMBRAL_DISTANCIA_CM) ? HIGH : LOW);
  }

  // Pulsador -> pitido + servo
  bool lectura = digitalRead(PIN_BOTON);
  if (lectura != botonLectura) { botonLectura = lectura; tCambioBoton = ahora; }
  if (ahora - tCambioBoton >= ANTIRREBOTE_MS && lectura != botonEstable) {
    botonEstable = lectura;
    if (botonEstable == LOW) {
      pulsaciones++;
      anguloServo = (anguloServo == ANGULO_A) ? ANGULO_B : ANGULO_A;
      servo.write(anguloServo);
      pitar(100);
      Serial.print(F(">> PULSADOR presionado (#"));
      Serial.print(pulsaciones);
      Serial.print(F(") -> servo a "));
      Serial.print(anguloServo);
      Serial.println(F(" grados"));
    }
  }

  // MQ-2 -> alarma intermitente
  gas = analogRead(PIN_MQ2);
  bool nuevoAlcohol = alcohol ? (gas >= referenciaGas + MARGEN_GAS - 50) : (gas >= referenciaGas + MARGEN_GAS);
  if (nuevoAlcohol != alcohol) {
    alcohol = nuevoAlcohol;
    Serial.print(alcohol ? F(">> ALCOHOL detectado, MQ-2=") : F(">> MQ-2 volvió a normal, MQ-2="));
    Serial.println(gas);
  }

  bool buzzer = (long)(tFinPitido - ahora) > 0 || (alcohol && (ahora % 400) < 200);
  digitalWrite(PIN_BUZZER, buzzer ? HIGH : LOW);

  // Línea de estado
  if (ahora - tEstado >= INTERVALO_ESTADO_MS) {
    tEstado = ahora;
    Serial.print(ahora / 1000.0, 1);
    Serial.print(F(" s  distancia="));
    if (distancia == 0) Serial.print(F("sin eco"));
    else { Serial.print(distancia, 1); Serial.print(F(" cm")); }
    Serial.print(F("  MQ-2="));
    Serial.print(gas);
    Serial.print(F(" (ref "));
    Serial.print(referenciaGas);
    Serial.print(F(")  pulsador="));
    Serial.print(botonEstable == LOW ? F("PRESIONADO") : F("suelto"));
    Serial.print(F("  servo="));
    Serial.println(anguloServo);
  }
}
