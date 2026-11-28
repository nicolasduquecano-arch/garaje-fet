/*
 * DIAGNÓSTICO - Arduino Uno (no es el proyecto final)
 * ---------------------------------------------------------------
 * Programa con menú por el Monitor serie (9600 baudios) para comprobar,
 * uno por uno, que cada sensor y actuador cableado en la protoboard
 * funciona. Cada prueba dice qué observar físicamente y al terminar
 * pregunta "¿Funcionó? (s/n)"; la opción R muestra el resumen.
 *
 * Conexiones (todas ya cableadas en la protoboard):
 *   - Pin 2  : PIR Parallax 555-28027 (OUT; HIGH = movimiento).
 *              Necesita ~40 s de calentamiento al encender.
 *   - Pin 3  : buzzer activo a través de un transistor (HIGH = suena).
 *   - Pin 4  : LED amarillo  - Pin 5: LED verde  - Pin 6: LED rojo.
 *   - Pin 7  : Trig del HC-SR04 - Pin 8: Echo del HC-SR04.
 *   - Pin 9  : señal del servo SG90.
 *   - A0     : AOUT del sensor de gas MQ-2.
 *   - Pines 0 y 1 libres (los usa el Monitor serie).
 *
 * Uso:
 *   - Escribe el número de la opción y presiona Enter.
 *   - Escribe 0 en cualquier momento para detener la prueba en curso:
 *     todo se apaga y el servo vuelve a 90°.
 *   - Funciona con cualquier ajuste de fin de línea del Monitor serie.
 */

#include <Servo.h>

// ---------------- Pines ----------------
const uint8_t PIN_PIR = 2;
const uint8_t PIN_BUZZER = 3;
const uint8_t PIN_LED_AMARILLO = 4;
const uint8_t PIN_LED_VERDE = 5;
const uint8_t PIN_LED_ROJO = 6;
const uint8_t PIN_TRIG = 7;
const uint8_t PIN_ECHO = 8;
const uint8_t PIN_SERVO = 9;
const uint8_t PIN_MQ2 = A0;

// ---------------- Tiempos y valores ----------------
const unsigned long DURACION_ULTRASONIDO_MS = 15000;
const unsigned long DURACION_MQ2_MS = 30000;
const unsigned long DURACION_PIR_MS = 30000;
const unsigned long DURACION_CORTA_MS = 10000;     // versión corta (opción 7)
const unsigned long INTERVALO_ULTRASONIDO_MS = 300;
const unsigned long INTERVALO_MQ2_MS = 500;
const unsigned long TIMEOUT_ECO_US = 30000UL;      // ~5 m ida y vuelta
const unsigned long LED_SOLO_MS = 1000;
const unsigned long LEDS_JUNTOS_MS = 2000;
const unsigned long PITIDO_CORTO_MS = 150;
const unsigned long PITIDO_LARGO_MS = 1000;
const unsigned long PAUSA_PITIDO_MS = 200;
const unsigned long PAUSA_SERVO_MS = 1500;
const int ANGULO_REPOSO = 90;

// ---------------- Resultados ----------------
enum Componente { C_LEDS, C_BUZZER, C_SERVO, C_ULTRASONIDO, C_MQ2, C_PIR, NUM_COMPONENTES };
const char* const NOMBRES[NUM_COMPONENTES] = {"LEDs", "Buzzer", "Servo", "Ultrasonido", "MQ-2", "PIR"};
char resultados[NUM_COMPONENTES];   // 's', 'n' o '-' (sin probar)

Servo servo;
bool cancelado = false;             // se pone en true al recibir "0" durante una prueba

// ================================================================
// Utilidades
// ================================================================

// Apaga LEDs y buzzer y deja el servo en reposo (90°).
void apagarTodo() {
  digitalWrite(PIN_LED_AMARILLO, LOW);
  digitalWrite(PIN_LED_VERDE, LOW);
  digitalWrite(PIN_LED_ROJO, LOW);
  digitalWrite(PIN_BUZZER, LOW);
  servo.write(ANGULO_REPOSO);
}

// Revisa la entrada durante una prueba: un "0" la cancela; lo demás se ignora.
void revisarCancelacion() {
  while (Serial.available() > 0) {
    if (Serial.read() == '0') cancelado = true;
  }
}

// Espera sin delay(), atendiendo la cancelación. Devuelve false si se canceló.
bool esperar(unsigned long ms) {
  unsigned long inicio = millis();
  while (millis() - inicio < ms) {
    revisarCancelacion();
    if (cancelado) return false;
  }
  return true;
}

// Espera hasta recibir un carácter útil (ignora saltos de línea y espacios).
char leerCaracter() {
  while (true) {
    if (Serial.available() > 0) {
      char c = Serial.read();
      if (c != '\n' && c != '\r' && c != ' ') return c;
    }
  }
}

