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
 *   - HC-SR04: TRIG -> D7, ECHO -> D6 (en la pared del fondo, apuntando
 *     a la puerta). Si siempre marca 0, intercambiar TRIG y ECHO abajo.
 *   - Buzzer activo con transistor 2N2222 (base con 1 kΩ) ... D5 (HIGH = suena)
 *   - LED verde con resistencia de 220 Ω ... D4
 *   - Pulsador ... D2, el otro lado a GND (INPUT_PULLUP: presionado = LOW)
 *   - MQ-2, salida analógica AOUT ... A0
 *
 * Comunicación: USB serial a 9600 baudios, líneas terminadas en \n.
 *   Arduino -> PC: una línea JSON con el estado cada 500 ms y en cada
 *   cambio de estado. El campo "evento" aparece UNA sola vez cuando pasa
 *   algo importante.
 *   PC -> Arduino: ABRIR_ENTRADA, PERMITIR, BLOQUEAR, MODO AUTOMATICO,
 *   MODO SUPERVISADO, MODO BLOQUEO, REINICIAR, ESTADO.
 *   Simulación (Monitor serie o Tinkercad): SIM ON, SIM OFF, SIM ALC <n>,
 *   SIM DIST <cm>, SIM BOTON CORTO, SIM BOTON LARGO.
 *   A cada comando el Arduino responde "OK <comando>" o "ERR <comando>".
 */

#include <Servo.h>

// =====================================================================
// PINES
// =====================================================================
const uint8_t PIN_BOTON  = 2;
const uint8_t PIN_LED    = 4;
const uint8_t PIN_BUZZER = 5;
const uint8_t PIN_ECHO   = 6;    // si el sensor siempre marca 0, intercambiar
const uint8_t PIN_TRIG   = 7;    // estos dos números
const uint8_t PIN_SERVO  = 12;
const uint8_t PIN_MQ2    = A0;

// =====================================================================
// CONSTANTES CALIBRABLES (ver "Cómo calibrar" en el README)
// =====================================================================
// --- Servo (puerta) ---
const int ANGULO_CERRADO = 0;      // grados con la puerta cerrada
const int ANGULO_ABIERTO = 90;     // grados con la puerta abierta

// --- Ultrasonido (distancia desde la pared del fondo) ---
// Carro estacionado: distancia MENOR o igual a esto.
// (5 y 8 cm: los mismos valores de la prueba 11_ultrasonido_servo)
const float DIST_ESTACIONADO_CM = 5.0;
// Carro afuera (garaje vacío): distancia MAYOR o igual a esto.
// Debe ser un poco menor que la distancia del sensor a la puerta cerrada.
const float DIST_AFUERA_CM = 8.0;
// La distancia debe mantenerse este tiempo para dar por hecho que el carro
// entró o salió (evita falsas detecciones mientras se mueve).
const unsigned long T_CONFIRMAR_CARRO = 1500UL;   // ms

// --- MQ-2 (alcohol) ---
// Promedio de la prueba MAYOR o igual a esto = POSITIVO (hay alcohol).
const int UMBRAL_ALCOHOL = 400;
// Cuántas lecturas se promedian durante la prueba.
const int MUESTRAS_PROMEDIO = 50;
// Calentamiento del MQ-2 al encender; mientras tanto no hay pruebas.
const unsigned long T_CALENTAMIENTO_S = 60;

// --- Tiempos del flujo (en milisegundos) ---
const unsigned long T_MEDICION           = 5000UL;   // el conductor sopla 5 s
const unsigned long T_AUTOMATICO         = 10000UL;  // cuenta antes de abrir (modo AUTOMATICO)
const unsigned long T_SUPERVISADO        = 30000UL;  // espera al dueño (modo SUPERVISADO)
const unsigned long T_EMERGENCIA_PULSADO = 3000UL;   // mantener el pulsador para EMERGENCIA
const unsigned long T_PUERTA_ABIERTA     = 20000UL;  // máximo con la puerta abierta al salir
const unsigned long T_CERRANDO           = 1500UL;   // tiempo para que el servo cierre
const unsigned long T_ALARMA             = 20000UL;  // duración máxima del buzzer en
                                                     // DENEGADO/EMERGENCIA (0 = sin límite)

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
  MIDIENDO,      // el conductor está soplando (T_MEDICION)
  CUENTA,        // prueba negativa en AUTOMATICO: el dueño puede bloquear
  ESPERA_DUENO,  // prueba negativa en SUPERVISADO: solo abre si el dueño permite
  RETENIDO,      // salida no autorizada; el carro se queda adentro
  EMERGENCIA,    // el conductor pidió salida de emergencia (pulsador 3 s)
  DENEGADO,      // prueba positiva: alarma y aviso al dueño
  SALIENDO,      // puerta abierta mientras el carro sale
  CERRANDO       // la puerta se cierra y se revisa si hay carro
};

