/*
 * PRUEBA 02 - Sensor de ultrasonido HC-SR04 en Arduino Uno
 * ---------------------------------------------------------------
 * Qué prueba:
 *   - Que el HC-SR04 mide distancia correctamente a 5 V.
 *   - Detección de presencia: el LED "L" (pin 13) se enciende cuando algo
 *     pasa a menos de UMBRAL_CM del sensor.
 *
 * Conexiones (HC-SR04 -> Arduino Uno), cableado de prueba actual:
 *   - VCC  -> 5V
 *   - Trig -> pin digital 7
 *   - Echo -> pin digital 8
 *   - GND  -> GND
 *   (Todavía no es la conexión definitiva de la maqueta.)
 *   - LED externo (opcional, más visible): pin 13 -> resistencia 220 ohm
 *     -> pata larga del LED; pata corta -> GND. Se enciende junto con el LED L.
 *
 * Resultado esperado (Monitor serie a 9600 baudios):
 *   - Cada 200 ms una línea "Distancia: XX.X cm".
 *   - Al acercar la mano al sensor el valor baja; al alejarla, sube.
 *   - Con la mano a menos de 20 cm el LED L se enciende y la línea termina
 *     en "<- DETECTADO"; al retirarla se apaga.
 *   - Rango útil aprox. 2 cm a 400 cm. Si no hay eco (nada al frente,
 *     o el sensor está mal conectado) imprime "Sin eco (fuera de rango)".
 *
 * Nota para el proyecto final: el Echo del HC-SR04 entrega 5 V. En la
 * NodeMCU (3,3 V) hay que bajarlo con un divisor de voltaje antes de
 * conectarlo a un pin.
 */

const uint8_t PIN_TRIG = 7;
const uint8_t PIN_ECHO = 8;
const uint8_t PIN_LED = LED_BUILTIN;  // pin 13, LED "L"
const float UMBRAL_CM = 20.0;         // distancia de detección

// 30 ms de espera máxima ~ 5 m de ida y vuelta
const unsigned long TIMEOUT_ECO_US = 30000UL;

void setup() {
  Serial.begin(9600);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  digitalWrite(PIN_TRIG, LOW);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  Serial.println(F("Prueba 02 - HC-SR04 (Trig 7, Echo 8)"));
}

void loop() {
  // Pulso de disparo de 10 us
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  unsigned long duracion = pulseIn(PIN_ECHO, HIGH, TIMEOUT_ECO_US);

  if (duracion == 0) {
    digitalWrite(PIN_LED, LOW);
    Serial.println(F("Sin eco (fuera de rango)"));
  } else {
    // Velocidad del sonido ~0,0343 cm/us; se divide entre 2 por ida y vuelta
    float distanciaCm = duracion * 0.0343 / 2.0;
    bool detectado = distanciaCm < UMBRAL_CM;
    digitalWrite(PIN_LED, detectado ? HIGH : LOW);
    Serial.print(F("Distancia: "));
    Serial.print(distanciaCm, 1);
    Serial.println(detectado ? F(" cm  <- DETECTADO") : F(" cm"));
  }

  delay(200);
}
