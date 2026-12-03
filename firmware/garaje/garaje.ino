/*
 * GARAJE FET - Maqueta de garaje con alcoholímetro (Arduino Uno)
 * =====================================================================
 * El carro está estacionado ADENTRO y solo puede SALIR si el conductor
 * pasa la prueba de alcohol. El Arduino toma TODAS las decisiones de
 * seguridad; el PC (servidor Python) solo muestra el estado en el celular
 * y le pasa al Arduino las órdenes del dueño.
 * Si el PC se desconecta, el Arduino sigue funcionando solo, en el último
 * modo elegido. La puerta NUNCA se abre por una falla de comunicación:
 * solo se abre con una orden explícita (ABRIR_ENTRADA, PERMITIR) o al
 * terminar la cuenta regresiva del modo AUTOMATICO tras una prueba negativa.
 *
 * Compila en el Arduino IDE / arduino-cli y en Tinkercad: solo usa Servo.h.
 * El JSON se arma a mano con Serial.print (sin ArduinoJson).
 * No hay delay() en la lógica: todo es una máquina de estados con millis().
 *
 * Conexiones (cambiarlas en el bloque PINES si el montaje es distinto):
 *   - Servo SG90 (puerta), señal ........ D12
 *   - HC-SR04: TRIG -> D8, ECHO -> D7. Va AFUERA, junto a la puerta,
 *     apuntando hacia donde llega el carro. Si siempre marca 0,
 *     intercambiar TRIG y ECHO abajo.
 *   - Buzzer activo con transistor 2N2222 (base con 1 kΩ) ... D5 (HIGH = suena)
 *   - LED verde con resistencia de 220 Ω ... D4
 *   - Pulsador ... D2, el otro lado a GND (INPUT_PULLUP: presionado = LOW).
 *     El pulsador físico no funciona por ahora: se simula con los comandos
 *     SIM BOTON LARGO / SIM BOTON CORTO (sin necesidad de SIM ON). La lectura
 *     de D2 sigue activa; el campo "boton" del JSON muestra lo que lee (1 = presionado).
 *   - MQ-2, salida analógica AOUT ... A0
 *   - El servo se alimenta con una fuente APARTE de 5 V cuya GND se une a la
 *     GND del Arduino (tierra común). No afecta al código.
 *
 * Uso del pulsador (con el carro estacionado):
 *   - MANTENERLO 3 s ............ inicia la prueba de alcohol (1 pitido).
 *   - PRESIONARLO 3 VECES SEGUIDAS (en menos de 2 s) ... emergencia.
 *   Resultado de la prueba: sin alcohol -> LED verde encendido fijo;
 *   con alcohol -> 3 pitidos y la salida queda bloqueada (DENEGADO).
 *
 * Comunicación: USB serial a 9600 baudios, líneas terminadas en \n.
 *   Arduino -> PC: una línea JSON con el estado cada 500 ms y en cada
 *   cambio de estado. El campo "evento" aparece UNA sola vez cuando pasa
 *   algo importante.
 *   PC -> Arduino: ABRIR_ENTRADA, PERMITIR, BLOQUEAR, MODO AUTOMATICO,
 *   MODO SUPERVISADO, MODO BLOQUEO, REINICIAR, ESTADO.
 *   Simulación (Monitor serie o Tinkercad): SIM ON, SIM OFF, SIM ALC <n>,
 *   SIM DIST <cm>, SIM BOTON LARGO (= mantener 3 s), SIM BOTON CORTO
 *   (= una presión corta; tres seguidas = emergencia), SIM BOTON TRIPLE.
 *   A cada comando el Arduino responde "OK <comando>" o "ERR <comando>".
 */

#include <Servo.h>

// =====================================================================
// PINES
// =====================================================================
const uint8_t PIN_BOTON  = 2;
const uint8_t PIN_LED    = 4;
const uint8_t PIN_BUZZER = 5;
const uint8_t PIN_ECHO   = 7;    // si el sensor siempre marca 0, intercambiar
const uint8_t PIN_TRIG   = 8;    // estos dos números
const uint8_t PIN_SERVO  = 12;
const uint8_t PIN_MQ2    = A0;

// =====================================================================
// CONSTANTES CALIBRABLES (ver "Cómo calibrar" en el README)
// =====================================================================
// --- Servo (puerta) ---
const int ANGULO_CERRADO = 0;      // grados con la puerta cerrada
const int ANGULO_ABIERTO = 90;     // grados con la puerta abierta

// --- Ultrasonido (sensor AFUERA, frente a la puerta) ---
// Con el garaje VACIO, un objeto a esta distancia o menos frente a la
// puerta es un carro que llega: la puerta se abre para que entre.
const float DIST_CARRO_CM = 15.0;
// El objeto debe mantenerse este tiempo (evita falsas detecciones).
const unsigned long T_DETECTAR_CARRO = 1000UL;    // ms

