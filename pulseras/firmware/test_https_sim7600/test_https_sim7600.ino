/*
  Sketch de PRUEBA: HTTPS real (TLS) desde el modem SIM7600 de esta placa
  hacia el mismo servidor que ya usa la produccion (panel2.modularbox.com),
  para confirmar que la ruta "por SIM" puede sustituir al Ethernet cuando
  no haya cable.

  TinyGSM NO soporta TLS nativo para el SIM7600 (ya confirmado en el
  proyecto de albergue), asi que aqui se envuelve el TinyGsmClient con la
  libreria SSLClient (govorox), que hace el TLS en el propio ESP32 -
  exactamente el mismo patron "setInsecure()" que ya usa el firmware de
  produccion con WiFiClientSecure sobre Ethernet.

  ANTES DE SUBIR ESTO, instala en el IDE (Herramientas > Gestionar
  Bibliotecas):
    - "GovoroxSSLClient" (OJO: no la que se llama solo "SSLClient", esa
      es de otro autor y no vale para esto)
  Ya deberias tener instaladas TinyGSM y ArduinoHttpClient.

  IMPORTANTE - falta un dato tuyo: pon el APN correcto de la SIM nueva
  ("apn" mas abajo) - no se cual es el operador/plan de esta SIM en
  concreto, dejalo vacio y seguramente no conecte.

  Pines del modem en esta placa ya confirmados (ver test_modem_sim7600):
  RX=13, TX=5, 115200 baudios, sin PWRKEY.

  Como usarlo:
    1. Rellena el APN (y usuario/contraseña si tu operador los pide).
    2. Sube el sketch, abre el Monitor Serie a 115200.
    3. Espera - el registro en red + conexion de datos + handshake TLS
       por modem son mas lentos que por WiFi/Ethernet, puede tardar
       varios minutos la primera vez.
    4. Pegame la salida completa.

  Esto SI manda un registro real a la API (con "placa pruebas" como
  nombre, igual que ya hace el firmware de produccion para probar) - no
  es solo un test de conexion, prueba el camino completo de principio a
  fin.
*/

#define TINY_GSM_MODEM_SIM7600
#define TINY_GSM_RX_BUFFER 1024 // el default de TinyGSM (64 bytes) se queda
                                // corto para un handshake TLS - tiene que ir
                                // ANTES de incluir TinyGsmClient.h

#include <HardwareSerial.h>
#include <TinyGsmClient.h>
#include <SSLClient.h>
#include <ArduinoHttpClient.h>
#include <ArduinoJson.h>
#include <esp_system.h>

// --- Modem (ya confirmados en test_modem_sim7600) ---
#define MODEM_RX_PIN 13
#define MODEM_TX_PIN 5
#define MODEM_BAUD   115200
const unsigned long ESPERA_ARRANQUE_MODEM_MS = 20000;

// --- SIM / APN --- Fibrabox usa su propio APN (confirmado mirando la
// configuracion ya funcionando en un movil con esta misma SIM), no el
// generico de Movistar aunque comparta su red.
const char* apn         = "inet";
const char* apnUsuario  = "";
const char* apnPassword = "";

// --- Servidor real (mismo que usa produccion) ---
char servidorHost[] = "panel2.modularbox.com";
int  servidorPuerto = 443;
const char* endpointRegistros = "/safey-panel/save-rfid-access";
const char* nombrePlaca = "placa pruebas";

void imprimirRazonReinicio() {
  esp_reset_reason_t razon = esp_reset_reason();
  Serial.print(F("Razon del ultimo reinicio: "));
  switch (razon) {
    case ESP_RST_POWERON:   Serial.println(F("POWERON (encendido normal)")); break;
    case ESP_RST_EXT:       Serial.println(F("EXT (pin de reset externo)")); break;
    case ESP_RST_SW:        Serial.println(F("SW (reinicio por software)")); break;
    case ESP_RST_PANIC:     Serial.println(F("PANIC (fallo/excepcion del firmware, ej. Guru Meditation)")); break;
    case ESP_RST_INT_WDT:   Serial.println(F("INT_WDT (watchdog interno)")); break;
    case ESP_RST_TASK_WDT:  Serial.println(F("TASK_WDT (watchdog de tarea, bloqueo)")); break;
    case ESP_RST_WDT:       Serial.println(F("WDT (otro watchdog)")); break;
    case ESP_RST_BROWNOUT:  Serial.println(F("BROWNOUT (caida de tension/alimentacion insuficiente)")); break;
    default:                Serial.println((int)razon); break;
  }
}

