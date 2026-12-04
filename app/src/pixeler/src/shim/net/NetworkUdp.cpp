#include "NetworkUdp.h"
#include "WiFi.h"

#include <algorithm>
#include <cstring>
#include <fcntl.h>
#include <netdb.h>
#include <mutex>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#include "pc_network.h"

static constexpr size_t NETWORK_UDP_BUFFER_SIZE = 1460;

struct NetworkUDP::SocketState
{
  std::recursive_mutex mutex;
  std::shared_ptr<PcNetworkEndpoint> endpoint;
  uint32_t generation{0};
  int socket{-1};
};

NetworkUDP::NetworkUDP() : _socket_state(std::make_shared<SocketState>()) {}
NetworkUDP::~NetworkUDP() { stop(); }

bool NetworkUDP::socketCurrent()
{
  if (_network_epoch && _network_epoch->load() != _network_generation)
    stop();
  return _socket_state->socket >= 0;
}

bool NetworkUDP::registerSocket()
{
  const auto state = _socket_state;
  const uint32_t generation = ++state->generation;
  const int fd = state->socket;
  const std::weak_ptr<SocketState> weak_state = state;
  auto endpoint = std::make_shared<PcNetworkEndpoint>([weak_state, generation, fd]()
  {
    if (const auto active = weak_state.lock())
    {
      std::lock_guard<std::recursive_mutex> lock(active->mutex);
      if (active->generation == generation && active->socket == fd)
      {
        ++active->generation;
        active->socket = -1;
        ::close(fd);
      }
    }
  });
  state->endpoint = endpoint;
  if (!WiFi.__registerNetworkEndpoint(endpoint, _network_generation))
  {
    stop();
    return false;
  }
  return true;
}

uint8_t NetworkUDP::begin(IPAddress address, uint16_t port)
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  stop();
  _network_epoch = WiFi.__networkEpoch();
  _network_generation = _network_epoch->load();
  _family = address.type() == IPv6 ? AF_INET6 : AF_INET;
  _socket_state->socket = ::socket(_family, SOCK_DGRAM, 0);
  const int fd = _socket_state->socket;
  if (fd < 0)
    return 0;
  int enabled = 1;
  sockaddr_storage local{};
  socklen_t length = 0;
  const int flags = fcntl(fd, F_GETFL, 0);
  if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled)) < 0 ||
      setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &enabled, sizeof(enabled)) < 0 ||
      flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0 ||
      !pcMakeSocketAddress(address, port, _family, local, length) ||
      bind(fd, reinterpret_cast<sockaddr*>(&local), length) < 0)
  {
    stop();
    return 0;
  }
  if (!socketCurrent() || !registerSocket())
    return 0;
  _server_port = port;
  _tx_ready = true;
  return 1;
}