// --- MQ-2 (alcohol) ---
// La prueba compara contra el aire de ese momento:
//   1. REFERENCIA: promedio de A0 mientras se mantiene el pulsador (3 s), o
//      durante T_REFERENCIA_SIM si llega SIM BOTON LARGO (no hay pulsación).
//   2. Pitido corto y se DESCARTAN las lecturas de T_DESCARTE.
//   3. Durante T_MEDICION se guarda el valor MÁXIMO de A0.
//   4. POSITIVO si (máximo - referencia) > DELTA_ALCOHOL.
// Calibrar DELTA_ALCOHOL con la línea "RESULTADO ..." del serial: más o menos
// la mitad de lo que sube con alcohol.
const int DELTA_ALCOHOL = 40;
const unsigned long T_REFERENCIA_SIM = 2000UL;   // ms (solo con SIM BOTON LARGO)
const unsigned long T_DESCARTE       = 1500UL;   // ms
const unsigned long T_MUESTRA_MQ2    = 100UL;    // ms entre lecturas de A0
// Calentamiento del MQ-2 al encender; mientras tanto no hay pruebas.
// El sensor se calienta mientras el MB102 está encendido: si solo se
// reinicia el Arduino, ya está caliente. Tras encender el MB102 desde
// cero, conviene esperar 2-3 min antes de la primera prueba real.
const unsigned long T_CALENTAMIENTO_S = 20;

// --- Tiempos del flujo (en milisegundos) ---
const unsigned long T_MEDICION           = 4000UL;   // se busca el máximo durante 4 s
const unsigned long T_AUTOMATICO         = 10000UL;  // cuenta antes de abrir (modo AUTOMATICO)
const unsigned long T_SUPERVISADO        = 30000UL;  // espera al dueño (modo SUPERVISADO)
const unsigned long T_PULSAR_PRUEBA      = 3000UL;   // mantener el pulsador para iniciar la prueba
const int PRESIONES_EMERGENCIA           = 3;        // presiones cortas seguidas = EMERGENCIA
const unsigned long T_VENTANA_EMERGENCIA = 2000UL;   // ...todas dentro de este tiempo
// Salida: la puerta abre, a los T_PUERTA_ABIERTA el carro se da por salido
// (garaje VACIO) y la puerta sigue abierta T_CIERRE_SALIDA más antes de cerrar.
const unsigned long T_PUERTA_ABIERTA     = 5000UL;
const unsigned long T_CIERRE_SALIDA      = 5000UL;
// Entrada: la puerta queda abierta este tiempo y luego se cierra (ESTACIONADO).
const unsigned long T_ENTRADA_ABIERTA    = 5000UL;
const unsigned long T_CERRANDO           = 1500UL;   // tiempo para que el servo cierre
// El servo avanza 1 grado cada T_PASO_SERVO ms (movimiento suave): así no
// pide un pico grande de corriente que haga reiniciar el Arduino.
// 90 grados x 12 ms = ~1,1 s para abrir o cerrar.
const unsigned long T_PASO_SERVO         = 12;
// Buzzer: un pitido al iniciar la prueba; PITIDOS_POSITIVO pitidos si hay alcohol.
const unsigned long T_PITIDO_INICIO      = 250;      // ms
const int PITIDOS_POSITIVO               = 3;
const unsigned long T_PITIDO_POSITIVO    = 300;      // ms encendido (y otro tanto apagado)
const unsigned long T_ALARMA             = 20000UL;  // duración máxima de la alarma de
                                                     // EMERGENCIA (0 = sin límite)

// --- Técnicos (normalmente no se cambian) ---
const unsigned long T_ANTIRREBOTE   = 30;       // ms
const unsigned long T_ENVIO_ESTADO  = 500;      // ms entre líneas JSON
const unsigned long T_ENTRE_LECTURAS = 60;      // ms entre disparos del HC-SR04
const unsigned long TIMEOUT_ECO_US  = 25000UL;  // ~4 m; evita que pulseIn se congele
const unsigned long T_FIN_COMANDO   = 200;      // ms sin caracteres = fin de comando
                                                // (Tinkercad no siempre envía \n)

const unsigned long T_CALENTAMIENTO_MS = T_CALENTAMIENTO_S * 1000UL;

// =====================================================================
// ESTADOS Y MODOS
// =====================================================================
enum Estado {
  CALENTANDO,    // MQ-2 calentándose: no se permiten pruebas
  VACIO,         // garaje sin carro, puerta cerrada
  ENTRANDO,      // puerta abierta esperando que el carro se estacione
  ESTACIONADO,   // carro adentro, puerta cerrada
  MIDIENDO,      // referencia (solo SIM) + descarte + medición del máximo
  CUENTA,        // prueba negativa en AUTOMATICO: el dueño puede bloquear
  ESPERA_DUENO,  // prueba negativa en SUPERVISADO: solo abre si el dueño permite
  RETENIDO,      // salida no autorizada; el carro se queda adentro
  EMERGENCIA,    // el conductor pidió salida de emergencia (3 presiones)
  DENEGADO,      // prueba positiva: alarma y aviso al dueño
  SALIENDO,      // puerta abierta mientras el carro sale
  CERRANDO       // la puerta se cierra y se revisa si hay carro
};

