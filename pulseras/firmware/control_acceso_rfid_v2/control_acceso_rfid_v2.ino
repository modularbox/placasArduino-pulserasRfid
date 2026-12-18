/*
  Registro de accesos (estadisticas) - Kincony KC868-A2 (ESP32-S)

  VERSION 2 (17/12/2026). Que cambia respecto a control_acceso_rfid.ino:
    - Una lectura solo se borra de la memoria cuando la API la confirma.
      Antes se borraban todas antes de enviarlas: con el router encendido
      pero sin internet, la placa se reiniciaba y se perdian.
    - Caben 100 lecturas seguidas en espera (antes 10) y cada una lleva la
      hora a la que paso la persona, no la hora a la que se pudo enviar.
    - El lector funciona desde que se enciende la placa, aunque el router
      tarde en arrancar. Con cable, espera al router hasta 90 s.
    - Por SIM la hora sale bien (salia 1 h adelantada; 2 h en verano).
    - Al arrancar dice por el Monitor Serie que ubicacion es esta placa,
      y en Arduino Cloud la variable estadoConexion tambien lo dice.
    - Si la pulsera se queda cerca del lector, ya no se apunta 3 o 4 veces:
      la misma pulsera en el mismo lector antes de 30 s es el mismo paso.
    - Tras actualizarla por Arduino Cloud, si la version nueva no consigue
      conectar con Arduino Cloud en 30 min (o se reinicia antes), la placa
      vuelve sola a la version anterior. Ver PLAZO_CONFIRMAR_VERSION_MS.
    - El mismo archivo vale para el editor web de Arduino Cloud (nucleo
      ESP32 2.0.x, actualizacion por internet) y para el IDE local
      (nucleo 3.x, por USB). Ver CON_SIM.

  COMO ACTUALIZAR UNA PLACA POR ARDUINO CLOUD (las 10 de Pescueza):
    1. Abrir el sketch de la Thing de ESA placa (cada placa tiene la suya,
       con sus propias claves: no copiar claves de otra).
    2. Sustituir el contenido del .ino por este archivo entero.
    3. Cambiar ID_NODO por el de esa placa (lista NODOS de mas abajo).
    4. Dejar CON_SIM en 0 y subir.
    5. Comprobar en Arduino Cloud que vuelve a salir conectada y que
       estadoConexion dice el numero y el nombre del sitio correctos.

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
    - ArduinoIoTCloud + Arduino_ConnectionHandler (Arduino Cloud)
    - Solo con CON_SIM 1:
      - TinyGSM          (Volodymyr Shymanskyy) - para la SIM
      - GovoroxSSLClient (govorox) - TLS sobre la SIM (TinyGSM no trae
        soporte HTTPS nativo para el SIM7600)
  ETH.h, WiFi.h y LittleFS.h vienen con el paquete de placas ESP32.

  Placa en el IDE: Herramientas > Placa > ESP32 Arduino > ESP32 Dev Module
*/

// 0 = solo cable Ethernet: lo que llevan las placas de Pescueza y lo unico
//     que compila en el editor web de Arduino Cloud (alli hay dos librerias
//     con el mismo SSLClient.h y elige la que no es).
// 1 = cable y, si no hay cable, la SIM. Solo desde el IDE local, por USB.
#define CON_SIM 0

#if CON_SIM
#define TINY_GSM_MODEM_SIM7600
#define TINY_GSM_RX_BUFFER 1024 // el default de TinyGSM (64 bytes) se queda
                                // corto para un handshake TLS - tiene que ir
                                // ANTES de incluir TinyGsmClient.h
#endif

#include <esp_arduino_version.h>
#include <ETH.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#if CON_SIM
#include <TinyGsmClient.h>
#include <SSLClient.h>
#endif
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <esp_system.h>
#include <esp_ota_ops.h>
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
const char* endpointEstado = "/safey-panel/save-estado-nodo"; // señal de "sigo viva", tabla aparte (nodo_estado)

// ID de esta placa - tiene que coincidir con el `id` (clave primaria)
// de la fila de esta placa en safey_nodos (asi es como el panel
// resuelve el nombre a mostrar - safey_nodos tiene tambien una columna
// llamada "idNodo", pero esa NO existe en producción, es el `id` de
// toda la vida el que hay que usar). CAMBIAR este numero en cada placa
// antes de flashear.
const int ID_NODO = 201; // <-- CAMBIAR EN CADA PLACA, con el numero de esta lista

