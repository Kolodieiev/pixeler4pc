#pragma once

#include <arpa/inet.h>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <net/if.h>

#include "WString.h"
#include "Print.h"
#include "lwip/ip_addr.h"

enum IPType { IPv4, IPv6 };

class IPAddress : public Printable
{
public:
  IPAddress() = default;
  IPAddress(IPType type) : _type(type) {}
  IPAddress(uint8_t a, uint8_t b, uint8_t c, uint8_t d) : _address{a, b, c, d} {}
  IPAddress(uint32_t address) { std::memcpy(_address, &address, 4); }
  IPAddress(const uint8_t* address) { std::memcpy(_address, address, 4); }
  IPAddress(IPType type, const uint8_t* address, uint8_t zone = 0) : _type(type), _zone(zone)
  {
    std::memcpy(_address, address, type == IPv4 ? 4 : 16);
  }
  IPAddress(uint8_t a0, uint8_t a1, uint8_t a2, uint8_t a3, uint8_t a4, uint8_t a5, uint8_t a6, uint8_t a7,
            uint8_t a8, uint8_t a9, uint8_t a10, uint8_t a11, uint8_t a12, uint8_t a13, uint8_t a14, uint8_t a15, uint8_t zone = 0)
      : _address{a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15}, _type(IPv6), _zone(zone) {}
  IPAddress(const char* address) { fromString(address); }
  IPAddress(const ip_addr_t* address) { from_ip_addr_t(address); }

  bool fromString(const char* address)
  {
    if (!address)
      return false;
    uint8_t bytes[16]{};
    if (inet_pton(AF_INET, address, bytes) == 1)
    {
      std::memcpy(_address, bytes, 16);
      _type = IPv4;
      _zone = 0;
      return true;
    }
    const char* scope = std::strchr(address, '%');
    String text(address, scope ? static_cast<unsigned int>(scope - address) : std::strlen(address));
    if (inet_pton(AF_INET6, text.c_str(), bytes) != 1)
      return false;
    uint32_t zone = 0;
    if (scope)
    {
      char* end = nullptr;
      const unsigned long numeric_zone = std::strtoul(scope + 1, &end, 10);
      if (end && *end == '\0' && end != scope + 1 && numeric_zone > UINT8_MAX)
        return false;
      zone = end && *end == '\0' && end != scope + 1 ? static_cast<uint32_t>(numeric_zone) : if_nametoindex(scope + 1);
      if (!zone || zone > UINT8_MAX)
        return false;
    }
    std::memcpy(_address, bytes, 16);
    _type = IPv6;
    _zone = static_cast<uint8_t>(zone);
    return true;
  }
  bool fromString(const String& address) { return fromString(address.c_str()); }
  String toString(bool include_zone = false) const
  {
    char buffer[INET6_ADDRSTRLEN]{};
    if (!inet_ntop(_type == IPv4 ? AF_INET : AF_INET6, _address, buffer, sizeof(buffer)))
      return String();
    String result(buffer);
    if (include_zone && _type == IPv6 && _zone)
      result += String("%") + String(_zone);
    return result;
  }
  size_t printTo(Print& output) const override { return output.print(toString()); }
  IPType type() const { return _type; }
  uint8_t zone() const { return _type == IPv6 ? _zone : 0; }
  const uint8_t* rawBytes() const { return _address; }
  void to_ip_addr_t(ip_addr_t* address) const
  {
    if (!address)
      return;
    std::memset(address, 0, sizeof(*address));
    std::memcpy(address->bytes, _address, _type == IPv4 ? 4 : 16);
    address->type = _type == IPv4 ? IPADDR_TYPE_V4 : IPADDR_TYPE_V6;
    address->zone = _zone;
  }
  IPAddress& from_ip_addr_t(const ip_addr_t* address)
  {
    if (address)
    {
      _type = address->type == IPADDR_TYPE_V6 ? IPv6 : IPv4;
      _zone = static_cast<uint8_t>(address->zone);
      std::memset(_address, 0, sizeof(_address));
      std::memcpy(_address, address->bytes, _type == IPv4 ? 4 : 16);
    }
    return *this;
  }
  uint8_t operator[](int index) const { return _address[index]; }
  uint8_t& operator[](int index) { return _address[index]; }
  operator uint32_t() const
  {
    uint32_t result;
    std::memcpy(&result, _address, sizeof(result));
    return _type == IPv4 ? result : 0;
  }
  bool operator==(const IPAddress& other) const
  {
    return _type == other._type && _zone == other._zone && std::memcmp(_address, other._address, _type == IPv4 ? 4 : 16) == 0;
  }
  bool operator!=(const IPAddress& other) const { return !(*this == other); }

private:
  uint8_t _address[16]{};
  IPType _type{IPv4};
  uint8_t _zone{0};
};
