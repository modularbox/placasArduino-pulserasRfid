/*
  Alta de credenciales nuevas - Kincony (ESP32 + Ethernet LAN8720)
  =================================================================

  Placa de OFICINA (no de campo): al pasar una pulsera/tarjeta NUEVA
  por el lector, la da de alta directamente en
  rfid_pulseras_asignaciones (solo el numero de serie, `llavepinserial`)
  para no tener que teclearlo a mano en el Almacen de Credenciales.

  A proposito MUY simple, sin cola en flash ni reintentos automaticos:
  esta placa esta en la oficina con Ethernet fiable y alguien delante
  viendo el resultado por el Monitor Serie, asi que si un envio falla
  basta con volver a pasar la misma pulsera. (Decision del usuario:
  "Mas simple, sin cola en flash" - no hace falta la robustez offline
  que si necesitan las placas de campo en control_acceso_rfid.ino).

  El lector conectado aqui es el modelo ANTIGUO/ya probado (sin el ruido
  STX/ETX de la tanda nueva de 10 lectores que va a produccion) - por eso
  la deteccion de lector NO lleva el manejo de STX/ETX/timeout que si
  tiene control_acceso_rfid.ino (esos cambios son solo para los lectores
  nuevos de campo, este sketch usa deliberadamente la version simple).

  IMPORTANTE: aunque el codigo de lectura sea distinto, reconstruirTramaAntigua()
  depende solo del UID de 8 caracteres hex ya limpio, no del lector que lo
  mando - asi que para una misma tarjeta fisica, el `rfid` que esta placa
  manda al darla de alta es IDENTICO al que luego mandaran las placas de
  campo (con los lectores nuevos) al leer esa misma tarjeta. Si esto
  dejara de cumplirse, las tarjetas apareceriaan en el panel como "sin
  asignar" aunque si lo esten.

  Antes de subir, cambiar:
    - servidorHost / servidorPuerto si hiciera falta.
*/

#include <ETH.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <esp_task_wdt.h>

// ---------------------------------------------------------------
// Servidor / API
// ---------------------------------------------------------------
const char* servidorHost = "panel2.modularbox.com";
const int   servidorPuerto = 443;
const char* endpointAlta = "/safey-panel/save-credencial-nueva";

// ---------------------------------------------------------------
// Ethernet (LAN8720 de la Kincony KC868-A2 / similar)
// ---------------------------------------------------------------
#define ETH_PHY_ADDR   0
#define ETH_PHY_MDC    23
#define ETH_PHY_MDIO   18
#define ETH_PHY_POWER  -1
#define ETH_CLK_MODE   ETH_CLOCK_GPIO17_OUT

const unsigned long ESPERA_LINK_ETHERNET_MS = 5000;
const unsigned long ESPERA_IP_ETHERNET_MS   = 8000;

volatile bool ethConectado = false;

// ---------------------------------------------------------------
// Lector RFID por UART - identico a control_acceso_rfid.ino
// ---------------------------------------------------------------
#define READER_RX_PIN 35
#define READER_TX_PIN 12
#define READER_BAUD   9600
#define RFID_FRAME_LENGTH 14
#define START_BYTE 0xA6

HardwareSerial ReaderSerial(2);

enum EstadoLector { LECTOR_IDLE, LECTOR_MODO_BINARIO, LECTOR_MODO_TEXTO };
EstadoLector estadoLector = LECTOR_IDLE;
uint8_t frameBuffer[RFID_FRAME_LENGTH];
size_t frameBufferLen = 0;
String lineaActual = "";

WiFiClientSecure clienteHttp;

// ---------------------------------------------------------------
// Watchdog basico (por seguridad general del sketch, no por
// robustez offline como en las placas de campo)
// ---------------------------------------------------------------
const uint32_t WATCHDOG_TIMEOUT_S = 60;

void configurarWatchdog() {
  esp_task_wdt_deinit();
  esp_task_wdt_config_t configWdt = {
    .timeout_ms = WATCHDOG_TIMEOUT_S * 1000UL,
    .idle_core_mask = 0,
    .trigger_panic = true
  };
  esp_task_wdt_init(&configWdt);
  esp_task_wdt_add(NULL);
}