struct NodoConocido { int id; const char* nombre; };
const NodoConocido NODOS[] = {
  {200, "TRAKING PESCUEZA (sin placa: solo para pruebas)"},
  {201, "CONSULTORIO MEDICO"},
  {202, "CASA DE LA CULTURA"},
  {203, "AYUNTAMIENTO"},
  {204, "IGLESIA"},
  {205, "SALA VELATORIO"},
  {206, "CEMENTERIO"},
  {207, "PARQUE DE LA LAGUNA"},
  {208, "PISTAS DEPORTIVAS"},
  {209, "PARQUE DEL PUENTE"},
  {210, "ALBERGUE"},
};

// --- Ethernet (LAN8720 de la KC868-A2, confirmado en el esquematico oficial) ---
#define ETH_PHY_ADDR   0
#define ETH_PHY_MDC    23
#define ETH_PHY_MDIO   18
#define ETH_PHY_POWER  -1
#define ETH_CLK_MODE   ETH_CLOCK_GPIO17_OUT

// --- Deteccion de Ethernet al arrancar (ver decidirModoConexion()) ---
const unsigned long ESPERA_LINK_ETHERNET_MS = 5000;  // cuanto esperar a ver si hay cable fisico
const unsigned long ESPERA_IP_ETHERNET_MS   = 90000; // cuanto esperar despues a que el DHCP de IP: tras un corte de luz, un router 4G tarda mas de un minuto en arrancar

#if CON_SIM
// --- Modem SIM7600 (solo se usa si no hay Ethernet) ---
#define MODEM_RX_PIN 13
#define MODEM_TX_PIN 5
#define MODEM_BAUD   115200
const unsigned long ESPERA_ARRANQUE_MODEM_MS = 20000;
const unsigned long ESPERA_REGISTRO_RED_MS   = 120000;
#endif

// Si no hay Ethernet Y la SIM tampoco consigue conectar (le pasa a este
// modem de vez en cuando, ver notas de agosto 2026), la placa NO se debe
// quedar parada para siempre esperando a que alguien vaya fisicamente a
// resetearla - se reinicia sola y lo vuelve a intentar desde cero. Este es
// el tiempo que espera antes de reiniciarse, para no encadenar reinicios
// demasiado rapido.
const unsigned long ESPERA_ANTES_DE_REINICIAR_MS = 60000;

// Cada cuanto manda la placa un "sigo viva" al panel (endpoint y tabla
// dedicados, endpointEstado/nodo_estado - ya no comparte endpoint/tabla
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

#if CON_SIM
// APN de la SIM de ESTA placa - depende del operador de cada linea, no
// hay un valor universal. Confirmar viendo la config ya funcionando en
// un movil con esa misma SIM (Ajustes > Redes moviles > APN).
const char* apnSim         = "inet"; // Fibrabox (SIM de pruebas) - cambiar por placa/operador real al desplegar
const char* apnSimUsuario  = "";
const char* apnSimPassword = "";
#endif

// --- Lector por UART (terminal A+/B- ) ---
#define READER_RX_PIN 35
#define READER_TX_PIN 12   // Pin libre de verdad (34/35 son solo-entrada)
#define READER_BAUD   9600 // OJO: el R35 hay que configurarlo a 9600 (ver arriba), viene a 115200 de fabrica
#define RFID_FRAME_LENGTH 14
#define START_BYTE    0xA6
#define READER_STX_BYTE 0x02 // el R35 antepone un STX al UID de texto antes del \r\n
#define READER_ETX_BYTE 0x03 // y entre lecturas suelta un ETX suelto (y a veces basura) que no forma parte del UID
const unsigned long LECTOR_TEXTO_TIMEOUT_MS = 50; // 1 de 10 unidades probadas no manda ni \r\n ni ETX: si no llega nada mas en este tiempo, se da el UID de texto por completo (~1ms/byte a 9600 baudios, 50ms es mucho margen sin cortar una lectura real a medias)

const unsigned long LECTOR_BINARIO_TIMEOUT_MS = 100; // una trama entera son ~15ms

// --- Cola de reintento en flash ---
#define QUEUE_FILE "/pendientes.jsonl"
#define QUEUE_FILE_NUEVA "/pendientes.tmp"
const unsigned long INTERVALO_REINTENTO_MS = 10000;
const size_t MAX_ENVIOS_POR_TANDA = 10;