HardwareSerial SerialModem(1);
TinyGsm        modem(SerialModem);
TinyGsmClient  baseClient(modem, 1);  // mux EXPLICITO (nunca 0 por defecto - bug ya cazado en albergue)
SSLClient      secureClient(&baseClient);
HttpClient     httpClient(secureClient, servidorHost, servidorPuerto);

void setup() {
  Serial.begin(115200);
  while (!Serial) { ; }

  imprimirRazonReinicio();

  if (apn[0] == '\0') {
    Serial.println(F("ERROR: falta rellenar el APN de la SIM nueva (variable 'apn' arriba)."));
    return;
  }

  Serial.println(F("=== Prueba de HTTPS real por SIM (SIM7600 + SSLClient) ==="));

  SerialModem.begin(MODEM_BAUD, SERIAL_8N1, MODEM_RX_PIN, MODEM_TX_PIN);

  Serial.print(F("Esperando "));
  Serial.print(ESPERA_ARRANQUE_MODEM_MS / 1000);
  Serial.println(F("s a que arranque el modem..."));
  delay(ESPERA_ARRANQUE_MODEM_MS);

  Serial.println(F("Inicializando modem..."));
  if (!modem.init()) {
    Serial.println(F("ERROR: no se pudo inicializar el modem (init fallo)."));
    Serial.println(F("Prueba a cortar la corriente de la placa por completo y reintentar."));
    return;
  }
  Serial.print(F("Modem detectado: "));
  Serial.println(modem.getModemInfo());

  int simStatus = modem.getSimStatus();
  Serial.print(F("Estado de la SIM: "));
  Serial.println(simStatus); // 1=SIM_READY esperado (SIM sin PIN)
  if (simStatus != 1) {
    Serial.println(F("ERROR: la SIM no esta lista (esperabamos SIM_READY=1, sin PIN)."));
    return;
  }

  Serial.println(F("Buscando red (hasta 120s, puede tardar)..."));
  if (!modem.waitForNetwork(120000UL)) {
    Serial.println(F("ERROR: no se registro en la red tras 120s."));
    Serial.println(F("Revisa cobertura/antena o si esta SIM tiene plan de datos activo."));
    return;
  }
  Serial.print(F("Registrado. Operador: "));
  Serial.println(modem.getOperator());
  Serial.print(F("CSQ (0-31, mas alto mejor): "));
  Serial.println(modem.getSignalQuality());

  Serial.print(F("Conectando datos moviles con APN \""));
  Serial.print(apn);
  Serial.print(F("\"..."));
  if (!modem.gprsConnect(apn, apnUsuario, apnPassword)) {
    Serial.println(F(" ERROR: no se pudo conectar (revisa el APN de esta SIM)."));
    return;
  }
  Serial.println(F(" conectado"));
  Serial.print(F("IP asignada: "));
  Serial.println(modem.getLocalIP());

  secureClient.setInsecure();              // igual que WiFiClientSecure.setInsecure() en Ethernet
  secureClient.setHandshakeTimeout(30000); // el modem por AT es mas lento que WiFi/Ethernet

  // Prueba de CONTROL: socket TCP en crudo (sin TLS, sin DNS - IP directa)
  // contra un servidor publico de sobra conocido (Cloudflare), para saber
  // si esta SIM tiene salida real a internet en absoluto, antes de seguir
  // mirando panel2.modularbox.com en concreto. Mux 2, explicito y distinto
  // del mux 1 de baseClient - nunca dejar el mux por defecto (0), es el
  // bug que ya nos crasheo el ESP32 en el proyecto de albergue.
  Serial.println();
  Serial.print(F("[CONTROL] Probando socket TCP en crudo a 1.1.1.1:443 (Cloudflare, IP directa)..."));
  TinyGsmClient controlClient(modem, 2);
  unsigned long inicioControl = millis();
  bool controlOk = controlClient.connect("1.1.1.1", 443);
  unsigned long duracionControl = millis() - inicioControl;
  if (controlOk) {
    Serial.print(F(" CONECTADO en "));
    Serial.print(duracionControl);
    Serial.println(F("ms -> esta SIM SI tiene salida real a internet"));
    controlClient.stop();
  } else {
    Serial.print(F(" FALLO tras "));
    Serial.print(duracionControl);
    Serial.println(F("ms -> esta SIM NO tiene salida real a internet (no es un problema de panel2.modularbox.com en concreto)"));
  }

  // Paso diagnostico: medir SOLO el TCP+TLS por separado, antes de meter
  // la parte HTTP - asi sabemos si el atasco esta aqui o mas adelante.
  Serial.println();
  Serial.print(F("Conectando (TCP+TLS) a "));
  Serial.print(servidorHost);
  Serial.print(F(":"));
  Serial.print(servidorPuerto);
  Serial.print(F("..."));
  unsigned long inicioConexion = millis();
  bool conectado = secureClient.connect(servidorHost, servidorPuerto);
  unsigned long duracionConexion = millis() - inicioConexion;
  if (conectado) {
    Serial.print(F(" CONECTADO en "));
    Serial.print(duracionConexion);
    Serial.println(F("ms"));
  } else {
    Serial.print(F(" FALLO tras "));
    Serial.print(duracionConexion);
    Serial.println(F("ms - el problema esta en el TCP/TLS, no llega a mandar el HTTP"));
    return;
  }

  StaticJsonDocument<192> doc;
  doc["placa"] = nombrePlaca;
  doc["rfid"] = "0000000000000000000000000000"; // valor de prueba, no es una tarjeta real
  doc["timestamp"] = 1700000000; // valor de prueba pero distinto de 0 - un 0 puede
                                  // interpretarse como "dato ausente" en el backend (JS)
  String payload;
  serializeJson(doc, payload);

  // Diagnostico: mandar la peticion HTTP a mano, directamente por el
  // socket TLS ya conectado (sin ArduinoHttpClient de por medio), y leer
  // byte a byte lo que vaya llegando durante 60s. Si tampoco llega nada
  // asi, el problema no es de la libreria HTTP, es mas abajo (SSLClient
  // o el propio TinyGsmClient no estan entregando los datos de vuelta).
  Serial.println();
  Serial.print(F("Mandando peticion HTTP en crudo a "));
  Serial.print(servidorHost);
  Serial.println(endpointRegistros);

  String peticion = String("POST ") + endpointRegistros + " HTTP/1.1\r\n" +
                     "Host: " + servidorHost + "\r\n" +
                     "Content-Type: application/json\r\n" +
                     "Content-Length: " + payload.length() + "\r\n" +
                     "Connection: close\r\n" +
                     "\r\n" + payload;

  unsigned long inicio = millis();
  secureClient.print(peticion);

  Serial.println(F("Peticion mandada, leyendo respuesta byte a byte (60s max, se para antes si deja de llegar algo)..."));
  String recibido = "";
  unsigned long ultimoByte = millis();
  while (millis() - inicio < 60000 && (millis() - ultimoByte < 10000)) {
    if (secureClient.available()) {
      char c = secureClient.read();
      recibido += c;
      ultimoByte = millis();
    } else {
      delay(20);
    }
  }

  Serial.print(F("Tardo "));
  Serial.print(millis() - inicio);
  Serial.println(F("ms"));
  Serial.print(F("Bytes recibidos: "));
  Serial.println(recibido.length());
  Serial.println(F("--- Respuesta en crudo ---"));
  Serial.println(recibido);
  Serial.println(F("--- fin de la respuesta ---"));
  secureClient.stop();

  if (recibido.length() > 0) {
    Serial.println(F("=== Llego algo de vuelta - el canal SI entrega datos ==="));
  } else {
    Serial.println(F("=== NADA recibido - el problema esta en la lectura por debajo de HTTP ==="));
  }
}

void loop() {
  // Prueba puntual, no hace falta repetir nada.
}
