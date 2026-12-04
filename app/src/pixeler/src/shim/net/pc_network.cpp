#include "pc_network.h"

#include <linux/neighbour.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <sys/time.h>
#include <unistd.h>

bool pcLookupNeighborMac(const IPAddress& address, unsigned int interface_index, uint8_t* mac)
{
  std::memset(mac, 0, 6);
  in6_addr ipv6_address{};
  if (address.type() == IPv6)
    std::memcpy(&ipv6_address, address.rawBytes(), sizeof(ipv6_address));
  if (!interface_index || (address.type() == IPv4 && address[0] == 127) ||
      (address.type() == IPv6 && IN6_IS_ADDR_LOOPBACK(&ipv6_address)))
    return false;

  const int fd = ::socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC, NETLINK_ROUTE);
  if (fd < 0)
    return false;
  timeval timeout{};
  timeout.tv_usec = 250000;
  if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0)
  {
    ::close(fd);
    return false;
  }
  struct
  {
    nlmsghdr header;
    ndmsg message;
  } request{};
  request.header.nlmsg_len = NLMSG_LENGTH(sizeof(request.message));
  request.header.nlmsg_type = RTM_GETNEIGH;
  request.header.nlmsg_flags = NLM_F_REQUEST | NLM_F_DUMP;
  request.header.nlmsg_seq = 1;
  request.message.ndm_family = address.type() == IPv6 ? AF_INET6 : AF_INET;
  sockaddr_nl kernel{};
  kernel.nl_family = AF_NETLINK;
  if (sendto(fd, &request, request.header.nlmsg_len, 0, reinterpret_cast<sockaddr*>(&kernel), sizeof(kernel)) < 0)
  {
    ::close(fd);
    return false;
  }
  bool found = false;
  bool done = false;
  alignas(nlmsghdr) char buffer[8192];
  while (!done && !found)
  {
    const ssize_t count = recv(fd, buffer, sizeof(buffer), 0);
    if (count <= 0)
      break;
    int remaining = static_cast<int>(count);
    for (nlmsghdr* header = reinterpret_cast<nlmsghdr*>(buffer); NLMSG_OK(header, remaining); header = NLMSG_NEXT(header, remaining))
    {
      if (header->nlmsg_seq != 1)
        continue;
      if (header->nlmsg_type == NLMSG_DONE || header->nlmsg_type == NLMSG_ERROR)
      {
        done = true;
        break;
      }
      if (header->nlmsg_type != RTM_NEWNEIGH || header->nlmsg_len < NLMSG_LENGTH(sizeof(ndmsg)))
        continue;
      const auto* neighbor = reinterpret_cast<const ndmsg*>(NLMSG_DATA(header));
      if (neighbor->ndm_family != request.message.ndm_family || neighbor->ndm_ifindex != static_cast<int>(interface_index) ||
          (neighbor->ndm_state & (NUD_FAILED | NUD_INCOMPLETE)))
        continue;
      int attributes_size = static_cast<int>(header->nlmsg_len - NLMSG_LENGTH(sizeof(ndmsg)));
      auto* attribute = reinterpret_cast<rtattr*>(reinterpret_cast<char*>(NLMSG_DATA(header)) + NLMSG_ALIGN(sizeof(ndmsg)));
      const void* destination = nullptr;
      const void* link_address = nullptr;
      const size_t ip_size = address.type() == IPv6 ? 16 : 4;
      for (; RTA_OK(attribute, attributes_size); attribute = RTA_NEXT(attribute, attributes_size))
      {
        if (attribute->rta_type == NDA_DST && RTA_PAYLOAD(attribute) == ip_size)
          destination = RTA_DATA(attribute);
        else if (attribute->rta_type == NDA_LLADDR && RTA_PAYLOAD(attribute) == 6)
          link_address = RTA_DATA(attribute);
      }
      if (destination && link_address && std::memcmp(destination, address.rawBytes(), ip_size) == 0)
      {
        std::memcpy(mac, link_address, 6);
        found = true;
        break;
      }
    }
  }
  ::close(fd);
  return found;
}
