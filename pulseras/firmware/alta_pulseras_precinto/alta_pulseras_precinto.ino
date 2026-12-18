// Alta masiva de pulseras con numero de precinto (la pegatina numerada).
//
// Cada pulsera NUEVA que pasa por el lector recibe el siguiente numero
// (001, 002, ...): es la pegatina que hay que pegarle. Si pasa una que ya
// tiene numero, avisa y NO cuenta - asi una lectura doble no descuadra toda
// la numeracion. La lista se guarda en la flash de la placa: si se reinicia
// (abrir el Monitor Serie la reinicia) sigue por donde iba.
//
// Sin red: no manda nada a ningun sitio. Al terminar, escribir "lista" en el
// Monitor Serie y copiar el resultado para generar el SQL.
//
// La lectura y la reconstruccion de la trama son las MISMAS que en
// control_acceso_rfid_cloud_ota.ino, para que el rfid guardado sea
// exactamente el que mandaran luego los lectores de produccion.

#include <LittleFS.h>

// --- Lector por UART (terminal A+/B-) ---
#define READER_RX_PIN 35
#define READER_TX_PIN 12
#define READER_BAUD   9600 // el R35 hay que configurarlo a 9600, viene a 115200 de fabrica
#define RFID_FRAME_LENGTH 14
#define START_BYTE    0xA6
#define READER_STX_BYTE 0x02
#define READER_ETX_BYTE 0x03
const unsigned long LECTOR_TEXTO_TIMEOUT_MS = 50;

// Mientras la pulsera sigue apoyada, el lector la repite: esas repeticiones
// seguidas se ignoran sin avisar.
const unsigned long IGNORAR_REPETIDA_MS = 3000;
const unsigned long CONFIRMAR_BORRADO_MS = 15000;

const char* ARCHIVO_LISTA = "/precintos.txt"; // una linea por pulsera: linea N = precinto N
const int MAX_PULSERAS = 600;

HardwareSerial ReaderSerial(2);

enum EstadoLector { LECTOR_IDLE, LECTOR_MODO_BINARIO, LECTOR_MODO_TEXTO };
EstadoLector estadoLector = LECTOR_IDLE;

uint8_t frameBuffer[RFID_FRAME_LENGTH];
size_t frameBufferLen = 0;
String lineaActual = "";
unsigned long ultimoByteLectorTexto = 0;

String rfids[MAX_PULSERAS]; // rfids[i] = pulsera con precinto i+1
int total = 0;

String ultimoLeido = "";
unsigned long ultimoLeidoMs = 0;

String comando = "";
bool esperandoConfirmarBorrado = false;
unsigned long pedidoBorradoMs = 0;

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
  for (int i = 0; i < RFID_FRAME_LENGTH - 1; i++) {
    xorTotal ^= trama[i];
  }
  trama[RFID_FRAME_LENGTH - 1] = xorTotal;

  return bytesAHex(trama, RFID_FRAME_LENGTH);
}

String numero3(int n) {
  char buf[8];
  snprintf(buf, sizeof(buf), "%03d", n);
  return String(buf);
}

int buscar(const String &rfid) {
  for (int i = 0; i < total; i++) {
    if (rfids[i] == rfid) return i;
  }
  return -1;
}

void cargarLista() {
  total = 0;
  if (!LittleFS.exists(ARCHIVO_LISTA)) return;
  File f = LittleFS.open(ARCHIVO_LISTA, "r");
  if (!f) return;
  while (f.available() && total < MAX_PULSERAS) {
    String linea = f.readStringUntil('\n');
    linea.trim();
    if (linea.length() > 0) rfids[total++] = linea;
  }
  f.close();
}

bool anadirAlArchivo(const String &rfid) {
  File f = LittleFS.open(ARCHIVO_LISTA, "a");
  if (!f) return false;
  bool ok = f.println(rfid) > 0;
  f.close();
  return ok;
}

bool reescribirArchivo() {
  File f = LittleFS.open(ARCHIVO_LISTA, "w");
  if (!f) return false;
  for (int i = 0; i < total; i++) f.println(rfids[i]);
  f.close();
  return true;
}

void imprimirEstado() {
  Serial.println();
  if (total == 0) {
    Serial.println(F("Lista vacia. La primera pulsera que pases sera la 001."));
  } else {
    Serial.print(F("Ya hay "));
    Serial.print(total);
    Serial.print(F(" pulseras guardadas (001 a "));
    Serial.print(numero3(total));
    Serial.print(F("). La siguiente sera la "));
    Serial.println(numero3(total + 1));
  }
}

void imprimirAyuda() {
  Serial.println();
  Serial.println(F("Comandos (escribelos arriba en el Monitor Serie y pulsa Enviar):"));
  Serial.println(F("  lista       -> saca todas las pulseras numeradas (precinto;rfid) para copiarlas"));
  Serial.println(F("  deshacer    -> quita la ULTIMA pulsera numerada"));
  Serial.println(F("  borrartodo  -> vacia la lista y vuelve a empezar desde 001 (pide confirmacion)"));
}

void imprimirLista() {
  Serial.println();
  Serial.println(F("----- LISTA precinto;rfid (copia desde aqui) -----"));
  for (int i = 0; i < total; i++) {
    Serial.print(numero3(i + 1));
    Serial.print(';');
    Serial.println(rfids[i]);
  }
  Serial.println(F("----- FIN DE LA LISTA -----"));
  Serial.print(F("Total: "));
  Serial.println(total);
}