uint8_t NetworkUDP::begin(uint16_t port) { return begin(pcNetworkBindAddress(), port); }
uint8_t NetworkUDP::beginMulticast(IPAddress address, uint16_t port)
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  const bool ipv6 = address.type() == IPv6;
  if ((ipv6 ? address[0] != 0xff : address[0] < 224 || address[0] > 239) ||
      !begin(ipv6 ? IPAddress(IPv6) : IPAddress(), port))
    return 0;
  bool joined;
  if (ipv6)
  {
    ipv6_mreq group{};
    std::memcpy(&group.ipv6mr_multiaddr, address.rawBytes(), 16);
    group.ipv6mr_interface = address.zone();
    joined = setsockopt(_socket_state->socket, IPPROTO_IPV6, IPV6_JOIN_GROUP, &group, sizeof(group)) == 0;
  }
  else
  {
    ip_mreq group{};
    group.imr_multiaddr.s_addr = static_cast<uint32_t>(address);
    group.imr_interface.s_addr = INADDR_ANY;
    joined = setsockopt(_socket_state->socket, IPPROTO_IP, IP_ADD_MEMBERSHIP, &group, sizeof(group)) == 0;
  }
  if (!joined)
  {
    stop();
    return 0;
  }
  _multicast_ip = address;
  return 1;
}
void NetworkUDP::stop()
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  ++_socket_state->generation;
  if (_socket_state->socket >= 0)
    ::close(_socket_state->socket);
  _socket_state->socket = -1;
  _socket_state->endpoint.reset();
  _network_epoch.reset();
  _server_port = 0;
  _remote_port = 0;
  _multicast_ip = IPAddress();
  _tx.clear();
  _rx.clear();
  _rx_index = 0;
  _tx_ready = false;
}
int NetworkUDP::beginMulticastPacket()
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  return _server_port && _multicast_ip != IPAddress() ? beginPacket(_multicast_ip, _server_port) : 0;
}
int NetworkUDP::beginPacket()
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  socketCurrent();
  if (!_remote_port)
    return 0;
  if (_socket_state->socket < 0)
  {
    _network_epoch = WiFi.__networkEpoch();
    _network_generation = _network_epoch->load();
    _family = _remote_ip.type() == IPv6 ? AF_INET6 : AF_INET;
    _socket_state->socket = ::socket(_family, SOCK_DGRAM, 0);
    const int fd = _socket_state->socket;
    if (fd < 0)
      return 0;
    const int flags = fcntl(fd, F_GETFL, 0);
    int enabled = 1;
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0 ||
        setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &enabled, sizeof(enabled)) < 0)
    {
      stop();
      return 0;
    }
    if (!registerSocket())
      return 0;
  }
  _tx.clear();
  _tx_ready = true;
  return 1;
}
int NetworkUDP::beginPacket(IPAddress ip, uint16_t port)
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  socketCurrent();
  _remote_ip = ip;
  _remote_port = port;
  return beginPacket();
}
int NetworkUDP::beginPacket(const char* host, uint16_t port)
{
  if (!host)
    return 0;
  addrinfo hints{};
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_DGRAM;
  addrinfo* addresses = nullptr;
  if (getaddrinfo(host, nullptr, &hints, &addresses) != 0)
    return 0;
  const IPAddress ip = pcAddressFromSocket(addresses->ai_addr);
  freeaddrinfo(addresses);
  return beginPacket(ip, port);
}
int NetworkUDP::endPacket()
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  if (!socketCurrent() || !WiFi.__networkReady() || !_tx_ready || !_remote_port)
    return 0;
  sockaddr_storage remote{};
  socklen_t length = 0;
  if (!pcMakeSocketAddress(_remote_ip, _remote_port, _family, remote, length))
    return 0;
  return sendto(_socket_state->socket, _tx.data(), _tx.size(), 0, reinterpret_cast<sockaddr*>(&remote), length) >= 0 ? 1 : 0;
}
size_t NetworkUDP::write(uint8_t data)
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  if (!socketCurrent() || !_tx_ready)
    return 0;
  if (_tx.size() == NETWORK_UDP_BUFFER_SIZE)
  {
    endPacket();
    _tx.clear();
  }
  _tx.push_back(data);
  return 1;
}
size_t NetworkUDP::write(const uint8_t* buffer, size_t size)
{
  size_t count = 0;
  while (count < size && write(buffer[count]))
    ++count;
  return count;
}
void NetworkUDP::flush() { clear(); }
int NetworkUDP::parsePacket()
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  if (!socketCurrent() || !_rx.empty())
    return 0;
  int pending = 0;
  if (ioctl(_socket_state->socket, FIONREAD, &pending) < 0 || pending <= 0)
    return 0;
  _rx.resize(NETWORK_UDP_BUFFER_SIZE);
  sockaddr_storage remote{};
  socklen_t length = sizeof(remote);
  const ssize_t count = recvfrom(_socket_state->socket, _rx.data(), _rx.size(), MSG_DONTWAIT, reinterpret_cast<sockaddr*>(&remote), &length);
  if (count <= 0)
  {
    _rx.clear();
    return 0;
  }
  _rx.resize(static_cast<size_t>(count));
  _rx_index = 0;
  _remote_ip = pcAddressFromSocket(reinterpret_cast<sockaddr*>(&remote));
  _remote_port = pcPortFromSocket(reinterpret_cast<sockaddr*>(&remote));
  return static_cast<int>(count);
}
int NetworkUDP::available()
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  return socketCurrent() ? static_cast<int>(_rx.size() - _rx_index) : 0;
}
int NetworkUDP::read()
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  if (!socketCurrent() || _rx.empty())
    return -1;
  const int value = _rx[_rx_index++];
  if (_rx_index == _rx.size())
    clear();
  return value;
}
int NetworkUDP::read(unsigned char* buffer, size_t len) { return read(reinterpret_cast<char*>(buffer), len); }
int NetworkUDP::read(char* buffer, size_t len)
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  if (!socketCurrent())
    return 0;
  const size_t count = std::min(len, _rx.size() - _rx_index);
  if (count)
    std::memcpy(buffer, _rx.data() + _rx_index, count);
  _rx_index += count;
  if (_rx_index == _rx.size())
    clear();
  return static_cast<int>(count);
}
int NetworkUDP::peek()
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  return !socketCurrent() || _rx.empty() ? -1 : _rx[_rx_index];
}
void NetworkUDP::clear()
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  _rx.clear();
  _rx_index = 0;
}
IPAddress NetworkUDP::remoteIP()
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  return _remote_ip;
}
uint16_t NetworkUDP::remotePort()
{
  std::lock_guard<std::recursive_mutex> lock(_socket_state->mutex);
  return _remote_port;
}
