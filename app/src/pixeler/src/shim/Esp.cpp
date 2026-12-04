#include "Esp.h"

#include <cstdio>
#include <limits>

EspClass ESP;

uint32_t EspClass::getFreeHeap() const
{
  FILE* file = std::fopen("/proc/meminfo", "r");
  if (!file)
    return 0;

  char line[256];
  unsigned long long available_kb = 0;
  while (std::fgets(line, sizeof(line), file))
  {
    if (std::sscanf(line, "MemAvailable: %llu kB", &available_kb) == 1)
      break;
  }
  std::fclose(file);

  const uint32_t max_value = std::numeric_limits<uint32_t>::max();
  if (available_kb > max_value / 1024u)
    return max_value;
  return static_cast<uint32_t>(available_kb * 1024u);
}
