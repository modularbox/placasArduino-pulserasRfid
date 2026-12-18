/*
  Copia LOCAL escrita a mano (a diferencia de la cabecera que genera el
  editor web de Arduino Cloud, que dice "DO NOT EDIT" porque se
  autogenera y sobreescribe). Usa KinconyEthConnectionHandler en vez del
  WiFiConnectionHandler que pone el asistente por defecto - esta placa no
  usa WiFi.

  Si en el futuro añades/quitas/renombras variables desde el dashboard de
  Arduino Cloud, hay que reflejar el cambio aqui a mano.
*/

#include <ArduinoIoTCloud.h>
#include "KinconyEthConnectionHandler.h"
#include "arduino_secrets.h"

const char DEVICE_LOGIN_NAME[] = SECRET_DEVICE_LOGIN_NAME;
const char DEVICE_KEY[]        = SECRET_DEVICE_KEY;

void onReiniciarChange();

String estadoConexion;
String ultimaLecturaOk;
int lecturasEnCola;
bool reiniciar;

void initProperties() {
  ArduinoCloud.setBoardId(DEVICE_LOGIN_NAME);
  ArduinoCloud.setSecretDeviceKey(DEVICE_KEY);
  ArduinoCloud.addProperty(estadoConexion, READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(ultimaLecturaOk, READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(lecturasEnCola, READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(reiniciar, READWRITE, ON_CHANGE, onReiniciarChange);
}

KinconyEthConnectionHandler ArduinoIoTPreferredConnection;
