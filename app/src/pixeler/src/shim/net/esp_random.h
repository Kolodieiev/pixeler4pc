#pragma once

#include <cstdlib>
#include <cstdint>
#include <openssl/rand.h>

inline unsigned long esp_random()
{
  uint32_t value;
  if (RAND_bytes(reinterpret_cast<unsigned char*>(&value), sizeof(value)) != 1)
    std::abort();
  return value;
}