// Pregunta si la prueba funcionó y guarda la respuesta. "0" deja sin responder
// y cancela (sirve para detener la prueba completa).
void preguntarResultado(Componente comp) {
  Serial.print(F("¿Funcionó? (s/n): "));
  while (true) {
    char c = leerCaracter();
    if (c == 's' || c == 'S') {
      resultados[comp] = 's';
      Serial.println(F("s - anotado"));
      return;
    }
    if (c == 'n' || c == 'N') {
      resultados[comp] = 'n';
      Serial.println(F("n - anotado. Revisa el cableado de este componente."));
      return;
    }
    if (c == '0') {
      cancelado = true;
      Serial.println(F("(sin respuesta)"));
      return;
    }
    Serial.print(F("\nResponde s o n: "));
  }
}

void imprimirSegundos(unsigned long ms) {
  Serial.print(ms / 1000.0, 1);
  Serial.print(F(" s  "));
}

// ================================================================
// Prueba 1 - LEDs: uno por uno 1 s, luego los tres juntos 2 s
// ================================================================
bool pruebaLeds() {
  Serial.println(F("\n=== 1 - LEDs ==="));
  Serial.println(F("Mira los LEDs: amarillo, verde y rojo se encienden uno por uno (1 s cada uno),"));
  Serial.println(F("y luego los tres juntos 2 s."));

  const uint8_t pines[] = {PIN_LED_AMARILLO, PIN_LED_VERDE, PIN_LED_ROJO};
  const char* const colores[] = {"amarillo (pin 4)", "verde (pin 5)", "rojo (pin 6)"};

  for (uint8_t i = 0; i < 3; i++) {
    Serial.print(F("  LED "));
    Serial.println(colores[i]);
    digitalWrite(pines[i], HIGH);
    bool ok = esperar(LED_SOLO_MS);
    digitalWrite(pines[i], LOW);
    if (!ok) return false;
  }

  Serial.println(F("  Los tres juntos"));
  for (uint8_t i = 0; i < 3; i++) digitalWrite(pines[i], HIGH);
  bool ok = esperar(LEDS_JUNTOS_MS);
  for (uint8_t i = 0; i < 3; i++) digitalWrite(pines[i], LOW);
  return ok;
}

// ================================================================
// Prueba 2 - Buzzer: 3 pitidos cortos y 1 largo
// ================================================================
bool pitido(unsigned long encendidoMs, unsigned long pausaMs) {
  digitalWrite(PIN_BUZZER, HIGH);
  bool ok = esperar(encendidoMs);
  digitalWrite(PIN_BUZZER, LOW);
  return ok && esperar(pausaMs);
}

bool pruebaBuzzer() {
  Serial.println(F("\n=== 2 - Buzzer ==="));
  Serial.println(F("Escucha el buzzer: 3 pitidos cortos y 1 largo."));
  for (uint8_t i = 0; i < 3; i++) {
    if (!pitido(PITIDO_CORTO_MS, PAUSA_PITIDO_MS)) return false;
  }
  if (!esperar(PAUSA_PITIDO_MS)) return false;
  return pitido(PITIDO_LARGO_MS, 0);
}

// ================================================================
// Prueba 3 - Servo: 0°, 90° y 180° con pausas de 1,5 s, vuelve a 90°
// ================================================================
bool pruebaServo() {
  Serial.println(F("\n=== 3 - Servo ==="));
  Serial.println(F("Mira el brazo del servo: va a 0°, 90° y 180° (1,5 s en cada uno) y vuelve a 90°."));
  const int angulos[] = {0, 90, 180};
  for (uint8_t i = 0; i < 3; i++) {
    Serial.print(F("  Servo -> "));
    Serial.print(angulos[i]);
    Serial.println(F("°"));
    servo.write(angulos[i]);
    if (!esperar(PAUSA_SERVO_MS)) return false;
  }
  servo.write(ANGULO_REPOSO);
  Serial.println(F("  Servo -> 90° (reposo)"));
  return true;
}

// ================================================================
// Prueba 4 - Ultrasonido: distancia cada 300 ms, con mínimo/máximo/promedio
// ================================================================

// Dispara el HC-SR04 y devuelve la distancia en cm, o -1 si no hubo eco.
float medirDistanciaCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long duracion = pulseIn(PIN_ECHO, HIGH, TIMEOUT_ECO_US);
  if (duracion == 0) return -1.0;
  return duracion * 0.0343 / 2.0;   // velocidad del sonido, ida y vuelta
}

