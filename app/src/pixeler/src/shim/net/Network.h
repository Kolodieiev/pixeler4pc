#pragma once

#include "NetworkClient.h"
#include "NetworkServer.h"
#include "NetworkUdp.h"
#include "WiFi.h"

class NetworkManager : public Printable
{
public:
  bool begin() { return true; }
  bool isOnline() { return WiFi.isConnected(); }
  int hostByName(const char* host, IPAddress& result);
  WiFiEventId_t onEvent(WiFiEventCb callback, WiFiEvent_t event = ARDUINO_EVENT_MAX) { return WiFi.onEvent(callback, event); }
  void removeEvent(WiFiEventId_t id) { WiFi.removeEvent(id); }
  size_t printTo(Print& output) const { return output.print(WiFi.localIP()); }
};

extern NetworkManager Network;
