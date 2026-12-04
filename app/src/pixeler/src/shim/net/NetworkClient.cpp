#include "NetworkClient.h"
#include "WiFi.h"
#include "pc_network.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

struct NetworkClient::State
{
  ~State()
  {
    const int fd = socket.exchange(-1);
    if (fd >= 0)
      ::close(fd);
  }
  std::recursive_mutex mutex;
  std::shared_ptr<PcNetworkEndpoint> endpoint;
  uint32_t generation{0};
  bool current()
  {
    if (socket.load() >= 0 && network_epoch && network_epoch->load() != network_generation)
    {
      const int fd = socket.exchange(-1);
      if (fd >= 0)
      {
        ::shutdown(fd, SHUT_RDWR);
        ::close(fd);
      }
    }
    return socket.load() >= 0;
  }
  std::shared_ptr<std::atomic<uint32_t>> network_epoch;
  uint32_t network_generation{0};
  std::atomic<int> socket{-1};
};

NetworkClient::NetworkClient() : _state(std::make_shared<State>()) {}
NetworkClient::~NetworkClient() = default;

void NetworkClient::clear()
{
  uint8_t buffer[512];
  while (available() > 0)
  {
    if (read(buffer, sizeof(buffer)) <= 0)
      break;
  }
}

size_t NetworkClient::write(Stream& stream)
{
  uint8_t buffer[1024];
  size_t total = 0;
  while (stream.available() > 0)
  {
    const size_t count = stream.readBytes(buffer, std::min<size_t>(stream.available(), sizeof(buffer)));
    if (!count)
      break;
    const size_t sent = write(buffer, count);
    total += sent;
    if (sent != count)
      break;
  }
  return total;
}

bool NetworkClient::adoptSocket(int fd)
{
  if (!WiFi.__networkReady())
  {
    ::close(fd);
    return false;
  }
  const auto epoch = WiFi.__networkEpoch();
  const uint32_t network_generation = epoch->load();
  std::lock_guard<std::recursive_mutex> lock(_state->mutex);
  const uint32_t generation = ++_state->generation;
  _state->network_epoch = epoch;
  _state->network_generation = network_generation;
  _state->socket = fd;
  const std::weak_ptr<State> weak_state = _state;
  auto endpoint = std::make_shared<PcNetworkEndpoint>([weak_state, generation, fd]()
  {
    if (const auto active = weak_state.lock())
    {
      std::lock_guard<std::recursive_mutex> guard(active->mutex);
      if (active->generation == generation && active->socket.load() == fd)
      {
        ++active->generation;
        active->socket = -1;
        ::shutdown(fd, SHUT_RDWR);
        ::close(fd);
      }
    }
  });
  _state->endpoint = endpoint;
  if (!WiFi.__registerNetworkEndpoint(endpoint, network_generation))
  {
    stop();
    return false;
  }
  return true;
}
std::recursive_mutex& NetworkClient::socketMutex() const { return _state->mutex; }
int NetworkClient::socketFd() const
{
  std::lock_guard<std::recursive_mutex> lock(_state->mutex);
  return _state->current() ? _state->socket.load() : -1;
}

int NetworkClient::connect(IPAddress ip, uint16_t port) { return connect(ip, port, _connect_timeout); }
int NetworkClient::connect(IPAddress ip, uint16_t port, int32_t timeout_ms) { return connect(ip.toString(true).c_str(), port, timeout_ms); }
int NetworkClient::connect(const char* host, uint16_t port) { return connect(host, port, _connect_timeout); }