enum Modo { AUTOMATICO, SUPERVISADO, BLOQUEO };

// BOTON_SOSTENIDO = se mantuvo T_PULSAR_PRUEBA; BOTON_TRIPLE = 3 presiones cortas
enum EventoBoton { BOTON_NADA, BOTON_SOSTENIDO, BOTON_TRIPLE };

// Prototipos escritos a mano: si el preprocesador de Arduino (o Tinkercad)
// los genera solo, puede ponerlos ANTES de los enum y falla con
// "'Estado' was not declared in this scope".
const __FlashStringHelper* nombreEstado(Estado e);
const __FlashStringHelper* nombreModo(Modo m);
void cambiarEstado(Estado nuevo, const __FlashStringHelper* evento);
void actualizarEstado(unsigned long ahora, EventoBoton boton);
EventoBoton registrarPresionCorta(unsigned long ahora);
EventoBoton revisarBoton(unsigned long ahora);

// =====================================================================
// VARIABLES
// =====================================================================
Servo puerta;
bool puertaAbierta = false;      // posición ORDENADA (abierta/cerrada)
int anguloActual = ANGULO_CERRADO;   // ángulo en que está el servo ahora
int anguloObjetivo = ANGULO_CERRADO; // ángulo al que debe llegar
unsigned long tPasoServo = 0;

Estado estado = CALENTANDO;
Modo modo = AUTOMATICO;
unsigned long tEstado = 0;       // momento en que se entró al estado actual
unsigned long tCondicion = 0;    // desde cuándo se cumple la condición de distancia
bool carroSalio = false;         // el carro salió: al cerrar, el garaje queda VACIO

// Ultrasonido: últimas 5 lecturas para sacar la mediana
float lecturas[5] = {0, 0, 0, 0, 0};
uint8_t indiceLectura = 0;
unsigned long tUltimaLectura = 0;
float distanciaMediana = 0;      // 0 = sin eco

// MQ-2: suma de la prueba en curso
// MQ-2: prueba en curso. Fases de MIDIENDO:
enum FasePrueba { FASE_REFERENCIA, FASE_DESCARTE, FASE_MEDICION };
FasePrueba fase = FASE_MEDICION;
unsigned long tFase = 0;         // inicio de la fase actual
long sumaRef = 0;                // suma de lecturas para la referencia
int nRef = 0;                    // cuántas lecturas lleva la referencia
unsigned long tUltimaRef = 0;
unsigned long tUltimaMuestra = 0;
int referencia = -1;             // promedio del aire antes de soplar
int maximo = -1;                 // máximo durante la medición
int ultimaDiferencia = -1;       // máximo - referencia de la última prueba (-1 = no hay)

// Pulsador
bool botonLectura = HIGH;        // última lectura cruda
bool botonEstable = HIGH;        // lectura ya sin rebote (HIGH = suelto)
unsigned long tCambioBoton = 0;
unsigned long tInicioPresion = 0;
bool sostenidoDisparado = false; // ya se avisó que se mantuvo 3 s
int presionesCortas = 0;         // presiones cortas contadas para la emergencia
unsigned long tPrimeraPresion = 0;

// Buzzer: pitido corto programado (además del patrón del estado)
unsigned long tFinPitido = 0;

// Simulación
bool simActivo = false;
int simAlcohol = 100;
float simDistancia = 0;
bool simDistanciaUsada = false;  // si no se usó SIM DIST, se lee el sensor real
char simBoton = 0;               // 'C' corto, 'L' largo, 'T' triple, 0 = nada

// Comandos recibidos por serial
char bufferCmd[32];
uint8_t largoCmd = 0;
bool descartando = false;        // la línea era demasiado larga
unsigned long tUltimoCaracter = 0;

unsigned long tUltimoEnvio = 0;

// =====================================================================
// NOMBRES (para el JSON)
// =====================================================================
const __FlashStringHelper* nombreEstado(Estado e) {
  switch (e) {
    case CALENTANDO:   return F("CALENTANDO");
    case VACIO:        return F("VACIO");
    case ENTRANDO:     return F("ENTRANDO");
    case ESTACIONADO:  return F("ESTACIONADO");
    case MIDIENDO:     return F("MIDIENDO");
    case CUENTA:       return F("CUENTA");
    case ESPERA_DUENO: return F("ESPERA_DUENO");
    case RETENIDO:     return F("RETENIDO");
    case EMERGENCIA:   return F("EMERGENCIA");
    case DENEGADO:     return F("DENEGADO");
    case SALIENDO:     return F("SALIENDO");
    case CERRANDO:     return F("CERRANDO");
  }
  return F("?");
}

const __FlashStringHelper* nombreModo(Modo m) {
  switch (m) {
    case AUTOMATICO:  return F("AUTOMATICO");
    case SUPERVISADO: return F("SUPERVISADO");
    case BLOQUEO:     return F("BLOQUEO");
  }
  return F("?");
}

// =====================================================================
// SENSORES
// =====================================================================

