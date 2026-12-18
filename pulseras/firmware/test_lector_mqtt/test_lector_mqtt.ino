/*
  PASO 2 de pruebas: Ethernet + lectura de PULSERA RFID por UART + MQTT.
  Esto es solo para ESTADISTICAS (saber que persona paso su pulsera,
  cuando) - NO abre puertas ni valida acceso, eso no es el objetivo.

  El dato llega por el terminal A+/B- (RS485) de la KC868-A2, que tras
  pasar por el transceptor RS485 de la placa entrega la señal ya en
  formato digital normal en el pin GPIO35 (confirmado con pruebas).

  Logica de trama basada en el codigo Node.js "processRfidFrame" de
  referencia: trama de 17 bytes que empieza por 0xA6, y el "rfid" es
  la trama COMPLETA en hexadecimal (no una sub-seccion como en el PIN).

  Lo unico que hace este sketch:
    1. Conecta la KC868-A2 a la red por Ethernet (LAN8720).
    2. Lee las tramas de la pulsera RFID por UART (GPIO35).
    3. Publica { "placa": "...", "rfid": "..." } al topic MQTT indicado.

  Librerias necesarias (Arduino Library Manager):
    - PubSubClient (knolleary)
    - ArduinoJson (bblanchon)

  Placa en el IDE: Herramientas > Placa > ESP32 Arduino > ESP32 Dev Module
*/

#include <ETH.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <esp_system.h>

// ============================= CONFIGURACIÓN =============================

// --- Ethernet (LAN8720 de la KC868-A2) ---
#define ETH_PHY_ADDR   0
#define ETH_PHY_MDC    23
#define ETH_PHY_MDIO   18
#define ETH_PHY_POWER  -1
#define ETH_CLK_MODE   ETH_CLOCK_GPIO17_OUT

// --- MQTT ---
// IMPORTANTE: al arrancar, mira la IP que imprime el ESP32 por el Monitor
// Serie y comprueba a que red pertenece (192.168.0.x o 192.168.1.x).
// Pon aqui la IP de este PC en ESA MISMA red.
const char* mqttHost = "192.168.0.101";  // <-- AJUSTAR segun la IP real
const int   mqttPort = 1883;
const char* mqttTopic = "control_acceso/lector";
const char* mqttClientId = "esp32-control-acceso";

// Identificador de esta placa, para saber cual la envio (cambialo si
// tienes o vas a tener mas de una placa)
const char* nombrePlaca = "placa pruebas";

// --- Lector de pulsera RFID por UART ---
// El dato llega por A+/B- (RS485); tras el transceptor de la placa
// sale ya en digital normal por GPIO35.
#define READER_RX_PIN 35
#define READER_TX_PIN 12   // Pin libre de verdad (34 es solo-entrada, no vale como TX)
#define READER_BAUD   9600
#define RFID_FRAME_LENGTH 14  // Confirmado con datos reales de este lector (no 17)
#define START_BYTE    0xA6

// ==========================================================================

HardwareSerial ReaderSerial(2);
WiFiClient netClient;
PubSubClient mqttClient(netClient);

uint8_t frameBuffer[64];
size_t frameBufferLen = 0;

static bool ethConectado = false;
unsigned long ultimoIntentoMQTT = 0;

void onEventoRed(WiFiEvent_t evento) {
  switch (evento) {
    case ARDUINO_EVENT_ETH_GOT_IP:
      Serial.print(F("IP asignada: "));
      Serial.println(ETH.localIP());
      ethConectado = true;
      break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:
      Serial.println(F("Cable Ethernet desconectado"));
      ethConectado = false;
      break;
    default:
      break;
  }
}

