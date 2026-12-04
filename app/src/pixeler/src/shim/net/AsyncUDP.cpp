#include "AsyncUDP.h"
#include "WiFi.h"
#include "lwip/err.h"
#include "pc_network.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <poll.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

static constexpr size_t UDP_MAX_PAYLOAD = 1460;

static err_t socketError(int error)
{
  switch (error)
  {
    case 0: return ERR_OK;
    case ENOMEM: case ENOBUFS: return ERR_MEM;
    case ETIMEDOUT: return ERR_TIMEOUT;
    case ENETUNREACH: case EHOSTUNREACH: return ERR_RTE;
    case EINPROGRESS: return ERR_INPROGRESS;
    case EAGAIN: return ERR_WOULDBLOCK;
    case EADDRINUSE: return ERR_USE;
    case EALREADY: return ERR_ALREADY;
    case EISCONN: return ERR_ISCONN;
    case ECONNREFUSED: case ENOTCONN: return ERR_CONN;
    case ECONNABORTED: return ERR_ABRT;
    case ECONNRESET: return ERR_RST;
    case EBADF: case EINVAL: return ERR_ARG;
    default: return ERR_IF;
  }
}

struct AsyncUDP::State
{
  std::mutex mutex;
  std::thread worker;
  AuPacketHandlerFunction handler;
  IPAddress remote_ip;
  std::shared_ptr<std::atomic<uint32_t>> network_epoch;
  std::shared_ptr<PcNetworkEndpoint> endpoint;
  uint32_t network_generation{0};
  std::atomic<bool> running{false};
  std::atomic<uint32_t> generation{0};
  std::atomic<uint32_t> dropped{0};
  int socket{-1};
  int family{AF_INET};
  int error{0};
  uint16_t local_port{0};
  uint16_t remote_port{0};
};

AsyncUDPMessage::AsyncUDPMessage(size_t size) : _buffer(std::min(size, UDP_MAX_PAYLOAD)) {}

size_t AsyncUDPMessage::write(const uint8_t* data, size_t len)
{
  const size_t count = std::min(len, space());
  if (count)
    std::memcpy(_buffer.data() + _index, data, count);
  _index += count;
  return count;
}

size_t AsyncUDPMessage::write(uint8_t data) { return write(&data, 1); }
size_t AsyncUDPMessage::space() { return _buffer.size() - _index; }
uint8_t* AsyncUDPMessage::data() { return _buffer.data(); }
size_t AsyncUDPMessage::length() { return _index; }
void AsyncUDPMessage::flush() { _index = 0; }

AsyncUDPPacket::AsyncUDPPacket(AsyncUDP* udp, std::shared_ptr<std::vector<uint8_t>> data, IPAddress local_ip,
                               uint16_t local_port, IPAddress remote_ip, uint16_t remote_port, tcpip_adapter_if_t interface,
                               unsigned int interface_index)
    : _udp(udp), _data(std::move(data)), _local_ip(local_ip), _remote_ip(remote_ip),
      _local_port(local_port), _remote_port(remote_port), _interface_index(interface_index), _interface(interface) {}

AsyncUDPPacket::AsyncUDPPacket(const AsyncUDPPacket& packet)
    : _udp(packet._udp), _data(packet._data), _local_ip(packet._local_ip), _remote_ip(packet._remote_ip),
      _local_port(packet._local_port), _remote_port(packet._remote_port), _interface_index(packet._interface_index),
      _mac_resolved(packet._mac_resolved), _interface(packet._interface)
{
  std::memcpy(_remote_mac, packet._remote_mac, sizeof(_remote_mac));
}

AsyncUDPPacket& AsyncUDPPacket::operator=(const AsyncUDPPacket& packet)
{
  if (this != &packet)
  {
    _udp = packet._udp;
    _data = packet._data;
    _local_ip = packet._local_ip;
    _remote_ip = packet._remote_ip;
    _local_port = packet._local_port;
    _remote_port = packet._remote_port;
    _interface_index = packet._interface_index;
    std::memcpy(_remote_mac, packet._remote_mac, sizeof(_remote_mac));
    _mac_resolved = packet._mac_resolved;
    _interface = packet._interface;
    _index = 0;
  }
  return *this;
}

