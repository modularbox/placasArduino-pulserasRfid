/*
  Registro de accesos (estadisticas) - Kincony KC868-A2 (ESP32-S)
  Esto NO abre puertas ni valida acceso: solo registra que persona (por
  su rfid) paso el lector, y cuando, enviandolo a una API remota.

  - Lector de tarjeta/pulsera por UART, por el terminal A+/B- (RS485)
    de la placa, que tras el transceptor RS485 sale en digital normal
    por GPIO35. Detecta SOLO, sin tocar el codigo, cual de los dos
    lectores soportados esta conectado (por si algun dia lo cambian en
    una ubicacion sin poder volver a programar la placa):
      - Lector antiguo: trama binaria de 14 bytes que empieza con 0xA6.
      - R35 (QR+RFID): texto plano terminado en \r\n. Solo nos interesa
        la parte RFID (el UID en hexadecimal, ej. "6A1ADC66") - los QR
        que detecte se descartan, no se guardan ni se envian a ningun
        sitio.
    IMPORTANTE: para que la deteccion automatica funcione, los DOS
    lectores tienen que hablar al MISMO baudrate (ver READER_BAUD). El
    R35 viene de fabrica a 115200 - antes de conectarlo la primera vez,
    hay que bajarlo a 9600 escaneando su codigo QR "R_CMD_BAUD_9600"
    (viene impreso en su manual).
  - Conexion a la API: Ethernet nativo (LAN8720 por RMII) si hay cable,
    o si no, el modem SIM7600 integrado en esta placa (variante V2.6).
    Se decide UNA SOLA VEZ al arrancar (ver setup()): se espera unos
    segundos a ver si hay cable con link fisico; si lo hay, se usa
    Ethernet toda la sesion igual que siempre; si no, se arranca el
    modem y se usa la SIM toda la sesion. No cambia en caliente a medio
    funcionar - encaja con como se despliegan estas placas (cada sitio
    tiene una conexion u otra, no las dos a la vez). Validado con los
    sketches de prueba test_modem_sim7600 y test_https_sim7600 antes de
    tocar este archivo.
    IMPORTANTE: el "apnSim" de mas abajo depende de la SIM/operador de
    CADA placa - hay que confirmarlo (viendo la config ya funcionando en
    un movil con esa misma SIM) antes de desplegar una placa con SIM.
  - CADA lectura se guarda primero en la memoria flash de la placa
    (LittleFS) antes de intentar mandarla - si no hay conexion, si falla
    el envio, o incluso si la placa se reinicia/cuelga a mitad del envio
    (via SIM puede tardar mucho y a veces la placa se ha reiniciado sola
    en pruebas - ver notas de agosto 2026), la lectura no se pierde:
    sigue en la cola y se reintenta sola, sobreviviendo incluso a un
    corte de luz mientras tanto.
  - Esta placa esta pensada para funcionar SOLA, sin que nadie vaya a
    tocarla fisicamente, asi que se recupera sola de los fallos que ya
    hemos visto en pruebas (importante si esta a cientos de km):
      - Si no hay Ethernet Y la SIM tampoco consigue conectar (le pasa a
        este modem de vez en cuando), la placa se reinicia sola sola a
        los pocos segundos y lo reintenta desde cero - no hace falta ir
        a resetearla a mano.
      - Watchdog de 5 minutos: si CUALQUIER otra cosa se queda colgada
        mas tiempo del que deberia (mas que cualquier espera normal de
        red), fuerza un reinicio limpio en vez de dejar la placa
        congelada para siempre sin que nadie se entere.
      - Cada 15 minutos (y justo al arrancar) manda una señal de "sigo
        viva" al panel, reutilizando el mismo endpoint de siempre con un
        rfid reservado ("HEARTBEAT") que nunca puede salir de una pulsera
        real - para poder ver en remoto si una placa lleva tiempo sin dar
        señales, sin tener que ir a verla en persona.
      - GARANTIA DURA (visto en pruebas: la placa se puede quedar "viva"
        pero sin mandar NADA durante horas, sin que salte el watchdog
        normal): si pasan mas de 45 minutos sin conseguir mandar nada con
        exito (ni una lectura ni un heartbeat), se reinicia sola sin mas,
        sea cual sea la causa exacta. No sustituye a arreglar la causa
        real si se identifica, pero garantiza que nunca se quede muerta
        indefinidamente.
  - El ESP32 tiene dos nucleos - todo lo de red (mandar el registro,
    reintentos, heartbeat) corre en una tarea aparte en el nucleo 0
    (ver tareaRed()), mientras que leer el lector sigue en el nucleo 1
    (loop() de siempre) SIN PARAR NUNCA, pase lo que pase con la red. Antes
    todo era secuencial: si el envio por HTTP se quedaba colgado (le pasa
    a la SIM, puede tardar mas de un minuto), el lector se quedaba
    congelado ese rato entero y parecia que "no leia" - con esto ya no
    pasa. Cuando el lector detecta una tarjeta, solo mete el rfid en una
    cola en memoria (xQueueSend) y sigue leyendo al instante; la tarea de
    red la recoge de ahi cuando puede.

  Librerias necesarias (Arduino Library Manager):
    - ArduinoJson        (bblanchon)
    - TinyGSM            (Volodymyr Shymanskyy) - para la SIM
    - GovoroxSSLClient   (govorox) - TLS sobre la SIM (TinyGSM no trae
      soporte HTTPS nativo para el SIM7600)
  ETH.h, WiFi.h y LittleFS.h vienen con el paquete de placas ESP32.

  Placa en el IDE: Herramientas > Placa > ESP32 Arduino > ESP32 Dev Module
*/

#define TINY_GSM_MODEM_SIM7600
#define TINY_GSM_RX_BUFFER 1024 // el default de TinyGSM (64 bytes) se queda
                                // corto para un handshake TLS - tiene que ir
                                // ANTES de incluir TinyGsmClient.h

