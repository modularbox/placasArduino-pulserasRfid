#include "KinconyEthConnectionHandler.h"

// Definida en control_acceso_rfid.ino (evento ARDUINO_EVENT_ETH_GOT_IP /
// DISCONNECTED) - este handler solo la lee. IMPORTANTE: tiene que
// declararse SIN "static" alli para que sea visible aqui (linkage
// externo) - si no, el enlazador no encuentra el simbolo.
extern bool ethConectado;

NetworkConnectionState KinconyEthConnectionHandler::update_handleInit() {
  if (!ethConectado) {
    return NetworkConnectionState::INIT; // sigue esperando a que haya IP por Ethernet
  }
  // A diferencia del sketch de prueba (test_arduino_cloud_eth), AQUI NO
  // se llama a configTime() - el propio control_acceso_rfid.ino ya
  // configura la hora con la zona horaria correcta de España en su
  // onEventoRed() (configTzTime, ARDUINO_EVENT_ETH_GOT_IP) antes de que
  // ethConectado se ponga a true. Si volvieramos a llamar aqui a
  // configTime() con UTC sin zona, pisariamos esa configuracion y se
  // romperia la hora local que usa el resto del firmware (marcaDeTiempo()
  // y, por extension, el filtrado por dia/hora del panel).
  return NetworkConnectionState::CONNECTING;
}

NetworkConnectionState KinconyEthConnectionHandler::update_handleConnecting() {
  if (!ethConectado) {
    return NetworkConnectionState::INIT;
  }
  return NetworkConnectionState::CONNECTED;
}

NetworkConnectionState KinconyEthConnectionHandler::update_handleConnected() {
  if (!ethConectado) {
    return NetworkConnectionState::DISCONNECTED;
  }
  return NetworkConnectionState::CONNECTED;
}

NetworkConnectionState KinconyEthConnectionHandler::update_handleDisconnecting() {
  return NetworkConnectionState::DISCONNECTED;
}

NetworkConnectionState KinconyEthConnectionHandler::update_handleDisconnected() {
  return _keep_alive ? NetworkConnectionState::INIT : NetworkConnectionState::CLOSED;
}