uint8_t* AsyncUDPPacket::data() { return _data->data(); }
size_t AsyncUDPPacket::length() { return _data->size(); }
bool AsyncUDPPacket::isBroadcast() { return _local_ip.type() == IPv4 && (_local_ip == IPAddress() || _local_ip[3] == 255); }
bool AsyncUDPPacket::isMulticast()
{
  return _local_ip.type() == IPv6 ? _local_ip[0] == 0xff : _local_ip[0] >= 224 && _local_ip[0] <= 239;
}
bool AsyncUDPPacket::isIPv6() { return _local_ip.type() == IPv6; }
tcpip_adapter_if_t AsyncUDPPacket::interface() { return _interface; }
IPAddress AsyncUDPPacket::localIP() { return _local_ip.type() == IPv4 ? _local_ip : IPAddress(); }
IPAddress AsyncUDPPacket::localIPv6() { return _local_ip.type() == IPv6 ? _local_ip : IPAddress(IPv6); }
uint16_t AsyncUDPPacket::localPort() { return _local_port; }
IPAddress AsyncUDPPacket::remoteIP() { return _remote_ip.type() == IPv4 ? _remote_ip : IPAddress(); }
IPAddress AsyncUDPPacket::remoteIPv6() { return _remote_ip.type() == IPv6 ? _remote_ip : IPAddress(IPv6); }
uint16_t AsyncUDPPacket::remotePort() { return _remote_port; }
void AsyncUDPPacket::remoteMac(uint8_t* mac)
{
  if (!_mac_resolved)
  {
    pcLookupNeighborMac(_remote_ip, _interface_index, _remote_mac);
    _mac_resolved = true;
  }
  std::memcpy(mac, _remote_mac, 6);
}
size_t AsyncUDPPacket::send(AsyncUDPMessage& message) { return write(message.data(), message.length()); }
int AsyncUDPPacket::available() { return static_cast<int>(_data->size() - _index); }
size_t AsyncUDPPacket::read(uint8_t* data, size_t len)
{
  const size_t count = std::min(len, _data->size() - _index);
  if (count)
    std::memcpy(data, _data->data() + _index, count);
  _index += count;
  return count;
}
int AsyncUDPPacket::read() { return _index < _data->size() ? (*_data)[_index++] : -1; }
int AsyncUDPPacket::peek() { return _index < _data->size() ? (*_data)[_index] : -1; }
void AsyncUDPPacket::flush() { _index = _data->size(); }
size_t AsyncUDPPacket::write(const uint8_t* data, size_t len) { return _udp->writeTo(data, len, _remote_ip, _remote_port); }
size_t AsyncUDPPacket::write(uint8_t data) { return write(&data, 1); }

AsyncUDP::AsyncUDP() : _state(std::make_shared<State>()) {}
AsyncUDP::~AsyncUDP() { close(); }

void AsyncUDP::onPacket(AuPacketHandlerFunctionWithArg callback, void* arg)
{
  onPacket(callback ? AuPacketHandlerFunction([callback, arg](AsyncUDPPacket& packet) { callback(arg, packet); })
                    : AuPacketHandlerFunction());
}

void AsyncUDP::onPacket(AuPacketHandlerFunction callback)
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  _state->handler = std::move(callback);
}

bool AsyncUDP::listen(uint16_t port)
{
  const IPAddress address = pcNetworkBindAddress();
  if (address != IPAddress())
    return listen(address, port);
  return listen(IPAddress(IPv6), port) || listen(IPAddress(), port);
}
bool AsyncUDP::listen(const ip_addr_t* address, uint16_t port)
{
  return !address || (address->type == IPADDR_TYPE_V4 && address->addr == 0) ? listen(port) : listen(IPAddress(address), port);
}