enum Modo { AUTOMATICO, SUPERVISADO, BLOQUEO };

enum EventoBoton { BOTON_NADA, BOTON_CORTO, BOTON_LARGO };

// =====================================================================
// VARIABLES
// =====================================================================
Servo puerta;
bool puertaAbierta = false;

Estado estado = CALENTANDO;
Modo modo = AUTOMATICO;
unsigned long tEstado = 0;       // momento en que se entró al estado actual
unsigned long tCondicion = 0;    // desde cuándo se cumple la condición de distancia

// Ultrasonido: últimas 5 lecturas para sacar la mediana
float lecturas[5] = {0, 0, 0, 0, 0};
uint8_t indiceLectura = 0;
unsigned long tUltimaLectura = 0;
float distanciaMediana = 0;      // 0 = sin eco

// MQ-2: suma de la prueba en curso
long sumaAlcohol = 0;
int muestrasTomadas = 0;
unsigned long tUltimaMuestra = 0;
int ultimoPromedio = -1;         // -1 = todavía no hay prueba

// Pulsador
bool botonLectura = HIGH;        // última lectura cruda
bool botonEstable = HIGH;        // lectura ya sin rebote (HIGH = suelto)
unsigned long tCambioBoton = 0;
unsigned long tInicioPresion = 0;
bool largoDisparado = false;

// Buzzer: pitido corto programado (además del patrón del estado)
unsigned long tFinPitido = 0;

// Simulación
bool simActivo = false;
int simAlcohol = 100;
float simDistancia = 0;
bool simDistanciaUsada = false;  // si no se usó SIM DIST, se lee el sensor real
EventoBoton simBoton = BOTON_NADA;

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

bool carroEstacionado(float d) { return d > 0 && d <= DIST_ESTACIONADO_CM; }
bool garajeVacio(float d)      { return d >= DIST_AFUERA_CM; }   // 0 (sin eco) NO cuenta

// Devuelve true cuando "condicion" lleva T_CONFIRMAR_CARRO ms cumpliéndose.
bool confirmado(bool condicion, unsigned long ahora) {
  if (!condicion) { tCondicion = ahora; return false; }
  return ahora - tCondicion >= T_CONFIRMAR_CARRO;
}

// Pulsador con antirrebote. Devuelve:
//  BOTON_CORTO al SOLTARLO si estuvo presionado menos de T_EMERGENCIA_PULSADO
//  BOTON_LARGO apenas se cumplen T_EMERGENCIA_PULSADO con el pulsador presionado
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
      largoDisparado = false;
    } else if (!largoDisparado) {         // se soltó antes de los 3 s
      return BOTON_CORTO;
    }
  }
  if (botonEstable == LOW && !largoDisparado && ahora - tInicioPresion >= T_EMERGENCIA_PULSADO) {
    largoDisparado = true;
    return BOTON_LARGO;
  }
  return BOTON_NADA;
}

// =====================================================================
// ACTUADORES
// =====================================================================
void moverPuerta(bool abrir) {
  if (abrir == puertaAbierta) return;
  puertaAbierta = abrir;
  puerta.write(abrir ? ANGULO_ABIERTO : ANGULO_CERRADO);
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
    case MIDIENDO:                         // parpadeo rápido
      led = (t % 200) < 100;
      break;
    case CUENTA:
    case ESPERA_DUENO:                     // parpadeo medio + pitido cada segundo
      led = (t % 500) < 250;
      buzzer = (t % 1000) < 60;
      break;
    case ENTRANDO:
    case SALIENDO:
    case CERRANDO:                         // encendido fijo
      led = true;
      break;
    case DENEGADO:                         // parpadeo rapidísimo + alarma intermitente
      led = (t % 100) < 50;
      buzzer = alarmaActiva(t) && (t % 400) < 200;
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
    case MIDIENDO:     total = T_MEDICION;       break;
    case CUENTA:       total = T_AUTOMATICO;     break;
    case ESPERA_DUENO: total = T_SUPERVISADO;    break;
    case SALIENDO:     total = T_PUERTA_ABIERTA; break;
    default:           return 0;
  }
  if (transcurrido >= total) return 0;
  return (total - transcurrido + 999) / 1000;   // redondeo hacia arriba
}

