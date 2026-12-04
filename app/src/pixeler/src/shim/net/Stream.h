#pragma once

#include <chrono>
#include <thread>

#include "Print.h"

class Stream : public Print
{
public:
  virtual int available() = 0;
  virtual int read() = 0;
  virtual int peek() = 0;
  virtual void flush() = 0;
  void setTimeout(unsigned long timeout) { _timeout = timeout; }
  unsigned long getTimeout() const { return _timeout; }
  virtual size_t readBytes(char* buffer, size_t length)
  {
    size_t count = 0;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_timeout);
    while (count < length)
    {
      const int value = read();
      if (value >= 0)
      {
        buffer[count++] = static_cast<char>(value);
        deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_timeout);
      }
      else if (std::chrono::steady_clock::now() >= deadline)
        break;
      else
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return count;
  }
  virtual size_t readBytes(uint8_t* buffer, size_t length) { return readBytes(reinterpret_cast<char*>(buffer), length); }
  size_t readBytesUntil(char terminator, char* buffer, size_t length)
  {
    size_t count = 0;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_timeout);
    while (count < length)
    {
      const int value = read();
      if (value >= 0)
      {
        if (value == static_cast<unsigned char>(terminator))
          break;
        buffer[count++] = static_cast<char>(value);
        deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_timeout);
      }
      else if (std::chrono::steady_clock::now() >= deadline)
        break;
      else
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return count;
  }
  size_t readBytesUntil(char terminator, uint8_t* buffer, size_t length)
  {
    return readBytesUntil(terminator, reinterpret_cast<char*>(buffer), length);
  }
  virtual String readString()
  {
    String result;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_timeout);
    for (;;)
    {
      const int value = read();
      if (value >= 0)
      {
        result += static_cast<char>(value);
        deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_timeout);
      }
      else if (std::chrono::steady_clock::now() >= deadline)
        return result;
      else
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  }
  String readStringUntil(char terminator)
  {
    String result;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_timeout);
    for (;;)
    {
      const int value = read();
      if (value >= 0)
      {
        if (value == static_cast<unsigned char>(terminator))
          return result;
        result += static_cast<char>(value);
        deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_timeout);
      }
      else if (std::chrono::steady_clock::now() >= deadline)
        return result;
      else
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  }

private:
  unsigned long _timeout{1000};
};