bool AsyncUDP::listen(IPAddress address, uint16_t port)
{
  close();
  const auto state = _state;
  const int family = address.type() == IPv6 ? AF_INET6 : AF_INET;
  const int fd = ::socket(family, SOCK_DGRAM, 0);
  if (fd < 0)
  {
    const int error = errno;
    log_e("UDP: socket для %s:%u: %s", address.toString(true).c_str(), static_cast<unsigned>(port), std::strerror(error));
    std::lock_guard<std::mutex> lock(state->mutex);
    state->error = socketError(error);
    return false;
  }
  int enabled = 1;
  const int dual_stack = 0;
  const int flags = fcntl(fd, F_GETFL, 0);
  if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0 ||
      setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &enabled, sizeof(enabled)) < 0 ||
      (family == AF_INET && setsockopt(fd, IPPROTO_IP, IP_PKTINFO, &enabled, sizeof(enabled)) < 0) ||
      (family == AF_INET6 && (setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &dual_stack, sizeof(dual_stack)) < 0 ||
                             setsockopt(fd, IPPROTO_IPV6, IPV6_RECVPKTINFO, &enabled, sizeof(enabled)) < 0)))
  {
    const int error = errno;
    log_e("UDP: налаштування сокета %s:%u: %s", address.toString(true).c_str(), static_cast<unsigned>(port), std::strerror(error));
    ::close(fd);
    std::lock_guard<std::mutex> lock(state->mutex);
    state->error = socketError(error);
    return false;
  }
  if (family == AF_INET6)
    setsockopt(fd, IPPROTO_IP, IP_PKTINFO, &enabled, sizeof(enabled));
  setsockopt(fd, SOL_SOCKET, SO_RXQ_OVFL, &enabled, sizeof(enabled));
  sockaddr_storage local{};
  socklen_t local_size = 0;
  if (!pcMakeSocketAddress(address, port, family, local, local_size))
  {
    log_e("UDP: некоректна адреса %s:%u", address.toString(true).c_str(), static_cast<unsigned>(port));
    ::close(fd);
    std::lock_guard<std::mutex> lock(state->mutex);
    state->error = ERR_ARG;
    return false;
  }
  if (::bind(fd, reinterpret_cast<sockaddr*>(&local), local_size) < 0)
  {
    const int error = errno;
    log_e("UDP: bind %s:%u: %s", address.toString(true).c_str(), static_cast<unsigned>(port), std::strerror(error));
    ::close(fd);
    std::lock_guard<std::mutex> lock(state->mutex);
    state->error = socketError(error);
    return false;
  }
  local_size = sizeof(local);
  getsockname(fd, reinterpret_cast<sockaddr*>(&local), &local_size);
  const auto network_epoch = WiFi.__networkEpoch();
  const uint32_t network_generation = network_epoch->load();
  const wifi_mode_t mode = WiFi.getMode();
  const tcpip_adapter_if_t interface = mode == WIFI_MODE_STA ? TCPIP_ADAPTER_IF_STA
                                       : mode == WIFI_MODE_AP ? TCPIP_ADAPTER_IF_AP : TCPIP_ADAPTER_IF_MAX;
  {
    std::lock_guard<std::mutex> lock(state->mutex);
    state->socket = fd;
    state->family = family;
    state->local_port = pcPortFromSocket(reinterpret_cast<sockaddr*>(&local));
    state->remote_port = 0;
    state->remote_ip = IPAddress();
    state->network_epoch = network_epoch;
    state->network_generation = network_generation;
    state->error = 0;
    state->dropped = 0;
    state->running = true;
  }
  const uint32_t generation = ++state->generation;
  const std::weak_ptr<State> weak_state = state;
  auto endpoint = std::make_shared<PcNetworkEndpoint>([weak_state, generation, fd]()
  {
    if (const auto active = weak_state.lock())
    {
      std::lock_guard<std::mutex> lock(active->mutex);
      if (active->generation == generation && active->socket == fd)
      {
        active->running = false;
        ++active->generation;
        active->socket = -1;
        active->error = ERR_CONN;
        ::close(fd);
      }
    }
  });
  {
    std::lock_guard<std::mutex> lock(state->mutex);
    state->endpoint = endpoint;
  }
  if (!WiFi.__registerNetworkEndpoint(endpoint, network_generation))
  {
    endpoint->close();
    return false;
  }
  try
  {
    state->worker = std::thread([state, this, fd, generation, network_epoch, network_generation, interface]()
    {
      while (state->running && state->generation == generation && network_epoch->load() == network_generation)
      {
        pollfd descriptor{fd, POLLIN, 0};
        if (poll(&descriptor, 1, 100) <= 0)
          continue;
        if (descriptor.revents & POLLERR)
        {
          int error = 0;
          socklen_t length = sizeof(error);
          {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (state->socket == fd && state->generation == generation &&
                getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &length) == 0 && error)
              state->error = socketError(error);
          }
        }
        if (descriptor.revents & (POLLNVAL | POLLHUP))
          break;
        if (!(descriptor.revents & POLLIN))
          continue;
        auto data = std::make_shared<std::vector<uint8_t>>(65536);
        sockaddr_storage remote{};
        union
        {
          cmsghdr alignment;
          char bytes[CMSG_SPACE(sizeof(in_pktinfo)) + CMSG_SPACE(sizeof(in6_pktinfo)) + CMSG_SPACE(sizeof(uint32_t))];
        } control{};
        iovec buffer{data->data(), data->size()};
        msghdr message{};
        message.msg_name = &remote;
        message.msg_namelen = sizeof(remote);
        message.msg_iov = &buffer;
        message.msg_iovlen = 1;
        message.msg_control = control.bytes;
        message.msg_controllen = sizeof(control.bytes);
        ssize_t received;
        {
          std::lock_guard<std::mutex> lock(state->mutex);
          if (state->socket != fd || state->generation != generation || !state->running)
            break;
          received = recvmsg(fd, &message, MSG_DONTWAIT);
        }
        if (received < 0 || !state->running || state->generation != generation || network_epoch->load() != network_generation)
          continue;
        data->resize(static_cast<size_t>(received));
        IPAddress local_ip;
        unsigned int interface_index = 0;
        for (cmsghdr* item = CMSG_FIRSTHDR(&message); item; item = CMSG_NXTHDR(&message, item))
        {
          if (item->cmsg_level == IPPROTO_IP && item->cmsg_type == IP_PKTINFO)
          {
            const auto* info = reinterpret_cast<const in_pktinfo*>(CMSG_DATA(item));
            local_ip = IPAddress(info->ipi_addr.s_addr);
            interface_index = info->ipi_ifindex;
          }
          else if (item->cmsg_level == IPPROTO_IPV6 && item->cmsg_type == IPV6_PKTINFO)
          {
            const auto* info = reinterpret_cast<const in6_pktinfo*>(CMSG_DATA(item));
            interface_index = info->ipi6_ifindex;
            if (IN6_IS_ADDR_V4MAPPED(&info->ipi6_addr))
              local_ip = IPAddress(info->ipi6_addr.s6_addr + 12);
            else
            {
              const bool scoped = IN6_IS_ADDR_LINKLOCAL(&info->ipi6_addr) || IN6_IS_ADDR_MC_LINKLOCAL(&info->ipi6_addr);
              local_ip = IPAddress(IPv6, info->ipi6_addr.s6_addr, scoped ? static_cast<uint8_t>(info->ipi6_ifindex) : 0);
            }
          }
          else if (item->cmsg_level == SOL_SOCKET && item->cmsg_type == SO_RXQ_OVFL &&
                   item->cmsg_len >= CMSG_LEN(sizeof(uint32_t)))
          {
            uint32_t dropped;
            std::memcpy(&dropped, CMSG_DATA(item), sizeof(dropped));
            state->dropped = dropped;
          }
        }
        AuPacketHandlerFunction handler;
        uint16_t local_port;
        {
          std::lock_guard<std::mutex> lock(state->mutex);
          handler = state->handler;
          local_port = state->local_port;
        }
        if (handler && state->running && state->generation == generation && network_epoch->load() == network_generation)
        {
          AsyncUDPPacket packet(this, data, local_ip, local_port, pcAddressFromSocket(reinterpret_cast<sockaddr*>(&remote)),
                                pcPortFromSocket(reinterpret_cast<sockaddr*>(&remote)), interface, interface_index);
          handler(packet);
        }
      }
      if (state->generation == generation)
      {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (state->generation == generation && state->socket == fd)
        {
          state->running = false;
          state->socket = -1;
          if (network_epoch->load() != network_generation)
            state->error = ERR_CONN;
          ::close(fd);
        }
      }
    });
  }
  catch (...)
  {
    std::lock_guard<std::mutex> lock(state->mutex);
    state->running = false;
    state->error = ERR_MEM;
    if (state->socket == fd && state->generation == generation)
    {
      state->socket = -1;
      ::close(fd);
    }
    state->endpoint.reset();
    return false;
  }
  if (!connected())
  {
    close();
    return false;
  }
  return true;
}

