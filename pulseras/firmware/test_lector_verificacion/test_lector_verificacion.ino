// Sketch de prueba SOLO para verificar que el lector-teclado de sobra da
// el mismo rfid que reconstruye el firmware de produccion a partir del
// mismo lector fisico. Sin red, sin nube, sin identidad de ningun nodo
// real - no manda nada a ningun sitio, solo imprime por Serial. Misma
// logica de deteccion/reconstruccion que control_acceso_rfid_cloud_ota.ino,
// copiada tal cual (ver ese archivo para los comentarios largos).

// --- Lector por UART (terminal A+/B-) ---
#define READER_RX_PIN 35
#define READER_TX_PIN 12
#define READER_BAUD   9600 // el R35 hay que configurarlo a 9600, viene a 115200 de fabrica
#define RFID_FRAME_LENGTH 14
#define START_BYTE    0xA6
#define READER_STX_BYTE 0x02
#define READER_ETX_BYTE 0x03
const unsigned long LECTOR_TEXTO_TIMEOUT_MS = 50;

HardwareSerial ReaderSerial(2);

enum EstadoLector { LECTOR_IDLE, LECTOR_MODO_BINARIO, LECTOR_MODO_TEXTO };
EstadoLector estadoLector = LECTOR_IDLE;

uint8_t frameBuffer[RFID_FRAME_LENGTH];
size_t frameBufferLen = 0;
String lineaActual = "";
unsigned long ultimoByteLectorTexto = 0;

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

void finalizarLineaTexto() {
  if (esUidValido(lineaActual)) {
    String rfid = reconstruirTramaAntigua(lineaActual);
    Serial.print(F(">>> RFID (R35, reconstruido): "));
    Serial.println(rfid);
  } else if (lineaActual.length() > 0) {
    Serial.print(F("[DESCARTADO, no es una tarjeta] texto=\""));
    Serial.print(lineaActual);
    Serial.print(F("\" longitud="));
    Serial.println(lineaActual.length());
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
        String rfid = bytesAHex(frameBuffer, RFID_FRAME_LENGTH);
        Serial.print(F(">>> RFID (lector antiguo, binario): "));
        Serial.println(rfid);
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
  Serial.println(F("Listo. Pasa una pulsera por el lector (sin red, solo prueba)..."));
}

void loop() {
  procesarLector();
  delay(10);
}
