#pragma once

#include <memory>

#include "NetworkClient.h"

class NetworkClientSecure : public NetworkClient
{
public:
  NetworkClientSecure();
  ~NetworkClientSecure() override;
  int connect(IPAddress ip, uint16_t port) override;
  int connect(IPAddress ip, uint16_t port, int32_t timeout_ms) override;
  int connect(const char* host, uint16_t port) override;
  int connect(const char* host, uint16_t port, int32_t timeout_ms) override;
  size_t write(uint8_t data) override;
  size_t write(const uint8_t* data, size_t size) override;
  int available() override;
  int read() override;
  int read(uint8_t* buffer, size_t size) override;
  int peek() override;
  void stop() override;
  uint8_t connected() override;
  void setInsecure();
  void setCACert(const char* certificate);
  void setCertificate(const char* certificate);
  void setPrivateKey(const char* key);
  void useBuiltinCACertBundle();
  void setHandshakeTimeout(unsigned long seconds);
  using Print::write;

private:
  struct TLSState;
  std::unique_ptr<TLSState> _tls;
};