void registrarPulsera(const String &rfid) {
  bool sigueApoyada = (rfid == ultimoLeido) && (millis() - ultimoLeidoMs < IGNORAR_REPETIDA_MS);
  ultimoLeido = rfid;
  ultimoLeidoMs = millis();
  if (sigueApoyada) return;

  int previa = buscar(rfid);
  if (previa >= 0) {
    Serial.println();
    Serial.print(F("    repetida: "));
    Serial.print(numero3(previa + 1));
    Serial.print(F("  ->  "));
    Serial.print(rfid);
    Serial.println(F("  (ya estaba, no cuenta)"));
    return;
  }

  if (total >= MAX_PULSERAS) {
    Serial.println(F("ERROR: lista llena, no caben mas pulseras."));
    return;
  }

  if (!anadirAlArchivo(rfid)) {
    ultimoLeido = ""; // que el siguiente intento con esta misma pulsera no se ignore
    Serial.println();
    Serial.println(F("ERROR: no se pudo guardar en la memoria de la placa."));
    Serial.println(F("NO pegues pegatina; vuelve a pasar esta pulsera."));
    return;
  }
  rfids[total++] = rfid;

  Serial.println();
  Serial.print(F(">>> "));
  Serial.print(numero3(total));
  Serial.print(F("  ->  "));
  Serial.println(rfid);
}

void ejecutarComando(const String &cmd) {
  if (cmd == "lista") {
    imprimirLista();
  } else if (cmd == "deshacer") {
    if (total == 0) {
      Serial.println(F("No hay ninguna pulsera que quitar."));
      return;
    }
    String quitada = rfids[total - 1];
    total--;
    if (!reescribirArchivo()) {
      total++;
      Serial.println(F("ERROR: no se pudo guardar el cambio. No se ha quitado nada."));
      return;
    }
    rfids[total] = "";
    ultimoLeido = "";
    Serial.print(F("Quitada la "));
    Serial.print(numero3(total + 1));
    Serial.print(F(" (rfid "));
    Serial.print(quitada);
    Serial.println(F(")."));
    Serial.print(F("La siguiente pulsera volvera a ser la "));
    Serial.println(numero3(total + 1));
  } else if (cmd == "borrartodo") {
    esperandoConfirmarBorrado = true;
    pedidoBorradoMs = millis();
    Serial.print(F("Se borrarian las "));
    Serial.print(total);
    Serial.println(F(" pulseras guardadas. Escribe  si  en los proximos 15 segundos para confirmar."));
  } else if (cmd == "si" && esperandoConfirmarBorrado && millis() - pedidoBorradoMs < CONFIRMAR_BORRADO_MS) {
    esperandoConfirmarBorrado = false;
    LittleFS.remove(ARCHIVO_LISTA);
    for (int i = 0; i < total; i++) rfids[i] = "";
    total = 0;
    ultimoLeido = "";
    Serial.println(F("Lista borrada. La siguiente pulsera sera la 001."));
  } else {
    Serial.print(F("Comando no reconocido: "));
    Serial.println(cmd);
    imprimirAyuda();
  }
}

void procesarComandos() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r' || c == '\n') {
      comando.trim();
      comando.toLowerCase();
      if (comando.length() > 0) ejecutarComando(comando);
      comando = "";
    } else if (comando.length() < 32) {
      comando += c;
    }
  }
  if (esperandoConfirmarBorrado && millis() - pedidoBorradoMs >= CONFIRMAR_BORRADO_MS) {
    esperandoConfirmarBorrado = false;
    Serial.println(F("Borrado cancelado (no se confirmo a tiempo)."));
  }
}

void finalizarLineaTexto() {
  if (esUidValido(lineaActual)) {
    registrarPulsera(reconstruirTramaAntigua(lineaActual));
  } else if (lineaActual.length() > 0) {
    Serial.print(F("[DESCARTADO, no es una pulsera] texto=\""));
    Serial.print(lineaActual);
    Serial.println(F("\""));
  }
  estadoLector = LECTOR_IDLE;
  lineaActual = "";
}

void procesarLector() {
  while (ReaderSerial.available()) {
    uint8_t b = ReaderSerial.read();
    ultimoByteLectorTexto = millis();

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
      } else if (b != '\r' && b != '\n') {
        estadoLector = LECTOR_MODO_TEXTO;
        lineaActual = String((char)b);
      }
      continue;
    }

    if (estadoLector == LECTOR_MODO_BINARIO) {
      frameBuffer[frameBufferLen++] = b;
      if (frameBufferLen >= RFID_FRAME_LENGTH) {
        registrarPulsera(bytesAHex(frameBuffer, RFID_FRAME_LENGTH));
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
    if (lineaActual.length() > 64) {
      estadoLector = LECTOR_IDLE;
      lineaActual = "";
    }
  }

  if (estadoLector == LECTOR_MODO_TEXTO && lineaActual.length() > 0 &&
      millis() - ultimoByteLectorTexto > LECTOR_TEXTO_TIMEOUT_MS) {
    finalizarLineaTexto();
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial) { ; }
  ReaderSerial.begin(READER_BAUD, SERIAL_8N1, READER_RX_PIN, READER_TX_PIN);

  Serial.println();
  Serial.println(F("=== ALTA DE PULSERAS CON NUMERO DE PRECINTO ==="));
  if (!LittleFS.begin(true)) {
    Serial.println(F("ERROR: no se pudo abrir la memoria flash - la lista NO se guardara."));
  }
  cargarLista();
  imprimirEstado();
  imprimirAyuda();
  Serial.println();
  Serial.println(F("Listo. Pasa la siguiente pulsera por el lector..."));
}

void loop() {
  procesarLector();
  procesarComandos();
  delay(5);
}