int NetworkClient::connect(const char* host, uint16_t port, int32_t timeout_ms)
{
  log_i("TCP: спроба підключення до %s:%u", host ? host : "(null)", static_cast<unsigned int>(port));
  stop();
  if (!host || !*host)
  {
    log_e("TCP: не вказано адресу сервера");
    return 0;
  }
  if (!WiFi.__networkReady())
  {
    log_e("TCP: фіктивна мережа WiFi не підключена");
    return 0;
  }
  const auto network_epoch = WiFi.__networkEpoch();
  const uint32_t network_generation = network_epoch->load();
  char service[6];
  std::snprintf(service, sizeof(service), "%u", static_cast<unsigned>(port));
  addrinfo hints{};
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  addrinfo* addresses = nullptr;
  const int dns_result = getaddrinfo(host, service, &hints, &addresses);
  if (dns_result != 0)
  {
    log_e("DNS: не вдалося визначити адресу %s: %s", host, gai_strerror(dns_result));
    return 0;
  }
  int connected_socket = -1;
  int last_error = 0;
  for (addrinfo* address = addresses; address; address = address->ai_next)
  {
    if (network_epoch->load() != network_generation)
      break;
    const int fd = ::socket(address->ai_family, address->ai_socktype, address->ai_protocol);
    if (fd < 0)
    {
      last_error = errno;
      continue;
    }
    const int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0)
    {
      last_error = errno;
      ::close(fd);
      continue;
    }
    uint32_t generation;
    bool success = false;
    bool pending = false;
    {
      std::lock_guard<std::recursive_mutex> lock(_state->mutex);
      generation = ++_state->generation;
      _state->network_epoch = network_epoch;
      _state->network_generation = network_generation;
      _state->socket = fd;
      const std::weak_ptr<State> weak_state = _state;
      auto endpoint = std::make_shared<PcNetworkEndpoint>([weak_state, generation, fd]()
      {
        if (const auto active = weak_state.lock())
        {
          std::lock_guard<std::recursive_mutex> lock(active->mutex);
          if (active->generation == generation && active->socket.load() == fd)
          {
            ++active->generation;
            active->socket = -1;
            ::shutdown(fd, SHUT_RDWR);
            ::close(fd);
          }
        }
      });
      _state->endpoint = endpoint;
      if (!WiFi.__registerNetworkEndpoint(endpoint, network_generation))
      {
        stop();
        break;
      }
      const int result = ::connect(fd, address->ai_addr, address->ai_addrlen);
      success = result == 0;
      pending = !success && errno == EINPROGRESS;
      if (!success && !pending)
        last_error = errno;
    }
    if (pending)
    {
      const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(std::max<int32_t>(timeout_ms, 0));
      while (network_epoch->load() == network_generation)
      {
        const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
        if (timeout_ms >= 0 && remaining <= 0)
        {
          last_error = ETIMEDOUT;
          break;
        }
        pollfd descriptor{fd, POLLOUT, 0};
        const int polled = poll(&descriptor, 1, timeout_ms < 0 ? 50 : static_cast<int>(std::min<int64_t>(remaining, 50)));
        if (polled == 0)
          continue;
        if (polled < 0 && errno == EINTR)
          continue;
        std::lock_guard<std::recursive_mutex> lock(_state->mutex);
        if (polled > 0 && _state->generation == generation && _state->socket.load() == fd)
        {
          int error = 0;
          socklen_t length = sizeof(error);
          success = getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &length) == 0 && error == 0;
          if (!success)
            last_error = error ? error : errno;
        }
        else if (polled < 0)
          last_error = errno;
        break;
      }
    }
    if (success)
    {
      std::lock_guard<std::recursive_mutex> lock(_state->mutex);
      if (_state->generation == generation && _state->socket.load() == fd &&
          network_epoch->load() == network_generation)
      {
        connected_socket = fd;
        break;
      }
    }
    {
      std::lock_guard<std::recursive_mutex> lock(_state->mutex);
      if (_state->generation == generation && _state->socket.load() == fd)
        stop();
    }
  }
  freeaddrinfo(addresses);
  if (connected_socket >= 0 && socketFd() == connected_socket)
    return 1;
  if (network_epoch->load() != network_generation)
    log_e("TCP: підключення до %s:%u скасовано через зміну стану WiFi", host, static_cast<unsigned int>(port));
  else if (last_error)
    log_e("TCP: не вдалося підключитися до %s:%u: %s (%d)", host, static_cast<unsigned int>(port), std::strerror(last_error), last_error);
  else
    log_e("TCP: не вдалося підключитися до %s:%u", host, static_cast<unsigned int>(port));
  return 0;
}

size_t NetworkClient::write(uint8_t data) { return write(&data, 1); }
size_t NetworkClient::write(const uint8_t* data, size_t size)
{
  const int fd = socketFd();
  if (fd < 0)
    return 0;
  size_t sent = 0;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(getTimeout());
  while (sent < size)
  {
    ssize_t count;
    int error;
    {
      std::lock_guard<std::recursive_mutex> lock(_state->mutex);
      if (socketFd() != fd)
        break;
      count = send(fd, data + sent, size - sent, MSG_NOSIGNAL);
      error = errno;
    }
    if (count > 0)
      sent += static_cast<size_t>(count);
    else if (count < 0 && error == EINTR)
      continue;
    else if (count < 0 && (error == EAGAIN || error == EWOULDBLOCK))
    {
      const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
      if (remaining <= 0)
        break;
      pollfd descriptor{fd, POLLOUT, 0};
      const int polled = poll(&descriptor, 1, static_cast<int>(std::min<int64_t>(remaining, 50)));
      if (polled < 0 && errno != EINTR)
        break;
    }
    else
      break;
  }
  return sent;
}