bool pruebaUltrasonido(unsigned long duracionMs) {
  Serial.println(F("\n=== 4 - Ultrasonido HC-SR04 ==="));
  Serial.print(F("Durante "));
  Serial.print(duracionMs / 1000);
  Serial.println(F(" s: acerca y aleja la mano frente al sensor; la distancia debe cambiar."));

  float minimo = 0, maximo = 0, suma = 0;
  unsigned int validas = 0, sinLectura = 0;
  unsigned long inicio = millis();
  unsigned long ultima = inicio - INTERVALO_ULTRASONIDO_MS;   // medir de inmediato

  while (millis() - inicio < duracionMs) {
    revisarCancelacion();
    if (cancelado) return false;

    if (millis() - ultima >= INTERVALO_ULTRASONIDO_MS) {
      ultima = millis();
      float d = medirDistanciaCm();
      imprimirSegundos(ultima - inicio);
      if (d < 0) {
        sinLectura++;
        Serial.println(F("sin lectura"));
      } else {
        if (validas == 0 || d < minimo) minimo = d;
        if (validas == 0 || d > maximo) maximo = d;
        suma += d;
        validas++;
        Serial.print(d, 1);
        Serial.println(F(" cm"));
      }
    }
  }

  Serial.println(F("--- Resultado ultrasonido ---"));
  if (validas > 0) {
    Serial.print(F("  Mínimo: "));   Serial.print(minimo, 1);           Serial.println(F(" cm"));
    Serial.print(F("  Máximo: "));   Serial.print(maximo, 1);           Serial.println(F(" cm"));
    Serial.print(F("  Promedio: ")); Serial.print(suma / validas, 1);   Serial.println(F(" cm"));
  } else {
    Serial.println(F("  No hubo ninguna lectura válida (revisa Trig/Echo o que haya algo al frente)."));
  }
  Serial.print(F("  Lecturas válidas: "));
  Serial.print(validas);
  Serial.print(F("  /  sin lectura: "));
  Serial.println(sinLectura);
  return true;
}

// ================================================================
// Prueba 5 - MQ-2: valor de A0 cada 500 ms, con el máximo registrado
// ================================================================
bool pruebaMq2(unsigned long duracionMs) {
  Serial.println(F("\n=== 5 - Sensor de gas MQ-2 ==="));
  Serial.println(F("AVISO: el MQ-2 debe llevar al menos 5 minutos encendido para que la lectura sea confiable."));
  Serial.print(F("Durante "));
  Serial.print(duracionMs / 1000);
  Serial.println(F(" s: en aire normal el valor debe ser estable; con alcohol cerca (sin tocar el sensor) debe subir."));

  int maximo = -1;
  unsigned long inicio = millis();
  unsigned long ultima = inicio - INTERVALO_MQ2_MS;

  while (millis() - inicio < duracionMs) {
    revisarCancelacion();
    if (cancelado) return false;

    if (millis() - ultima >= INTERVALO_MQ2_MS) {
      ultima = millis();
      int valor = analogRead(PIN_MQ2);
      if (valor > maximo) maximo = valor;
      imprimirSegundos(ultima - inicio);
      Serial.print(F("MQ-2: valor="));
      Serial.print(valor);
      Serial.print(F("  máximo="));
      Serial.println(maximo);
    }
  }

  Serial.print(F("--- Máximo registrado MQ-2: "));
  Serial.println(maximo);
  if (maximo >= 1020) {
    Serial.println(F("  (1023 = saturado: alcohol muy cerca, o AOUT tocando 5V)"));
  }
  return true;
}

// ================================================================
// Prueba 6 - PIR: imprime los cambios de estado; LED amarillo = detecta
// ================================================================
bool pruebaPir(unsigned long duracionMs) {
  Serial.println(F("\n=== 6 - Sensor de movimiento PIR ==="));
  Serial.println(F("AVISO: si la placa acaba de encenderse, espera unos 40 s de calentamiento del PIR."));
  Serial.print(F("Durante "));
  Serial.print(duracionMs / 1000);
  Serial.println(F(" s: muévete frente al sensor y luego quédate quieto."));
  Serial.println(F("Mira el LED amarillo: debe encenderse mientras el PIR detecta movimiento."));

  unsigned long inicio = millis();
  int anterior = digitalRead(PIN_PIR);
  digitalWrite(PIN_LED_AMARILLO, anterior);
  imprimirSegundos(0);
  Serial.println(anterior == HIGH ? F("MOVIMIENTO (estado inicial)") : F("quieto (estado inicial)"));

  while (millis() - inicio < duracionMs) {
    revisarCancelacion();
    if (cancelado) return false;

    int estado = digitalRead(PIN_PIR);
    if (estado != anterior) {
      anterior = estado;
      digitalWrite(PIN_LED_AMARILLO, estado);
      imprimirSegundos(millis() - inicio);
      Serial.println(estado == HIGH ? F("MOVIMIENTO") : F("quieto"));
    }
  }

  digitalWrite(PIN_LED_AMARILLO, LOW);
  return true;
}

