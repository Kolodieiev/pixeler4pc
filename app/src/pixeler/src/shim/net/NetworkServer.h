#pragma once

#include <cstdint>
#include <memory>

#include "NetworkClient.h"

class NetworkServer
{
public:
  explicit NetworkServer(uint16_t port);
  NetworkServer(IPAddress address, uint16_t port);
  ~NetworkServer();
  NetworkServer(const NetworkServer&) = delete;
  NetworkServer& operator=(const NetworkServer&) = delete;

  void begin();
  void begin(uint16_t port);
  void close();
  void setNoDelay(bool enabled);
  NetworkClient accept();

private:
  struct State;
  std::shared_ptr<State> _state;
  IPAddress _address;
  uint16_t _port;
  bool _no_delay{false};
};