// Ejemplo de línea:
// {"estado":"CUENTA","modo":"AUTOMATICO","alcohol":312,"promedio":298,"umbral":400,
//  "distancia":5.2,"puerta":"CERRADA","restante":7,"sim":false,"evento":"PRUEBA_NEGATIVA"}
void enviarEstado(const __FlashStringHelper* evento) {
  Serial.print(F("{\"estado\":\""));    Serial.print(nombreEstado(estado));
  Serial.print(F("\",\"modo\":\""));    Serial.print(nombreModo(modo));
  Serial.print(F("\",\"alcohol\":"));   Serial.print(leerAlcohol());
  Serial.print(F(",\"promedio\":"));    Serial.print(ultimoPromedio);
  Serial.print(F(",\"umbral\":"));      Serial.print(UMBRAL_ALCOHOL);
  Serial.print(F(",\"distancia\":"));   Serial.print(distanciaActual(), 1);
  Serial.print(F(",\"puerta\":\""));    Serial.print(puertaAbierta ? F("ABIERTA") : F("CERRADA"));
  Serial.print(F("\",\"restante\":"));  Serial.print(segundosRestantes());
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

  if (nuevo == MIDIENDO) {               // empezar una prueba nueva
    sumaAlcohol = 0;
    muestrasTomadas = 0;
    tUltimaMuestra = tEstado;
    pitar(150);                          // pitido de inicio: "sople ahora"
  }
  enviarEstado(evento);
}

// Con la puerta ya cerrada: ¿hay carro o no?
// Solo se declara VACIO si el sensor ve claramente el garaje vacío. Si la
// lectura es dudosa (sin eco o distancia intermedia), se asume que hay carro:
// así nunca se puede sacar un carro sin pasar la prueba.
void decidirSegunUltrasonido() {
  if (garajeVacio(distanciaActual())) cambiarEstado(VACIO, NULL);
  else cambiarEstado(ESTACIONADO, NULL);
}

// Termina la prueba de alcohol y decide según el resultado y el modo.
void terminarMedicion() {
  ultimoPromedio = (muestrasTomadas > 0) ? sumaAlcohol / muestrasTomadas : leerAlcohol();
  pitar(300);                            // pitido de fin de la prueba

  if (ultimoPromedio >= UMBRAL_ALCOHOL) {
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
      // En simulación no hace falta esperar el calentamiento.
      if (simActivo || ahora >= T_CALENTAMIENTO_MS) cambiarEstado(CERRANDO, NULL);
      break;

    case VACIO:
      // Espera la orden ABRIR_ENTRADA del dueño (ver procesarComando).
      break;

    case ENTRANDO:
      // Puerta abierta hasta que el carro quede estacionado.
      if (confirmado(carroEstacionado(d), ahora)) cambiarEstado(ESTACIONADO, F("CARRO_ENTRO"));
      break;

    case ESTACIONADO:
      if (boton == BOTON_CORTO) cambiarEstado(MIDIENDO, NULL);
      else if (boton == BOTON_LARGO) cambiarEstado(EMERGENCIA, F("EMERGENCIA"));
      break;

    case MIDIENDO:
      // Una muestra cada T_MEDICION / MUESTRAS_PROMEDIO ms.
      if (ahora - tUltimaMuestra >= T_MEDICION / MUESTRAS_PROMEDIO) {
        tUltimaMuestra = ahora;
        sumaAlcohol += leerAlcohol();
        muestrasTomadas++;
        ultimoPromedio = sumaAlcohol / muestrasTomadas;   // promedio parcial
      }
      if (t >= T_MEDICION) terminarMedicion();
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

    case SALIENDO: {
      // Salió si el sensor ve el garaje vacío o ya no recibe eco
      // (la puerta está abierta y no hay nada delante).
      bool salio = (d == 0) || garajeVacio(d);
      if (confirmado(salio, ahora)) cambiarEstado(CERRANDO, F("CARRO_SALIO"));
      else if (t >= T_PUERTA_ABIERTA) cambiarEstado(CERRANDO, NULL);
      break;
    }

    case CERRANDO:
      // Esperar a que el servo cierre y a tener lecturas nuevas.
      if (t >= T_CERRANDO) {
        if (!simActivo && ahora < T_CALENTAMIENTO_MS) cambiarEstado(CALENTANDO, NULL);
        else decidirSegunUltrasonido();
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
    simBoton = BOTON_NADA;
    // Si el MQ-2 real aún no termina de calentar, volver a CALENTANDO.
    if (millis() < T_CALENTAMIENTO_MS && estado != CALENTANDO) cambiarEstado(CALENTANDO, NULL);
    else enviarEstado(NULL);
    return true;
  }
  if (strncmp(c, "SIM ", 4) == 0 && !simActivo) return false;   // primero SIM ON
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
  if (strcmp(c, "SIM BOTON CORTO") == 0) { simBoton = BOTON_CORTO; return true; }
  if (strcmp(c, "SIM BOTON LARGO") == 0) { simBoton = BOTON_LARGO; return true; }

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
  if (boton == BOTON_NADA && simBoton != BOTON_NADA) {   // botón simulado
    boton = simBoton;
    simBoton = BOTON_NADA;
  }

  actualizarEstado(ahora, boton);
  actualizarIndicadores(ahora);

  if (ahora - tUltimoEnvio >= T_ENVIO_ESTADO) enviarEstado(NULL);
}
