#include "Button.h"

#include "config/input_config.hpp"

namespace pixeler
{
  Button::Button(uint8_t btn_id, bool) : _BTN_ID{btn_id}
  {
    enable();
  }

  uint8_t Button::getID() const
  {
    return _BTN_ID;
  }

  bool Button::isHolded() const
  {
    return _is_holded;
  }

  bool Button::isPressed() const
  {
    return _is_pressed;
  }

  bool Button::isReleased() const
  {
    return _is_released;
  }

  bool Button::operator<(const Button& other) const
  {
    return _BTN_ID < other.getID();
  }

  void Button::lock(unsigned long lock_duration)
  {
    _is_locked = true;
    _is_holded = false;
    _is_released = false;
    _is_pressed = false;
    _is_touched = false;
    _lock_duration = lock_duration;
    _lock_time = millis();
  }

  void Button::__update()
  {
    if (!_is_enabled)
      return;

    if (_is_locked)
    {
      if (millis() - _lock_time < _lock_duration)
        return;

      _is_locked = false;
    }

    _is_holded = _is_phys_down;
    updateState();
  }

  void Button::__extUpdate(bool is_holded)
  {
    _is_phys_down = is_holded;
  }

  void Button::updateState()
  {
    if (!_is_holded)
    {
      if (_is_touched)
      {
        _is_touched = false;
        _is_released = true;
      }

      return;
    }

    if (_is_touched)
    {
      if (!_is_pressed && millis() - _hold_duration > PRESS_DURATION_TIME_MS)
      {
        _is_touched = false;
        _is_pressed = true;
      }
    }
    else
    {
      _is_touched = true;
      _is_released = false;
      _hold_duration = millis();
    }
  }

  void Button::reset()
  {
    _is_holded = false;
    _is_pressed = false;
    _is_released = false;
  }

  void Button::enable()
  {
    _is_enabled = true;
  }

  void Button::disable()
  {
    _is_enabled = false;
    _is_locked = false;
    _is_touched = false;
    reset();
  }
}  // namespace pixeler
