#include "KinconyEthConnectionHandler.h"

// Definida y actualizada en el .ino principal (evento ARDUINO_EVENT_ETH_GOT_IP
// / ARDUINO_EVENT_ETH_DISCONNECTED) - este handler solo la lee.
extern volatile bool ethConectado;

NetworkConnectionState KinconyEthConnectionHandler::update_handleInit() {
  if (!ethConectado) {
    return NetworkConnectionState::INIT; // sigue esperando a que haya IP por Ethernet
  }
  // ArduinoIoTCloud necesita la hora correcta para el TLS con su
  // servidor (igual que hace WiFiConnectionHandler tras conectar).
  configTime(0, 0, "time.arduino.cc", "pool.ntp.org", "time.nist.gov");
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
