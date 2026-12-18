/*
  Copia LOCAL escrita a mano (a diferencia de la cabecera que genera el
  editor web de Arduino Cloud, que dice "DO NOT EDIT" porque se
  autogenera y sobreescribe). Usa KinconyEthConnectionHandler en vez del
  WiFiConnectionHandler que pone el asistente por defecto - esta placa no
  usa WiFi.

  IMPORTANTE: DEVICE_LOGIN_NAME es el Device ID del Device NUEVO
  ("ESP32 Dev Module", el que sustituyo al que se creo mal como
  "ESP32S3 Dev Module") - rellenalo con el valor real del PDF que
  descargaste al crearlo.
*/

#include <ArduinoIoTCloud.h>
#include "KinconyEthConnectionHandler.h"
#include "arduino_secrets.h"

const char DEVICE_LOGIN_NAME[] = "4b532daf-38cb-428f-abed-48e82f721193";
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