int NetworkClient::available()
{
  std::lock_guard<std::recursive_mutex> lock(_state->mutex);
  int count = 0;
  const int fd = socketFd();
  return fd >= 0 && ioctl(fd, FIONREAD, &count) == 0 ? count : 0;
}
int NetworkClient::read()
{
  uint8_t byte;
  return read(&byte, 1) == 1 ? byte : -1;
}
int NetworkClient::read(uint8_t* buffer, size_t size)
{
  std::lock_guard<std::recursive_mutex> lock(_state->mutex);
  const int fd = socketFd();
  if (fd < 0 || !size)
    return -1;
  const ssize_t count = recv(fd, buffer, size, MSG_DONTWAIT);
  return count > 0 ? static_cast<int>(count) : -1;
}
int NetworkClient::peek()
{
  std::lock_guard<std::recursive_mutex> lock(_state->mutex);
  const int fd = socketFd();
  if (fd < 0)
    return -1;
  uint8_t byte;
  return recv(fd, &byte, 1, MSG_PEEK | MSG_DONTWAIT) == 1 ? byte : -1;
}
void NetworkClient::flush() {}
void NetworkClient::stop()
{
  std::lock_guard<std::recursive_mutex> lock(_state->mutex);
  ++_state->generation;
  _state->endpoint.reset();
  const int fd = _state->socket.exchange(-1);
  if (fd >= 0)
  {
    ::shutdown(fd, SHUT_RDWR);
    ::close(fd);
  }
}
uint8_t NetworkClient::connected()
{
  std::lock_guard<std::recursive_mutex> lock(_state->mutex);
  const int fd = socketFd();
  if (fd < 0)
    return 0;
  uint8_t byte;
  const ssize_t result = recv(fd, &byte, 1, MSG_PEEK | MSG_DONTWAIT);
  return result > 0 || (result < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) ? 1 : 0;
}
void NetworkClient::setConnectionTimeout(uint32_t timeout) { _connect_timeout = timeout; }
int NetworkClient::setNoDelay(bool enabled)
{
  std::lock_guard<std::recursive_mutex> lock(_state->mutex);
  const int value = enabled ? 1 : 0;
  const int fd = socketFd();
  return fd >= 0 ? setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &value, sizeof(value)) : -1;
}
bool NetworkClient::getNoDelay()
{
  std::lock_guard<std::recursive_mutex> lock(_state->mutex);
  int value = 0;
  socklen_t length = sizeof(value);
  const int fd = socketFd();
  return fd >= 0 && getsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &value, &length) == 0 && value;
}
IPAddress NetworkClient::remoteIP() const
{
  std::lock_guard<std::recursive_mutex> lock(_state->mutex);
  sockaddr_storage address{};
  socklen_t length = sizeof(address);
  const int fd = socketFd();
  return fd >= 0 && getpeername(fd, reinterpret_cast<sockaddr*>(&address), &length) == 0
             ? pcAddressFromSocket(reinterpret_cast<sockaddr*>(&address)) : IPAddress();
}
uint16_t NetworkClient::remotePort() const
{
  std::lock_guard<std::recursive_mutex> lock(_state->mutex);
  sockaddr_storage address{};
  socklen_t length = sizeof(address);
  const int fd = socketFd();
  return fd >= 0 && getpeername(fd, reinterpret_cast<sockaddr*>(&address), &length) == 0
             ? pcPortFromSocket(reinterpret_cast<sockaddr*>(&address)) : 0;
}
IPAddress NetworkClient::localIP() const
{
  std::lock_guard<std::recursive_mutex> lock(_state->mutex);
  sockaddr_storage address{};
  socklen_t length = sizeof(address);
  const int fd = socketFd();
  return fd >= 0 && getsockname(fd, reinterpret_cast<sockaddr*>(&address), &length) == 0
             ? pcAddressFromSocket(reinterpret_cast<sockaddr*>(&address)) : IPAddress();
}
uint16_t NetworkClient::localPort() const
{
  std::lock_guard<std::recursive_mutex> lock(_state->mutex);
  sockaddr_storage address{};
  socklen_t length = sizeof(address);
  const int fd = socketFd();
  return fd >= 0 && getsockname(fd, reinterpret_cast<sockaddr*>(&address), &length) == 0
             ? pcPortFromSocket(reinterpret_cast<sockaddr*>(&address)) : 0;
}
