#include "SpectrumVisualizer.h"

#include <Arduino.h>
#include <math.h>

static constexpr uint8_t SPECTRUM_BAND_COUNT = 16;
static constexpr uint8_t LAST_SPECTRUM_BAND = SPECTRUM_BAND_COUNT - 1;

/**
 * @brief Обчислює колір смуги в градієнті RGB565.
 *
 * @param foreground Початковий колір.
 * @param end_color Кінцевий колір.
 * @param index Номер смуги від 0 до 15.
 * @return Колір смуги.
 */
static uint16_t gradientColor(uint16_t foreground, uint16_t end_color, uint8_t index)
{
  const uint16_t red = (((foreground >> 11) & 31) * (LAST_SPECTRUM_BAND - index) + ((end_color >> 11) & 31) * index) / LAST_SPECTRUM_BAND;
  const uint16_t green = (((foreground >> 5) & 63) * (LAST_SPECTRUM_BAND - index) + ((end_color >> 5) & 63) * index) / LAST_SPECTRUM_BAND;
  const uint16_t blue = ((foreground & 31) * (LAST_SPECTRUM_BAND - index) + (end_color & 31) * index) / LAST_SPECTRUM_BAND;
  return (red << 11) | (green << 5) | blue;
}

SpectrumVisualizer::SpectrumVisualizer(pixeler::DisplayWrapper* display, uint16_t x, uint16_t y, uint16_t width, uint16_t height)
    : _display(display), _x(x), _y(y), _width(width), _height(height)
{
}

SpectrumVisualizer::~SpectrumVisualizer()
{
}

void SpectrumVisualizer::setEffect(Effect effect)
{
  _effect = effect;
}

void SpectrumVisualizer::setColors(uint16_t background, uint16_t foreground, uint16_t end_color)
{
  _background = background;
  _foreground = foreground;
  _end_color = end_color;
}

void SpectrumVisualizer::setResponse(uint8_t attack, uint8_t release, uint8_t sharpness)
{
  _attack = attack ? attack : 1;
  _release = release ? release : 1;
  _sharpness = sharpness ? sharpness : 1;
}

void SpectrumVisualizer::setSensitivity(float sensitivity)
{
  _sensitivity = fmaxf(1.0f, fminf(10.0f, sensitivity));
}

void SpectrumVisualizer::setTransientMode(bool enabled)
{
  if (_transient_mode == enabled)
    return;

  _transient_mode = enabled;
  _transient_initialized = false;
}

void SpectrumVisualizer::update(const uint8_t* bands)
{
  const uint32_t now = millis();
  uint32_t elapsed = _last_update ? now - _last_update : 50;
  _last_update = now;
  if (elapsed > 250)
    elapsed = 250;

  const float attack = _attack == 255 && elapsed ? 1.0f : 1.0f - powf(1.0f - _attack / 255.0f, elapsed / 50.0f);
  const float release = 1.0f - powf(1.0f - _release / 255.0f, elapsed / 50.0f);
  float input[SPECTRUM_BAND_COUNT];
  for (uint8_t i = 0; i < SPECTRUM_BAND_COUNT; ++i)
  {
    const float level = bands[i];
    if (_transient_mode)
    {
      if (!_transient_initialized)
      {
        _transient_baseline[i] = level;
        _transient_previous[i] = level;
      }
      const float threshold = 3.0f + _transient_baseline[i] * 0.18f;
      input[i] = fmaxf(0.0f, level - _transient_previous[i] - threshold) * 4.0f;
      _transient_previous[i] = level;
      _transient_baseline[i] += (level - _transient_baseline[i]) * elapsed / (600.0f + elapsed);
    }
    else
      input[i] = level;
  }
  _transient_initialized = _transient_mode;

  for (uint8_t i = 0; i < SPECTRUM_BAND_COUNT; ++i)
  {
    const float neighbors = (input[i ? i - 1 : i] + input[i < LAST_SPECTRUM_BAND ? i + 1 : i]) * 0.5f;
    const float level = fmaxf(0.0f, fminf(255.0f, input[i] + (input[i] - neighbors) * (static_cast<int>(_sharpness) - 128) / 128.0f));
    const float target = level * _sensitivity / (1.0f + (_sensitivity - 1.0f) * level / 255.0f);
    _levels[i] += (target - _levels[i]) * (target > _levels[i] ? attack : release);
  }
}

void SpectrumVisualizer::draw()
{
  if (!_width || !_height)
    return;

  _display->fillRect(_x, _y, _width, _height, _background);
  if (_effect == BARS)
    drawBars();
  else if (_effect == LINE || _effect == MIRRORED_LINE)
    drawLine(_effect == MIRRORED_LINE);
}

void SpectrumVisualizer::drawBars()
{
  for (uint8_t i = 0; i < SPECTRUM_BAND_COUNT; ++i)
  {
    const uint16_t left = static_cast<uint32_t>(i) * _width / SPECTRUM_BAND_COUNT;
    const uint16_t right = static_cast<uint32_t>(i + 1) * _width / SPECTRUM_BAND_COUNT;
    const uint16_t height = _levels[i] * _height / 255.0f;
    if (left == right)
      continue;

    const uint16_t color = gradientColor(_foreground, _end_color, i);
    _display->fillRect(_x + left, _y + _height - 1, right - left, 1, color);
    const uint16_t width = right - left > 1 ? right - left - 1 : 1;
    if (height)
      _display->fillRect(_x + left, _y + _height - height, width, height, color);
  }
}

void SpectrumVisualizer::drawLine(bool mirrored)
{
  const uint16_t amplitude = mirrored ? (_height - 1) / 2 : _height - 1;
  const int16_t baseline = mirrored ? _y + (_height - 1) / 2 : _y + _height - 1;
  int16_t previous_x = _x;
  int16_t previous_y = baseline - static_cast<uint32_t>(_levels[0] * amplitude / 255.0f);
  for (uint8_t i = 1; i < SPECTRUM_BAND_COUNT; ++i)
  {
    const int16_t x = _x + static_cast<uint32_t>(i) * (_width - 1) / LAST_SPECTRUM_BAND;
    const int16_t y = baseline - static_cast<uint32_t>(_levels[i] * amplitude / 255.0f);
    const uint16_t color = gradientColor(_foreground, _end_color, i);
    _display->drawLine(previous_x, previous_y, x, y, color);
    if (mirrored)
      _display->drawLine(previous_x, 2 * baseline - previous_y, x, 2 * baseline - y, color);
    previous_x = x;
    previous_y = y;
  }
}