// ================================================================
// Ejecución de pruebas, menú y resumen
// ================================================================

// Ejecuta una prueba (1 a 6); "corta" usa 10 s en las de sensores.
// Devuelve false si se canceló con "0".
bool ejecutarPrueba(char opcion, bool corta) {
  Componente comp;
  bool completada;

  switch (opcion) {
    case '1': comp = C_LEDS;        completada = pruebaLeds(); break;
    case '2': comp = C_BUZZER;      completada = pruebaBuzzer(); break;
    case '3': comp = C_SERVO;       completada = pruebaServo(); break;
    case '4': comp = C_ULTRASONIDO; completada = pruebaUltrasonido(corta ? DURACION_CORTA_MS : DURACION_ULTRASONIDO_MS); break;
    case '5': comp = C_MQ2;         completada = pruebaMq2(corta ? DURACION_CORTA_MS : DURACION_MQ2_MS); break;
    case '6': comp = C_PIR;         completada = pruebaPir(corta ? DURACION_CORTA_MS : DURACION_PIR_MS); break;
    default: return false;
  }

  apagarTodo();
  if (!completada) {
    Serial.println(F("\nPrueba detenida (0). Todo apagado y servo en 90°."));
    return false;
  }
  preguntarResultado(comp);
  return !cancelado;
}

// Prueba 7: 1, 2 y 3 completas; 4, 5 y 6 en versión corta (10 s).
void pruebaCompleta() {
  Serial.println(F("\n##### 7 - Prueba completa #####"));
  Serial.println(F("Se ejecutan 1, 2 y 3, y luego 4, 5 y 6 en versión corta (10 s). Escribe 0 para detenerla."));
  const char opciones[] = {'1', '2', '3', '4', '5', '6'};
  for (uint8_t i = 0; i < 6; i++) {
    if (!ejecutarPrueba(opciones[i], true)) {
      Serial.println(F("Prueba completa detenida."));
      return;
    }
  }
  Serial.println(F("\n##### Prueba completa terminada #####"));
  mostrarResumen();
}

void mostrarResumen() {
  Serial.println(F("\n=== Resumen ==="));
  for (uint8_t i = 0; i < NUM_COMPONENTES; i++) {
    Serial.print(F("  "));
    Serial.print(NOMBRES[i]);
    for (uint8_t j = strlen(NOMBRES[i]); j < 14; j++) Serial.print(' ');
    if (resultados[i] == 's')      Serial.println(F("s  (funcionó)"));
    else if (resultados[i] == 'n') Serial.println(F("n  (NO funcionó)"));
    else                           Serial.println(F("-  (sin probar)"));
  }
}

void mostrarMenu() {
  Serial.println(F("\n========== DIAGNÓSTICO - garaje-fet =========="));
  Serial.println(F("  1 - LEDs (amarillo, verde, rojo)"));
  Serial.println(F("  2 - Buzzer"));
  Serial.println(F("  3 - Servo"));
  Serial.println(F("  4 - Ultrasonido (15 s)"));
  Serial.println(F("  5 - MQ-2 (30 s)"));
  Serial.println(F("  6 - PIR (30 s)"));
  Serial.println(F("  7 - Prueba completa"));
  Serial.println(F("  R - Resumen de resultados"));
  Serial.println(F("  0 - Apagar todo / detener prueba"));
  Serial.print(F("Elige una opción: "));
}

void setup() {
  // Salidas en LOW antes de activarlas, para que nada se encienda al arrancar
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
  pinMode(PIN_PIR, INPUT);

  servo.write(ANGULO_REPOSO);   // fija 90° antes de empezar a enviar pulsos
  servo.attach(PIN_SERVO);

  for (uint8_t i = 0; i < NUM_COMPONENTES; i++) resultados[i] = '-';

  Serial.begin(9600);
  mostrarMenu();
}

void loop() {
  if (Serial.available() == 0) return;
  char c = Serial.read();
  if (c == '\n' || c == '\r' || c == ' ') return;

  Serial.println(c);
  cancelado = false;

  switch (c) {
    case '1': case '2': case '3': case '4': case '5': case '6':
      ejecutarPrueba(c, false);
      break;
    case '7':
      pruebaCompleta();
      break;
    case '0':
      apagarTodo();
      Serial.println(F("Todo apagado y servo en 90°."));
      break;
    case 'r': case 'R':
      mostrarResumen();
      break;
    default:
      Serial.println(F("Opción no válida."));
      break;
  }
  mostrarMenu();
}
