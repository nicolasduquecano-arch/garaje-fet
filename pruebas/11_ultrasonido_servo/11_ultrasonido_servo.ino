/*
 * PRUEBA 11 - Ultrasonido mueve el servo (Arduino Uno)
 * ---------------------------------------------------------------
 * Qué prueba:
 *   - Cuando el HC-SR04 detecta un objeto a 5 cm o menos, el servo se
 *     mueve a 90° (puerta abierta).
 *   - Cuando el objeto se aleja a más de 8 cm, el servo vuelve a 0°
 *     (puerta cerrada). Entre 5 y 8 cm no cambia (así no tiembla en el borde).
 *   - Usa la mediana de 3 lecturas para ignorar lecturas sueltas erróneas.
 *
 * Conexiones:
 *   - HC-SR04: TRIG -> D7, ECHO -> D6. Si siempre dice "sin eco",
 *     intercambiar los números de PIN_TRIG y PIN_ECHO.
 *   - Servo SG90, señal -> D12 (rojo 5V, café GND).
 *
 * Monitor serie a 9600 baudios: imprime la distancia 4 veces por segundo
 * y avisa cada vez que el servo se mueve.
 */

#include <Servo.h>

const uint8_t PIN_TRIG  = 7;
const uint8_t PIN_ECHO  = 6;
const uint8_t PIN_SERVO = 12;

const float DIST_ACTIVAR_CM   = 5.0;   // a esta distancia o menos: mover el servo
const float DIST_LIBERAR_CM   = 8.0;   // a más de esto: volver a la posición inicial
const int ANGULO_REPOSO       = 0;
const int ANGULO_ACTIVO       = 90;
const unsigned long INTERVALO_MS   = 60;     // entre disparos del sensor
const unsigned long IMPRIMIR_MS    = 250;
const unsigned long TIMEOUT_ECO_US = 25000UL;

Servo servo;
bool activo = false;
float lecturas[3] = {0, 0, 0};
uint8_t indice = 0;
float distancia = 0;
unsigned long tMedicion = 0, tImpresion = 0;

float medirCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long d = pulseIn(PIN_ECHO, HIGH, TIMEOUT_ECO_US);
  return d == 0 ? 0 : d * 0.0343 / 2.0;   // 0 = sin eco
}

// Mediana de 3: el valor del medio
float mediana3(float a, float b, float c) {
  if ((a <= b && b <= c) || (c <= b && b <= a)) return b;
  if ((b <= a && a <= c) || (c <= a && a <= b)) return a;
  return c;
}

void setup() {
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  digitalWrite(PIN_TRIG, LOW);
  servo.write(ANGULO_REPOSO);
  servo.attach(PIN_SERVO);
  Serial.begin(9600);
  Serial.println(F("Prueba 11 - Acerca un objeto a 5 cm del ultrasonido para mover el servo."));
}

void loop() {
  unsigned long ahora = millis();

  if (ahora - tMedicion >= INTERVALO_MS) {
    tMedicion = ahora;
    lecturas[indice] = medirCm();
    indice = (indice + 1) % 3;
    distancia = mediana3(lecturas[0], lecturas[1], lecturas[2]);

    if (!activo && distancia > 0 && distancia <= DIST_ACTIVAR_CM) {
      activo = true;
      servo.write(ANGULO_ACTIVO);
      Serial.print(F(">> OBJETO a "));
      Serial.print(distancia, 1);
      Serial.print(F(" cm -> servo a "));
      Serial.print(ANGULO_ACTIVO);
      Serial.println(F(" grados"));
    } else if (activo && (distancia == 0 || distancia > DIST_LIBERAR_CM)) {
      activo = false;
      servo.write(ANGULO_REPOSO);
      Serial.print(F(">> Objeto retirado -> servo a "));
      Serial.print(ANGULO_REPOSO);
      Serial.println(F(" grados"));
    }
  }

  if (ahora - tImpresion >= IMPRIMIR_MS) {
    tImpresion = ahora;
    Serial.print(F("distancia="));
    if (distancia == 0) Serial.print(F("sin eco"));
    else { Serial.print(distancia, 1); Serial.print(F(" cm")); }
    Serial.print(F("  servo="));
    Serial.println(activo ? ANGULO_ACTIVO : ANGULO_REPOSO);
  }
}