// Valor del MQ-2 (0-1023). En simulación se usa el valor de SIM ALC.
int leerAlcohol() {
  if (simActivo) return simAlcohol;
  return analogRead(PIN_MQ2);
}

// Distancia en cm (mediana de las últimas 5 lecturas). 0 = sin eco.
float distanciaActual() {
  if (simActivo && simDistanciaUsada) return simDistancia;
  return distanciaMediana;
}

// Hace UNA lectura del HC-SR04 cada T_ENTRE_LECTURAS ms (no todas de golpe,
// para que el eco anterior no confunda a la siguiente) y recalcula la mediana.
void actualizarUltrasonido(unsigned long ahora) {
  if (ahora - tUltimaLectura < T_ENTRE_LECTURAS) return;
  tUltimaLectura = ahora;

  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);              // pulso de disparo (microsegundos, no es delay())
  digitalWrite(PIN_TRIG, LOW);
  unsigned long duracion = pulseIn(PIN_ECHO, HIGH, TIMEOUT_ECO_US);  // 0 si no hubo eco

  lecturas[indiceLectura] = (duracion == 0) ? 0 : duracion * 0.0343 / 2.0;
  indiceLectura = (indiceLectura + 1) % 5;

  // Mediana: ordenar una copia de las 5 lecturas y tomar la del medio.
  // Así una lectura loca no cambia el resultado.
  float copia[5];
  for (uint8_t i = 0; i < 5; i++) copia[i] = lecturas[i];
  for (uint8_t i = 1; i < 5; i++) {        // ordenamiento por inserción
    float x = copia[i];
    int8_t j = i - 1;
    while (j >= 0 && copia[j] > x) { copia[j + 1] = copia[j]; j--; }
    copia[j + 1] = x;
  }
  distanciaMediana = copia[2];
}

// Con el sensor afuera: ¿hay un carro frente a la puerta, o está libre?
bool carroFrente(float d) { return d > 0 && d <= DIST_CARRO_CM; }   // 0 = sin eco = nada delante

// Devuelve true cuando "condicion" lleva "tiempo" ms cumpliéndose sin interrupción.
bool confirmado(bool condicion, unsigned long ahora, unsigned long tiempo = T_DETECTAR_CARRO) {
  if (!condicion) { tCondicion = ahora; return false; }
  return ahora - tCondicion >= tiempo;
}

// Cuenta una presión corta. Si es la tercera dentro de T_VENTANA_EMERGENCIA,
// devuelve BOTON_TRIPLE (emergencia).
EventoBoton registrarPresionCorta(unsigned long ahora) {
  if (presionesCortas == 0 || ahora - tPrimeraPresion > T_VENTANA_EMERGENCIA) {
    presionesCortas = 0;                  // empezar a contar de nuevo
    tPrimeraPresion = ahora;
  }
  presionesCortas++;
  if (presionesCortas >= PRESIONES_EMERGENCIA) {
    presionesCortas = 0;
    return BOTON_TRIPLE;
  }
  return BOTON_NADA;
}

// Pulsador con antirrebote. Devuelve:
//  BOTON_SOSTENIDO apenas se cumplen T_PULSAR_PRUEBA con el pulsador presionado
//                  (una sola vez por presión, aunque se siga manteniendo)
//  BOTON_TRIPLE    al soltar la tercera presión corta seguida
EventoBoton revisarBoton(unsigned long ahora) {
  bool lectura = digitalRead(PIN_BOTON);
  if (lectura != botonLectura) {          // cambió: reiniciar el antirrebote
    botonLectura = lectura;
    tCambioBoton = ahora;
  }
  if (ahora - tCambioBoton >= T_ANTIRREBOTE && lectura != botonEstable) {
    botonEstable = lectura;               // la lectura ya es estable
    if (botonEstable == LOW) {            // se acaba de presionar
      tInicioPresion = ahora;
      sostenidoDisparado = false;
      sumaRef = 0;                        // la referencia se toma mientras se mantiene
      nRef = 0;
      tUltimaRef = ahora;
    } else if (!sostenidoDisparado) {     // se soltó antes de los 3 s: presión corta
      return registrarPresionCorta(ahora);
    }
  }
  // Mientras se mantiene presionado (y aún no van 3 s), promediar el aire: referencia.
  if (botonEstable == LOW && !sostenidoDisparado && ahora - tUltimaRef >= T_MUESTRA_MQ2) {
    tUltimaRef = ahora;
    sumaRef += leerAlcohol();
    nRef++;
  }
  if (botonEstable == LOW && !sostenidoDisparado && ahora - tInicioPresion >= T_PULSAR_PRUEBA) {
    sostenidoDisparado = true;
    presionesCortas = 0;                  // una presión larga anula el conteo
    return BOTON_SOSTENIDO;
  }
  return BOTON_NADA;
}

// =====================================================================
// ACTUADORES
// =====================================================================
// Ordena abrir o cerrar; el movimiento lo hace actualizarServo() poco a poco.
void moverPuerta(bool abrir) {
  if (abrir == puertaAbierta) return;
  puertaAbierta = abrir;
  anguloObjetivo = abrir ? ANGULO_ABIERTO : ANGULO_CERRADO;
}

