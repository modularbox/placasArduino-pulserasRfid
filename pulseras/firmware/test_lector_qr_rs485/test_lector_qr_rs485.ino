/*
  Sketch de PRUEBA para el lector QR+RFID (modelo R35) por RS485.

  Prueba varios baudrios AUTOMATICAMENTE, uno detras de otro (no hay que
  tocar nada del codigo ni adivinar cual es) - por si el R35 ha quedado
  a una velocidad distinta de la esperada tras tanto escanear codigos de
  configuracion.

  Como usarlo:
    1. Cablea el R35 (485-A/485-B) al terminal A+/B- de la Kincony.
    2. Sube este sketch tal cual, sin cambiar nada.
    3. Abre el Monitor Serie a 115200 baudios (esta es la velocidad del
       PROPIO MONITOR/USB, no cambia - lo que va cambiando es la
       velocidad a la que se escucha al lector, y el sketch avisa cada
       vez que cambia).
    4. Cada 6 segundos prueba un baudrate distinto y lo anuncia con un
       aviso "=== Probando XXXX baudios ===". Mientras veas ese aviso
       para un baudrate concreto, acerca una tarjeta o escanea un QR.
    5. Si en algun baudrate aparece una linea "[HEX] ..." con contenido
       que parezca texto legible en hexadecimal (por ejemplo
       "36 41 31 41..." que es "6A1A..." en ASCII), esa es la velocidad
       real a la que esta el lector ahora mismo. Si no aparece nada en
       NINGUN baudrate tras un par de vueltas completas, el problema ya
       no es de baudrate sino de cableado, alimentacion, o el modo de
       salida del lector (revisar que siga en RS485 y no en USB).
    6. Pega aqui lo que veas (el aviso de que baudrate estaba probando
       cuando salio algo, y la linea en hexadecimal).
*/

#define READER_RX_PIN 35   // GPIO35: salida del transceptor RS485 (terminal A+/B-)
#define READER_TX_PIN 12   // Pin libre de verdad (34 es solo-entrada, no vale como TX)

HardwareSerial ReaderSerial(2); // UART2 del ESP32

const long baudiosAProbar[] = {9600, 115200, 19200, 38400, 4800, 57600, 2400};
const int cantidadBaudios = sizeof(baudiosAProbar) / sizeof(baudiosAProbar[0]);
int indiceBaudioActual = 0;

unsigned long inicioVentanaActual = 0;
const unsigned long DURACION_VENTANA_MS = 6000;

void empezarVentana(int indice) {
  ReaderSerial.end();
  delay(50);
  ReaderSerial.begin(baudiosAProbar[indice], SERIAL_8N1, READER_RX_PIN, READER_TX_PIN);
  inicioVentanaActual = millis();

  Serial.println();
  Serial.print(F("=== Probando "));
  Serial.print(baudiosAProbar[indice]);
  Serial.println(F(" baudios (acerca una tarjeta o escanea un QR ahora) ==="));
}

void setup() {
  Serial.begin(115200);
  while (!Serial) { ; }

  Serial.println(F("=== Deteccion automatica de baudrate del lector R35 ==="));
  empezarVentana(indiceBaudioActual);
}

void loop() {
  if (ReaderSerial.available()) {
    Serial.print(F("[HEX] "));
    while (ReaderSerial.available()) {
      uint8_t b = ReaderSerial.read();
      if (b < 0x10) Serial.print('0');
      Serial.print(b, HEX);
      Serial.print(' ');
    }
    Serial.println();
  }

  if (millis() - inicioVentanaActual > DURACION_VENTANA_MS) {
    indiceBaudioActual = (indiceBaudioActual + 1) % cantidadBaudios;
    empezarVentana(indiceBaudioActual);
  }
}
