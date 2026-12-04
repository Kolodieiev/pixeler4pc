#pragma once

#include <algorithm>

#include "IPAddress.h"
#include "Print.h"
#include "Stream.h"

class __FlashStringHelper;
using PGM_P = const char*;
using PGM_VOID_P = const void*;
inline void* memccpy_P(void* dest, const void* src, int value, size_t size)
{
  return memccpy(dest, src, value, size);
}
inline void yield() { std::this_thread::yield(); }

#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef F
#define F(value) (value)
#endif
#ifndef FPSTR
#define FPSTR(value) (value)
#endif
#ifndef strlen_P
#define strlen_P(value) strlen(value)
#endif
#include "defines.h"
#include "esp32-hal-log.h"

using std::max;
using std::min;