bool AsyncUDP::listenMulticast(IPAddress address, uint16_t port, uint8_t ttl, tcpip_adapter_if_t)
{
  const bool ipv6 = address.type() == IPv6;
  if ((ipv6 ? address[0] != 0xff : address[0] < 224 || address[0] > 239) ||
      !listen(ipv6 ? IPAddress(IPv6) : IPAddress(), port))
    return false;
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    bool joined = false;
    if (ipv6)
    {
      ipv6_mreq group{};
      std::memcpy(&group.ipv6mr_multiaddr, address.rawBytes(), 16);
      group.ipv6mr_interface = address.zone();
      const int hops = ttl;
      joined = setsockopt(_state->socket, IPPROTO_IPV6, IPV6_JOIN_GROUP, &group, sizeof(group)) == 0 &&
               setsockopt(_state->socket, IPPROTO_IPV6, IPV6_MULTICAST_HOPS, &hops, sizeof(hops)) == 0;
    }
    else
    {
      ip_mreq group{};
      group.imr_multiaddr.s_addr = static_cast<uint32_t>(address);
      group.imr_interface.s_addr = INADDR_ANY;
      joined = setsockopt(_state->socket, IPPROTO_IP, IP_ADD_MEMBERSHIP, &group, sizeof(group)) == 0 &&
               setsockopt(_state->socket, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof(ttl)) == 0;
    }
    if (joined)
    {
      _state->remote_ip = address;
      _state->remote_port = port;
      return true;
    }
    _state->error = socketError(errno);
  }
  close();
  return false;
}
bool AsyncUDP::listenMulticast(const ip_addr_t* address, uint16_t port, uint8_t ttl, tcpip_adapter_if_t interface)
{
  return address && listenMulticast(IPAddress(address), port, ttl, interface);
}

