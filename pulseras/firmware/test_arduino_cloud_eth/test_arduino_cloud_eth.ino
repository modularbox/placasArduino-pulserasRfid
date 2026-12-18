/*
  PRUEBA PILOTO: Arduino Cloud + Ethernet nativo del ESP32 (Kincony)
  ====================================================================

  Sketch de PRUEBA, aislado de control_acceso_rfid.ino - no toca nada de
  lo que ya funciona en produccion. Objetivo: confirmar que las 4
  variables cloud (estadoConexion, ultimaLecturaOk, lecturasEnCola,
  reiniciar) sincronizan bien contra el dashboard de Arduino Cloud
  usando el Ethernet nativo (ETH.h, LAN8720) de la placa - la libreria
  oficial de Arduino Cloud NO trae un ConnectionHandler ya hecho para
  esto (ver KinconyEthConnectionHandler.h/.cpp, adaptador propio
  necesario, con la explicacion completa de por que).

  Librerias necesarias (Arduino Library Manager):
    - ArduinoIoTCloud (Arduino) - instala tambien sus dependencias
      (Arduino_ConnectionHandler, ArduinoBearSSL, Arduino_DebugUtils...)
      si el gestor de librerias te lo pide.

  Antes de subir:
    1. Rellena arduino_secrets.h con tu Secret Key real (la que
       descargaste al crear el Device "pescueza parque de la laguna").
    2. Conecta el cable Ethernet a la placa.

  Como probarlo:
    1. Sube el sketch, abre el Monitor Serie a 115200 baudios.
    2. En el dashboard de Arduino Cloud deberias ver "estadoConexion" y
       "ultimaLecturaOk" actualizandose cada 5s, y "lecturasEnCola"
       subiendo de uno en uno (es un valor de prueba, no una lectura
       real de RFID).
    3. Activa el switch de "reiniciar" desde el dashboard - la placa se
       debe reiniciar sola (veras "POWERON" de nuevo en el Monitor
       Serie, y el switch debe volver solo a apagado).

  Si esto funciona de forma estable, el siguiente paso es integrar este
  mismo patron (KinconyEthConnectionHandler + estas 4 variables) dentro
  de control_acceso_rfid.ino de verdad, con cuidado de no romper nada
  de lo que ya hay.
*/

#include <ETH.h>
#include "thingProperties.h"

// --- Ethernet (LAN8720 de la Kincony KC868-A2, mismos pines que en
// control_acceso_rfid.ino) ---
#define ETH_PHY_ADDR   0
#define ETH_PHY_MDC    23
#define ETH_PHY_MDIO   18
#define ETH_PHY_POWER  -1
#define ETH_CLK_MODE   ETH_CLOCK_GPIO17_OUT

volatile bool ethConectado = false; // leida por KinconyEthConnectionHandler.cpp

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

unsigned long arranqueMs = 0; // fijado en setup(), para la proteccion anti-bucle de abajo

// Callback de ArduinoIoTCloud: se llama sola en cuanto detecta que
// `reiniciar` ha cambiado (lo pusiste a true desde el dashboard).
void onReiniciarChange() {
  if (!reiniciar) return;

  // Proteccion anti-bucle: si esto se dispara recien arrancados (p.ej.
  // porque el "true" seguia guardado en la nube de un reinicio
  // anterior y se ha vuelto a sincronizar solo al reconectar), NO
  // reiniciamos otra vez - lo ignoramos y lo devolvemos a false. Sin
  // esto, la placa podia quedarse reiniciandose para siempre sin que
  // nadie pudiera arreglarlo en remoto.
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

unsigned long ultimoLatido = 0;
int contadorPrueba = 0;

void setup() {
  Serial.begin(115200);
  arranqueMs = millis();

  WiFi.onEvent(onEventoRed);
  Serial.println(F("Conectando Ethernet..."));
  ETH.begin(ETH_PHY_LAN8720, ETH_PHY_ADDR, ETH_PHY_MDC, ETH_PHY_MDIO, ETH_PHY_POWER, ETH_CLK_MODE);

  initProperties();
  ArduinoCloud.begin(ArduinoIoTPreferredConnection);

  setDebugMessageLevel(2);
  ArduinoCloud.printDebugInfo();
}

void loop() {
  ArduinoCloud.update();

  if (millis() - ultimoLatido > 5000) {
    ultimoLatido = millis();
    estadoConexion = ethConectado ? "Ethernet OK" : "SIN CONEXION";
    ultimaLecturaOk = String(millis() / 1000) + "s desde el arranque (valor de prueba)";
    lecturasEnCola = contadorPrueba++;
    Serial.print(F("Actualizando variables cloud... estadoConexion="));
    Serial.println(estadoConexion);
  }
}
