#include "DisplayWrapper.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "manager/res/BmpLoader.h"

namespace pixeler
{
  DisplayWrapper::DisplayWrapper()
  {
  }

  DisplayWrapper::~DisplayWrapper()
  {
  }

  void DisplayWrapper::fillScreen(uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->fillScreen(color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::setCursor(int16_t x, int16_t y)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->setCursor(x, y);
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::setTextWrap(bool state)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->setTextWrap(state);
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::setTextBound(int16_t x, int16_t y, int16_t w, int16_t h)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->setTextBound(x, y, w, h);
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::resetTextBound()
  {
#ifdef GRAPHICS_ENABLED
    _canvas->resetTextBound();
#endif  // #ifdef GRAPHICS_ENABLED
  }

  size_t DisplayWrapper::print(const char* str)
  {
#ifdef GRAPHICS_ENABLED
    _is_buff_changed = true;
    return _canvas->print(str);
#else   // not def GRAPHICS_ENABLED
    return 0;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  uint32_t DisplayWrapper::drawCircularText(const char* str, uint16_t radius, int16_t angle, float anchor, uint32_t scroll_px)
  {
    _is_buff_changed = true;
    return _canvas->drawCircularText(str, radius, angle, anchor, scroll_px);
  }

  void DisplayWrapper::drawVerticalText(const char* str)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->drawVerticalText(str);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::setPPA(bool state)
  {
  }

  bool DisplayWrapper::isPPAEnabled() const
  {
    return false;
  }

  void DisplayWrapper::setFont(const uint8_t* font)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->setFont(font);
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::setTextSize(uint8_t size)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->setTextSize(size, size, 0);
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::setTextColor(uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->setTextColor(color);
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::calcTextBounds(const char* str, int16_t x, int16_t y, int16_t& x_out, int16_t& y_out, uint16_t& w_out, uint16_t& h_out)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->getTextBounds(str, x, y, x_out, y_out, w_out, h_out);
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::drawPixel(int16_t x, int16_t y, uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->drawPixel(x, y, color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->drawLine(x0, y0, x1, y1, color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::drawCircle(int16_t x, int16_t y, int16_t r, uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->drawCircle(x, y, r, color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::fillCircle(int16_t x, int16_t y, int16_t r, uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->fillCircle(x, y, r, color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::drawEllipse(int16_t x, int16_t y, int16_t rx, int16_t ry, uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->drawEllipse(x, y, rx, ry, color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::fillEllipse(int16_t x, int16_t y, int16_t rx, int16_t ry, uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->fillEllipse(x, y, rx, ry, color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::drawArc(int16_t x, int16_t y, int16_t r1, int16_t r2, float start, float end, uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->drawArc(x, y, r1, r2, start, end, color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::fillArc(int16_t x, int16_t y, int16_t r1, int16_t r2, float start, float end, uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->fillArc(x, y, r1, r2, start, end, color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::drawRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->drawRect(x, y, w, h, color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->fillRect(x, y, w, h, color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::drawRoundRect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius, uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->drawRoundRect(x, y, w, h, radius, color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::fillRoundRect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius, uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->fillRoundRect(x, y, w, h, radius, color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->drawTriangle(x0, y0, x1, y1, x2, y2, color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->fillTriangle(x0, y0, x1, y1, x2, y2, color);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::drawBitmap(int16_t x, int16_t y, const uint16_t* bitmap, int16_t w, int16_t h)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->draw16bitRGBBitmap(x, y, bitmap, w, h);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::drawBitmapTransp(int16_t x, int16_t y, const uint16_t* bitmap, int16_t w, int16_t h)
  {
#ifdef GRAPHICS_ENABLED
    _canvas->draw16bitRGBBitmapWithTranColor(x, y, bitmap, COLOR_TRANSPARENT, w, h);
    _is_buff_changed = true;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::drawBitmapRotated(int16_t x, int16_t y, const uint16_t* bitmap, int16_t w, int16_t h, float piv_x, float piv_y, float angle)
  {
#ifdef GRAPHICS_ENABLED
#ifndef DIRECT_DRAWING
    const int32_t left = std::max(0, -x);
    const int32_t top = std::max(0, -y);
    const int32_t right = std::min<int32_t>(w, _canvas->width() - x);
    const int32_t bottom = std::min<int32_t>(h, _canvas->height() - y);
    if (left >= right || top >= bottom)
      return;

    const int32_t dst_left = x + left;
    const int32_t visible_width = right - left;
    const float rad = angle * (static_cast<float>(M_PI) / 180.0f);
    const float cos_a = cosf(rad);
    const float sin_a = sinf(rad);
    const float rel_x0 = 0.5f - piv_x;
    const float x0_cos = rel_x0 * cos_a + piv_x;
    const float x0_sin = -rel_x0 * sin_a + piv_y;

    uint16_t* frame = _canvas->getFramebuffer();
    for (int32_t dst_y = top; dst_y < bottom; ++dst_y)
    {
      const float rel_y = static_cast<float>(dst_y) - piv_y + 0.5f;
      float src_x_f = x0_cos + rel_y * sin_a;
      float src_y_f = x0_sin + rel_y * cos_a;
      uint16_t* dst_row = frame + (y + dst_y) * _canvas->width() + dst_left;
      // Preserve the original rounding when the left edge is clipped.
      for (int32_t i = 0; i < left; ++i)
      {
        src_x_f += cos_a;
        src_y_f -= sin_a;
      }

      for (int32_t dst_x = 0; dst_x < visible_width; ++dst_x, src_x_f += cos_a, src_y_f -= sin_a)
      {
        const int32_t src_x = static_cast<int32_t>(src_x_f);
        const int32_t src_y = static_cast<int32_t>(src_y_f);
        if (uint32_t(src_x) >= uint32_t(w) || uint32_t(src_y) >= uint32_t(h))
          continue;

        const uint16_t pixel = bitmap[src_y * w + src_x];
        if (pixel == COLOR_TRANSPARENT)
          continue;

        dst_row[dst_x] = pixel;
      }
    }

    _is_buff_changed = true;
#endif  // #ifndef DIRECT_DRAWING
#endif  // #ifdef GRAPHICS_ENABLED
  }

  uint16_t DisplayWrapper::getFontHeight(const uint8_t* font, uint8_t size)
  {
#ifdef GRAPHICS_ENABLED
    int16_t x1, y1;
    uint16_t w, h;
    _display.setTextSize(size);
    _display.setFont(font);
    _display.calcTextBounds("Ґg", 0, 0, x1, y1, w, h);
    return h;
#else   // not def GRAPHICS_ENABLED
    return 0;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  SemaphoreHandle_t DisplayWrapper::getMutex()
  {
#ifdef GRAPHICS_ENABLED
    return _sync_mutex;
#else   // not def GRAPHICS_ENABLED
    return nullptr;
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::rotateDisplaySquare(uint16_t x, uint16_t y, uint16_t side_len, RotateAngle angle)
  {
#ifdef GRAPHICS_ENABLED
#ifndef DIRECT_DRAWING
    side_len = std::min<uint16_t>(side_len, std::min(UI_WIDTH, UI_HEIGHT));
    uint16_t* display_buff = _canvas->getFramebuffer();
    const uint16_t canvas_w = _canvas->width();
    const uint16_t canvas_h = _canvas->height();

    if (angle == ROTATE_ANGLE_180 && 2 * x + side_len == canvas_w && 2 * y + side_len == canvas_h)
    {
      for (int32_t row = 0; row < (side_len + 1) / 2; ++row)
      {
        const int32_t opposite = side_len - 1 - row;
        uint16_t* first = display_buff + (y + row) * canvas_w + x;
        uint16_t* last = display_buff + (y + opposite) * canvas_w + x + side_len;
        const int32_t count = row == opposite ? side_len / 2 : side_len;
        for (int32_t i = 0; i < count; ++i)
          std::swap(first[i], *--last);
      }

      _is_buff_changed = true;
      return;
    }

    const size_t square_img_size = side_len * side_len * sizeof(uint16_t);

    uint16_t* square_img = static_cast<uint16_t*>(ps_malloc(square_img_size));
    if (!square_img)
    {
      log_e("Memory allocation failed");
      esp_restart();
    }

    for (uint16_t row = 0; row < side_len; row++)
    {
      uint16_t* src_row_ptr = &display_buff[(y + row) * canvas_w + x];
      uint16_t* dst_row_ptr = &square_img[row * side_len];
      memcpy(dst_row_ptr, src_row_ptr, side_len * sizeof(uint16_t));
    }

    switch (angle)
    {
      case ROTATE_ANGLE_90:
        _canvas->drawBitmapToFramebufferRotate1(square_img, side_len, side_len, display_buff, x, y, canvas_w, canvas_h);
        break;
      case ROTATE_ANGLE_180:
        _canvas->drawBitmapToFramebufferRotate2(square_img, side_len, side_len, display_buff, x, y, canvas_w, canvas_h);
        break;
      case ROTATE_ANGLE_270:
        _canvas->drawBitmapToFramebufferRotate3(square_img, side_len, side_len, display_buff, x, y, canvas_w, canvas_h);
        break;
    }

    free(square_img);
    _is_buff_changed = true;
#endif  // #ifdef DIRECT_DRAWING
#endif  // #ifdef GRAPHICS_ENABLED
  }

  void DisplayWrapper::__init(sf::RenderWindow* window)
  {
#ifdef GRAPHICS_ENABLED
    _canvas = new Arduino_Canvas{UI_WIDTH, UI_HEIGHT};  // Перевірку ініціалізації не додаємо. Очікується, що користувач завжди викликає цей метод ДО будь-яких малювань.
    _canvas->begin(window);
    _canvas->setTextWrap(false);

#ifdef INVERT_COLORS
    _output->invertDisplay(INVERT_COLORS);
#endif  //  #ifdef INVERT_COLORS

    _sync_mutex = xSemaphoreCreateMutex();

    if (!_sync_mutex)
    {
      log_e("Недостатньо ресурсів для роботи графічного драйвера");
      esp_restart();
    }

#endif  // #ifdef GRAPHICS_ENABLED
  }

#ifdef ENABLE_SCREENSHOTER
  void DisplayWrapper::takeScreenshot()
  {
    _take_screenshot = true;
    _is_buff_changed = true;
  }
#endif  // ENABLE_SCREENSHOTER

  void DisplayWrapper::setBrightness(uint8_t value)
  {
    _cur_brightness = value;
    _is_buff_changed = true;
  }

  uint8_t DisplayWrapper::getBrightness() const
  {
    return _cur_brightness;
  }

#ifdef GRAPHICS_ENABLED
  void DisplayWrapper::__flush()
  {
    if (_is_buff_changed)
    {
      _is_buff_changed = false;

#ifdef SHOW_FPS
      if (millis() - _frame_timer < 1000)
      {
        ++_temp_frame_counter;
      }
      else
      {
        _frame_counter = _temp_frame_counter + 1;
        _temp_frame_counter = 0;
        _frame_timer = millis();
      }

      String fps_str = String(_frame_counter);

      _canvas->setTextSize(1);
      _canvas->setFont(font_unifont);
      _canvas->setTextColor(COLOR_RED);

      int16_t x{0};
      int16_t y{0};
      int16_t x_out{0};
      int16_t y_out{0};
      uint16_t w{0};
      uint16_t h{0};

      _canvas->getTextBounds(fps_str.c_str(), x, y, x_out, y_out, w, h);
      const uint16_t box_w = std::max<uint16_t>(w + 6, 36);
      const uint16_t box_h = h + 6;
      const int16_t box_x = static_cast<int16_t>((_canvas->width() - box_w) / 2);
      const int16_t text_x = static_cast<int16_t>(box_x + (box_w - w) / 2 - x_out);
      const int16_t text_y = static_cast<int16_t>(3 - y_out);
      _canvas->fillRect(box_x, 0, box_w, box_h, COLOR_BLACK);
      _canvas->setCursor(text_x, text_y);
      _canvas->print(fps_str.c_str());
#endif  // SHOW_FPS

      xSemaphoreTake(_sync_mutex, portMAX_DELAY);
      _canvas->flushMainBuff(_cur_brightness);
      xSemaphoreGive(_sync_mutex);

#ifdef ENABLE_SCREENSHOTER
      if (_take_screenshot)
        takeScreenshot(this);
#endif  // ENABLE_SCREENSHOTER
    }
  }
#endif  // #ifdef GRAPHICS_ENABLED

#ifdef ENABLE_SCREENSHOTER
  void DisplayWrapper::takeScreenshot(DisplayWrapper* self)
  {
    self->_take_screenshot = false;

    BmpHeader header;
    header.width = self->_canvas->width();
    header.height = self->_canvas->height();

    String path_to_bmp = "/screenshot_";
    path_to_bmp += millis();
    path_to_bmp += ".bmp";

    BmpLoader loader;
    bool res = loader.saveBmp(header,
                              self->_canvas->getFramebuffer(),
                              path_to_bmp.c_str(),
                              true);

    if (res)
      log_i("Скріншот %s успішно збережено", path_to_bmp.c_str());
    else
      log_e("Помилка створення скріншоту");
  }
#endif  // ENABLE_SCREENSHOTER

  DisplayWrapper _display;
}  // namespace pixeler