#include <ETH.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <TinyGsmClient.h>
#include <SSLClient.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <esp_system.h>
#include <esp_task_wdt.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <time.h>
#include <vector>
#include "thingProperties.h" // Arduino Cloud (control/monitorizacion remota) - solo se usa en modo Ethernet, ver setup()/tareaRed()

// ============================= CONFIGURACIÓN =============================

// --- Servidor / API ---
char servidorHost[] = "panel2.modularbox.com";
int  servidorPuerto = 443; // HTTPS
const char* endpointRegistros = "/safey-panel/save-rfid-access";
const char* endpointEstado = "/safey-panel/save-estado-nodo"; // señal de "sigo viva", tabla aparte (rfid_estado)

// ID de esta placa - tiene que coincidir con el `id` (clave primaria)
// de la fila de esta placa en safey_nodos (asi es como el panel
// resuelve el nombre a mostrar - safey_nodos tiene tambien una columna
// llamada "idNodo", pero esa NO existe en producción, es el `id` de
// toda la vida el que hay que usar). CAMBIAR este numero en cada placa
// antes de flashear.
const int ID_NODO = 201; // <-- parque del puente

// --- Ethernet (LAN8720 de la KC868-A2, confirmado en el esquematico oficial) ---
#define ETH_PHY_ADDR   0
#define ETH_PHY_MDC    23
#define ETH_PHY_MDIO   18
#define ETH_PHY_POWER  -1
#define ETH_CLK_MODE   ETH_CLOCK_GPIO17_OUT

// --- Deteccion de Ethernet al arrancar (ver decidirModoConexion()) ---
const unsigned long ESPERA_LINK_ETHERNET_MS = 3000; // cuanto esperar a ver si hay cable fisico
const unsigned long ESPERA_IP_ETHERNET_MS   = 8000; // cuanto esperar despues a que el DHCP de IP

// --- Modem SIM7600 (solo se usa si no hay Ethernet) ---
#define MODEM_RX_PIN 13
#define MODEM_TX_PIN 5
#define MODEM_BAUD   115200
const unsigned long ESPERA_ARRANQUE_MODEM_MS = 20000;
const unsigned long ESPERA_REGISTRO_RED_MS   = 120000;

// Si no hay Ethernet Y la SIM tampoco consigue conectar (le pasa a este
// modem de vez en cuando, ver notas de agosto 2026), la placa NO se debe
// quedar parada para siempre esperando a que alguien vaya fisicamente a
// resetearla - se reinicia sola y lo vuelve a intentar desde cero. Este es
// el tiempo que espera antes de reiniciarse, para no encadenar reinicios
// demasiado rapido.
const unsigned long ESPERA_ANTES_DE_REINICIAR_MS = 60000;

// Cada cuanto manda la placa un "sigo viva" al panel (endpoint y tabla
// dedicados, endpointEstado/rfid_estado - ya no comparte endpoint/tabla
// con las lecturas reales) - para poder ver en remoto si una placa
// lleva tiempo sin dar señales, sin tener que ir a verla en persona.
const unsigned long INTERVALO_HEARTBEAT_MS = 15UL * 60UL * 1000UL; // 15 min

// Ultimo recurso: si algo se queda colgado de verdad en cualquier otro
// sitio del codigo (mas tiempo del que deberia tardar cualquier operacion
// normal, incluidas las esperas de red mas largas), esto fuerza un
// reinicio limpio en vez de dejar la placa congelada para siempre.
const uint32_t WATCHDOG_TIMEOUT_S = 360; // 6 min - por encima de la suma de TODAS las esperas
                                          // normales de arranque (Ethernet+SIM+margen), para
                                          // que nunca salte durante un arranque legitimo aunque
                                          // sea lento

// GARANTIA DURA (agosto 2026): si la placa lleva demasiado tiempo sin
// conseguir mandar NADA con exito (ni una lectura real ni un heartbeat),
// se reinicia sola sin mas - da igual la causa exacta (el modem, un
// socket que no se libera bien, lo que sea). Visto en pruebas reales que
// la placa puede quedarse "viva" pero sin mandar nada durante horas sin
// que el watchdog normal salte (esto cubre ese caso). 45 min da margen de
// sobra a que fallen varios ciclos de heartbeat (cada 15 min) antes de
// darse por vencidos.
const unsigned long MAX_TIEMPO_SIN_EXITO_MS = 45UL * 60UL * 1000UL;

// APN de la SIM de ESTA placa - depende del operador de cada linea, no
// hay un valor universal. Confirmar viendo la config ya funcionando en
// un movil con esa misma SIM (Ajustes > Redes moviles > APN).
const char* apnSim         = "inet"; // Fibrabox (SIM de pruebas) - cambiar por placa/operador real al desplegar
const char* apnSimUsuario  = "";
const char* apnSimPassword = "";

// --- Lector por UART (terminal A+/B- ) ---
#define READER_RX_PIN 35
#define READER_TX_PIN 12   // Pin libre de verdad (34/35 son solo-entrada)
#define READER_BAUD   9600 // OJO: el R35 hay que configurarlo a 9600 (ver arriba), viene a 115200 de fabrica
#define RFID_FRAME_LENGTH 14
#define START_BYTE    0xA6
#define READER_STX_BYTE 0x02 // el R35 antepone un STX al UID de texto antes del \r\n
#define READER_ETX_BYTE 0x03 // y entre lecturas suelta un ETX suelto (y a veces basura) que no forma parte del UID
const unsigned long LECTOR_TEXTO_TIMEOUT_MS = 50; // 1 de 10 unidades probadas no manda ni \r\n ni ETX: si no llega nada mas en este tiempo, se da el UID de texto por completo (~1ms/byte a 9600 baudios, 50ms es mucho margen sin cortar una lectura real a medias)

