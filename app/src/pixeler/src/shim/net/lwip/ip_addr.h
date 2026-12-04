#pragma once

#include <cstdint>

struct ip_addr_t
{
  union
  {
    uint32_t addr;
    uint8_t bytes[16];
  };
  uint8_t type;
  uint32_t zone;
};

inline constexpr uint8_t IPADDR_TYPE_V4 = 0;
inline constexpr uint8_t IPADDR_TYPE_V6 = 6;
inline constexpr ip_addr_t pc_ip_any{{0}, IPADDR_TYPE_V4, 0};
inline constexpr ip_addr_t pc_ip_broadcast{{0xffffffffu}, IPADDR_TYPE_V4, 0};
inline constexpr const ip_addr_t* IP_ANY_TYPE = &pc_ip_any;
inline constexpr const ip_addr_t* IP_ADDR_BROADCAST = &pc_ip_broadcast;
