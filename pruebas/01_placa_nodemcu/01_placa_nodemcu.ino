/*
 * PRUEBA 01 - Placa NodeMCU 1.0 (ESP-12E)
 * ---------------------------------------------------------------
 * Qué prueba:
 *   - Que la placa enciende, recibe programas y habla por Serial.
 *   - El LED integrado (parpadeo cada 500 ms).
 *   - La radio WiFi (escaneo de redes cercanas cada 10 s).
 *     Solo escanea: NO se conecta a ninguna red ni usa contraseñas.
 *   - El botón FLASH de la placa (GPIO0, INPUT_PULLUP).
 *
 * Conexiones:
 *   - Solo el cable USB (de datos). No conectar nada a los pines.
 *   - LED integrado: GPIO2 (D4), ya viene en la placa. Lógica invertida:
 *     LOW = encendido, HIGH = apagado.
 *   - Botón FLASH: GPIO0 (D3), ya viene en la placa. Con INPUT_PULLUP
 *     se lee HIGH suelto y LOW presionado.
 *
 * Resultado esperado (Monitor serie a 115200 baudios):
 *   - El LED azul del módulo ESP-12E parpadea.
 *   - Cada 10 s aparece la lista de redes WiFi con su intensidad (RSSI, dBm).
 *   - Al presionar FLASH aparece "Boton FLASH: PRESIONADO" y al soltarlo
 *     "Boton FLASH: SUELTO".
 *
 * Nota: no mantengas presionado FLASH al conectar o reiniciar la placa;
 * GPIO0 en LOW durante el arranque pone el ESP8266 en modo de carga.
 */

#include <ESP8266WiFi.h>

const uint8_t PIN_LED = LED_BUILTIN;   // GPIO2 (D4), activo en LOW
const uint8_t PIN_BOTON = 0;           // GPIO0 = botón FLASH

const unsigned long INTERVALO_LED = 500;      // ms
const unsigned long INTERVALO_ESCANEO = 10000; // ms
const unsigned long ANTIRREBOTE = 50;         // ms

unsigned long ultimoLed = 0;
unsigned long ultimoEscaneo = 0;
unsigned long ultimoCambioBoton = 0;
bool estadoLed = false;
int estadoBoton = HIGH;
int lecturaAnterior = HIGH;

void escanearRedes() {
  Serial.println(F("\n--- Escaneando redes WiFi... ---"));
  int n = WiFi.scanNetworks();
  if (n <= 0) {
    Serial.println(F("No se encontraron redes."));
  } else {
    Serial.printf("Redes encontradas: %d\n", n);
    for (int i = 0; i < n; i++) {
      Serial.printf("%2d) %-32s %4d dBm  canal %2d  %s\n",
                    i + 1,
                    WiFi.SSID(i).c_str(),
                    WiFi.RSSI(i),
                    WiFi.channel(i),
                    WiFi.encryptionType(i) == ENC_TYPE_NONE ? "abierta" : "protegida");
    }
  }
  WiFi.scanDelete();
}

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println(F("\n\nPrueba 01 - NodeMCU: LED + WiFi + boton FLASH"));

  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, HIGH);  // apagado
  pinMode(PIN_BOTON, INPUT_PULLUP);

  // Modo estación sin conectarse ni guardar nada en la flash.
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);

  escanearRedes();
  ultimoEscaneo = millis();
}

void loop() {
  unsigned long ahora = millis();

  // Parpadeo del LED sin bloquear
  if (ahora - ultimoLed >= INTERVALO_LED) {
    ultimoLed = ahora;
    estadoLed = !estadoLed;
    digitalWrite(PIN_LED, estadoLed ? LOW : HIGH);
  }

  // Botón FLASH con antirrebote
  int lectura = digitalRead(PIN_BOTON);
  if (lectura != lecturaAnterior) {
    ultimoCambioBoton = ahora;
    lecturaAnterior = lectura;
  }
  if ((ahora - ultimoCambioBoton) > ANTIRREBOTE && lectura != estadoBoton) {
    estadoBoton = lectura;
    Serial.println(estadoBoton == LOW ? F("Boton FLASH: PRESIONADO") : F("Boton FLASH: SUELTO"));
  }

  // Escaneo periódico (tarda ~2 s y bloquea mientras escanea)
  if (ahora - ultimoEscaneo >= INTERVALO_ESCANEO) {
    escanearRedes();
    ultimoEscaneo = millis();
  }
}
