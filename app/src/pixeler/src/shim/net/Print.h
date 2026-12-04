#pragma once

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <vector>

#include "WString.h"
#include "Printable.h"

class Print
{
public:
  virtual ~Print() = default;
  virtual size_t write(uint8_t value) = 0;
  virtual size_t write(const uint8_t* data, size_t size)
  {
    size_t count = 0;
    while (count < size && write(data[count]))
      ++count;
    return count;
  }
  size_t write(const char* text) { return text ? write(reinterpret_cast<const uint8_t*>(text), std::strlen(text)) : 0; }
  size_t write(const char* data, size_t size) { return write(reinterpret_cast<const uint8_t*>(data), size); }
  size_t print(const String& value) { return write(reinterpret_cast<const uint8_t*>(value.c_str()), value.length()); }
  size_t print(const char* value) { return write(value); }
  size_t print(const Printable& value) { return value.printTo(*this); }
  size_t print(char value) { return write(static_cast<uint8_t>(value)); }
  size_t print(int value) { return print(String(value)); }
  size_t print(unsigned int value) { return print(String(value)); }
  size_t print(long value) { return print(String(value)); }
  size_t print(unsigned long value) { return print(String(value)); }
  size_t println() { return write("\r\n"); }
  template <typename T>
  size_t println(const T& value) { return print(value) + println(); }
  size_t printf(const char* format, ...)
  {
    va_list args;
    va_start(args, format);
    va_list copy;
    va_copy(copy, args);
    const int length = std::vsnprintf(nullptr, 0, format, copy);
    va_end(copy);
    if (length < 0)
    {
      va_end(args);
      return 0;
    }
    std::vector<char> buffer(static_cast<size_t>(length) + 1);
    std::vsnprintf(buffer.data(), buffer.size(), format, args);
    va_end(args);
    return write(reinterpret_cast<const uint8_t*>(buffer.data()), static_cast<size_t>(length));
  }
};
