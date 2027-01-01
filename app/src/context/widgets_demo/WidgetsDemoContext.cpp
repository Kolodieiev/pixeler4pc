#include "WidgetsDemoContext.h"

#include "../WidgetCreator.h"
#include "context/menu/MenuContext.h"
#include "context/menu/res/settings.h"
#include "widget/image/Image.h"
#include "widget/layout/EmptyLayout.h"
#include "widget/menu/item/GridItem.h"

static constexpr uint8_t HEADER_HEIGHT{24};
static constexpr uint8_t HINT_HEIGHT{18};
static constexpr uint8_t CONTENT_PAD{8};
static constexpr unsigned long ARC_ANIM_MS{40};
static constexpr unsigned long LINEAR_ANIM_MS{800};
static constexpr unsigned long TABLE_ANIM_MS{250};
static constexpr unsigned long GRID_ANIM_MS{550};

static constexpr uint16_t GRID_TILE_COLORS[] = {
    EDITOR_PALETTE_BLUE,
    EDITOR_PALETTE_GREEN,
    EDITOR_PALETTE_ORANGE,
    EDITOR_PALETTE_PURPLE,
    EDITOR_PALETTE_CYAN,
    EDITOR_PALETTE_RED,
    EDITOR_PALETTE_GOLD,
    EDITOR_PALETTE_AZURE,
    EDITOR_PALETTE_PINK,
    EDITOR_PALETTE_LIGHT_GREEN,
};

WidgetsDemoContext::WidgetsDemoContext()
{
  setCpuFrequency(FREQ_BALANCED);
  showTemplate(TMPL_ARC_BAR);
}

bool WidgetsDemoContext::loop()
{
  return true;
}

void WidgetsDemoContext::update()
{
  if (_input.isReleased(BtnID::BTN_BACK))
  {
    openContext(new MenuContext());
    return;
  }

  if (_input.isReleased(BtnID::BTN_LEFT))
  {
    const uint8_t prev = (_cur_tmpl == 0) ? (TMPL_COUNT - 1) : (_cur_tmpl - 1);
    showTemplate(static_cast<TemplateID>(prev));
    return;
  }

  if (_input.isReleased(BtnID::BTN_RIGHT))
  {
    const uint8_t next = (_cur_tmpl + 1) % TMPL_COUNT;
    showTemplate(static_cast<TemplateID>(next));
    return;
  }

  if (_cur_tmpl == TMPL_TABLE && _table)
  {
    if (_input.isHolded(BtnID::BTN_UP))
      _table->focusUp();
    else if (_input.isHolded(BtnID::BTN_DOWN))
      _table->focusDown();
  }
  else if (_cur_tmpl == TMPL_GRID_MENU && _grid_menu)
  {
    if (_input.isReleased(BtnID::BTN_UP))
      _grid_menu->focusUp();
    else if (_input.isReleased(BtnID::BTN_DOWN))
      _grid_menu->focusDown();
    else if (_input.isReleased(BtnID::BTN_OK))
    {
      _grid_auto_step = !_grid_auto_step;
      const String msg = _grid_menu->getCurrItemText() + (_grid_auto_step ? " (auto ON)" : " (auto OFF)");
      showToast(msg.c_str(), TOAST_LENGTH_SHORT);
    }
  }
  else if (_cur_tmpl == TMPL_LINEAR_LAYOUT && _linear_main && _input.isReleased(BtnID::BTN_OK))
  {
    const bool stretch = !_linear_main->isStretchCross();
    _linear_main->setStretchCross(stretch);
    _linear_main->setCrossAlign(stretch ? IWidget::ALIGN_START : IWidget::ALIGN_CENTER);
  }

  updateAnimation();
}

void WidgetsDemoContext::showTemplate(TemplateID tmpl)
{
  _cur_tmpl = tmpl;
  _arc_left = nullptr;
  _arc_right = nullptr;
  _linear_main = nullptr;
  _linear_toggle_lbl = nullptr;
  _linear_counter_lbl = nullptr;
  _table = nullptr;
  _grid_menu = nullptr;
  _last_anim_ts = millis();
  _tick_counter = 0;

  switch (_cur_tmpl)
  {
    case TMPL_ARC_BAR:
      showArcBarTemplate();
      break;
    case TMPL_LINEAR_LAYOUT:
      showLinearLayoutTemplate();
      break;
    case TMPL_TABLE:
      showTableTemplate();
      break;
    case TMPL_GRID_MENU:
      showGridMenuTemplate();
      break;
    default:
      break;
  }
}

