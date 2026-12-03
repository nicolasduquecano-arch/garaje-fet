#include <Servo.h>

// ==================================================
//              CONEXIONES DEL PROYECTO
// ==================================================

const int trigPin = 8;
const int echoPin = 7;
const int servoPin = 12;
const int mq2Pin = A0;
const int buzzerPin = 5;
const int ledVerdePin = 4;

// ==================================================
//              CONFIGURACION GENERAL
// ==================================================

const int distanciaEntrada = 15;
const int distanciaSalida = 20;

const int puertaCerrada = 0;
const int puertaAbierta = 90;

const int lecturasParaConfirmar = 5;

// ==================================================
//              CONFIGURACION MQ-2
// ==================================================

const unsigned long tiempoCalentamiento = 120000UL;
// 2 minutos de calentamiento inicial

const unsigned long duracionPrueba = 5000UL;
// Analisis de 5 segundos

const int intervaloLectura = 100;

const int margenDeteccion = 100;
const int lecturasNecesarias = 10;

int referenciaMQ2 = 0;

// ==================================================
//              VARIABLES DEL SISTEMA
// ==================================================

Servo servoGaraje;

enum Estado {
  ESPERANDO_ENTRADA,
  VEHICULO_ENTRANDO,
  ESPERANDO_PRUEBA,
  VEHICULO_SALIENDO
};

Estado estado = ESPERANDO_ENTRADA;

int lecturasAusencia = 0;

bool vehiculoDetectadoSalida = false;

unsigned long tiempoAnterior = 0;

// ==================================================
//              MEDIR DISTANCIA
// ==================================================

float medirDistancia() {

  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);

  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  unsigned long duracion = pulseIn(echoPin, HIGH, 30000);

  if (duracion == 0) {
    return -1;
  }

  return duracion * 0.0343 / 2.0;
}

// ==================================================
//              CALIBRACION DEL MQ-2
// ==================================================

void calibrarMQ2() {

  Serial.println();
  Serial.println("================================");
  Serial.println("       CALENTANDO MQ-2");
  Serial.println("================================");

  Serial.println("Espere 2 minutos para estabilizar el sensor.");

  unsigned long inicio = millis();

  while (millis() - inicio < tiempoCalentamiento) {
    delay(100);
  }

  Serial.println("Iniciando calibracion...");
  Serial.println("No acerque el algodon con alcohol.");

  long suma = 0;

  for (int i = 0; i < 50; i++) {

    int lectura = analogRead(mq2Pin);

    suma += lectura;

    delay(100);
  }

  referenciaMQ2 = suma / 50;

  Serial.println("--------------------------------");

  Serial.print("REFERENCIA MQ-2: ");
  Serial.println(referenciaMQ2);

  Serial.print("UMBRAL EXPERIMENTAL: ");
  Serial.println(referenciaMQ2 + margenDeteccion);

  Serial.println("--------------------------------");
  Serial.println("Calibracion terminada.");
  Serial.println("Sistema listo para funcionar.");
}

// ==================================================
//              PRUEBA DEL MQ-2
// ==================================================

bool medirMQ2() {

  int umbral = referenciaMQ2 + margenDeteccion;

  int cantidadSuperadas = 0;

  unsigned long tiempoInicio = millis();

  Serial.println();
  Serial.println("================================");
  Serial.println("       INICIANDO PRUEBA");
  Serial.println("================================");

  Serial.println("Analizando sensor MQ-2...");
  Serial.println("Tiempo: 5 segundos.");

  Serial.print("Referencia: ");
  Serial.println(referenciaMQ2);

  Serial.print("Umbral: ");
  Serial.println(umbral);

  while (millis() - tiempoInicio < duracionPrueba) {

    int lectura = analogRead(mq2Pin);

    Serial.print("Lectura MQ-2: ");
    Serial.println(lectura);

    if (lectura > umbral) {
      cantidadSuperadas++;
    }

    delay(intervaloLectura);
  }

  Serial.println("--------------------------------");

  Serial.print("Lecturas superiores al umbral: ");
  Serial.println(cantidadSuperadas);

  Serial.print("Lecturas necesarias: ");
  Serial.println(lecturasNecesarias);

  Serial.println("--------------------------------");

  if (cantidadSuperadas >= lecturasNecesarias) {

    Serial.println("DETECCION EXPERIMENTAL POSITIVA");

    return true;

  } else {

    Serial.println("DETECCION EXPERIMENTAL NEGATIVA");

    return false;
  }
}

// ==================================================
//              CONTROL DEL SERVOMOTOR
// ==================================================

void abrirPuerta() {

  servoGaraje.write(puertaAbierta);

  Serial.println("PUERTA ABIERTA");
}