// --- Codigos de enviarRegistro() cuando no hay respuesta de la API ---
const int SIN_CONEXION = -1;
const int SIN_RESPUESTA = -3;

// --- Hora (NTP), solo para poner fecha/hora real en cada registro ---
const char* servidorNTP = "pool.ntp.org";
const char* servidorNTP2 = "time.google.com";
const char* servidorNTP3 = "time.cloudflare.com";
const char* zonaHorariaEspana = "CET-1CEST,M3.5.0,M10.5.0/3";
const time_t HORA_MINIMA = 1767225600; // 01/01/2026
const time_t HORA_MAXIMA = 2082758400; // 01/01/2036
const unsigned long INTERVALO_HORA_SIM_MS = 6UL * 60UL * 60UL * 1000UL;

// ==========================================================================

HardwareSerial ReaderSerial(2);

// --- Ethernet ---
WiFiClientSecure ethClient;

#if CON_SIM
// --- SIM (mux explicito, nunca 0 por defecto - bug real ya cazado en el
// proyecto de albergue: un TinyGsmClient sin mux choca con otros y
// corrompe el estado, crasheando el ESP32) ---
HardwareSerial SerialModem(1);
TinyGsm        modem(SerialModem);
TinyGsmClient  simBaseClient(modem, 1);
SSLClient      simSecureClient(&simBaseClient);
#endif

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
unsigned long ultimoHeartbeat = 0;
unsigned long ultimoExitoRed = 0; // se pone a millis() cada vez que enviarRegistro() consigue un 2xx

// Cola en memoria (no en flash) entre el lector (nucleo 1, loop() de
// siempre) y la tarea de red (nucleo 0, tareaRed()) - el lector solo
// deja aqui el rfid y sigue leyendo, sin esperar nunca a la red.
#define LONGITUD_MAX_RFID_COLA 32
struct LecturaCola {
  char rfid[LONGITUD_MAX_RFID_COLA];
  uint32_t hora;     // epoch en el momento de pasar la pulsera, 0 si el reloj aun no estaba en hora
  uint32_t msLectura; // millis() de ese momento, para calcular la hora despues si hora == 0
};
const int MAX_LECTURAS_EN_COLA = 100;
QueueHandle_t colaLecturasRFID = NULL;

uint32_t idArranque = 0;      // distinto en cada encendido: el msLectura guardado solo vale en el suyo
bool hayPendientes = true;    // puede haber lecturas en flash por enviar (de antes de un reinicio tambien)
unsigned long proximoEnvio = 0;
unsigned long ultimaHoraSim = 0;

// Conexion activa ahora mismo, sea cual sea el modo elegido al arrancar.
bool hayConexion() {
  return modoSim ? simConectado : ethConectado;
}

// --- Arduino Cloud (control/monitorizacion remota y actualizaciones) ---
// En todas las placas, cada una con su propio device. Solo en modo
// Ethernet (ver setup()) - el modo SIM con TinyGSM no tiene un
// ConnectionHandler validado todavia.
unsigned long arranqueMs = 0; // fijado en setup(), para la proteccion anti-bucle de onReiniciarChange()
unsigned long ultimaActualizacionCloud = 0;
const unsigned long INTERVALO_ACTUALIZACION_CLOUD_MS = 5000;

// --- Red de seguridad al actualizar por internet ---
// Tras una actualizacion por Arduino Cloud, esta version no se da por buena
// hasta que consigue conectar con Arduino Cloud (por SIM, hasta que manda
// algo a la API). Si antes se reinicia, por lo que sea, o no lo consigue en
// PLAZO_CONFIRMAR_VERSION_MS, la placa vuelve sola a la version anterior,
// la que si conectaba: nunca se queda sin poder actualizarse a distancia.
// Lo hace el arranque del ESP32 (los dos nucleos lo traen activado). Si la
// placa se ha grabado por USB, no hay nada que confirmar y esto no hace nada.
const unsigned long PLAZO_CONFIRMAR_VERSION_MS = 30UL * 60UL * 1000UL;
bool versionPorConfirmar = false;

