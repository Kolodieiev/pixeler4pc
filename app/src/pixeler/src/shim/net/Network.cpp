#include "Network.h"
#include "pc_network.h"

#include <netdb.h>

int NetworkManager::hostByName(const char* host, IPAddress& result)
{
  if (!host || !*host || !WiFi.__networkReady())
    return 0;
  addrinfo hints{};
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  addrinfo* addresses = nullptr;
  if (getaddrinfo(host, nullptr, &hints, &addresses) != 0)
    return 0;
  result = pcAddressFromSocket(addresses->ai_addr);
  freeaddrinfo(addresses);
  return 1;
}

NetworkManager Network;
