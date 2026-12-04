#include "MD5Builder.h"

#include <cstdio>

MD5Builder::MD5Builder() : _context(EVP_MD_CTX_new()) {}
MD5Builder::~MD5Builder() { EVP_MD_CTX_free(_context); }

void MD5Builder::begin()
{
  _valid = _context && EVP_DigestInit_ex(_context, EVP_md5(), nullptr) == 1;
}

void MD5Builder::add(const String& value)
{
  if (_valid)
    _valid = EVP_DigestUpdate(_context, value.c_str(), value.length()) == 1;
}

void MD5Builder::calculate()
{
  unsigned int length = 0;
  if (_valid)
    _valid = EVP_DigestFinal_ex(_context, _digest, &length) == 1 && length == sizeof(_digest);
}

String MD5Builder::toString() const
{
  if (!_valid)
    return String();
  char output[33];
  for (size_t i = 0; i < sizeof(_digest); ++i)
    std::snprintf(output + i * 2, 3, "%02x", _digest[i]);
  return String(output);
}
