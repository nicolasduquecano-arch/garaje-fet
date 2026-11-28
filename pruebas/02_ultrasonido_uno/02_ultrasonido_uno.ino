/*
 * PRUEBA 02 - Sensor de ultrasonido HC-SR04 en Arduino Uno
 * ---------------------------------------------------------------
 * Qué prueba:
 *   - Que el HC-SR04 mide distancia correctamente a 5 V.
 *
 * Conexiones (HC-SR04 -> Arduino Uno):
 *   - VCC  -> 5V
 *   - Trig -> pin digital 9
 *   - Echo -> pin digital 10
 *   - GND  -> GND
 *
 * Resultado esperado (Monitor serie a 9600 baudios):
 *   - Cada 200 ms una línea "Distancia: XX.X cm".
 *   - Al acercar la mano al sensor el valor baja; al alejarla, sube.
 *   - Rango útil aprox. 2 cm a 400 cm. Si no hay eco (nada al frente,
 *     o el sensor está mal conectado) imprime "Sin eco (fuera de rango)".
 *
 * Nota para el proyecto final: el Echo del HC-SR04 entrega 5 V. En la
 * NodeMCU (3,3 V) hay que bajarlo con un divisor de voltaje antes de
 * conectarlo a un pin.
 */

const uint8_t PIN_TRIG = 9;
const uint8_t PIN_ECHO = 10;

// 30 ms de espera máxima ~ 5 m de ida y vuelta
const unsigned long TIMEOUT_ECO_US = 30000UL;

void setup() {
  Serial.begin(9600);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  digitalWrite(PIN_TRIG, LOW);
  Serial.println(F("Prueba 02 - HC-SR04 (Trig 9, Echo 10)"));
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
    Serial.println(F("Sin eco (fuera de rango)"));
  } else {
    // Velocidad del sonido ~0,0343 cm/us; se divide entre 2 por ida y vuelta
    float distanciaCm = duracion * 0.0343 / 2.0;
    Serial.print(F("Distancia: "));
    Serial.print(distanciaCm, 1);
    Serial.println(F(" cm"));
  }

  delay(200);
}
