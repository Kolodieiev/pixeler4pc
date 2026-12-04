#pragma once

#include <cstdint>

class EspClass
{
public:
  uint32_t getFreeHeap() const;
};

extern EspClass ESP;