bool AsyncUDP::connect(IPAddress address, uint16_t port)
{
  if (!listen(0))
    return false;
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    sockaddr_storage destination{};
    socklen_t length = 0;
    if (pcMakeSocketAddress(address, port, _state->family, destination, length) &&
        ::connect(_state->socket, reinterpret_cast<sockaddr*>(&destination), length) == 0)
    {
      _state->remote_ip = address;
      _state->remote_port = port;
      return true;
    }
    _state->error = socketError(errno);
  }
  close();
  return false;
}
bool AsyncUDP::connect(const ip_addr_t* address, uint16_t port)
{
  return address && connect(IPAddress(address), port);
}

void AsyncUDP::close()
{
  const auto state = _state;
  state->running = false;
  ++state->generation;
  if (state->worker.joinable())
  {
    if (state->worker.get_id() == std::this_thread::get_id())
      state->worker.detach();
    else
      state->worker.join();
  }
  std::lock_guard<std::mutex> lock(state->mutex);
  if (state->socket >= 0)
    ::close(state->socket);
  state->socket = -1;
  state->endpoint.reset();
  state->local_port = 0;
  state->remote_port = 0;
}

size_t AsyncUDP::writeTo(const uint8_t* data, size_t len, IPAddress address, uint16_t port, tcpip_adapter_if_t)
{
  if (!WiFi.__networkReady())
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    _state->error = ERR_RTE;
    return 0;
  }
  std::lock_guard<std::mutex> lock(_state->mutex);
  if (_state->socket >= 0 && _state->network_epoch &&
      _state->network_epoch->load() != _state->network_generation)
  {
    _state->error = ERR_CONN;
    return 0;
  }
  if (_state->socket < 0)
  {
    _state->family = address.type() == IPv6 ? AF_INET6 : AF_INET;
    _state->socket = ::socket(_state->family, SOCK_DGRAM, 0);
    if (_state->socket < 0)
    {
      _state->error = socketError(errno);
      return 0;
    }
    int enabled = 1;
    const int flags = fcntl(_state->socket, F_GETFL, 0);
    if (flags < 0 || fcntl(_state->socket, F_SETFL, flags | O_NONBLOCK) < 0 ||
        setsockopt(_state->socket, SOL_SOCKET, SO_BROADCAST, &enabled, sizeof(enabled)) < 0)
    {
      _state->error = socketError(errno);
      ::close(_state->socket);
      _state->socket = -1;
      return 0;
    }
    _state->network_epoch = WiFi.__networkEpoch();
    _state->network_generation = _state->network_epoch->load();
    const uint32_t generation = ++_state->generation;
    const int fd = _state->socket;
    const std::weak_ptr<State> weak_state = _state;
    auto endpoint = std::make_shared<PcNetworkEndpoint>([weak_state, generation, fd]()
    {
      if (const auto active = weak_state.lock())
      {
        std::lock_guard<std::mutex> lock(active->mutex);
        if (active->generation == generation && active->socket == fd)
        {
          active->running = false;
          ++active->generation;
          active->socket = -1;
          active->error = ERR_CONN;
          ::close(fd);
        }
      }
    });
    _state->endpoint = endpoint;
    if (!WiFi.__registerNetworkEndpoint(endpoint, _state->network_generation))
    {
      ::close(_state->socket);
      _state->socket = -1;
      _state->endpoint.reset();
      _state->error = ERR_CONN;
      return 0;
    }
  }
  sockaddr_storage destination{};
  socklen_t destination_size = 0;
  if (!pcMakeSocketAddress(address, port, _state->family, destination, destination_size))
  {
    _state->error = ERR_ARG;
    return 0;
  }
  const size_t count = std::min(len, UDP_MAX_PAYLOAD);
  const ssize_t result = sendto(_state->socket, data, count, 0, reinterpret_cast<sockaddr*>(&destination), destination_size);
  _state->error = result < 0 ? socketError(errno) : ERR_OK;
  return result < 0 ? 0 : static_cast<size_t>(result);
}

