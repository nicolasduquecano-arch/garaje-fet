// Garaje con alcoholimetro - prueba del boton + sensor de gas
// Mantener el boton 3 s -> se mide el alcohol ->
//   con alcohol: suena el buzzer | sin alcohol: se enciende el LED verde
#include <Servo.h>

// ---- Pines ----
const int PIN_SERVO  = 12;
const int PIN_TRIG   = 7;
const int PIN_ECHO   = 6;
const int PIN_BUZZER = 5;   // via transistor NPN (HIGH = suena)
const int PIN_LED    = 4;   // LED verde
const int PIN_BOTON  = 2;   // INPUT_PULLUP, presionado = LOW
const int PIN_MQ2    = A0;

// ---- Ajustes (calibrar en la maqueta real) ----
// En aire limpio el MQ-2 dio ~240 en las pruebas anteriores; con el algodón
// con alcohol sube a 700-1023. 400 queda en medio: no es preciso, solo
// sirve para comprobar que con alcohol suena el buzzer.
const int UMBRAL_ALCOHOL          = 400 ;   // por encima = hay alcohol
const unsigned long T_PULSAR      = 3000;  // tiempo que hay que mantener el boton
const unsigned long T_MEDICION    = 3000;  // tiempo soplando (se promedia)
const unsigned long T_RESULTADO   = 5000;  // cuanto dura el aviso (LED o buzzer)
const unsigned long T_ANTIRREBOTE = 50;

enum Estado { ESPERA, PULSANDO, MIDIENDO, APROBADO, ALCOHOL };
Estado estado = ESPERA;

Servo puerta;
unsigned long tEstado = 0, tPrint = 0, tCambioBoton = 0;
bool botonEstable = false, botonLeido = false;
long sumaGas = 0;
int muestras = 0;

float leerDistancia() {
  digitalWrite(PIN_TRIG, LOW);  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long d = pulseIn(PIN_ECHO, HIGH, 30000UL);
  return d * 0.0343 / 2.0;
}

// Lee el boton con antirrebote; devuelve true mientras esta presionado
bool botonPresionado() {
  bool lectura = digitalRead(PIN_BOTON) == LOW;
  if (lectura != botonLeido) { botonLeido = lectura; tCambioBoton = millis(); }
  if (millis() - tCambioBoton > T_ANTIRREBOTE) botonEstable = botonLeido;
  return botonEstable;
}

// (recibe int para evitar un error del preprocesador de Arduino con el enum)
void cambiarEstado(int nuevo) {
  estado = (Estado)nuevo;
  tEstado = millis();
}

void setup() {
  Serial.begin(9600);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BOTON, INPUT_PULLUP);
  puerta.attach(PIN_SERVO);
  puerta.write(0);
  Serial.println("Listo. Mantenga el boton 3 segundos para iniciar la prueba.");
}

void loop() {
  unsigned long ahora = millis();
  bool presionado = botonPresionado();
  unsigned long t = ahora - tEstado;

  switch (estado) {
    case ESPERA:
      digitalWrite(PIN_LED, LOW);
      digitalWrite(PIN_BUZZER, LOW);
      if (presionado) { cambiarEstado(PULSANDO); Serial.println("Boton presionado... mantenga 3 s"); }
      break;

    case PULSANDO:
      if (!presionado) { cambiarEstado(ESPERA); Serial.println("Soltado antes de 3 s: cancelado"); }
      else if (t >= T_PULSAR) {
        sumaGas = 0; muestras = 0;
        cambiarEstado(MIDIENDO);
        Serial.println("Midiendo alcohol... sople cerca del sensor");
      }
      break;

    case MIDIENDO:
      sumaGas += analogRead(PIN_MQ2);
      muestras++;
      // El LED queda apagado mientras se mide: solo se enciende con el
      // resultado SIN ALCOHOL, para que no se confunda con "aprobado".
      digitalWrite(PIN_LED, LOW);
      if (t >= T_MEDICION) {
        int promedio = sumaGas / muestras;
        Serial.print("Promedio MQ-2: "); Serial.print(promedio);
        Serial.print(" (umbral "); Serial.print(UMBRAL_ALCOHOL); Serial.println(")");
        digitalWrite(PIN_LED, LOW);
        if (promedio > UMBRAL_ALCOHOL) { cambiarEstado(ALCOHOL);  Serial.println("RESULTADO: ALCOHOL DETECTADO -> buzzer"); }
        else                           { cambiarEstado(APROBADO); Serial.println("RESULTADO: SIN ALCOHOL -> LED verde"); }
      }
      break;

    case APROBADO:
      digitalWrite(PIN_LED, HIGH);
      if (t >= T_RESULTADO) cambiarEstado(ESPERA);
      break;

    case ALCOHOL:
      digitalWrite(PIN_BUZZER, (t / 300) % 2);   // alarma intermitente
      if (t >= T_RESULTADO) { digitalWrite(PIN_BUZZER, LOW); cambiarEstado(ESPERA); }
      break;
  }

  // Monitoreo cada segundo (solo en espera, para no llenar la pantalla)
  if (estado == ESPERA && ahora - tPrint >= 1000) {
    tPrint = ahora;
    Serial.print("Distancia: "); Serial.print(leerDistancia()); Serial.print(" cm | ");
    Serial.print("MQ-2 (A0): "); Serial.println(analogRead(PIN_MQ2));
  }
}
