#pragma once

#include <cstdlib>
#include <functional>
#include <sys/socket.h>

#include "IPAddress.h"

bool pcLookupNeighborMac(const IPAddress& address, unsigned int interface_index, uint8_t* mac);

struct PcNetworkEndpoint
{
  explicit PcNetworkEndpoint(std::function<void()> close_handler) : close(std::move(close_handler)) {}
  std::function<void()> close;
};

inline IPAddress pcNetworkBindAddress()
{
  const char* address = std::getenv("PIXELER_BIND_IP");
  IPAddress ip;
  if (address && *address)
    ip.fromString(address);
  return ip;
}

inline bool pcMakeSocketAddress(const IPAddress& ip, uint16_t port, int family, sockaddr_storage& storage, socklen_t& length)
{
  storage = {};
  if (family == AF_INET && ip.type() == IPv4)
  {
    auto* address = reinterpret_cast<sockaddr_in*>(&storage);
    address->sin_family = AF_INET;
    address->sin_port = htons(port);
    address->sin_addr.s_addr = static_cast<uint32_t>(ip);
    length = sizeof(*address);
    return true;
  }
  if (family == AF_INET6)
  {
    auto* address = reinterpret_cast<sockaddr_in6*>(&storage);
    address->sin6_family = AF_INET6;
    address->sin6_port = htons(port);
    if (ip.type() == IPv6)
    {
      std::memcpy(&address->sin6_addr, ip.rawBytes(), 16);
      address->sin6_scope_id = ip.zone();
    }
    else
    {
      address->sin6_addr.s6_addr[10] = 0xff;
      address->sin6_addr.s6_addr[11] = 0xff;
      std::memcpy(address->sin6_addr.s6_addr + 12, ip.rawBytes(), 4);
    }
    length = sizeof(*address);
    return true;
  }
  return false;
}

inline IPAddress pcAddressFromSocket(const sockaddr* address)
{
  if (address->sa_family == AF_INET)
    return IPAddress(reinterpret_cast<const sockaddr_in*>(address)->sin_addr.s_addr);
  if (address->sa_family == AF_INET6)
  {
    const auto* ip = reinterpret_cast<const sockaddr_in6*>(address);
    if (IN6_IS_ADDR_V4MAPPED(&ip->sin6_addr))
      return IPAddress(ip->sin6_addr.s6_addr + 12);
    return IPAddress(IPv6, ip->sin6_addr.s6_addr, static_cast<uint8_t>(ip->sin6_scope_id));
  }
  return IPAddress();
}

inline uint16_t pcPortFromSocket(const sockaddr* address)
{
  if (address->sa_family == AF_INET)
    return ntohs(reinterpret_cast<const sockaddr_in*>(address)->sin_port);
  if (address->sa_family == AF_INET6)
    return ntohs(reinterpret_cast<const sockaddr_in6*>(address)->sin6_port);
  return 0;
}
