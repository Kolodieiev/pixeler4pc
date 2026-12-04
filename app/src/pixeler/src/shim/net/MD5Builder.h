#pragma once

#include <openssl/evp.h>

#include "WString.h"

class MD5Builder
{
public:
  MD5Builder();
  ~MD5Builder();
  MD5Builder(const MD5Builder&) = delete;
  MD5Builder& operator=(const MD5Builder&) = delete;

  void begin();
  void add(const String& value);
  void calculate();
  String toString() const;

private:
  EVP_MD_CTX* _context;
  unsigned char _digest[16]{};
  bool _valid{false};
};