// Mueve el servo 1 grado hacia el objetivo cada T_PASO_SERVO ms (sin delay).
void actualizarServo(unsigned long ahora) {
  if (anguloActual == anguloObjetivo) return;
  if (ahora - tPasoServo < T_PASO_SERVO) return;
  tPasoServo = ahora;
  anguloActual += (anguloObjetivo > anguloActual) ? 1 : -1;
  puerta.write(anguloActual);
}

// Programa un pitido de "ms" milisegundos, sin detener el programa.
void pitar(unsigned long ms) {
  tFinPitido = millis() + ms;
}

bool alarmaActiva(unsigned long t) {
  return T_ALARMA == 0 || t < T_ALARMA;
}

// Patrones del LED y del buzzer según el estado (t = tiempo en el estado).
void actualizarIndicadores(unsigned long ahora) {
  unsigned long t = ahora - tEstado;
  bool led = false;
  bool buzzer = false;

  switch (estado) {
    case CALENTANDO:                       // parpadeo muy lento
      led = (t % 3000) < 1500;
      break;
    case VACIO:
    case ESTACIONADO:                      // un destello corto cada 3 s
      led = (t % 3000) < 80;
      break;
    case MIDIENDO:                         // parpadeo rápido mientras se sopla
      led = (t % 200) < 100;               // (pitido al inicio y al final)
      break;
    case CUENTA:
    case ESPERA_DUENO:                     // prueba negativa: LED verde fijo
    case ENTRANDO:
    case SALIENDO:
    case CERRANDO:                         // encendido fijo
      led = true;
      break;
    case DENEGADO:                         // parpadeo rapidísimo + 3 pitidos
      led = (t % 100) < 50;
      buzzer = t < PITIDOS_POSITIVO * 2 * T_PITIDO_POSITIVO && (t % (2 * T_PITIDO_POSITIVO)) < T_PITIDO_POSITIVO;
      break;
    case RETENIDO: {                       // dos destellos y pausa
      unsigned long f = t % 1500;
      led = f < 150 || (f >= 300 && f < 450);
      break;
    }
    case EMERGENCIA:                       // alarma larga intermitente
      led = (t % 1200) < 800;
      buzzer = alarmaActiva(t) && led;
      break;
  }

  if ((long)(tFinPitido - ahora) > 0) buzzer = true;   // pitido programado
  digitalWrite(PIN_LED, led ? HIGH : LOW);
  digitalWrite(PIN_BUZZER, buzzer ? HIGH : LOW);
}

// =====================================================================
// ENVÍO DEL ESTADO (JSON armado a mano)
// =====================================================================
unsigned long segundosRestantes() {
  unsigned long ahora = millis();
  unsigned long total;
  unsigned long transcurrido = ahora - tEstado;
  switch (estado) {
    case CALENTANDO:
      if (simActivo) return 0;
      total = T_CALENTAMIENTO_MS;
      transcurrido = ahora;              // se cuenta desde que se encendió
      break;
    case MIDIENDO:                       // lo que falta de esta fase y las siguientes
      transcurrido = ahora - tFase;
      total = T_MEDICION;
      if (fase == FASE_DESCARTE)   total += T_DESCARTE;
      if (fase == FASE_REFERENCIA) total += T_DESCARTE + T_REFERENCIA_SIM;
      break;
    case CUENTA:       total = T_AUTOMATICO;     break;
    case ESPERA_DUENO: total = T_SUPERVISADO;    break;
    case ENTRANDO:     total = T_ENTRADA_ABIERTA; break;
    case SALIENDO:     total = T_PUERTA_ABIERTA + T_CIERRE_SALIDA; break;
    default:           return 0;
  }
  if (transcurrido >= total) return 0;
  return (total - transcurrido + 999) / 1000;   // redondeo hacia arriba
}

// Ejemplo de línea:
// {"estado":"CUENTA","modo":"AUTOMATICO","alcohol":312,"promedio":12,"umbral":40,"referencia":318,"maximo":330,
//  "distancia":5.2,"puerta":"CERRADA","restante":7,"boton":0,"sim":false,"evento":"PRUEBA_NEGATIVA"}
void enviarEstado(const __FlashStringHelper* evento) {
  Serial.print(F("{\"estado\":\""));    Serial.print(nombreEstado(estado));
  Serial.print(F("\",\"modo\":\""));    Serial.print(nombreModo(modo));
  Serial.print(F("\",\"alcohol\":"));   Serial.print(leerAlcohol());
  // "promedio" y "umbral" se conservan para el servidor y la página:
  // ahora son la diferencia (máximo - referencia) y DELTA_ALCOHOL.
  Serial.print(F(",\"promedio\":"));    Serial.print(ultimaDiferencia);
  Serial.print(F(",\"umbral\":"));      Serial.print(DELTA_ALCOHOL);
  Serial.print(F(",\"referencia\":"));  Serial.print(referencia);
  Serial.print(F(",\"maximo\":"));      Serial.print(maximo);
  Serial.print(F(",\"distancia\":"));   Serial.print(distanciaActual(), 1);
  Serial.print(F(",\"puerta\":\""));    Serial.print(puertaAbierta ? F("ABIERTA") : F("CERRADA"));
  Serial.print(F("\",\"restante\":"));  Serial.print(segundosRestantes());
  Serial.print(F(",\"salio\":"));       Serial.print(carroSalio ? 1 : 0);
  Serial.print(F(",\"boton\":"));       Serial.print(botonEstable == LOW ? 1 : 0);
  Serial.print(F(",\"sim\":"));         Serial.print(simActivo ? F("true") : F("false"));
  if (evento != NULL) {
    Serial.print(F(",\"evento\":\""));  Serial.print(evento);  Serial.print('"');
  }
  Serial.println('}');
  tUltimoEnvio = millis();
}

