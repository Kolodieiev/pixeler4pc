#pragma once

#include <vector>
#include <atomic>
#include <memory>

#include "Udp.h"

class NetworkUDP : public UDP
{
public:
  NetworkUDP();
  ~NetworkUDP() override;
  NetworkUDP(const NetworkUDP&) = delete;
  NetworkUDP& operator=(const NetworkUDP&) = delete;
  uint8_t begin(IPAddress address, uint16_t port);
  uint8_t begin(uint16_t port) override;
  uint8_t beginMulticast(IPAddress address, uint16_t port) override;
  void stop() override;
  int beginMulticastPacket();
  int beginPacket();
  int beginPacket(IPAddress ip, uint16_t port) override;
  int beginPacket(const char* host, uint16_t port) override;
  int endPacket() override;
  size_t write(uint8_t data) override;
  size_t write(const uint8_t* buffer, size_t size) override;
  void flush() override;
  int parsePacket() override;
  int available() override;
  int read() override;
  int read(unsigned char* buffer, size_t len) override;
  int read(char* buffer, size_t len) override;
  int peek() override;
  void clear();
  IPAddress remoteIP() override;
  uint16_t remotePort() override;
  using Print::write;

private:
  struct SocketState;
  bool socketCurrent();
  bool registerSocket();
  std::shared_ptr<SocketState> _socket_state;
  int _family{AF_INET};
  std::shared_ptr<std::atomic<uint32_t>> _network_epoch;
  uint32_t _network_generation{0};
  IPAddress _multicast_ip;
  IPAddress _remote_ip;
  std::vector<uint8_t> _tx;
  std::vector<uint8_t> _rx;
  size_t _rx_index{0};
  uint16_t _server_port{0};
  uint16_t _remote_port{0};
  bool _tx_ready{false};
};
