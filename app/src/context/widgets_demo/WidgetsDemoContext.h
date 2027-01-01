#pragma once

#include "context/IContext.h"
#include "widget/arc/ArcBar.h"
#include "widget/layout/EmptyLayout.h"
#include "widget/layout/LinearLayout.h"
#include "widget/menu/GridMenu.h"
#include "widget/table/Table.h"
#include "widget/text/Label.h"

using namespace pixeler;

class WidgetsDemoContext : public IContext
{
public:
  WidgetsDemoContext();
  virtual ~WidgetsDemoContext() override = default;

protected:
  virtual bool loop() override;
  virtual void update() override;

private:
  enum TemplateID : uint8_t
  {
    TMPL_ARC_BAR = 0,
    TMPL_LINEAR_LAYOUT,
    TMPL_TABLE,
    TMPL_GRID_MENU,
    TMPL_COUNT,
  };

  enum WidgetID : uint16_t
  {
    ID_HEADER = 1,
    ID_HINT,
    ID_ARC_LEFT,
    ID_ARC_RIGHT,
    ID_LINEAR_MAIN,
    ID_LINEAR_ROW,
    ID_LINEAR_LBL_1,
    ID_LINEAR_LBL_2,
    ID_LINEAR_LBL_3,
    ID_LINEAR_BADGE_1,
    ID_LINEAR_BADGE_2,
    ID_LINEAR_BADGE_3,
    ID_TABLE,
    ID_GRID_MENU,
  };

  /** @brief Побудувати обраний шаблон демонстрації. */
  void showTemplate(TemplateID tmpl);

  /** @brief Створює спільний каркас екрана із заголовком та нижньою підказкою. */
  EmptyLayout* createBaseLayout(const char* title, const char* hint, uint16_t& content_y, uint16_t& content_h);

  /** @brief Шаблон демонстрації ArcBar. */
  void showArcBarTemplate();

  /** @brief Шаблон демонстрації LinearLayout. */
  void showLinearLayoutTemplate();

  /** @brief Шаблон демонстрації Table. */
  void showTableTemplate();

  /** @brief Шаблон демонстрації GridMenu. */
  void showGridMenuTemplate();

  /** @brief Оновлює анімацію поточного шаблону. */
  void updateAnimation();

  ArcBar* _arc_left{nullptr};
  ArcBar* _arc_right{nullptr};
  LinearLayout* _linear_main{nullptr};
  Label* _linear_toggle_lbl{nullptr};
  Label* _linear_counter_lbl{nullptr};
  Table* _table{nullptr};
  GridMenu* _grid_menu{nullptr};

  unsigned long _last_anim_ts{0};
  uint32_t _tick_counter{0};
  int32_t _arc_val{0};
  int32_t _arc_dir{2};
  uint16_t _arc_thick{12};
  int16_t _arc_thick_dir{1};

  TemplateID _cur_tmpl{TMPL_ARC_BAR};
  bool _grid_auto_step{true};
};