void onEventoRed(WiFiEvent_t evento) {
  switch (evento) {
    case ARDUINO_EVENT_ETH_GOT_IP:
      Serial.print(F("Ethernet listo, IP: "));
      Serial.println(ETH.localIP());
      ethConectado = true;
      break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:
      Serial.println(F("Ethernet desconectado"));
      ethConectado = false;
      break;
    default:
      break;
  }
}

// ---------------------------------------------------------------
// Deteccion dual de lector (antiguo binario / R35 texto) - copiada
// tal cual de control_acceso_rfid.ino para producir el mismo `rfid`
// ---------------------------------------------------------------

String bytesAHex(const uint8_t *datos, size_t longitud) {
  String resultado = "";
  for (size_t i = 0; i < longitud; i++) {
    if (datos[i] < 0x10) resultado += "0";
    resultado += String(datos[i], HEX);
  }
  return resultado;
}

bool esUidValido(const String &linea) {
  if (linea.length() != 8) return false;
  for (size_t i = 0; i < linea.length(); i++) {
    if (!isHexadecimalDigit(linea[i])) return false;
  }
  return true;
}

String reconstruirTramaAntigua(const String &uidR35) {
  uint8_t trama[RFID_FRAME_LENGTH] = {
    0xA6, 0x00, 0x0C, 0x01, 0x40, 0x01, 0x04,
    0, 0, 0, 0,
    0x00, 0x00,
    0
  };
  for (int i = 0; i < 4; i++) {
    String par = uidR35.substring(i * 2, i * 2 + 2);
    trama[7 + (3 - i)] = (uint8_t)strtol(par.c_str(), nullptr, 16);
  }
  uint8_t xorTotal = 0;
  for (int i = 0; i < RFID_FRAME_LENGTH - 1; i++) xorTotal ^= trama[i];
  trama[RFID_FRAME_LENGTH - 1] = xorTotal;
  return bytesAHex(trama, RFID_FRAME_LENGTH);
}

void darDeAlta(const String &rfid);

// A diferencia de control_acceso_rfid.ino (que encola el registro para
// que otra tarea lo mande sin bloquear la lectura), aqui se llama
// directamente a darDeAlta() en cuanto se detecta la tarjeta: no pasa
// nada por esperar el segundo que tarda el POST, hay alguien delante
// viendolo en el Monitor Serie.
void procesarLector() {
  while (ReaderSerial.available()) {
    uint8_t b = ReaderSerial.read();

    if (estadoLector == LECTOR_IDLE) {
      if (b == START_BYTE) {
        estadoLector = LECTOR_MODO_BINARIO;
        frameBuffer[0] = b;
        frameBufferLen = 1;
      } else if (b != '\r' && b != '\n') {
        estadoLector = LECTOR_MODO_TEXTO;
        lineaActual = String((char)b);
      }
      continue;
    }

    if (estadoLector == LECTOR_MODO_BINARIO) {
      frameBuffer[frameBufferLen++] = b;
      if (frameBufferLen >= RFID_FRAME_LENGTH) {
        String rfid = bytesAHex(frameBuffer, RFID_FRAME_LENGTH);
        darDeAlta(rfid);
        estadoLector = LECTOR_IDLE;
      }
      continue;
    }

    // LECTOR_MODO_TEXTO
    if (b == '\r' || b == '\n') {
      if (esUidValido(lineaActual)) {
        String rfid = reconstruirTramaAntigua(lineaActual);
        darDeAlta(rfid);
      } else if (lineaActual.length() > 0) {
        Serial.print(F("[descartado, no es una tarjeta valida] "));
        Serial.println(lineaActual);
      }
      estadoLector = LECTOR_IDLE;
      continue;
    }

    lineaActual += (char)b;
    if (lineaActual.length() > 64) estadoLector = LECTOR_IDLE;
  }
}

// ---------------------------------------------------------------
// Alta contra la API (bloqueante, sin cola ni reintentos)
// ---------------------------------------------------------------

