#pragma once

#include <stdint.h>

#include "driver/graphics/DisplayWrapper.h"

class SpectrumVisualizer
{
public:
  enum Effect : uint8_t
  {
    LINE,
    MIRRORED_LINE,
    BARS
  };

  /**
   * @brief Створює візуалізатор у межах заданої області дисплея.
   *
   * @param display Дисплей, який належить викликачеві.
   * @param x Координата лівого краю.
   * @param y Координата верхнього краю.
   * @param width Ширина області.
   * @param height Висота області.
   */
  SpectrumVisualizer(pixeler::DisplayWrapper* display, uint16_t x, uint16_t y, uint16_t width, uint16_t height);
  ~SpectrumVisualizer();
  SpectrumVisualizer(const SpectrumVisualizer&) = delete;
  SpectrumVisualizer& operator=(const SpectrumVisualizer&) = delete;

  /**
   * @brief Обирає ефект.
   *
   * @param effect Кольорова лінія, дзеркальна лінія або стовпчики.
   */
  void setEffect(Effect effect);

  /**
   * @brief Встановлює кольори RGB565.
   *
   * @param background Колір фону.
   * @param foreground Початковий колір градієнта.
   * @param end_color Кінцевий колір градієнта.
   */
  void setColors(uint16_t background, uint16_t foreground, uint16_t end_color);

  /**
   * @brief Налаштовує реакцію на спектр.
   *
   * @param attack Швидкість наростання від 1 до 255.
   * @param release Швидкість спадання від 1 до 255.
   * @param sharpness Контраст сусідніх смуг від 1 до 255; 128 — без змін.
   */
  void setResponse(uint8_t attack, uint8_t release, uint8_t sharpness);

  /**
   * @brief Задає чутливість візуалізації без зміни гучності аудіо.
   *
   * @param sensitivity Множник від 1 до 10; значення поза діапазоном обмежуються.
   */
  void setSensitivity(float sensitivity);

  /**
   * @brief Перемикає між рівнями спектра та реакцією на різкі атаки.
   *
   * @param enabled Якщо true, тривалі звуки пригнічуються.
   */
  void setTransientMode(bool enabled);

  /**
   * @brief Приймає 16 смуг від Audio та оновлює стан ефекту.
   *
   * @param bands Масив із 16 значень від 0 до 255.
   */
  void update(const uint8_t* bands);

  /**
   * @brief Малює поточний кадр у визначеній області.
   */
  void draw();

private:
  /**
   * @brief Малює спектр стовпчиками.
   */
  void drawBars();

  /**
   * @brief Малює спектр лінією.
   *
   * @param mirrored Чи віддзеркалювати лінію.
   */
  void drawLine(bool mirrored);

  pixeler::DisplayWrapper* _display;
  float _levels[16]{};
  float _transient_baseline[16]{};
  float _transient_previous[16]{};
  float _sensitivity{1.0f};
  uint32_t _last_update{0};
  uint16_t _x, _y, _width, _height;
  uint16_t _background{0}, _foreground{0xffff}, _end_color{0xffff};
  Effect _effect{LINE};
  uint8_t _attack{220}, _release{40}, _sharpness{128};
  bool _transient_mode{false};
  bool _transient_initialized{false};
};
