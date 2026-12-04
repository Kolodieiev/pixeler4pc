#include "NetworkServer.h"

#include "WiFi.h"
#include "pc_network.h"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

struct NetworkServer::State
{
  ~State()
  {
    if (fd >= 0)
      ::close(fd);
  }
  std::mutex mutex;
  std::shared_ptr<PcNetworkEndpoint> endpoint;
  int fd{-1};
  uint32_t generation{0};
};

NetworkServer::NetworkServer(uint16_t port) : _state(std::make_shared<State>()), _port(port) {}
NetworkServer::NetworkServer(IPAddress address, uint16_t port)
    : _state(std::make_shared<State>()), _address(address), _port(port) {}
NetworkServer::~NetworkServer() { close(); }

void NetworkServer::begin(uint16_t port)
{
  _port = port;
  begin();
}

void NetworkServer::begin()
{
  close();
  if (!WiFi.__networkReady())
  {
    log_e("TCP server: Wi-Fi не підключено");
    return;
  }
  const auto epoch = WiFi.__networkEpoch();
  const uint32_t generation = epoch->load();
  const int fd = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
  if (fd < 0)
  {
    log_e("TCP server: socket: %s", std::strerror(errno));
    return;
  }
  const int reuse = 1;
  setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
  IPAddress address = _address;
  const IPAddress bind_address = pcNetworkBindAddress();
  if (address == IPAddress() && bind_address != IPAddress())
    address = bind_address;
  sockaddr_storage storage{};
  socklen_t length = 0;
  if (!pcMakeSocketAddress(address, _port, AF_INET, storage, length))
  {
    log_e("TCP server: адреса %s не підтримується (потрібна IPv4)", address.toString().c_str());
    ::close(fd);
    return;
  }
  if (::bind(fd, reinterpret_cast<sockaddr*>(&storage), length) != 0)
  {
    log_e("TCP server: bind %s:%u: %s", address.toString().c_str(), static_cast<unsigned>(_port), std::strerror(errno));
    ::close(fd);
    return;
  }
  if (::listen(fd, SOMAXCONN) != 0)
  {
    log_e("TCP server: listen %s:%u: %s", address.toString().c_str(), static_cast<unsigned>(_port), std::strerror(errno));
    ::close(fd);
    return;
  }

  std::lock_guard<std::mutex> lock(_state->mutex);
  _state->fd = fd;
  const uint32_t socket_generation = ++_state->generation;
  const std::weak_ptr<State> weak_state = _state;
  auto endpoint = std::make_shared<PcNetworkEndpoint>([weak_state, fd, socket_generation]()
  {
    if (const auto state = weak_state.lock())
    {
      std::lock_guard<std::mutex> guard(state->mutex);
      if (state->fd == fd && state->generation == socket_generation)
      {
        state->fd = -1;
        ++state->generation;
        ::close(fd);
      }
    }
  });
  _state->endpoint = endpoint;
  if (!WiFi.__registerNetworkEndpoint(endpoint, generation))
  {
    log_e("TCP server: мережа вимкнулася під час запуску");
    _state->fd = -1;
    ::close(fd);
    return;
  }
  log_i("TCP server: прослуховується %s:%u", address.toString().c_str(), static_cast<unsigned>(_port));
}

void NetworkServer::close()
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  if (_state->fd >= 0)
  {
    ::close(_state->fd);
    _state->fd = -1;
    ++_state->generation;
  }
  _state->endpoint.reset();
}

void NetworkServer::setNoDelay(bool enabled) { _no_delay = enabled; }

NetworkClient NetworkServer::accept()
{
  NetworkClient client;
  std::lock_guard<std::mutex> lock(_state->mutex);
  if (_state->fd < 0)
    return client;
  const int fd = ::accept4(_state->fd, nullptr, nullptr, SOCK_NONBLOCK);
  if (fd >= 0)
  {
    const int no_delay = _no_delay ? 1 : 0;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &no_delay, sizeof(no_delay));
    client.adoptSocket(fd);
  }
  return client;
}