void darDeAlta(const String &rfid) {
  Serial.print(F("[LEIDO] "));
  Serial.println(rfid);

  if (!ethConectado) {
    Serial.println(F(">>> SIN CONEXION ETHERNET. Revisa el cable y vuelve a pasar la pulsera."));
    return;
  }

  StaticJsonDocument<128> doc;
  doc["llavepinserial"] = rfid;
  String payload;
  serializeJson(doc, payload);

  clienteHttp.stop();
  if (!clienteHttp.connect(servidorHost, servidorPuerto)) {
    Serial.println(F(">>> ERROR: no se pudo conectar con el servidor. Vuelve a pasar la pulsera."));
    return;
  }

  String peticion = String("POST ") + endpointAlta + " HTTP/1.1\r\n" +
                     "Host: " + servidorHost + "\r\n" +
                     "Content-Type: application/json\r\n" +
                     "Content-Length: " + payload.length() + "\r\n" +
                     "Connection: close\r\n\r\n" +
                     payload;
  clienteHttp.print(peticion);

  String respuesta = "";
  unsigned long inicio = millis();
  unsigned long ultimoByte = millis();
  while (millis() - inicio < 10000 && millis() - ultimoByte < 3000) {
    esp_task_wdt_reset();
    if (clienteHttp.available()) {
      respuesta += (char)clienteHttp.read();
      ultimoByte = millis();
    } else if (!clienteHttp.connected()) {
      break;
    } else {
      delay(5);
    }
  }
  clienteHttp.stop();

  int idxEspacio = respuesta.indexOf(' ');
  int statusCode = idxEspacio > 0 ? respuesta.substring(idxEspacio + 1, idxEspacio + 4).toInt() : -1;

  if (statusCode < 200 || statusCode >= 300) {
    Serial.print(F(">>> ERROR al dar de alta (HTTP "));
    Serial.print(statusCode);
    Serial.println(F("). Vuelve a pasar la pulsera."));
    return;
  }

  int finCabeceras = respuesta.indexOf("\r\n\r\n");
  String cuerpo = finCabeceras != -1 ? respuesta.substring(finCabeceras + 4) : respuesta;

  StaticJsonDocument<128> respDoc;
  DeserializationError err = deserializeJson(respDoc, cuerpo);

  if (err == DeserializationError::Ok && respDoc["yaExistia"] == true) {
    Serial.println(F(">>> Esta pulsera YA estaba dada de alta. No se ha creado una fila nueva."));
  } else {
    Serial.println(F(">>> ALTA CORRECTA. Ya se puede rellenar el resto desde el Almacen de Credenciales."));
  }
}

void setup() {
  Serial.begin(115200);

  configurarWatchdog();

  ReaderSerial.begin(READER_BAUD, SERIAL_8N1, READER_RX_PIN, READER_TX_PIN);

  WiFi.onEvent(onEventoRed);
  Serial.println(F("Conectando Ethernet..."));
  ETH.begin(ETH_PHY_LAN8720, ETH_PHY_ADDR, ETH_PHY_MDC, ETH_PHY_MDIO, ETH_PHY_POWER, ETH_CLK_MODE);

  unsigned long inicioLink = millis();
  bool hayLink = false;
  while (millis() - inicioLink < ESPERA_LINK_ETHERNET_MS) {
    esp_task_wdt_reset();
    if (ETH.linkUp()) { hayLink = true; break; }
    delay(100);
  }

  if (hayLink) {
    unsigned long inicioIP = millis();
    while (!ethConectado && millis() - inicioIP < ESPERA_IP_ETHERNET_MS) {
      esp_task_wdt_reset();
      delay(100);
    }
  }

  if (!ethConectado) {
    Serial.println(F("AVISO: todavia sin Ethernet. Revisa el cable - se seguira detectando la conexion en segundo plano."));
  }

  clienteHttp.setInsecure();

  Serial.println(F("Listo. Pasa una pulsera/tarjeta NUEVA por el lector para darla de alta..."));
}

void loop() {
  esp_task_wdt_reset();
  procesarLector();
  delay(10);
}