// El nucleo la llama al arrancar: true = esta version decide cuando se da
// por buena (si no, el nucleo la da por buena nada mas arrancar).
extern "C" bool verifyRollbackLater() { return true; }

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
// consumirla. Solo es para informar en Arduino Cloud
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
  // Con el numero y el nombre del sitio: asi se ve desde Arduino Cloud si a
  // esta placa se le puso el ID_NODO equivocado.
  estadoConexion = String(ID_NODO) + " " + nombreDeEstaPlaca() +
                   (ethConectado ? " - Ethernet OK" : " - SIN CONEXION");
  ultimaLecturaOk = haceCuanto(ultimoExitoRed);
  lecturasEnCola = contarLineasCola();
}

void onEventoRed(WiFiEvent_t evento) {
  switch (evento) {
    case ARDUINO_EVENT_ETH_GOT_IP:
      Serial.print(F("IP asignada: "));
      Serial.println(ETH.localIP());
      ethConectado = true;
      configTzTime(zonaHorariaEspana, servidorNTP, servidorNTP2, servidorNTP3);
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

#if CON_SIM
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
  esperarLeyendo(ESPERA_ARRANQUE_MODEM_MS, true);
  if (ethConectado) return; // el router ha arrancado entretanto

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
  ponerHoraDesdeSim();
}
#endif

// Como delay(), pero sin dejar de leer pulseras. Con cortarConEthernet,
// termina en cuanto el cable de red consigue IP.
void esperarLeyendo(unsigned long ms, bool cortarConEthernet) {
  unsigned long inicio = millis();
  while (millis() - inicio < ms && !(cortarConEthernet && ethConectado)) {
    esp_task_wdt_reset();
    procesarLector();
    delay(10);
  }
}

// Espera unos segundos a ver si hay cable Ethernet con link fisico y
// llega a coger IP; si no, arranca la SIM en su lugar (solo con CON_SIM).
// Se decide una sola vez aqui, no vuelve a cambiar durante la sesion.
void decidirModoConexion() {
  WiFi.onEvent(onEventoRed);
  Serial.println(F("Comprobando si hay cable Ethernet..."));
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ETH.begin(ETH_PHY_LAN8720, ETH_PHY_ADDR, ETH_PHY_MDC, ETH_PHY_MDIO, ETH_PHY_POWER, ETH_CLK_MODE);
#else
  // Nucleo 2.x (editor web de Arduino Cloud): mismos datos, otro orden
  ETH.begin(ETH_PHY_ADDR, ETH_PHY_POWER, ETH_PHY_MDC, ETH_PHY_MDIO, ETH_PHY_LAN8720, ETH_CLK_MODE);
#endif

  unsigned long inicioLink = millis();
  bool hayLink = false;
  while (!hayLink && millis() - inicioLink < ESPERA_LINK_ETHERNET_MS) {
    hayLink = ETH.linkUp();
    esperarLeyendo(100, true);
  }

  if (hayLink) {
    Serial.println(F("Cable detectado, esperando IP por DHCP..."));
    esperarLeyendo(ESPERA_IP_ETHERNET_MS, true);
  } else {
    Serial.println(F("No se detecta cable Ethernet."));
  }

  if (!ethConectado) {
#if CON_SIM
    Serial.println(F("=== Sin Ethernet, modo SIM ==="));
    modoSim = true;
    conectarSim();

    if (simConectado) {
      simSecureClient.setInsecure();
      simSecureClient.setHandshakeTimeout(30); // en SEGUNDOS: sin un limite, una conexion colgada no falla nunca
      redCliente = &simSecureClient;
      return;
    }
    Serial.print(F("ERROR: sin Ethernet y sin SIM. Reiniciando en "));
#else
    Serial.print(F("ERROR: sin Ethernet. Reiniciando en "));
#endif

    // Sin conexion no hay forma de mandar nada ahora mismo. Se espera un
    // poco, por si el router aun esta arrancando; si tampoco, se reinicia
    // sola y lo reintenta desde cero, con lo leido a salvo en la flash.
    Serial.print(ESPERA_ANTES_DE_REINICIAR_MS / 1000);
    Serial.println(F("s para reintentar..."));
    esperarLeyendo(ESPERA_ANTES_DE_REINICIAR_MS, true);
    if (!ethConectado) {
      guardarLecturasNuevas();
      ESP.restart();
    }
  }

  Serial.println(F("=== Modo ETHERNET ==="));
  modoSim = false;
  // Sin validar el certificado del servidor (mas simple; ver nota en
  // el mensaje de chat sobre las implicaciones de seguridad de esto).
  ethClient.setInsecure();
  ethClient.setHandshakeTimeout(30); // en segundos
  redCliente = &ethClient;
}

const char* nombreDeEstaPlaca() {
  for (const NodoConocido &n : NODOS) {
    if (n.id == ID_NODO) return n.nombre;
  }
  return "NODO QUE NO ESTA EN LA LISTA, revisa ID_NODO";
}

void imprimirUbicacion() {
  Serial.print(F(">>> ESTA PLACA ES: "));
  Serial.print(ID_NODO);
  Serial.print(F(" - "));
  Serial.println(nombreDeEstaPlaca());
}

// Al arrancar: ¿es esta una version recien llegada por internet?
void comprobarVersionNueva() {
  const esp_partition_t *actual = esp_ota_get_running_partition();
  esp_ota_img_states_t estado;
  if (actual != NULL && esp_ota_get_state_partition(actual, &estado) == ESP_OK &&
      estado == ESP_OTA_IMG_PENDING_VERIFY) {
    versionPorConfirmar = true;
    Serial.println(F("Version recien actualizada: se dara por buena al conectar con Arduino Cloud"));
  }
}

// Desde tareaRed(): da por buena la version nueva o vuelve a la anterior.
void confirmarVersionSiToca() {
  if (!versionPorConfirmar) return;
  bool conecta = modoSim ? ultimoExitoRed != 0 : ArduinoCloud.connected();
  if (conecta) {
    versionPorConfirmar = false;
    esp_ota_mark_app_valid_cancel_rollback();
    Serial.println(F("Version nueva confirmada"));
  } else if (millis() > PLAZO_CONFIRMAR_VERSION_MS) {
    versionPorConfirmar = false; // si no hay version anterior a la que volver, se sigue con esta
    Serial.println(F("La version nueva no conecta con Arduino Cloud: se vuelve a la anterior"));
    guardarLecturasNuevas();
    esp_ota_mark_app_invalid_rollback_and_reboot();
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial) { ; }

  imprimirRazonReinicio();
  imprimirUbicacion();
  comprobarVersionNueva();
  idArranque = esp_random();

  // API nueva (core ESP32 basado en ESP-IDF 5.x, con struct de config en
  // vez de los dos argumentos sueltos de versiones antiguas). IMPORTANTE:
  // este core trae de fabrica un watchdog YA activo con un timeout mucho
  // mas corto (~10s, visto en pruebas reales) - si no se quita primero,
  // esp_task_wdt_init() falla ("already initialized") y se queda el corto,
  // que salta durante esperas normales (el propio chequeo de Ethernet ya
  // tarda mas de 10s) y deja la placa en un bucle de reinicios sin parar.
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  esp_task_wdt_deinit(); // quitar el que venga por defecto, sea cual sea
  esp_task_wdt_config_t configWdt = {
    .timeout_ms = WATCHDOG_TIMEOUT_S * 1000UL,
    .idle_core_mask = 0,
    .trigger_panic = true // reinicia la placa si se dispara
  };
  esp_task_wdt_init(&configWdt);
#else
  // Nucleo 2.x (editor web de Arduino Cloud): API antigua del watchdog, 2
  // argumentos sueltos; si ya estaba activo, solo le cambia el tiempo.
  esp_task_wdt_init(WATCHDOG_TIMEOUT_S, true);
#endif
  esp_task_wdt_add(NULL); // vigila esta misma tarea (loop principal)

  if (!LittleFS.begin(true)) { // true: formatear automaticamente si hace falta
    Serial.println(F("ERROR: no se pudo montar el almacenamiento en flash (LittleFS)"));
  }
  LittleFS.remove(QUEUE_FILE_NUEVA); // resto de un apagon a mitad de escritura: la cola buena es la otra

  ReaderSerial.begin(READER_BAUD, SERIAL_8N1, READER_RX_PIN, READER_TX_PIN);

  colaLecturasRFID = xQueueCreate(MAX_LECTURAS_EN_COLA, sizeof(LecturaCola));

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

// Hora actual en segundos desde 1970 (epoch, UTC): la API la convierte a
// hora de España al guardarla. Devuelve 0 si el reloj aun no esta en hora
// (recien encendida). IMPORTANTE: la API rechaza un timestamp en 0.
// Por Ethernet el reloj se pone solo por NTP; por SIM, ponerHoraDesdeSim().
unsigned long marcaDeTiempo() {
  time_t ahora;
  time(&ahora);
  return ahora > HORA_MINIMA && ahora < HORA_MAXIMA ? (unsigned long)ahora : 0;
}

// Por SIM no hay NTP (el modem no da al ESP32 una ruta TCP/IP propia): se
// pide la hora a la red movil, que la da en hora de España, y se pone con
// ella el reloj de la placa.
#if CON_SIM
void ponerHoraDesdeSim() {
  ultimaHoraSim = millis();
  int anio, mes, dia, hora, minuto, segundo;
  float zonaHoraria;
  if (!modem.getNetworkTime(&anio, &mes, &dia, &hora, &minuto, &segundo, &zonaHoraria)) return;

  setenv("TZ", zonaHorariaEspana, 1);
  tzset();
  struct tm t = {0};
  t.tm_year = anio - 1900;
  t.tm_mon  = mes - 1;
  t.tm_mday = dia;
  t.tm_hour = hora;
  t.tm_min  = minuto;
  t.tm_sec  = segundo;
  t.tm_isdst = -1; // que decida la zona horaria si es horario de verano
  time_t epoch = mktime(&t);
  if (epoch < HORA_MINIMA || epoch > HORA_MAXIMA) return; // el modem aun no tiene la hora de la red
  struct timeval tv = {epoch, 0};
  settimeofday(&tv, NULL);
}
#endif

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

  // Trama binaria a medias: era un byte suelto de ruido igual al de inicio.
  // Sin esto se tragaba las lecturas siguientes hasta juntar 14 bytes.
  if (estadoLector == LECTOR_MODO_BINARIO && millis() - ultimoByteLectorTexto > LECTOR_BINARIO_TIMEOUT_MS) {
    estadoLector = LECTOR_IDLE;
  }
}

// Deja el rfid en la cola en memoria para que lo recoja la tarea de red -
// no bloquea nunca (por eso el lector nunca se congela esperando a la
// red). Si por lo que sea la cola estuviera llena (no deberia, la tarea
// de red la vacia todo el rato), se descarta esta lectura en concreto -
// mejor eso que congelar el lector.
// Mientras la pulsera sigue cerca, el lector la vuelve a leer cada 1-2 s
// (visto en las pruebas: 4 veces en 15 s en la Casa de la Cultura): la
// misma pulsera otra vez en este lector antes de VENTANA_REPETIDA_MS es el
// mismo paso y no se apunta. Se recuerdan las ultimas pulseras distintas.
const unsigned long VENTANA_REPETIDA_MS = 30000;
const int RECIENTES = 16;
String rfidReciente[RECIENTES];
unsigned long msReciente[RECIENTES];
int siguienteReciente = 0;

bool esRepeticion(const String &rfid) {
  unsigned long ahora = millis();
  for (int i = 0; i < RECIENTES; i++) {
    if (rfidReciente[i] == rfid && ahora - msReciente[i] < VENTANA_REPETIDA_MS) {
      msReciente[i] = ahora; // mientras siga pegada al lector, sigue siendo el mismo paso
      return true;
    }
  }
  rfidReciente[siguienteReciente] = rfid;
  msReciente[siguienteReciente] = ahora;
  siguienteReciente = (siguienteReciente + 1) % RECIENTES;
  return false;
}

void encolarParaRed(const String &rfid) {
  if (colaLecturasRFID == NULL) return;
  if (esRepeticion(rfid)) {
    Serial.println(F("(la misma pulsera otra vez seguida: es el mismo paso, no se apunta)"));
    return;
  }
  LecturaCola lectura;
  rfid.toCharArray(lectura.rfid, sizeof(lectura.rfid));
  lectura.hora = marcaDeTiempo();
  lectura.msLectura = millis();
  if (xQueueSend(colaLecturasRFID, &lectura, 0) != pdTRUE) {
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

  LecturaCola lectura;

  for (;;) {
    esp_task_wdt_reset();

    // GARANTIA DURA: si pasa demasiado tiempo sin exito, reiniciar sin mas
    // (ver comentario de MAX_TIEMPO_SIN_EXITO_MS mas arriba).
    if (millis() - ultimoExitoRed > MAX_TIEMPO_SIN_EXITO_MS) {
      Serial.println(F("ERROR GRAVE: demasiado tiempo sin conseguir mandar nada con exito. Reiniciando..."));
      delay(1000); // dar tiempo a que el log anterior salga por el puerto serie
      guardarLecturasNuevas();
      ESP.restart();
    }

#if CON_SIM
    if (modoSim && millis() - ultimaHoraSim > INTERVALO_HORA_SIM_MS) {
      ponerHoraDesdeSim();
    }
#endif

    if (!modoSim) {
      ArduinoCloud.update();
      if (millis() - ultimaActualizacionCloud > INTERVALO_ACTUALIZACION_CLOUD_MS) {
        ultimaActualizacionCloud = millis();
        actualizarVariablesCloud();
      }
    }
    confirmarVersionSiToca();

    // Primero se guarda en flash todo lo leido, y luego se envia
    if (xQueueReceive(colaLecturasRFID, &lectura, pdMS_TO_TICKS(200)) == pdTRUE) {
      guardarLectura(lectura);
      guardarLecturasNuevas();
    }

    if (hayPendientes && hayConexion() && (long)(millis() - proximoEnvio) >= 0) {
      bool todoBien = procesarColaPendiente();
      proximoEnvio = millis() + (todoBien ? 0 : INTERVALO_REINTENTO_MS);
    }

    if (hayConexion() && millis() - ultimoHeartbeat > INTERVALO_HEARTBEAT_MS) {
      ultimoHeartbeat = millis();
      enviarHeartbeat();
    }
  }
}

// Guarda una lectura en la cola de flash, SIEMPRE antes de intentar
// enviarla: si la placa se reinicia o se va la luz, no se pierde.
void guardarLectura(const LecturaCola &lectura) {
  StaticJsonDocument<192> doc;
  doc["idNodo"] = ID_NODO;
  doc["rfid"] = (const char*)lectura.rfid;
  doc["timestamp"] = lectura.hora;
  if (lectura.hora == 0) {
    doc["ms"] = lectura.msLectura;
    doc["arranque"] = idArranque;
  }

  String payload;
  serializeJson(doc, payload);
  encolarRegistro(payload);
  hayPendientes = true;
}

// Pasa a flash todo lo que haya en la cola en memoria.
void guardarLecturasNuevas() {
  LecturaCola lectura;
  while (xQueueReceive(colaLecturasRFID, &lectura, 0) == pdTRUE) {
    guardarLectura(lectura);
  }
}

// Manda una señal de "sigo viva" a un endpoint y una tabla dedicados
// (nodo_estado, vía endpointEstado) - ya NO comparte endpoint ni tabla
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

// Hace el POST del registro a la API. Devuelve el codigo HTTP, o
// SIN_CONEXION / SIN_RESPUESTA si no ha llegado a contestar. Mide el tiempo de CADA paso por separado (conexion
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
int enviarRegistro(const String &payload, const char* endpoint) {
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
    return SIN_CONEXION;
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
  int statusCode = SIN_RESPUESTA;
  int idxEspacio = respuesta.indexOf(' ');
  if (idxEspacio > 0) {
    int codigo = respuesta.substring(idxEspacio + 1, idxEspacio + 4).toInt();
    if (codigo > 0) statusCode = codigo;
  }

  Serial.print(F("HTTP status: "));
  Serial.print(statusCode);
  Serial.print(F(" (peticion+respuesta: "));
  Serial.print(msHttp);
  Serial.print(F("ms, "));
  Serial.print(respuesta.length());
  Serial.println(F(" bytes recibidos)"));

  if (statusCode >= 200 && statusCode < 300) {
    ultimoExitoRed = millis(); // alimenta la garantia dura de tareaRed()
  }
  return statusCode;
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

// Una lectura guardada sin hora (recien encendida la placa, con el reloj
// aun sin poner) se completa aqui, porque la API rechaza un timestamp en 0.
// Si se leyo en este mismo encendido, se sabe el segundo exacto; si no, se
// le pone la hora de ahora. Devuelve el texto vacio si la linea no se
// puede leer, y la deja igual si el reloj sigue sin hora.
String completarHora(const String &payload) {
  StaticJsonDocument<256> doc;
  if (deserializeJson(doc, payload) != DeserializationError::Ok) return "";
  if (doc["timestamp"].as<unsigned long>() != 0) return payload;

  unsigned long hora = marcaDeTiempo();
  if (hora == 0) return payload;
  if (doc["arranque"].as<uint32_t>() == idArranque) {
    hora -= ((uint32_t)millis() - doc["ms"].as<uint32_t>()) / 1000;
  }

  StaticJsonDocument<192> completo;
  completo["idNodo"] = doc["idNodo"];
  completo["rfid"] = doc["rfid"];
  completo["timestamp"] = hora;
  String resultado;
  serializeJson(completo, resultado);
  return resultado;
}

// Envia las primeras lecturas pendientes de la cola (una tanda) y quita de
// la flash SOLO las que la API ha confirmado. Si se va la luz o se
// reinicia a mitad, como mucho se repite alguna, pero no se pierde
// ninguna. Devuelve true si todo ha ido bien y se puede seguir ya con la
// siguiente tanda.
bool procesarColaPendiente() {
  File cola = LittleFS.open(QUEUE_FILE, FILE_READ);
  if (!cola) {
    hayPendientes = false;
    return true;
  }

  std::vector<String> tanda;
  while (cola.available() && tanda.size() < MAX_ENVIOS_POR_TANDA) {
    String linea = cola.readStringUntil('\n');
    linea.trim();
    if (linea.length() > 0) tanda.push_back(linea);
  }
  size_t finTanda = cola.position();
  cola.close();

  std::vector<String> quedan;     // no se han podido enviar: siguen las primeras
  std::vector<String> rechazadas; // la API contesta, pero con error: pasan al final para no frenar al resto
  bool hayRed = true;

  for (const String &original : tanda) {
    if (!hayRed) {
      quedan.push_back(original);
      continue;
    }

    esp_task_wdt_reset(); // cada envio puede tardar mas de un minuto
    guardarLecturasNuevas();

    String linea = completarHora(original);
    if (linea.length() == 0) {
      Serial.println(F("Lectura ilegible en la cola, se descarta"));
      continue;
    }
    if (linea.indexOf("\"timestamp\":0") >= 0) { // el reloj aun no esta en hora
      quedan.push_back(original);
      continue;
    }

    int codigo = enviarRegistro(linea, endpointRegistros);
    if (codigo >= 200 && codigo < 300) continue;
    if (codigo == 400) {
      Serial.println(F("La API no admite esta lectura, se descarta"));
      continue;
    }
    if (codigo < 0) {
      hayRed = false;
      quedan.push_back(linea);
    } else {
      rechazadas.push_back(linea);
    }
  }

  if (quedan.size() < tanda.size()) {
    reescribirCola(quedan, finTanda, rechazadas);
  }
  return quedan.empty() && rechazadas.empty();
}

// Deja en la cola: quedan + lo que hubiera detras de la tanda (incluido lo
// leido mientras se enviaba) + rechazadas. Se escribe en otro archivo y se
// cambia por el bueno de golpe, para que un apagon nunca deje la cola a medias.
void reescribirCola(const std::vector<String> &quedan, size_t finTanda, const std::vector<String> &rechazadas) {
  File nueva = LittleFS.open(QUEUE_FILE_NUEVA, FILE_WRITE);
  if (!nueva) return; // sigue la cola de antes: se repetiran envios, pero no se pierde nada
  size_t escritos = 0;
  bool bien = true;

  for (const String &linea : quedan) {
    size_t n = nueva.println(linea);
    escritos += n;
    bien = bien && n > linea.length();
  }

  File cola = LittleFS.open(QUEUE_FILE, FILE_READ);
  cola.seek(finTanda);
  uint8_t bloque[256];
  size_t leidos;
  while ((leidos = cola.read(bloque, sizeof(bloque))) > 0) {
    escritos += leidos;
    bien = bien && nueva.write(bloque, leidos) == leidos;
  }
  cola.close();

  for (const String &linea : rechazadas) {
    size_t n = nueva.println(linea);
    escritos += n;
    bien = bien && n > linea.length();
  }
  nueva.close();

  if (!bien) {
    LittleFS.remove(QUEUE_FILE_NUEVA);
  } else if (escritos == 0) {
    LittleFS.remove(QUEUE_FILE);
    LittleFS.remove(QUEUE_FILE_NUEVA);
    hayPendientes = false;
  } else {
    LittleFS.rename(QUEUE_FILE_NUEVA, QUEUE_FILE);
  }
}