// =====================================================================
// MÁQUINA DE ESTADOS
// =====================================================================

// Único lugar donde cambia el estado. La puerta solo queda abierta en
// ENTRANDO y SALIENDO; en cualquier otro estado se cierra.
void cambiarEstado(Estado nuevo, const __FlashStringHelper* evento) {
  estado = nuevo;
  tEstado = millis();
  tCondicion = tEstado;
  moverPuerta(nuevo == ENTRANDO || nuevo == SALIENDO);
  if (nuevo == SALIENDO) carroSalio = false;
  if (nuevo != CERRANDO && nuevo != SALIENDO) carroSalio = false;

  if (nuevo == MIDIENDO) {               // empezar una prueba nueva
    maximo = -1;
    tFase = tEstado;
    if (nRef > 0) {                      // pulsador físico: la referencia ya se tomó
      referencia = sumaRef / nRef;
      fase = FASE_DESCARTE;
      pitar(T_PITIDO_INICIO);            // un pitido: "sople"
    } else {                             // SIM BOTON LARGO: tomar la referencia ahora
      referencia = -1;
      sumaRef = 0;                       // empezar la suma desde cero
      nRef = 0;
      fase = FASE_REFERENCIA;
      tUltimaRef = tEstado;
    }
  }
  enviarEstado(evento);
}

// Termina la prueba de alcohol y decide según el resultado y el modo.
void terminarMedicion() {
  ultimaDiferencia = maximo - referencia;
  bool positivo = ultimaDiferencia > DELTA_ALCOHOL;
  sumaRef = 0;                           // la próxima prueba toma su propia referencia
  nRef = 0;
  // Sin pitido al terminar: así 1 pitido = inicio y 3 pitidos = alcohol.

  // Línea para calibrar DELTA_ALCOHOL
  Serial.print(F("RESULTADO referencia="));  Serial.print(referencia);
  Serial.print(F(" maximo="));               Serial.print(maximo);
  Serial.print(F(" diferencia="));           Serial.print(ultimaDiferencia);
  Serial.print(F(" delta="));                Serial.print(DELTA_ALCOHOL);
  Serial.println(positivo ? F(" -> POSITIVO") : F(" -> NEGATIVO"));

  if (positivo) {
    cambiarEstado(DENEGADO, F("PRUEBA_POSITIVA"));
    return;
  }
  switch (modo) {
    case AUTOMATICO:  cambiarEstado(CUENTA, F("PRUEBA_NEGATIVA"));       break;
    case SUPERVISADO: cambiarEstado(ESPERA_DUENO, F("PRUEBA_NEGATIVA")); break;
    case BLOQUEO:     cambiarEstado(RETENIDO, F("PRUEBA_NEGATIVA"));     break;
  }
}

