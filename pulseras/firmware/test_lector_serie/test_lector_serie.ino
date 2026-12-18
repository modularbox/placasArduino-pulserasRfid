/*
  Sketch de PRUEBA para el lector de tarjeta/PIN de la Kincony KC868-A2.
  No hace nada mas que mostrar por el Monitor Serie (USB) cada byte que
  llega por el cable de datos del lector, en hexadecimal.

  Version 2: se asigna un pin TX real (aunque no se use) en vez de -1,
  para descartar que el -1 sea la causa de que no llegue nada. Tambien
  imprime un latido cada 3s para confirmar que el programa esta vivo y
  realmente escuchando, y un contador total de bytes recibidos.

  Como usarlo:
    1. Conecta SOLO uno de los dos cables (por ejemplo el morado) al pin
       indicado en READER_RX_PIN. Dejar el otro sin conectar por ahora.
    2. Sube este sketch, abre el Monitor Serie a 115200 baudios.
    3. Pasa una pulsera o marca un PIN en el lector.
    4. Si no ves nada tras varios segundos (ni siquiera basura), prueba
       con el cable amarillo en su lugar.
*/

#define READER_RX_PIN 35   // GPIO35: salida del transceptor RS485 (terminal A+/B-)
#define READER_TX_PIN 12   // Pin libre de verdad (34 es solo-entrada, no vale como TX)
#define READER_BAUD 9600   // Segun el codigo de referencia (SerialPort a 9600)

HardwareSerial ReaderSerial(2); // UART2 del ESP32

unsigned long totalBytesRecibidos = 0;
unsigned long ultimoLatido = 0;

void setup() {
  Serial.begin(115200);
  while (!Serial) { ; }

  ReaderSerial.begin(READER_BAUD, SERIAL_8N1, READER_RX_PIN, READER_TX_PIN);

  Serial.println(F("=== Test de lector por serie (v2) ==="));
  Serial.print(F("Escuchando en GPIO"));
  Serial.print(READER_RX_PIN);
  Serial.print(F(" a "));
  Serial.print(READER_BAUD);
  Serial.println(F(" baudios..."));
}

void loop() {
  if (ReaderSerial.available()) {
    Serial.print(F("["));
    while (ReaderSerial.available()) {
      uint8_t b = ReaderSerial.read();
      totalBytesRecibidos++;
      if (b < 0x10) Serial.print('0');
      Serial.print(b, HEX);
      Serial.print(' ');
    }
    Serial.println(F("]"));
  }

  if (millis() - ultimoLatido > 3000) {
    ultimoLatido = millis();
    Serial.print(F("(vivo, bytes totales recibidos hasta ahora: "));
    Serial.print(totalBytesRecibidos);
    Serial.println(F(")"));
  }
}
