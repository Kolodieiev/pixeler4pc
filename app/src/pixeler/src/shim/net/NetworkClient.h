#pragma once

#include <memory>
#include <mutex>

#include "Client.h"

class NetworkClient : public Client
{
public:
  NetworkClient();
  ~NetworkClient() override;
  int connect(IPAddress ip, uint16_t port) override;
  virtual int connect(IPAddress ip, uint16_t port, int32_t timeout_ms);
  int connect(const char* host, uint16_t port) override;
  virtual int connect(const char* host, uint16_t port, int32_t timeout_ms);
  size_t write(uint8_t data) override;
  size_t write(const uint8_t* data, size_t size) override;
  int available() override;
  int read() override;
  virtual int read(uint8_t* buffer, size_t size);
  int peek() override;
  void flush() override;
  void clear();
  size_t write_P(const char* data, size_t size) { return write(data, size); }
  size_t write(Stream& stream);
  void stop() override;
  uint8_t connected() override;
  operator bool() override { return connected(); }
  void setConnectionTimeout(uint32_t timeout);
  int setNoDelay(bool enabled);
  bool getNoDelay();
  IPAddress remoteIP() const;
  uint16_t remotePort() const;
  IPAddress localIP() const;
  uint16_t localPort() const;
  using Print::write;

protected:
  int socketFd() const;
  std::recursive_mutex& socketMutex() const;

private:
  friend class NetworkServer;
  bool adoptSocket(int fd);
  struct State;
  std::shared_ptr<State> _state;
  uint32_t _connect_timeout{5000};
};