void cerrarPuerta() {

  servoGaraje.write(puertaCerrada);

  Serial.println("PUERTA CERRADA");
}

// ==================================================
//              CONFIGURACION INICIAL
// ==================================================

void setup() {

  Serial.begin(9600);

  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);

  pinMode(buzzerPin, OUTPUT);
  pinMode(ledVerdePin, OUTPUT);

  digitalWrite(buzzerPin, LOW);
  digitalWrite(ledVerdePin, LOW);

  servoGaraje.attach(servoPin);

  cerrarPuerta();

  Serial.println("================================");
  Serial.println("      GARAJE INTELIGENTE");
  Serial.println("================================");

  calibrarMQ2();

  Serial.println();
  Serial.println("Esperando vehiculo...");
}

// ==================================================
//              PROGRAMA PRINCIPAL
// ==================================================

void loop() {

  float distancia = medirDistancia();

  // MOSTRAR DISTANCIA CADA SEGUNDO

  if (millis() - tiempoAnterior >= 1000) {

    tiempoAnterior = millis();

    Serial.print("Distancia: ");

    if (distancia < 0) {

      Serial.println("Sin eco");

    } else {

      Serial.print(distancia);
      Serial.println(" cm");
    }
  }

  switch (estado) {

    // ----------------------------------------------
    // 1. ESPERAR VEHICULO
    // ----------------------------------------------

    case ESPERANDO_ENTRADA:

      if (distancia > 0 && distancia <= distanciaEntrada) {

        Serial.println("VEHICULO DETECTADO");

        abrirPuerta();

        lecturasAusencia = 0;

        estado = VEHICULO_ENTRANDO;
      }

      break;

    // ----------------------------------------------
    // 2. VEHICULO ENTRANDO
    // ----------------------------------------------

    case VEHICULO_ENTRANDO:

      if (distancia < 0 || distancia >= distanciaSalida) {

        lecturasAusencia++;

      } else {

        lecturasAusencia = 0;
      }

      if (lecturasAusencia >= lecturasParaConfirmar) {

        cerrarPuerta();

        Serial.println("VEHICULO DENTRO DEL GARAJE");

        Serial.println("Escriba P y presione ENTER para iniciar la prueba.");

        lecturasAusencia = 0;

        estado = ESPERANDO_PRUEBA;
      }

      break;

    // ----------------------------------------------
    // 3. ESPERAR E INICIAR PRUEBA
    // ----------------------------------------------

    case ESPERANDO_PRUEBA:

      if (Serial.available() > 0) {

        char comando = Serial.read();

        if (comando == 'P' || comando == 'p') {

          digitalWrite(ledVerdePin, LOW);

          noTone(buzzerPin);

          bool deteccion = medirMQ2();

          if (deteccion) {

            Serial.println();
            Serial.println("================================");
            Serial.println("       DETECCION POSITIVA");
            Serial.println("================================");

            Serial.println("La puerta permanecera cerrada.");

            digitalWrite(ledVerdePin, LOW);

            tone(buzzerPin, 2000);

            delay(2000);

            noTone(buzzerPin);

            cerrarPuerta();

            Serial.println("Puede repetir la prueba con P.");

          } else {

            Serial.println();
            Serial.println("================================");
            Serial.println("       DETECCION NEGATIVA");
            Serial.println("================================");

            Serial.println("Se permite abrir la puerta.");

            digitalWrite(ledVerdePin, HIGH);

            abrirPuerta();

            vehiculoDetectadoSalida = false;

            lecturasAusencia = 0;

            estado = VEHICULO_SALIENDO;
          }
        }
      }

      break;

    // ----------------------------------------------
    // 4. VEHICULO SALIENDO
    // ----------------------------------------------

    case VEHICULO_SALIENDO:

      if (distancia > 0 && distancia <= distanciaEntrada) {

        vehiculoDetectadoSalida = true;

        lecturasAusencia = 0;
      }

      if (vehiculoDetectadoSalida) {

        if (distancia < 0 || distancia >= distanciaSalida) {

          lecturasAusencia++;

        } else {

          lecturasAusencia = 0;
        }

        if (lecturasAusencia >= lecturasParaConfirmar) {

          cerrarPuerta();

          digitalWrite(ledVerdePin, LOW);

          Serial.println("VEHICULO SALIO CORRECTAMENTE");

          Serial.println("Garaje listo para otro vehiculo.");

          vehiculoDetectadoSalida = false;

          lecturasAusencia = 0;

          estado = ESPERANDO_ENTRADA;
        }
      }

      break;
  }

  delay(200);
}