void actualizarEstado(unsigned long ahora, EventoBoton boton) {
  unsigned long t = ahora - tEstado;
  float d = distanciaActual();

  switch (estado) {
    case CALENTANDO:
      // Al terminar el calentamiento se arranca SIEMPRE en ESTACIONADO
      // (la opción segura: para salir hay que pasar la prueba). Con el sensor
      // afuera no se puede saber si hay un carro adentro; el garaje pasa a
      // VACIO cuando un carro sale.
      // En simulación no hace falta esperar el calentamiento.
      if (simActivo || ahora >= T_CALENTAMIENTO_MS) cambiarEstado(ESTACIONADO, NULL);
      break;

    case VACIO:
      // Un carro que se queda frente a la puerta T_DETECTAR_CARRO -> se abre
      // para que entre. (También se puede abrir con la orden ABRIR_ENTRADA.)
      if (confirmado(carroFrente(d), ahora, T_DETECTAR_CARRO)) cambiarEstado(ENTRANDO, NULL);
      break;

    case ENTRANDO:
      // Puerta abierta T_ENTRADA_ABIERTA para que el carro entre; luego se
      // cierra y queda ESTACIONADO, esperando la prueba.
      if (t >= T_ENTRADA_ABIERTA) cambiarEstado(ESTACIONADO, F("CARRO_ENTRO"));
      break;

    case ESTACIONADO:
      if (boton == BOTON_SOSTENIDO) cambiarEstado(MIDIENDO, NULL);            // mantener 3 s
      else if (boton == BOTON_TRIPLE) cambiarEstado(EMERGENCIA, F("EMERGENCIA")); // 3 presiones
      break;

    case MIDIENDO:
      if (fase == FASE_REFERENCIA) {     // solo con SIM BOTON LARGO
        if (ahora - tUltimaRef >= T_MUESTRA_MQ2) {
          tUltimaRef = ahora;
          sumaRef += leerAlcohol();
          nRef++;
        }
        if (ahora - tFase >= T_REFERENCIA_SIM) {
          referencia = sumaRef / nRef;
          fase = FASE_DESCARTE;
          tFase = ahora;
          pitar(T_PITIDO_INICIO);        // un pitido: "sople"
        }
      } else if (fase == FASE_DESCARTE) {
        if (ahora - tFase >= T_DESCARTE) {   // lecturas descartadas
          fase = FASE_MEDICION;
          tFase = ahora;
          tUltimaMuestra = ahora - T_MUESTRA_MQ2;   // primera lectura ya
        }
      } else {                           // FASE_MEDICION: guardar el máximo
        if (ahora - tUltimaMuestra >= T_MUESTRA_MQ2) {
          tUltimaMuestra = ahora;
          int v = leerAlcohol();
          if (v > maximo) maximo = v;
        }
        if (ahora - tFase >= T_MEDICION) terminarMedicion();
      }
      break;

    case CUENTA:
      // Si nadie bloquea en T_AUTOMATICO, se abre.
      if (t >= T_AUTOMATICO) cambiarEstado(SALIENDO, F("SALIDA_PERMITIDA"));
      break;

    case ESPERA_DUENO:
      // Solo abre si el dueño PERMITE; si no responde, se retiene.
      if (t >= T_SUPERVISADO) cambiarEstado(RETENIDO, F("RETENIDO_SIN_RESPUESTA"));
      break;

    case RETENIDO:
    case DENEGADO:
    case EMERGENCIA:
      // Esperan la orden del dueño (PERMITIR / BLOQUEAR) o REINICIAR.
      break;

    case SALIENDO:
      // A los T_PUERTA_ABIERTA el carro se da por salido (garaje VACIO);
      // la puerta sigue abierta T_CIERRE_SALIDA más y luego se cierra.
      if (!carroSalio && t >= T_PUERTA_ABIERTA) {
        carroSalio = true;
        enviarEstado(F("CARRO_SALIO"));
      }
      if (t >= T_PUERTA_ABIERTA + T_CIERRE_SALIDA) cambiarEstado(CERRANDO, NULL);
      break;

    case CERRANDO:
      // Esperar a que el servo cierre. Si el carro salió, el garaje queda
      // VACIO; si no (REINICIAR o tiempo agotado), se asume que sigue adentro.
      if (t >= T_CERRANDO) {
        if (!simActivo && ahora < T_CALENTAMIENTO_MS) cambiarEstado(CALENTANDO, NULL);
        else cambiarEstado(carroSalio ? VACIO : ESTACIONADO, NULL);
      }
      break;
  }
}

// =====================================================================
// COMANDOS
// =====================================================================

// true si el texto es un número (enteros o con punto decimal).
bool esNumero(const char* s) {
  if (*s == '\0') return false;
  bool punto = false;
  for (; *s; s++) {
    if (*s == '.' && !punto) { punto = true; continue; }
    if (*s < '0' || *s > '9') return false;
  }
  return true;
}

