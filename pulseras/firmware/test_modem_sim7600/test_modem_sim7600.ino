/*
  Sketch de PRUEBA para localizar el modem SIM7600 (3G/4G/GPS) integrado
  en esta placa Kincony KC868-A2 de PULSERAS (variante "V2.6" con SIM).

  Es el mismo sketch que ya se uso para el proyecto de albergue (en esa
  placa el modem salio en RX=13/TX=5, 115200 baudios, sin PWRKEY) - como
  es una placa fisica distinta, se vuelve a comprobar aqui por si acaso,
  en vez de asumir que son exactamente iguales.

  Que hace este sketch, en dos fases:

  FASE 1 - por si el modem se enciende solo con la alimentacion (sin
  pulso) y lo unico que faltaba antes era esperar: prueba GPIO13/GPIO5
  en los dos ordenes a 115200, reintentando durante 20 segundos.

  FASE 2 - si la fase 1 no encuentra nada: prueba, uno a uno, varios
  pines candidatos a ser el PWRKEY (4, 12, 14, 32, 33), dandole a cada
  uno un pulso a nivel bajo de 800ms (dentro del rango que exige el
  SIM7600), esperando 15 segundos a que arranque, y probando de nuevo
  GPIO13/GPIO5 en los dos ordenes durante otros 15 segundos antes de
  pasar al siguiente candidato.

  IMPORTANTE para esta placa en concreto: el lector RFID (RS485) usa
  GPIO35 (RX) y GPIO12 (TX) - GPIO12 esta en la lista de candidatos a
  PWRKEY de abajo. Si el modem resulta necesitar PWRKEY y cae justo en
  GPIO12, habria conflicto con el lector y tocaria revisar. Por eso este
  sketch imprime muy claro en cual acaba encontrandolo.

  Como usarlo:
    1. Sube este sketch tal cual, sin tocar nada.
    2. Abre el Monitor Serie a 115200 baudios y espera - tarda unos 3
       minutos en total si no encuentra nada antes.
    3. Pegame la salida completa.
*/

#include <HardwareSerial.h>

HardwareSerial ModemSerial(1); // UART1 del ESP32, libre en este proyecto

const long BAUD_MODEM = 115200;

// Candidatos a PWRKEY: se prueban uno a uno en la fase 2. OJO: 12 es el
// TX del lector RFID en esta placa - si el modem sale aqui, hay conflicto.
const int pinesPwrkeyCandidatos[] = {4, 12, 14, 32, 33};

bool encontrado = false;
int rxEncontrado = -1;
int txEncontrado = -1;

// Manda "AT\r\n" por los pines indicados y mira si llega algo con "OK".
// Se usa dentro de una ventana de reintentos, asi que abre/cierra el
// puerto una sola vez por fuera (ver probarDuranteVentana).
bool intentarAT() {
  while (ModemSerial.available()) ModemSerial.read(); // vaciar basura

  ModemSerial.print("AT\r\n");

  String respuesta = "";
  unsigned long inicio = millis();
  while (millis() - inicio < 400) {
    while (ModemSerial.available()) {
      respuesta += (char)ModemSerial.read();
    }
  }

  if (respuesta.length() > 0) {
    Serial.print(F("    recibido: ["));
    for (size_t i = 0; i < respuesta.length(); i++) {
      char c = respuesta[i];
      if (c == '\r') Serial.print(F("\\r"));
      else if (c == '\n') Serial.print(F("\\n"));
      else if (c >= 32 && c < 127) Serial.print(c);
      else { Serial.print(F("<")); Serial.print((uint8_t)c, HEX); Serial.print(F(">")); }
    }
    Serial.println(F("]"));
  }

  return respuesta.indexOf("OK") != -1;
}

// Prueba un orden de pines (rx, tx) durante `segundos`, mandando AT
// cada segundo. Devuelve true en cuanto responda OK.
bool probarDuranteVentana(int rx, int tx, int segundos) {
  Serial.print(F("  Probando RX="));
  Serial.print(rx);
  Serial.print(F(" TX="));
  Serial.print(tx);
  Serial.print(F(" durante "));
  Serial.print(segundos);
  Serial.println(F("s..."));

  ModemSerial.end();
  delay(50);
  ModemSerial.begin(BAUD_MODEM, SERIAL_8N1, rx, tx);
  delay(100);

  unsigned long fin = millis() + (unsigned long)segundos * 1000UL;
  while (millis() < fin) {
    if (intentarAT()) {
      rxEncontrado = rx;
      txEncontrado = tx;
      return true;
    }
    delay(1000);
  }
  return false;
}

bool probarLosDosOrdenes(int segundosCadaUno) {
  if (probarDuranteVentana(13, 5, segundosCadaUno)) return true;
  if (probarDuranteVentana(5, 13, segundosCadaUno)) return true;
  return false;
}

void setup() {
  Serial.begin(115200);
  while (!Serial) { ; }

  Serial.println(F("=== FASE 1: por si el modem arranca solo con la alimentacion ==="));
  Serial.println(F("(GPIO13/GPIO5 confirmados en la placa de albergue, sin pulso de encendido)"));
  if (probarLosDosOrdenes(20)) {
    encontrado = true;
  }

  if (!encontrado) {
    Serial.println();
    Serial.println(F("=== FASE 2: probando pulso de encendido (PWRKEY) en varios pines ==="));
    for (size_t i = 0; i < sizeof(pinesPwrkeyCandidatos) / sizeof(pinesPwrkeyCandidatos[0]) && !encontrado; i++) {
      int pinPwrkey = pinesPwrkeyCandidatos[i];

      Serial.print(F("--- Probando PWRKEY en GPIO"));
      Serial.print(pinPwrkey);
      Serial.println(F(" ---"));

      pinMode(pinPwrkey, OUTPUT);
      digitalWrite(pinPwrkey, HIGH); // reposo alto (activo en bajo)
      delay(200);
      digitalWrite(pinPwrkey, LOW);  // pulso de encendido
      delay(800);
      digitalWrite(pinPwrkey, HIGH); // soltar
      pinMode(pinPwrkey, INPUT);     // dejar de tocar este pin por si no era el correcto

      Serial.println(F("  Pulso hecho, esperando 15s a que arranque el modem..."));
      delay(15000);

      if (probarLosDosOrdenes(15)) {
        encontrado = true;
        Serial.print(F("  (con PWRKEY en GPIO"));
        Serial.print(pinPwrkey);
        Serial.println(F(")"));
      }
    }
  }

  Serial.println();
  if (encontrado) {
    Serial.println(F("=== ENCONTRADO ==="));
    Serial.print(F("RX="));
    Serial.print(rxEncontrado);
    Serial.print(F(" TX="));
    Serial.print(txEncontrado);
    Serial.print(F(" baudrate="));
    Serial.println(BAUD_MODEM);
    Serial.println(F("Repitiendo AT cada segundo para confirmar que es estable..."));
  } else {
    Serial.println(F("=== NO SE HA ENCONTRADO NADA, NI CON ESPERA NI CON PULSO DE ENCENDIDO ==="));
    Serial.println(F("Siguiente paso: probar el micro-USB propio del modem directamente desde"));
    Serial.println(F("un PC (sin pasar por la ESP32) para saber si el modem esta vivo de verdad."));
  }
}

void loop() {
  if (encontrado) {
    delay(1000);
    intentarAT();
  }
}
