#include "Neo6m.h"

namespace pixeler
{
  Neo6m::Neo6m(HardwareSerial&, int8_t, int8_t, uint32_t)
  {
  }

  Neo6m::~Neo6m() = default;

  bool Neo6m::begin()
  {
    return true;
  }

  void Neo6m::end()
  {
  }

  void Neo6m::poll()
  {
  }

  GpsFix Neo6m::getFix() const
  {
    return {};
  }
}  // namespace pixeler