void imprimirRazonReinicio() {
  esp_reset_reason_t razon = esp_reset_reason();
  Serial.print(F("Razon del ultimo reinicio: "));
  switch (razon) {
    case ESP_RST_POWERON:   Serial.println(F("POWERON (encendido normal)")); break;
    case ESP_RST_EXT:       Serial.println(F("EXT (pin de reset externo)")); break;
    case ESP_RST_SW:        Serial.println(F("SW (reinicio por software)")); break;
    case ESP_RST_PANIC:     Serial.println(F("PANIC (fallo/excepcion del firmware)")); break;
    case ESP_RST_INT_WDT:   Serial.println(F("INT_WDT (watchdog interno)")); break;
    case ESP_RST_TASK_WDT:  Serial.println(F("TASK_WDT (watchdog de tarea, bloqueo)")); break;
    case ESP_RST_WDT:       Serial.println(F("WDT (otro watchdog)")); break;
    case ESP_RST_BROWNOUT:  Serial.println(F("BROWNOUT (caida de tension/alimentacion)")); break;
    default:                Serial.println((int)razon); break;
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial) { ; }

  imprimirRazonReinicio();

  ReaderSerial.begin(READER_BAUD, SERIAL_8N1, READER_RX_PIN, READER_TX_PIN);

  WiFi.onEvent(onEventoRed);
  Serial.println(F("Iniciando Ethernet..."));
  ETH.begin(ETH_PHY_LAN8720, ETH_PHY_ADDR, ETH_PHY_MDC, ETH_PHY_MDIO, ETH_PHY_POWER, ETH_CLK_MODE);

  mqttClient.setServer(mqttHost, mqttPort);

  Serial.println(F("Listo. Esperando lector..."));
}

void loop() {
  if (ethConectado && !mqttClient.connected() && millis() - ultimoIntentoMQTT > 2000) {
    ultimoIntentoMQTT = millis();
    conectarMQTT();
  }
  mqttClient.loop();

  procesarLector();
}

void conectarMQTT() {
  Serial.print(F("Conectando a MQTT "));
  Serial.print(mqttHost);
  Serial.print(F("..."));
  if (mqttClient.connect(mqttClientId)) {
    Serial.println(F("conectado"));
  } else {
    Serial.print(F("fallo, rc="));
    Serial.println(mqttClient.state());
  }
}

// Convierte una secuencia de bytes a su representacion hexadecimal,
// igual que Buffer.toString('hex') en el codigo Node.js de referencia.
String bytesAHex(const uint8_t *datos, size_t longitud) {
  String resultado = "";
  for (size_t i = 0; i < longitud; i++) {
    if (datos[i] < 0x10) resultado += "0";
    resultado += String(datos[i], HEX);
  }
  return resultado;
}

// Busca tramas de 17 bytes que empiecen por 0xA6 (protocolo de la pulsera
// RFID) y publica la trama completa en hexadecimal por MQTT.
void procesarLector() {
  while (ReaderSerial.available() && frameBufferLen < sizeof(frameBuffer)) {
    frameBuffer[frameBufferLen++] = ReaderSerial.read();
  }

  while (frameBufferLen >= RFID_FRAME_LENGTH) {
    int indiceInicio = -1;
    for (size_t i = 0; i < frameBufferLen; i++) {
      if (frameBuffer[i] == START_BYTE) {
        indiceInicio = i;
        break;
      }
    }

    if (indiceInicio == -1) {
      frameBufferLen = 0;
      return;
    }

    if (indiceInicio > 0) {
      memmove(frameBuffer, frameBuffer + indiceInicio, frameBufferLen - indiceInicio);
      frameBufferLen -= indiceInicio;
      continue;
    }

    if (frameBufferLen < RFID_FRAME_LENGTH) {
      return; // Aun no ha llegado la trama completa
    }

    String rfid = bytesAHex(frameBuffer, RFID_FRAME_LENGTH);

    memmove(frameBuffer, frameBuffer + RFID_FRAME_LENGTH, frameBufferLen - RFID_FRAME_LENGTH);
    frameBufferLen -= RFID_FRAME_LENGTH;

    Serial.print(F("[RFID DETECTADO] rfid: "));
    Serial.println(rfid);

    StaticJsonDocument<128> doc;
    doc["placa"] = nombrePlaca;
    doc["rfid"] = rfid;

    String payload;
    serializeJson(doc, payload);

    if (mqttClient.connected()) {
      mqttClient.publish(mqttTopic, payload.c_str());
      Serial.print(F("-> publicado por MQTT: "));
      Serial.println(payload);
    } else {
      Serial.println(F("-> MQTT no conectado, no se publico"));
    }
  }
}
