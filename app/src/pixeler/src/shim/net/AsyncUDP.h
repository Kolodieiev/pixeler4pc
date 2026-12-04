#pragma once

#include <functional>
#include <memory>
#include <vector>

#include "IPAddress.h"
#include "Stream.h"
#include "defines.h"

enum tcpip_adapter_if_t : uint8_t
{
  TCPIP_ADAPTER_IF_STA,
  TCPIP_ADAPTER_IF_AP,
  TCPIP_ADAPTER_IF_ETH,
  TCPIP_ADAPTER_IF_PPP,
  TCPIP_ADAPTER_IF_MAX
};

class AsyncUDP;
class AsyncUDPPacket;
using AuPacketHandlerFunction = std::function<void(AsyncUDPPacket&)>;
using AuPacketHandlerFunctionWithArg = std::function<void(void*, AsyncUDPPacket&)>;

class AsyncUDPMessage : public Print
{
public:
  explicit AsyncUDPMessage(size_t size = 1460);
  size_t write(const uint8_t* data, size_t len) override;
  size_t write(uint8_t data) override;
  size_t space();
  uint8_t* data();
  size_t length();
  void flush();
  operator bool() { return !_buffer.empty(); }
  using Print::write;

private:
  std::vector<uint8_t> _buffer;
  size_t _index{0};
};

class AsyncUDPPacket : public Stream
{
public:
  AsyncUDPPacket(const AsyncUDPPacket& packet);
  AsyncUDPPacket& operator=(const AsyncUDPPacket& packet);
  uint8_t* data();
  size_t length();
  bool isBroadcast();
  bool isMulticast();
  bool isIPv6();
  tcpip_adapter_if_t interface();
  IPAddress localIP();
  IPAddress localIPv6();
  uint16_t localPort();
  IPAddress remoteIP();
  IPAddress remoteIPv6();
  uint16_t remotePort();
  void remoteMac(uint8_t* mac);
  size_t send(AsyncUDPMessage& message);
  int available() override;
  size_t read(uint8_t* data, size_t len);
  int read() override;
  int peek() override;
  void flush() override;
  size_t write(const uint8_t* data, size_t len) override;
  size_t write(uint8_t data) override;
  using Print::write;

private:
  friend class AsyncUDP;
  AsyncUDPPacket(AsyncUDP* udp, std::shared_ptr<std::vector<uint8_t>> data, IPAddress local_ip,
                 uint16_t local_port, IPAddress remote_ip, uint16_t remote_port, tcpip_adapter_if_t interface, unsigned int interface_index);
  AsyncUDP* _udp;
  std::shared_ptr<std::vector<uint8_t>> _data;
  IPAddress _local_ip;
  IPAddress _remote_ip;
  size_t _index{0};
  uint16_t _local_port;
  uint16_t _remote_port;
  unsigned int _interface_index{0};
  uint8_t _remote_mac[6]{};
  bool _mac_resolved{false};
  tcpip_adapter_if_t _interface{TCPIP_ADAPTER_IF_MAX};
};

class AsyncUDP : public Print
{
public:
  AsyncUDP();
  ~AsyncUDP() override;
  AsyncUDP(const AsyncUDP&) = delete;
  AsyncUDP& operator=(const AsyncUDP&) = delete;
  void onPacket(AuPacketHandlerFunctionWithArg callback, void* arg = nullptr);
  void onPacket(AuPacketHandlerFunction callback);
  bool listen(IPAddress address, uint16_t port);
  bool listen(const ip_addr_t* address, uint16_t port);
  bool listen(uint16_t port);
  bool listenMulticast(IPAddress address, uint16_t port, uint8_t ttl = 1, tcpip_adapter_if_t interface = TCPIP_ADAPTER_IF_MAX);
  bool listenMulticast(const ip_addr_t* address, uint16_t port, uint8_t ttl = 1, tcpip_adapter_if_t interface = TCPIP_ADAPTER_IF_MAX);
  bool connect(IPAddress address, uint16_t port);
  bool connect(const ip_addr_t* address, uint16_t port);
  void close();
  size_t writeTo(const uint8_t* data, size_t len, IPAddress address, uint16_t port, tcpip_adapter_if_t interface = TCPIP_ADAPTER_IF_MAX);
  size_t writeTo(const uint8_t* data, size_t len, const ip_addr_t* address, uint16_t port, tcpip_adapter_if_t interface = TCPIP_ADAPTER_IF_MAX);
  size_t write(const uint8_t* data, size_t len) override;
  size_t write(uint8_t data) override;
  size_t broadcastTo(uint8_t* data, size_t len, uint16_t port, tcpip_adapter_if_t interface = TCPIP_ADAPTER_IF_MAX);
  size_t broadcastTo(const char* data, uint16_t port, tcpip_adapter_if_t interface = TCPIP_ADAPTER_IF_MAX);
  size_t broadcast(uint8_t* data, size_t len);
  size_t broadcast(const char* data);
  size_t sendTo(AsyncUDPMessage& message, IPAddress address, uint16_t port, tcpip_adapter_if_t interface = TCPIP_ADAPTER_IF_MAX);
  size_t sendTo(AsyncUDPMessage& message, const ip_addr_t* address, uint16_t port, tcpip_adapter_if_t interface = TCPIP_ADAPTER_IF_MAX);
  size_t send(AsyncUDPMessage& message);
  size_t broadcastTo(AsyncUDPMessage& message, uint16_t port, tcpip_adapter_if_t interface = TCPIP_ADAPTER_IF_MAX);
  size_t broadcast(AsyncUDPMessage& message);
  size_t dropCount();
  IPAddress listenIP();
  IPAddress listenIPv6();
  bool connected();
  esp_err_t lastErr();
  operator bool() { return connected(); }
  using Print::write;

private:
  struct State;
  std::shared_ptr<State> _state;
};