size_t AsyncUDP::write(const uint8_t* data, size_t len)
{
  IPAddress address;
  uint16_t port;
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    address = _state->remote_ip;
    port = _state->remote_port;
  }
  return port ? writeTo(data, len, address, port) : 0;
}
size_t AsyncUDP::writeTo(const uint8_t* data, size_t len, const ip_addr_t* address, uint16_t port, tcpip_adapter_if_t interface)
{
  return address ? writeTo(data, len, IPAddress(address), port, interface) : 0;
}
size_t AsyncUDP::write(uint8_t data) { return write(&data, 1); }
size_t AsyncUDP::broadcastTo(uint8_t* data, size_t len, uint16_t port, tcpip_adapter_if_t interface)
{
  return writeTo(data, len, IPAddress(255, 255, 255, 255), port, interface);
}
size_t AsyncUDP::broadcastTo(const char* data, uint16_t port, tcpip_adapter_if_t interface)
{
  return data ? writeTo(reinterpret_cast<const uint8_t*>(data), std::strlen(data), IPAddress(255, 255, 255, 255), port, interface) : 0;
}
size_t AsyncUDP::broadcast(uint8_t* data, size_t len)
{
  uint16_t port;
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    port = _state->local_port;
  }
  return port ? broadcastTo(data, len, port) : 0;
}
size_t AsyncUDP::broadcast(const char* data) { return data ? broadcast(reinterpret_cast<uint8_t*>(const_cast<char*>(data)), std::strlen(data)) : 0; }
size_t AsyncUDP::sendTo(AsyncUDPMessage& message, IPAddress address, uint16_t port, tcpip_adapter_if_t interface)
{
  return message ? writeTo(message.data(), message.length(), address, port, interface) : 0;
}
size_t AsyncUDP::sendTo(AsyncUDPMessage& message, const ip_addr_t* address, uint16_t port, tcpip_adapter_if_t interface)
{
  return message && address ? writeTo(message.data(), message.length(), address, port, interface) : 0;
}
size_t AsyncUDP::send(AsyncUDPMessage& message) { return message ? write(message.data(), message.length()) : 0; }
size_t AsyncUDP::broadcastTo(AsyncUDPMessage& message, uint16_t port, tcpip_adapter_if_t interface)
{
  return message ? broadcastTo(message.data(), message.length(), port, interface) : 0;
}
size_t AsyncUDP::broadcast(AsyncUDPMessage& message) { return message ? broadcast(message.data(), message.length()) : 0; }
size_t AsyncUDP::dropCount() { return _state->dropped; }
IPAddress AsyncUDP::listenIP()
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return _state->remote_ip.type() == IPv4 ? _state->remote_ip : IPAddress();
}
IPAddress AsyncUDP::listenIPv6()
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return _state->remote_ip.type() == IPv6 ? _state->remote_ip : IPAddress(IPv6);
}
bool AsyncUDP::connected()
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return _state->running && _state->network_epoch && _state->network_epoch->load() == _state->network_generation;
}
esp_err_t AsyncUDP::lastErr()
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return _state->error;
}