// Ejecuta un comando y devuelve true si se aceptó.
bool ejecutarComando(const char* c) {
  // ----- Órdenes del dueño -----
  if (strcmp(c, "ABRIR_ENTRADA") == 0) {
    if (estado != VACIO) return false;
    cambiarEstado(ENTRANDO, NULL);
    return true;
  }
  if (strcmp(c, "PERMITIR") == 0) {
    if (estado != CUENTA && estado != ESPERA_DUENO && estado != DENEGADO && estado != EMERGENCIA) return false;
    cambiarEstado(SALIENDO, F("SALIDA_PERMITIDA"));
    return true;
  }
  if (strcmp(c, "BLOQUEAR") == 0) {
    if (estado != CUENTA && estado != ESPERA_DUENO && estado != DENEGADO && estado != EMERGENCIA) return false;
    cambiarEstado(RETENIDO, F("SALIDA_BLOQUEADA"));
    return true;
  }
  if (strcmp(c, "MODO AUTOMATICO") == 0)  { modo = AUTOMATICO;  enviarEstado(NULL); return true; }
  if (strcmp(c, "MODO SUPERVISADO") == 0) { modo = SUPERVISADO; enviarEstado(NULL); return true; }
  if (strcmp(c, "MODO BLOQUEO") == 0)     { modo = BLOQUEO;     enviarEstado(NULL); return true; }
  if (strcmp(c, "REINICIAR") == 0) {
    // Cerrar la puerta y volver al estado correcto según el ultrasonido.
    if (estado == CALENTANDO) return true;   // sigue calentando
    cambiarEstado(CERRANDO, NULL);
    return true;
  }
  if (strcmp(c, "ESTADO") == 0) { enviarEstado(NULL); return true; }

  // ----- Simulación -----
  if (strcmp(c, "SIM ON") == 0) { simActivo = true; enviarEstado(NULL); return true; }
  if (strcmp(c, "SIM OFF") == 0) {
    simActivo = false;
    simDistanciaUsada = false;
    simBoton = 0;
    // Si el MQ-2 real aún no termina de calentar, volver a CALENTANDO.
    if (millis() < T_CALENTAMIENTO_MS && estado != CALENTANDO) cambiarEstado(CALENTANDO, NULL);
    else enviarEstado(NULL);
    return true;
  }
  // Botón simulado: se acepta SIEMPRE (sin SIM ON) porque el pulsador físico
  // no funciona. Se procesa igual que una pulsación real y la prueba usa el
  // MQ-2 real (a menos que se haya activado SIM ON / SIM ALC).
  if (strcmp(c, "SIM BOTON CORTO") == 0)  { simBoton = 'C'; return true; }
  if (strcmp(c, "SIM BOTON LARGO") == 0)  { simBoton = 'L'; return true; }
  if (strcmp(c, "SIM BOTON TRIPLE") == 0) { simBoton = 'T'; return true; }

  if (strncmp(c, "SIM ", 4) == 0 && !simActivo) return false;   // lo demás: primero SIM ON
  if (strncmp(c, "SIM ALC ", 8) == 0) {
    if (!esNumero(c + 8)) return false;
    int v = atoi(c + 8);
    if (v < 0 || v > 1023) return false;
    simAlcohol = v;
    return true;
  }
  if (strncmp(c, "SIM DIST ", 9) == 0) {
    if (!esNumero(c + 9)) return false;
    float v = atof(c + 9);
    if (v > 400) return false;
    simDistancia = v;
    simDistanciaUsada = true;
    return true;
  }
  return false;   // comando desconocido
}

void procesarComando(char* c) {
  // Quitar espacios al inicio y al final
  while (*c == ' ') c++;
  int n = strlen(c);
  while (n > 0 && c[n - 1] == ' ') c[--n] = '\0';
  if (n == 0) return;

  bool ok = ejecutarComando(c);
  Serial.print(ok ? F("OK ") : F("ERR "));
  Serial.println(c);
}

// Lee caracteres sin bloquear. Un comando termina con \n, \r o tras
// T_FIN_COMANDO ms sin recibir nada.
void leerSerial(unsigned long ahora) {
  while (Serial.available() > 0) {
    char ch = Serial.read();
    tUltimoCaracter = ahora;
    if (ch == '\n' || ch == '\r') {
      if (descartando) { Serial.println(F("ERR LINEA_DEMASIADO_LARGA")); descartando = false; }
      else if (largoCmd > 0) { bufferCmd[largoCmd] = '\0'; procesarComando(bufferCmd); }
      largoCmd = 0;
    } else if (!descartando) {
      if (largoCmd < sizeof(bufferCmd) - 1) bufferCmd[largoCmd++] = toupper(ch);
      else descartando = true;
    }
  }
  // Sin fin de línea (Tinkercad): procesar tras un rato sin caracteres
  if ((largoCmd > 0 || descartando) && ahora - tUltimoCaracter >= T_FIN_COMANDO) {
    if (descartando) { Serial.println(F("ERR LINEA_DEMASIADO_LARGA")); descartando = false; }
    else { bufferCmd[largoCmd] = '\0'; procesarComando(bufferCmd); }
    largoCmd = 0;
  }
}

// =====================================================================
// SETUP Y LOOP
// =====================================================================
void setup() {
  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_LED, LOW);
  digitalWrite(PIN_TRIG, LOW);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_BOTON, INPUT_PULLUP);

  puerta.write(ANGULO_CERRADO);   // fijar el ángulo antes de conectar el servo
  puerta.attach(PIN_SERVO);
  puertaAbierta = false;

  Serial.begin(9600);
  tEstado = millis();
  enviarEstado(NULL);             // primer estado: CALENTANDO
}

void loop() {
  unsigned long ahora = millis();

  leerSerial(ahora);
  actualizarUltrasonido(ahora);

  EventoBoton boton = revisarBoton(ahora);
  if (boton == BOTON_NADA && simBoton != 0) {   // botón simulado
    if (simBoton == 'L') { boton = BOTON_SOSTENIDO; sumaRef = 0; nRef = 0; }   // sin pulsación: referencia en MIDIENDO
    else if (simBoton == 'T') boton = BOTON_TRIPLE;
    else boton = registrarPresionCorta(ahora);  // 'C': cuenta como una presión corta
    simBoton = 0;
  }

  actualizarEstado(ahora, boton);
  actualizarServo(ahora);
  actualizarIndicadores(ahora);

  if (ahora - tUltimoEnvio >= T_ENVIO_ESTADO) enviarEstado(NULL);
}