EmptyLayout* WidgetsDemoContext::createBaseLayout(const char* title, const char* hint, uint16_t& content_y, uint16_t& content_h)
{
  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_HEADER, title);
  header->setBackColor(THEME_NOTICE_BACK);
  header->setBorderColor(THEME_CONTEXT_BORDER);
  header->setBorder(true);
  header->setHeight(HEADER_HEIGHT);
  layout->addWidget(header);

  Label* hint_lbl = WidgetCreator::getWindowHeader(ID_HINT, hint);
  hint_lbl->setFont(font_6x12);
  hint_lbl->setTextColor(THEME_TEXT_ACCENT);
  hint_lbl->setHeight(HINT_HEIGHT);
  hint_lbl->setPos(0, UI_HEIGHT - HINT_HEIGHT);
  layout->addWidget(hint_lbl);

  content_y = HEADER_HEIGHT + CONTENT_PAD;
  content_h = UI_HEIGHT - HEADER_HEIGHT - HINT_HEIGHT - CONTENT_PAD * 2;
  return layout;
}

void WidgetsDemoContext::showArcBarTemplate()
{
  uint16_t content_y{0};
  uint16_t content_h{0};
  EmptyLayout* layout = createBaseLayout("1/4 ArcBar", "< > шаблон | BACK вихід", content_y, content_h);

  _arc_val = 0;
  _arc_dir = 2;
  _arc_thick = 12;
  _arc_thick_dir = 1;

  const uint16_t half_w = (UI_WIDTH - CONTENT_PAD * 3) / 2;
  const uint16_t side = half_w < content_h ? half_w : content_h;
  const uint16_t y_pos = content_y + (content_h - side) / 2;

  _arc_left = new ArcBar(ID_ARC_LEFT);
  _arc_left->setPos(CONTENT_PAD, y_pos);
  _arc_left->setWidth(side);
  _arc_left->setHeight(side);
  _arc_left->setBackColor(COLOR_MAIN_BACK);
  _arc_left->setRange(0, 100);
  _arc_left->setValue(0);
  _arc_left->setAngles(135.0f, 270.0f);
  _arc_left->setThickness(12);
  _arc_left->setTrackColor(COLOR_GREY);
  _arc_left->setFillColor(THEME_SUCCESS);
  _arc_left->setUnit("%");
  layout->addWidget(_arc_left);

  _arc_right = new ArcBar(ID_ARC_RIGHT);
  _arc_right->setPos(UI_WIDTH - CONTENT_PAD - side, y_pos);
  _arc_right->setWidth(side);
  _arc_right->setHeight(side);
  _arc_right->setBackColor(COLOR_MAIN_BACK);
  _arc_right->setRange(-20, 60);
  _arc_right->setValue(-20);
  _arc_right->setAngles(270.0f, 360.0f);
  _arc_right->setThickness(_arc_thick);
  _arc_right->setRoundCaps(true);
  _arc_right->setTrackColor(COLOR_NAVY);
  _arc_right->setFillColor(THEME_FOCUS_BORDER);
  _arc_right->setUnit("C");
  layout->addWidget(_arc_right);
}