// --- Cola de reintento en flash ---
#define QUEUE_FILE "/pendientes.jsonl"
const unsigned long INTERVALO_REINTENTO_MS = 10000;

// --- Hora (NTP), solo para poner fecha/hora real en cada registro ---
const char* servidorNTP = "pool.ntp.org";

// ==========================================================================

HardwareSerial ReaderSerial(2);

// --- Ethernet ---
WiFiClientSecure ethClient;

// --- SIM (mux explicito, nunca 0 por defecto - bug real ya cazado en el
// proyecto de albergue: un TinyGsmClient sin mux choca con otros y
// corrompe el estado, crasheando el ESP32) ---
HardwareSerial SerialModem(1);
TinyGsm        modem(SerialModem);
TinyGsmClient  simBaseClient(modem, 1);
SSLClient      simSecureClient(&simBaseClient);

// Se decide UNA VEZ en setup() cual de los dos tubos de red se usa toda
// la sesion - ver decidirModoConexion(). redCliente apunta al que toque
// (ethClient o simSecureClient) - enviarRegistro() habla directamente con
// el (construye y manda el HTTP a mano, ver comentario alli del porque).
bool modoSim = false;
Client* redCliente = nullptr;

// Que lector esta mandando datos ahora mismo - se detecta solo por el
// primer byte de cada mensaje nuevo, ver procesarLector() mas abajo.
enum EstadoLector { LECTOR_IDLE, LECTOR_MODO_BINARIO, LECTOR_MODO_TEXTO };
EstadoLector estadoLector = LECTOR_IDLE;

uint8_t frameBuffer[RFID_FRAME_LENGTH];
size_t frameBufferLen = 0;
String lineaActual = "";
unsigned long ultimoByteLectorTexto = 0; // para el timeout de LECTOR_TEXTO_TIMEOUT_MS

bool ethConectado = false; // SIN "static": KinconyEthConnectionHandler.cpp necesita verla (extern)
static bool simConectado = false;
unsigned long ultimoReintento = 0;
unsigned long ultimoHeartbeat = 0;
unsigned long ultimoExitoRed = 0; // se pone a millis() cada vez que enviarRegistro() consigue un 2xx

// Cola en memoria (no en flash) entre el lector (nucleo 1, loop() de
// siempre) y la tarea de red (nucleo 0, tareaRed()) - el lector solo
// deja aqui el rfid y sigue leyendo, sin esperar nunca a la red.
#define LONGITUD_MAX_RFID_COLA 32
QueueHandle_t colaLecturasRFID = NULL;

// Conexion activa ahora mismo, sea cual sea el modo elegido al arrancar.
bool hayConexion() {
  return modoSim ? simConectado : ethConectado;
}

// --- Arduino Cloud (control/monitorizacion remota) ---
// Solo se activa en modo Ethernet (ver setup()) - el modo SIM con
// TinyGSM no tiene un ConnectionHandler validado todavia, se deja para
// una fase futura para no meter comportamiento sin probar en ese camino.
unsigned long arranqueMs = 0; // fijado en setup(), para la proteccion anti-bucle de onReiniciarChange()
unsigned long ultimaActualizacionCloud = 0;
const unsigned long INTERVALO_ACTUALIZACION_CLOUD_MS = 5000;

// Callback de ArduinoIoTCloud: se llama sola en cuanto detecta que
// `reiniciar` ha cambiado (alguien lo puso a true desde el dashboard).
void onReiniciarChange() {
  if (!reiniciar) return;

  // Proteccion anti-bucle: la nube conserva el ultimo valor que se le
  // mando. Si "true" seguia guardado alli de un reinicio anterior, en
  // cuanto la placa reconecta se lo vuelve a sincronizar - sin esto, la
  // placa se quedaria reiniciandose para siempre (confirmado en pruebas
  // con el sketch piloto test_arduino_cloud_eth). En los primeros 30s
  // tras arrancar, se ignora y se corrige solo, sin reiniciar otra vez.
  if (millis() - arranqueMs < 30000) {
    Serial.println(F(">>> Reinicio ignorado (la placa acaba de arrancar, evitando bucle)"));
    reiniciar = false;
    return;
  }

  Serial.println(F(">>> Reinicio solicitado desde Arduino Cloud..."));
  reiniciar = false;
  ArduinoCloud.update(); // fuerza a mandar el "false" a la nube ANTES de reiniciar
  delay(500); // da tiempo a que el log/estado salga antes de cortar
  ESP.restart();
}

// Cuenta las lineas (registros pendientes) de la cola en flash SIN
// consumirla - a diferencia de procesarColaPendiente(), que la lee,
// borra y reintenta enviar. Esta solo es para informar en Arduino Cloud
// cuantas lecturas llevan acumuladas sin poder mandarse.
int contarLineasCola() {
  if (!LittleFS.exists(QUEUE_FILE)) return 0;
  File f = LittleFS.open(QUEUE_FILE, FILE_READ);
  if (!f) return 0;
  int total = 0;
  while (f.available()) {
    String linea = f.readStringUntil('\n');
    linea.trim();
    if (linea.length() > 0) total++;
  }
  f.close();
  return total;
}

// Texto corto tipo "hace 12s" / "hace 3 min" a partir de una marca de
// millis() - se usa para ultimaLecturaOk, que refleja ultimoExitoRed
// (ultimo envio con exito, sea lectura real o heartbeat).
String haceCuanto(unsigned long marcaMillis) {
  unsigned long transcurridoS = (millis() - marcaMillis) / 1000UL;
  if (transcurridoS < 60) return "hace " + String(transcurridoS) + "s";
  return "hace " + String(transcurridoS / 60) + " min";
}

