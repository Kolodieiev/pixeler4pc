/**
 * @file Neo6m.h
 * @brief Заглушка GPS-приймача NEO-6M.
 */
#pragma once

#include "IGps.h"

class HardwareSerial;

namespace pixeler
{
  class Neo6m final : public IGps
  {
  public:
    Neo6m() = default;
    explicit Neo6m(HardwareSerial& serial, int8_t pin_rx, int8_t pin_tx, uint32_t baud_rate);
    ~Neo6m() override;
    Neo6m(const Neo6m&) = delete;
    Neo6m& operator=(const Neo6m&) = delete;

    bool begin() override;
    void end() override;
    void poll() override;
    GpsFix getFix() const override;
  };
}  // namespace pixeler
