/*
  "Osciloscopio pobre": comprueba si llega ALGO de señal a varios pines
  a la vez, sin depender de baudios, protocolo ni UART. Solo mira si el
  nivel digital (alto/bajo) de cada pin cambia alguna vez.

  Version 2: vigila a la vez GPIO36 (etiquetado "IN0" en el terminal de
  tornillos de la KC868-A2) y GPIO39 ("IN1"), que es donde parece que
  estan conectados los cables del lector ahora mismo, ademas de GPIO34
  por si acaso.

  Como usarlo:
    1. Sube el sketch, abre el Monitor Serie a 115200.
    2. Pasa la pulsera / marca el PIN en el lector.
    3. Mira en cual de los 3 pines aparecen "CAMBIO".

  Interpretacion:
    - El pin que muestre cambios justo al pasar la pulsera es el que
      tiene el cable de datos real conectado.
    - Si ninguno muestra nada, el cable no esta llegando a ninguno de
      estos 3 puntos.
*/

#define PIN_RS485_RX 35  // Salida del transceptor RS485 (terminal A+/B-) hacia el ESP32
#define PIN_RS485_TX 32  // Por si el lector necesita el otro sentido
#define PIN_IN0  36      // Terminal "IN0" de la KC868-A2, por si acaso
#define PIN_IN1  39      // Terminal "IN1" de la KC868-A2, por si acaso

const int pines[] = { PIN_RS485_RX, PIN_RS485_TX, PIN_IN0, PIN_IN1 };
const char* nombres[] = { "RS485 RX (GPIO35)", "RS485 TX (GPIO32)", "IN0 (GPIO36)", "IN1 (GPIO39)" };
const int NUM_PINES = 4;

int ultimoEstado[NUM_PINES];
unsigned long totalCambios[NUM_PINES];

void setup() {
  Serial.begin(115200);
  while (!Serial) { ; }

  Serial.println(F("Vigilando IN0, IN1 y GPIO34 en busca de cualquier cambio de nivel..."));

  for (int i = 0; i < NUM_PINES; i++) {
    pinMode(pines[i], INPUT);
    ultimoEstado[i] = digitalRead(pines[i]);
    totalCambios[i] = 0;
    Serial.print(F("Estado inicial "));
    Serial.print(nombres[i]);
    Serial.print(F(": "));
    Serial.println(ultimoEstado[i] == HIGH ? "ALTO" : "BAJO");
  }
}

unsigned long ultimoLatido = 0;

void loop() {
  for (int i = 0; i < NUM_PINES; i++) {
    int estadoActual = digitalRead(pines[i]);

    if (estadoActual != ultimoEstado[i]) {
      totalCambios[i]++;
      Serial.print(F("CAMBIO en "));
      Serial.print(nombres[i]);
      Serial.print(F(" #"));
      Serial.print(totalCambios[i]);
      Serial.print(F(" -> "));
      Serial.print(estadoActual == HIGH ? "ALTO" : "BAJO");
      Serial.print(F(" (micros="));
      Serial.print(micros());
      Serial.println(F(")"));
      ultimoEstado[i] = estadoActual;
    }
  }

  if (millis() - ultimoLatido > 3000) {
    ultimoLatido = millis();
    Serial.print(F("(vivo, cambios totales: "));
    for (int i = 0; i < NUM_PINES; i++) {
      Serial.print(nombres[i]);
      Serial.print(F("="));
      Serial.print(totalCambios[i]);
      Serial.print(F("  "));
    }
    Serial.println(F(")"));
  }
}