// Refresca las 4 variables de Arduino Cloud con datos reales de la
// placa - se llama periodicamente desde tareaRed() (solo modo Ethernet).
void actualizarVariablesCloud() {
  estadoConexion = ethConectado ? "Ethernet OK" : "SIN CONEXION";
  ultimaLecturaOk = haceCuanto(ultimoExitoRed);
  lecturasEnCola = contarLineasCola();
}

void onEventoRed(WiFiEvent_t evento) {
  switch (evento) {
    case ARDUINO_EVENT_ETH_GOT_IP:
      Serial.print(F("IP asignada: "));
      Serial.println(ETH.localIP());
      ethConectado = true;
      // Hora LOCAL de España (no UTC) - importante: la base de datos y el
      // panel comparan fechas asumiendo hora local, asi que si aqui se
      // guarda UTC, el filtrado por dia/hora sale descuadrado (visto en
      // agosto 2026). El TZ string de abajo gestiona el cambio de
      // horario de verano/invierno el solo.
      configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", servidorNTP);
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

// Arranca el modem SIM7600, se registra en la red y conecta datos con
// el APN configurado (apnSim). Deja simConectado=true solo si todo el
// proceso termina bien. Tarda bastante mas que Ethernet (modem + red
// movil) - normal, solo pasa una vez al arrancar y solo si no hay cable.
void conectarSim() {
  if (apnSim[0] == '\0') {
    Serial.println(F("ERROR: falta configurar 'apnSim' para esta placa (SIM sin Ethernet)."));
    return;
  }

  SerialModem.begin(MODEM_BAUD, SERIAL_8N1, MODEM_RX_PIN, MODEM_TX_PIN);

  Serial.print(F("Esperando "));
  Serial.print(ESPERA_ARRANQUE_MODEM_MS / 1000);
  Serial.println(F("s a que arranque el modem..."));
  delay(ESPERA_ARRANQUE_MODEM_MS);

  Serial.println(F("Inicializando modem..."));
  if (!modem.init()) {
    Serial.println(F("ERROR: no se pudo inicializar el modem SIM."));
    return;
  }
  Serial.print(F("Modem detectado: "));
  Serial.println(modem.getModemInfo());

  int simStatus = modem.getSimStatus();
  if (simStatus != 1) { // 1 = SIM_READY
    Serial.print(F("ERROR: la SIM no esta lista (estado "));
    Serial.print(simStatus);
    Serial.println(F(")."));
    return;
  }

  Serial.println(F("Buscando red movil..."));
  if (!modem.waitForNetwork(ESPERA_REGISTRO_RED_MS)) {
    Serial.println(F("ERROR: no se registro en la red movil."));
    return;
  }
  Serial.print(F("Registrado. Operador: "));
  Serial.println(modem.getOperator());

  Serial.print(F("Conectando datos con APN \""));
  Serial.print(apnSim);
  Serial.print(F("\"..."));
  if (!modem.gprsConnect(apnSim, apnSimUsuario, apnSimPassword)) {
    Serial.println(F(" ERROR: no se pudo conectar datos moviles (revisa el APN)."));
    return;
  }
  Serial.println(F(" conectado"));
  Serial.print(F("IP asignada: "));
  Serial.println(modem.getLocalIP());

  simConectado = true;
}

// Espera unos segundos a ver si hay cable Ethernet con link fisico y
// llega a coger IP; si no, arranca la SIM en su lugar. Se decide una
// sola vez aqui, no vuelve a cambiar durante el resto de la sesion.
void decidirModoConexion() {
  WiFi.onEvent(onEventoRed);
  Serial.println(F("Comprobando si hay cable Ethernet..."));
  ETH.begin(ETH_PHY_LAN8720, ETH_PHY_ADDR, ETH_PHY_MDC, ETH_PHY_MDIO, ETH_PHY_POWER, ETH_CLK_MODE);

  unsigned long inicioLink = millis();
  bool hayLink = false;
  while (millis() - inicioLink < ESPERA_LINK_ETHERNET_MS) {
    if (ETH.linkUp()) { hayLink = true; break; }
    delay(100);
  }

  if (hayLink) {
    Serial.println(F("Cable detectado, esperando IP por DHCP..."));
    unsigned long inicioIP = millis();
    while (!ethConectado && millis() - inicioIP < ESPERA_IP_ETHERNET_MS) {
      delay(100);
    }
  } else {
    Serial.println(F("No se detecta cable Ethernet."));
  }

  if (ethConectado) {
    Serial.println(F("=== Modo ETHERNET ==="));
    modoSim = false;
    // Sin validar el certificado del servidor (mas simple; ver nota en
    // el mensaje de chat sobre las implicaciones de seguridad de esto).
    ethClient.setInsecure();
    redCliente = &ethClient;
  } else {
    Serial.println(F("=== Sin Ethernet, modo SIM ==="));
    modoSim = true;
    conectarSim();

    if (!simConectado) {
      // Sin Ethernet Y sin SIM: esta placa no tiene ninguna forma de
      // conectarse ahora mismo. En vez de quedarse asi para siempre
      // (habria que ir fisicamente a resetearla), se reinicia sola y lo
      // reintenta desde cero - las lecturas de mientras tanto siguen
      // guardandose en la cola de flash sin perderse (ver registrarLectura()).
      Serial.print(F("ERROR: sin Ethernet y sin SIM. Reiniciando en "));
      Serial.print(ESPERA_ANTES_DE_REINICIAR_MS / 1000);
      Serial.println(F("s para reintentar..."));
      delay(ESPERA_ANTES_DE_REINICIAR_MS);
      ESP.restart();
    }

    simSecureClient.setInsecure();
    simSecureClient.setHandshakeTimeout(30000); // limite explicito - sin esto,
                                                 // una conexion colgada podia
                                                 // tardar mucho mas de lo
                                                 // razonable antes de fallar
    redCliente = &simSecureClient;
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial) { ; }

  imprimirRazonReinicio();

  // API nueva (core ESP32 basado en ESP-IDF 5.x, con struct de config en
  // vez de los dos argumentos sueltos de versiones antiguas). IMPORTANTE:
  // este core trae de fabrica un watchdog YA activo con un timeout mucho
  // mas corto (~10s, visto en pruebas reales) - si no se quita primero,
  // esp_task_wdt_init() falla ("already initialized") y se queda el corto,
  // que salta durante esperas normales (el propio chequeo de Ethernet ya
  // tarda mas de 10s) y deja la placa en un bucle de reinicios sin parar.
  esp_task_wdt_deinit(); // quitar el que venga por defecto, sea cual sea
  esp_task_wdt_config_t configWdt = {
    .timeout_ms = WATCHDOG_TIMEOUT_S * 1000UL,
    .idle_core_mask = 0,
    .trigger_panic = true // reinicia la placa si se dispara
  };
  esp_task_wdt_init(&configWdt);
  esp_task_wdt_add(NULL); // vigila esta misma tarea (loop principal)

  if (!LittleFS.begin(true)) { // true: formatear automaticamente si hace falta
    Serial.println(F("ERROR: no se pudo montar el almacenamiento en flash (LittleFS)"));
  }

  ReaderSerial.begin(READER_BAUD, SERIAL_8N1, READER_RX_PIN, READER_TX_PIN);

  colaLecturasRFID = xQueueCreate(10, LONGITUD_MAX_RFID_COLA); // 10 lecturas de margen, de sobra

  decidirModoConexion(); // deja fijados modoSim/ethConectado/simConectado/redCliente
                          // ANTES de arrancar la tarea de red, para que no la lea a medias

  arranqueMs = millis();
  if (!modoSim) {
    // Arduino Cloud solo en modo Ethernet por ahora (ver comentario junto
    // a arranqueMs mas arriba). ArduinoCloud.update() se llama desde
    // tareaRed(), no desde aqui ni desde loop() - el lector (nucleo 1) no
    // debe depender de esto para nada.
    initProperties();
    ArduinoCloud.begin(ArduinoIoTPreferredConnection);
  }

  xTaskCreatePinnedToCore(
    tareaRed,
    "tareaRed",
    16384, // pila generosa - el handshake TLS (mbedTLS) puede necesitar bastante
           // pila, y una tarea que se queda sin pila puede colgarse o comportarse
           // de forma rara en vez de dar un error claro
    NULL,
    1,     // prioridad
    NULL,  // no hace falta guardar el handle de la tarea
    0      // nucleo 0 - loop() ya usa el nucleo 1 por defecto en Arduino-ESP32
  );

  Serial.println(F("Listo. Esperando lector..."));
}

void loop() {
  esp_task_wdt_reset(); // avisa al watchdog de que seguimos vivos y avanzando
  procesarLector();      // nunca bloquea - todo lo de red vive en tareaRed()
  delay(10);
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

// Devuelve la hora actual en segundos desde 1970 (epoch), pero en HORA
// LOCAL de España, no UTC - importante: la base de datos y el panel
// comparan fechas asumiendo hora local, asi que si aqui se devolviera UTC
// el filtrado por dia/hora del panel sale descuadrado (bug real, visto y
// corregido en agosto 2026). Devuelve 0 si todavia no hay hora fiable
// (por ejemplo, justo al arrancar). Por Ethernet usa NTP (ya sincronizado
// via configTzTime() al conseguir IP, con el TZ de España); por SIM no
// hay NTP posible (el modem no da al ESP32 una ruta TCP/IP propia, solo
// la abstraccion de sockets de TinyGSM), asi que se pide la hora
// directamente a la red movil (AT+CCLK, ya en hora local segun la propia
// red movil - no hace falta convertir nada), que no necesita datos, solo
// estar registrado. IMPORTANTE: la API rechaza un timestamp en 0 como
// "falta ese dato" (comprobado en las pruebas) - si esto devuelve 0, el
// registro se queda en la cola hasta que haya hora valida.
unsigned long marcaDeTiempo() {
  if (modoSim) {
    int anio, mes, dia, hora, minuto, segundo;
    float zonaHoraria; // no se usa: la red movil ya da la hora en local
    if (!modem.getNetworkTime(&anio, &mes, &dia, &hora, &minuto, &segundo, &zonaHoraria)) {
      return 0;
    }
    struct tm t = {0};
    t.tm_year = anio - 1900;
    t.tm_mon  = mes - 1;
    t.tm_mday = dia;
    t.tm_hour = hora;
    t.tm_min  = minuto;
    t.tm_sec  = segundo;
    time_t local = mktime(&t);
    if (local <= 0) return 0;
    return (unsigned long)local;
  }

  time_t ahora;
  time(&ahora);
  if (ahora < 1000000000UL) {
    return 0;
  }
  return (unsigned long)ahora;
}

// El R35 manda texto plano terminado en \r\n: el UID de la tarjeta en
// hexadecimal (ej. "6A1ADC66") si lee una pulsera, o el contenido leido
// si escanea un QR - que no nos interesa. Se acepta como lectura valida
// unicamente una cadena de 8 caracteres hexadecimales (el largo de UID
// visto en las pruebas); todo lo demas (QR u otra cosa) se descarta sin
// guardar ni enviar nada.
bool esUidValido(const String &linea) {
  if (linea.length() != 8) return false;
  for (size_t i = 0; i < linea.length(); i++) {
    if (!isHexadecimalDigit(linea[i])) return false;
  }
  return true;
}

// La base de datos identifica cada pulsera por la trama de 14 bytes
// que manda el lector antiguo, no por el UID de 4 bytes que da el
// R35. Para que el "rfid" enviado sea el mismo pase lo que pase con
// el lector, se reconstruye aqui esa trama a partir del UID del R35:
// cabecera fija + UID (en orden inverso al que da el R35) + 00 00 +
// un byte de checksum (XOR de los 13 bytes anteriores). Formula
// deducida comparando capturas reales de ambos lectores con las
// mismas tarjetas - ver pulseras/README.md.
String reconstruirTramaAntigua(const String &uidR35) {
  uint8_t trama[RFID_FRAME_LENGTH] = {
    0xA6, 0x00, 0x0C, 0x01, 0x40, 0x01, 0x04, // cabecera fija
    0, 0, 0, 0,                               // UID (se rellena abajo)
    0x00, 0x00,                               // constantes
    0                                         // checksum (se calcula abajo)
  };

  for (int i = 0; i < 4; i++) {
    String par = uidR35.substring(i * 2, i * 2 + 2);
    trama[7 + (3 - i)] = (uint8_t)strtol(par.c_str(), nullptr, 16);
  }

  uint8_t xorTotal = 0;
  for (int i = 0; i < RFID_FRAME_LENGTH - 1; i++) {
    xorTotal ^= trama[i];
  }
  trama[RFID_FRAME_LENGTH - 1] = xorTotal;

  return bytesAHex(trama, RFID_FRAME_LENGTH);
}

// No hace falta saber de antemano cual de los dos lectores esta
// conectado: se detecta solo mirando el primer byte de cada mensaje
// nuevo. Si es 0xA6, es una trama binaria del lector antiguo (longitud
// fija, 14 bytes); si es otra cosa, es texto del R35 (se acumula hasta
// el siguiente \r o \n). Requiere que ambos lectores esten al mismo
// baudrate (ver READER_BAUD mas arriba).
// Comprueba/reporta la linea de texto acumulada, la envia si es un UID
// valido, y siempre deja el lector listo para la siguiente lectura.
// Se llama tanto al llegar un \r\n (R35 normal) como por timeout (lector
// sin ningun caracter de fin de linea, ver LECTOR_TEXTO_TIMEOUT_MS).
void finalizarLineaTexto() {
  if (esUidValido(lineaActual)) {
    String rfid = reconstruirTramaAntigua(lineaActual);
    Serial.print(F("[RFID DETECTADO] rfid: "));
    Serial.println(rfid);
    encolarParaRed(rfid);
  } else if (lineaActual.length() > 0) {
    // Volcado en hex para depurar el protocolo del lector nuevo: el
    // Monitor Serie NO dibuja bytes de control no imprimibles (p.ej.
    // un STX 0x02 al principio o un checksum al final), asi que el
    // texto "bonito" puede parecer valido a simple vista aunque
    // lineaActual tenga mas (o menos) bytes de los que se ven.
    Serial.print(F("[DESCARTADO, no es una tarjeta] texto=\""));
    Serial.print(lineaActual);
    Serial.print(F("\" longitud="));
    Serial.print(lineaActual.length());
    Serial.print(F(" bytes="));
    for (size_t i = 0; i < lineaActual.length(); i++) {
      uint8_t c = (uint8_t)lineaActual[i];
      if (c < 0x10) Serial.print('0');
      Serial.print(c, HEX);
      Serial.print(' ');
    }
    Serial.println();
  }
  estadoLector = LECTOR_IDLE;
  lineaActual = "";
}

void procesarLector() {
  while (ReaderSerial.available()) {
    uint8_t b = ReaderSerial.read();
    ultimoByteLectorTexto = millis();

    // El R35 manda, ademas del UID, bytes sueltos de framing/ruido (STX,
    // ETX, y a veces basura) entre lecturas - no forman parte del UID.
    // Un STX SIEMPRE resincroniza la linea de texto (se descarta lo que
    // hubiera a medio acumular, sea ruido o los restos de una lectura
    // anterior), y el ETX se ignora siempre. Ambos se saltan solo si no
    // estamos a mitad de una trama binaria del lector antiguo, donde
    // esos mismos valores de byte si pueden ser datos legitimos.
    if (estadoLector != LECTOR_MODO_BINARIO) {
      if (b == READER_STX_BYTE) {
        estadoLector = LECTOR_MODO_TEXTO;
        lineaActual = "";
        continue;
      }
      if (b == READER_ETX_BYTE) {
        continue;
      }
    }

    if (estadoLector == LECTOR_IDLE) {
      if (b == START_BYTE) {
        estadoLector = LECTOR_MODO_BINARIO;
        frameBuffer[0] = b;
        frameBufferLen = 1;
      } else if (b != '\r' && b != '\n') { // ignora restos de un \r\n anterior
        estadoLector = LECTOR_MODO_TEXTO;
        lineaActual = String((char)b);
      }
      continue;
    }

    if (estadoLector == LECTOR_MODO_BINARIO) {
      frameBuffer[frameBufferLen++] = b;
      if (frameBufferLen >= RFID_FRAME_LENGTH) {
        String rfid = bytesAHex(frameBuffer, RFID_FRAME_LENGTH);
        Serial.print(F("[RFID DETECTADO] rfid: "));
        Serial.println(rfid);
        encolarParaRed(rfid);
        estadoLector = LECTOR_IDLE;
      }
      continue;
    }

    // LECTOR_MODO_TEXTO
    if (b == '\r' || b == '\n') {
      finalizarLineaTexto();
      continue;
    }

    lineaActual += (char)b;
    if (lineaActual.length() > 64) { // proteccion: nunca deberia crecer tanto
      estadoLector = LECTOR_IDLE;
      lineaActual = "";
    }
  }

  // 1 de 10 unidades del R35 probadas no manda ni \r\n ni ETX: el UID se
  // queda acumulado en lineaActual para siempre si solo miramos bytes
  // nuevos. Si llevamos LECTOR_TEXTO_TIMEOUT_MS sin recibir nada mas
  // mientras hay texto a medias, se asume completo y se procesa igual
  // que si hubiera llegado un \r\n.
  if (estadoLector == LECTOR_MODO_TEXTO && lineaActual.length() > 0 &&
      millis() - ultimoByteLectorTexto > LECTOR_TEXTO_TIMEOUT_MS) {
    finalizarLineaTexto();
  }
}

// Deja el rfid en la cola en memoria para que lo recoja la tarea de red -
// no bloquea nunca (por eso el lector nunca se congela esperando a la
// red). Si por lo que sea la cola estuviera llena (no deberia, la tarea
// de red la vacia todo el rato), se descarta esta lectura en concreto -
// mejor eso que congelar el lector.
void encolarParaRed(const String &rfid) {
  if (colaLecturasRFID == NULL) return;
  char buffer[LONGITUD_MAX_RFID_COLA];
  rfid.toCharArray(buffer, sizeof(buffer));
  if (xQueueSend(colaLecturasRFID, buffer, 0) != pdTRUE) {
    Serial.println(F("AVISO: cola de lecturas llena, se descarta esta lectura"));
  }
}

// Todo lo de red (mandar, reintentar, heartbeat) vive aqui, en una tarea
// aparte en el nucleo 0 - el lector (nucleo 1, loop()) nunca espera a
// esto, por lento o colgado que se ponga.
void tareaRed(void *parametro) {
  esp_task_wdt_add(NULL); // esta tarea tambien se vigila a si misma
  ultimoExitoRed = millis(); // arranca el reloj de la garantia dura desde ya

  if (hayConexion()) {
    enviarHeartbeat(); // señal de "acabo de arrancar y estoy conectada"
    ultimoHeartbeat = millis();
  }

  char rfidRecibido[LONGITUD_MAX_RFID_COLA];

  for (;;) {
    esp_task_wdt_reset();

    // GARANTIA DURA: si pasa demasiado tiempo sin exito, reiniciar sin mas
    // (ver comentario de MAX_TIEMPO_SIN_EXITO_MS mas arriba).
    if (millis() - ultimoExitoRed > MAX_TIEMPO_SIN_EXITO_MS) {
      Serial.println(F("ERROR GRAVE: demasiado tiempo sin conseguir mandar nada con exito. Reiniciando..."));
      delay(1000); // dar tiempo a que el log anterior salga por el puerto serie
      ESP.restart();
    }

    if (!modoSim) {
      ArduinoCloud.update();
      if (millis() - ultimaActualizacionCloud > INTERVALO_ACTUALIZACION_CLOUD_MS) {
        ultimaActualizacionCloud = millis();
        actualizarVariablesCloud();
      }
    }

    if (xQueueReceive(colaLecturasRFID, rfidRecibido, pdMS_TO_TICKS(200)) == pdTRUE) {
      registrarLectura(String(rfidRecibido));
    }

    if (hayConexion() && millis() - ultimoReintento > INTERVALO_REINTENTO_MS) {
      ultimoReintento = millis();
      procesarColaPendiente();
    }

    if (hayConexion() && millis() - ultimoHeartbeat > INTERVALO_HEARTBEAT_MS) {
      ultimoHeartbeat = millis();
      enviarHeartbeat();
    }
  }
}

// Guarda el registro en la cola de flash SIEMPRE, antes de intentar nada -
// si la placa se reinicia o se cuelga a mitad del envio (ha pasado, ver
// notas de depuracion de agosto 2026), la lectura no se pierde: ya esta a
// salvo en flash y se reintentara sola. Despues, si hay conexion, se
// intenta mandar ya mismo lo que haya pendiente (reutiliza exactamente la
// misma logica que el reintento periodico de loop(), no hay dos caminos
// distintos para "recien leido" y "pendiente de antes").
void registrarLectura(const String &rfid) {
  StaticJsonDocument<192> doc;
  doc["idNodo"] = ID_NODO;
  doc["rfid"] = rfid;
  doc["timestamp"] = marcaDeTiempo();

  String payload;
  serializeJson(doc, payload);

  encolarRegistro(payload);

  if (hayConexion()) {
    procesarColaPendiente();
  }
}

// Manda una señal de "sigo viva" a un endpoint y una tabla dedicados
// (rfid_estado, vía endpointEstado) - ya NO comparte endpoint ni tabla
// con las lecturas reales. Sirve para poder ver en el panel, en remoto,
// si una placa lleva tiempo sin dar señales - sin tener que ir a verla
// en persona. A propósito NO pasa por la cola de flash (si falla, no
// importa, la siguiente sera dentro de poco - una señal de vida vieja
// reintentada no aporta nada que la siguiente fresca no vaya a decir ya).
void enviarHeartbeat() {
  StaticJsonDocument<64> doc;
  doc["idNodo"] = ID_NODO;

  String payload;
  serializeJson(doc, payload);

  enviarRegistro(payload, endpointEstado);
}

// Hace el POST del registro a la API. Devuelve true solo si respondio
// con un codigo 2xx. Mide el tiempo de CADA paso por separado (conexion
// vs peticion+respuesta) porque hemos visto casos raros donde la placa
// deja de mandar nada durante horas sin explicacion clara.
//
// IMPORTANTE (agosto 2026): esto ya NO usa ArduinoHttpClient para mandar
// la peticion - se vio, con routers 4G de gama domestica (TP-Link Archer
// MR202), que el envio se quedaba colgado justo despues de conectar (~30s
// de escritura + ~30s de lectura = ~61s, timeouts de NetworkClientSecure).
// Sospecha: el router "pierde" la conexion entre los VARIOS envios
// pequeños por separado que hace ArduinoHttpClient (linea de peticion,
// cada cabecera, cuerpo...). Aqui se manda la peticion entera en UN SOLO
// envio (igual que en el sketch de pruebas que si funciono bien), con
// TCP_NODELAY activado para que el propio ESP32 tampoco la retrase.
bool enviarRegistro(const String &payload, const char* endpoint) {
  // Defensivo: por si una conexion anterior quedo a medio cerrar - forzar
  // el cierre antes de intentar una conexion nueva.
  redCliente->stop();

  unsigned long inicioConexion = millis();
  bool conectado = redCliente->connect(servidorHost, servidorPuerto);
  unsigned long msConexion = millis() - inicioConexion;

  if (!conectado) {
    Serial.print(F("enviarRegistro: FALLO al conectar tras "));
    Serial.print(msConexion);
    Serial.println(F("ms"));
    return false;
  }
  // setNoDelay() (desactiva Nagle, para que no se agrupen/retrasen paquetes
  // pequeños) solo existe en la clase concreta de Ethernet, no en la
  // interfaz generica "Client" - por SIM tampoco tiene sentido de verdad
  // (no hay un socket TCP directo, va todo por comandos AT al modem).
  if (!modoSim) {
    ethClient.setNoDelay(true);
  }

  String peticion = String("POST ") + endpoint + " HTTP/1.1\r\n" +
                     "Host: " + servidorHost + "\r\n" +
                     "Content-Type: application/json\r\n" +
                     "Content-Length: " + payload.length() + "\r\n" +
                     "Connection: close\r\n" +
                     "\r\n" + payload;

  unsigned long inicioHttp = millis();
  redCliente->print(peticion); // TODO de una vez, un solo envio

  // Leer la respuesta en crudo, byte a byte, con timeout de inactividad
  // (60s en total como tope, o 15s sin recibir nada nuevo) - y cortar en
  // cuanto el servidor cierre su lado y ya no quede nada mas por leer, en
  // vez de esperar ciegamente el maximo de 15s aunque la respuesta ya
  // haya llegado entera hace rato (mandamos "Connection: close", asi que
  // el servidor cierra el solo al terminar de responder).
  String respuesta;
  respuesta.reserve(256);
  unsigned long ultimoByte = millis();
  while (millis() - inicioHttp < 60000 && millis() - ultimoByte < 15000) {
    if (redCliente->available()) {
      respuesta += (char)redCliente->read();
      ultimoByte = millis();
    } else if (!redCliente->connected()) {
      break; // el servidor ya cerro y no queda nada mas por leer
    } else {
      delay(5);
    }
  }
  redCliente->stop(); // cerrar siempre: si se deja abierta, el siguiente
                       // envio a veces intenta reusar una conexion ya
                       // muerta y se queda colgado hasta expirar
  unsigned long msHttp = millis() - inicioHttp;

  // La primera linea de una respuesta HTTP es "HTTP/1.1 XXX ..." - el
  // codigo son los 3 digitos justo despues del primer espacio.
  int statusCode = -3; // por defecto, como si hubiera dado timeout
  int idxEspacio = respuesta.indexOf(' ');
  if (idxEspacio > 0) {
    statusCode = respuesta.substring(idxEspacio + 1, idxEspacio + 4).toInt();
  }

  Serial.print(F("HTTP status: "));
  Serial.print(statusCode);
  Serial.print(F(" (peticion+respuesta: "));
  Serial.print(msHttp);
  Serial.print(F("ms, "));
  Serial.print(respuesta.length());
  Serial.println(F(" bytes recibidos)"));

  bool exito = statusCode >= 200 && statusCode < 300;
  if (exito) {
    ultimoExitoRed = millis(); // alimenta la garantia dura de tareaRed()
  }
  return exito;
}

// Añade un registro (ya en JSON) al final de la cola en flash, una linea
// por registro.
void encolarRegistro(const String &payload) {
  File f = LittleFS.open(QUEUE_FILE, FILE_APPEND);
  if (!f) {
    Serial.println(F("ERROR: no se pudo abrir la cola en flash"));
    return;
  }
  f.println(payload);
  f.close();
}

// Si un registro se guardo con timestamp=0 (sin hora real disponible en su
// momento - por ejemplo, una lectura justo al arrancar antes de que el
// modem SIM consiguiera hora de red), la API lo rechaza siempre con 400:
// sin esto, se quedaria reintentando para siempre sin exito nunca, cada
// INTERVALO_REINTENTO_MS, indefinidamente. Aqui se le pone la hora actual
// justo antes de reintentar, por si ahora si hay hora real disponible -
// mejor una hora aproximada (la de este reintento) que no poder entregarlo
// jamas.
String repararTimestampSiHaceFalta(const String &payload) {
  StaticJsonDocument<192> doc;
  if (deserializeJson(doc, payload) != DeserializationError::Ok) return payload;

  if (doc["timestamp"].as<unsigned long>() != 0) return payload;

  unsigned long ahora = marcaDeTiempo();
  if (ahora == 0) return payload; // sigue sin haber hora real, se deja igual

  doc["timestamp"] = ahora;
  String reparado;
  serializeJson(doc, reparado);
  return reparado;
}

// Lee todos los registros pendientes de la cola, intenta reenviarlos, y
// vuelve a guardar en la cola solo los que sigan fallando.
void procesarColaPendiente() {
  if (!LittleFS.exists(QUEUE_FILE)) return;

  File f = LittleFS.open(QUEUE_FILE, FILE_READ);
  if (!f) return;

  std::vector<String> pendientes;
  while (f.available()) {
    String linea = f.readStringUntil('\n');
    linea.trim();
    if (linea.length() > 0) pendientes.push_back(linea);
  }
  f.close();

  if (pendientes.empty()) return;

  Serial.print(F("Reintentando enviar "));
  Serial.print(pendientes.size());
  Serial.println(F(" registro(s) pendiente(s)..."));

  LittleFS.remove(QUEUE_FILE);

  for (String &linea : pendientes) {
    linea = repararTimestampSiHaceFalta(linea);
    if (!enviarRegistro(linea, endpointRegistros)) {
      encolarRegistro(linea); // sigue fallando, se queda para el proximo intento
    }
  }
}