void WidgetsDemoContext::showLinearLayoutTemplate()
{
  uint16_t content_y{0};
  uint16_t content_h{0};
  EmptyLayout* layout = createBaseLayout("2/4 LinearLayout", "< > шаблон | OK режим | BACK", content_y, content_h);

  _linear_main = new LinearLayout(ID_LINEAR_MAIN);
  _linear_main->setPos(CONTENT_PAD, content_y);
  _linear_main->setWidth(UI_WIDTH - CONTENT_PAD * 2);
  _linear_main->setHeight(content_h);
  _linear_main->setBackColor(THEME_NOTICE_BACK);
  _linear_main->setBorder(true);
  _linear_main->setBorderColor(THEME_CONTEXT_BORDER);
  _linear_main->setPadding(8);
  _linear_main->setSpacing(8);
  _linear_main->setOrientation(IWidget::VERTICAL);
  _linear_main->setStretchCross(true);
  layout->addWidget(_linear_main);

  Label* title_lbl = new Label(ID_LINEAR_LBL_1);
  title_lbl->setText("Вертикальний LinearLayout");
  title_lbl->setWidth(180);
  title_lbl->setHeight(26);
  title_lbl->setBackColor(COLOR_DARKCYAN);
  title_lbl->setAlign(IWidget::ALIGN_CENTER);
  title_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _linear_main->addWidget(title_lbl);

  _linear_toggle_lbl = new Label(ID_LINEAR_LBL_2);
  _linear_toggle_lbl->setText("Елемент що зникає / з'являється");
  _linear_toggle_lbl->setWidth(200);
  _linear_toggle_lbl->setHeight(26);
  _linear_toggle_lbl->setBackColor(COLOR_MAROON);
  _linear_toggle_lbl->setAlign(IWidget::ALIGN_CENTER);
  _linear_toggle_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _linear_main->addWidget(_linear_toggle_lbl);

  _linear_counter_lbl = new Label(ID_LINEAR_LBL_3);
  _linear_counter_lbl->setText("Цикл: 0");
  _linear_counter_lbl->setWidth(140);
  _linear_counter_lbl->setHeight(26);
  _linear_counter_lbl->setBackColor(COLOR_FOCUS_BACK);
  _linear_counter_lbl->setAlign(IWidget::ALIGN_CENTER);
  _linear_counter_lbl->setGravity(IWidget::GRAVITY_CENTER);
  _linear_main->addWidget(_linear_counter_lbl);

  LinearLayout* row = new LinearLayout(ID_LINEAR_ROW);
  row->setHeight(34);
  row->setWidth(220);
  row->setBackColor(COLOR_MAIN_BACK);
  row->setBorder(true);
  row->setBorderColor(COLOR_GREY);
  row->setOrientation(IWidget::HORIZONTAL);
  row->setPadding(6);
  row->setSpacing(6);
  row->setStretchMain(true);
  row->setStretchCross(true);
  _linear_main->addWidget(row);

  const uint16_t badge_ids[3] = {ID_LINEAR_BADGE_1, ID_LINEAR_BADGE_2, ID_LINEAR_BADGE_3};
  const char* badge_txt[3] = {"A", "B", "C"};
  const uint16_t badge_col[3] = {COLOR_DARKGREEN, COLOR_NAVY, COLOR_PURPLE};
  for (uint8_t i = 0; i < 3; ++i)
  {
    Label* badge = new Label(badge_ids[i]);
    badge->setText(badge_txt[i]);
    badge->setWidth(56);
    badge->setHeight(22);
    badge->setBackColor(badge_col[i]);
    badge->setAlign(IWidget::ALIGN_CENTER);
    badge->setGravity(IWidget::GRAVITY_CENTER);
    row->addWidget(badge);
  }
}

void WidgetsDemoContext::showTableTemplate()
{
  uint16_t content_y{0};
  uint16_t content_h{0};
  EmptyLayout* layout = createBaseLayout("3/4 Table", "< > шаблон | ^ v вибір | BACK", content_y, content_h);

  _table = new Table(ID_TABLE);
  _table->setPos(CONTENT_PAD, content_y);
  _table->setWidth(UI_WIDTH - CONTENT_PAD * 2);
  _table->setHeight(content_h);
  _table->setBackColor(COLOR_MAIN_BACK);
  _table->setBorder(true);
  _table->setBorderColor(THEME_CONTEXT_BORDER);
  _table->setColumns(3);
  _table->setColumnWeight(0, 3);
  _table->setColumnWeight(1, 2);
  _table->setColumnWeight(2, 2);
  _table->setColumnAlign(0, IWidget::ALIGN_START);
  _table->setColumnAlign(1, IWidget::ALIGN_END);
  _table->setColumnAlign(2, IWidget::ALIGN_CENTER);
  _table->setHeader(0, "Параметр");
  _table->setHeader(1, "Значення");
  _table->setHeader(2, "Стан");
  _table->setHeaderBackColor(THEME_NOTICE_BACK);
  _table->setUseAltRowColor(true);
  _table->setAltRowBackColor(0x1082);
  _table->setFocusBackColor(COLOR_FOCUS_BACK);
  _table->setSelectable(true);

  _table->addRow({"Uptime", "0 s", "OK"});
  _table->addRow({"Tick", "0", "RUN"});
  _table->addRow({"Temp", "24 C", "NORM"});
  _table->addRow({"Load", "12 %", "LOW"});
  _table->addRow({"RSSI", "-58 dBm", "GOOD"});
  _table->addRow({"Heap", "142 KB", "OK"});
  _table->addRow({"PSRAM", "7.4 MB", "OK"});
  _table->addRow({"FPS", "30", "SYNC"});
  _table->addRow({"Battery", "87 %", "CHG"});

  layout->addWidget(_table);
}

