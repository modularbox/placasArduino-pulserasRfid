/*
  Adaptador propio de ConnectionHandler para el Ethernet nativo del ESP32
  (ETH.h, PHY LAN8720 por RMII) - la libreria oficial Arduino_ConnectionHandler
  NO trae uno para esto: mirando su codigo fuente (ConnectionHandlerDefinitions.h),
  BOARD_HAS_ETHERNET solo se activa para Portenta H7/C33 y OPTA, nunca para
  ESP32 (que solo obtiene BOARD_HAS_WIFI). Por eso hace falta este adaptador.

  IMPORTANTE: este handler NO llama a ETH.begin() el mismo - se asume que
  el sketch principal ya lo hizo en su propio setup() (como ya hace
  control_acceso_rfid.ino con decidirModoConexion()). Aqui solo se vigila
  el estado via la variable global `ethConectado` (actualizada por el
  manejador de eventos ARDUINO_EVENT_ETH_GOT_IP/DISCONNECTED que ya teneis).

  Patron de los 5 metodos de estado (update_handleInit/Connecting/
  Connected/Disconnecting/Disconnected) calcado del WiFiConnectionHandler
  oficial (Arduino_ConnectionHandler), sustituyendo WiFi.status() por
  nuestro ethConectado. El getClient()/getUDP() usan WiFiClient/WiFiUDP
  (SIN TLS propio, igual que hace el WiFiConnectionHandler oficial en
  ESP32) porque ArduinoIoTCloud gestiona su propio TLS por encima del
  Client que le demos - y en el ESP32 ambos (WiFiClient y WiFiUDP)
  funcionan igual de bien sobre Ethernet que sobre WiFi, son la misma
  pila TCP/IP (lwIP) por debajo, solo cambia la interfaz de salida.
*/

#pragma once

#include <ConnectionHandlerInterface.h>
#include <WiFi.h>
#include <WiFiUdp.h>

class KinconyEthConnectionHandler : public ConnectionHandler {
  public:
    KinconyEthConnectionHandler(bool const keep_alive = true)
      : ConnectionHandler(keep_alive, NetworkAdapter::ETHERNET) {}

    unsigned long getTime() override { return 0; }
    Client & getClient() override { return _eth_client; }
    UDP & getUDP() override { return _eth_udp; }

    int ping(IPAddress ip, uint8_t ttl = 128, uint8_t count = 1) override { return 0; }
    int ping(const String &hostname, uint8_t ttl = 128, uint8_t count = 1) override { return 0; }
    int ping(const char* host, uint8_t ttl = 128, uint8_t count = 1) override { return 0; }

  protected:
    NetworkConnectionState update_handleInit() override;
    NetworkConnectionState update_handleConnecting() override;
    NetworkConnectionState update_handleConnected() override;
    NetworkConnectionState update_handleDisconnecting() override;
    NetworkConnectionState update_handleDisconnected() override;

  private:
    WiFiUDP _eth_udp;
    WiFiClient _eth_client;
};