void WidgetsDemoContext::showGridMenuTemplate()
{
  uint16_t content_y{0};
  uint16_t content_h{0};
  EmptyLayout* layout = createBaseLayout("4/4 GridMenu", "< > шаблон | ^ v / OK | BACK", content_y, content_h);

  _grid_auto_step = true;

  _grid_menu = new GridMenu(ID_GRID_MENU);
  _grid_menu->setPos(CONTENT_PAD, content_y);
  _grid_menu->setWidth(UI_WIDTH - CONTENT_PAD * 2);
  _grid_menu->setHeight(content_h);
  _grid_menu->setBackColor(COLOR_MAIN_BACK);
  _grid_menu->setBorder(true);
  _grid_menu->setBorderColor(THEME_CONTEXT_BORDER);
  _grid_menu->setColumns(3);
  _grid_menu->setRows(2);
  _grid_menu->setSpacing(6);
  _grid_menu->setPadding(6);
  _grid_menu->setLooped(true);

  const size_t count = sizeof(GRID_TILE_COLORS) / sizeof(GRID_TILE_COLORS[0]);
  for (size_t i = 0; i < count; ++i)
  {
    GridItem* item = new GridItem(static_cast<uint16_t>(i + 1));
    item->setBackColor(GRID_TILE_COLORS[i]);
    item->setFocusBackColor(GRID_TILE_COLORS[i]);
    item->setChangingBorder(true);
    item->setFocusBorderColor(THEME_TEXT);
    item->setCornerRadius(10);

    Image* img = new Image(1);
    img->setTransparent(true);
    img->setWidth(35);
    img->setHeight(35);
    img->setSrc(SETTINGS_IMG);
    item->setImage(img);

    Label* lbl = item->getLabel();
    lbl->setFont(font_6x12);
    lbl->setTextColor(COLOR_BLACK);
    if (i != 2)
      lbl->setText(String("Tile ") + String(static_cast<unsigned>(i + 1)));

    _grid_menu->addItem(item);
  }

  layout->addWidget(_grid_menu);
}

void WidgetsDemoContext::updateAnimation()
{
  const unsigned long now = millis();

  if (_cur_tmpl == TMPL_ARC_BAR && _arc_left && _arc_right)
  {
    if (now - _last_anim_ts < ARC_ANIM_MS)
      return;

    _last_anim_ts = now;
    _arc_val += _arc_dir;
    if (_arc_val >= 100)
    {
      _arc_val = 100;
      _arc_dir = -2;
    }
    else if (_arc_val <= 0)
    {
      _arc_val = 0;
      _arc_dir = 2;
    }

    _arc_left->setValue(_arc_val);
    if (_arc_val < 40)
      _arc_left->setFillColor(THEME_SUCCESS);
    else if (_arc_val < 75)
      _arc_left->setFillColor(THEME_TEXT_ACCENT);
    else
      _arc_left->setFillColor(THEME_ERROR);

    const int32_t temp_val = -20 + (_arc_val * 80) / 100;
    _arc_right->setValue(temp_val);

    if ((++_tick_counter % 8) == 0)
    {
      _arc_thick = static_cast<uint16_t>(_arc_thick + _arc_thick_dir);
      if (_arc_thick >= 22)
        _arc_thick_dir = -1;
      else if (_arc_thick <= 6)
        _arc_thick_dir = 1;

      _arc_right->setThickness(_arc_thick);
    }
  }
  else if (_cur_tmpl == TMPL_LINEAR_LAYOUT && _linear_main && _linear_toggle_lbl && _linear_counter_lbl)
  {
    if (now - _last_anim_ts < LINEAR_ANIM_MS)
      return;

    _last_anim_ts = now;
    ++_tick_counter;

    const IWidget::Visibility vis = (_tick_counter & 1) ? IWidget::INVISIBLE : IWidget::VISIBLE;
    _linear_toggle_lbl->setVisibility(vis);
    _linear_counter_lbl->setText(String("Цикл: ") + String(_tick_counter));
    _linear_main->updateLayout();
  }
  else if (_cur_tmpl == TMPL_TABLE && _table)
  {
    if (now - _last_anim_ts < TABLE_ANIM_MS)
      return;

    _last_anim_ts = now;
    ++_tick_counter;

    _table->setCell(0, 1, String(now / 1000) + " s");
    _table->setCell(1, 1, String(_tick_counter));
    const int32_t temp = 22 + static_cast<int32_t>(_tick_counter % 15);
    _table->setCell(2, 1, String(temp) + " C");
    _table->setCell(2, 2, temp > 32 ? "HOT" : "NORM");
    const uint32_t load = 10 + (_tick_counter * 7) % 85;
    _table->setCell(3, 1, String(load) + " %");
    _table->setCell(3, 2, load > 70 ? "HIGH" : "LOW");
  }
  else if (_cur_tmpl == TMPL_GRID_MENU && _grid_menu && _grid_auto_step)
  {
    if (now - _last_anim_ts < GRID_ANIM_MS)
      return;

    _last_anim_ts = now;
    _grid_menu->focusRight();
  }
}
