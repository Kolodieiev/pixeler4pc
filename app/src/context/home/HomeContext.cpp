#include "HomeContext.h"

#include "../WidgetCreator.h"
#include "../resources/ico/battery.h"
#include "context/menu/MenuContext.h"
#include "manager/SettingsManager.h"
#include "manager/res/JpegLoader.h"
#include "util/string_util.h"

#define UPD_DISPLAY_INTERVAL_MS 5000UL

struct DemoNote
{
  uint8_t midi;
  uint32_t hold_ms;
};

static constexpr uint8_t DEMO_REST{0xFFu};
static constexpr uint8_t DEMO_CHORD_COUNT{4u};
static constexpr uint8_t DEMO_CHORD_NOTES{3u};
static constexpr uint8_t DEMO_CHORDS[DEMO_CHORD_COUNT][DEMO_CHORD_NOTES]{
    {57u, 60u, 64u},  // Am (A3, C4, E4)
    {53u, 57u, 60u},  // F  (F3, A3, C4)
    {55u, 60u, 64u},  // C  (G3, C4, E4)
    {55u, 59u, 62u}   // G  (G3, B3, D4)
};

static constexpr DemoNote DEMO_LEAD_MELODY[]{
    {69u, 320u},  // A4
    {72u, 320u},  // C5
    {76u, 480u},  // E5
    {74u, 240u},  // D5
    {72u, 240u},  // C5
    {71u, 400u},  // B4
    {69u, 240u},  // A4
    {67u, 240u},  // G4
    {69u, 900u}   // A4 (утримання з вібрато)
};

static constexpr uint8_t DEMO_SEQ_BASS[16]{
    45u, 45u, 57u, 45u,
    45u, DEMO_REST, 55u, 43u,
    41u, 41u, 53u, 41u,
    43u, 43u, 55u, 40u};

static constexpr DemoNote DEMO_OVERDUB_MELODY[]{
    {76u, 420u},  // E5
    {74u, 420u},  // D5
    {72u, 420u},  // C5
    {71u, 420u}   // B4
};

HomeContext::HomeContext()
{
  _fs.mount();

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  String walpp_path = SettingsManager::get(STR_WALLPP_FILENAME);

  if (!walpp_path.isEmpty())
  {
    if (endsWith(walpp_path.c_str(), ".jpg") || endsWith(walpp_path.c_str(), ".jpeg"))
    {
      JpegLoader loader;
      _wall_res = loader.load(walpp_path.c_str());
    }
    else
    {
      BmpLoader loader;
      _wall_res = loader.load(walpp_path.c_str());
    }

    if (_wall_res)
    {
      Image* wallpp_img = new Image(ID_WALLPAPER);
      layout->addWidget(wallpp_img);
      wallpp_img->setWidth(_wall_res->getWidth());
      wallpp_img->setHeight(_wall_res->getHeight());
      wallpp_img->setSrc(static_cast<const uint16_t*>(_wall_res->getData()));
    }
  }

  Label* lbl = new Label(ID_MESSAGE_LBL);
  layout->addWidget(lbl);
  lbl->setText("Натисни Enter");
  lbl->setWidth(UI_WIDTH);
  lbl->setHeight(UI_HEIGHT);
  lbl->setGravity(IWidget::GRAVITY_CENTER);
  lbl->setAlign(IWidget::ALIGN_CENTER);
  lbl->setTextSize(2);
  lbl->setTextColor(THEME_HOME_MESSAGE);
  lbl->setTransparent(true);

  _batt_volt_lbl = new Label(ID_BAT_LVL);
  _batt_volt_lbl->setTextColor(THEME_TEXT);
  layout->addWidget(_batt_volt_lbl);
  _batt_volt_lbl->setText(STR_EMPTY_BAT);
  _batt_volt_lbl->setWidth(ICO_BATTERY_WIDTH);
  _batt_volt_lbl->setHeight(ICO_BATTERY_HEIGHT);
  _batt_volt_lbl->setFont(font_5x7);
  _batt_volt_lbl->setAlign(Label::ALIGN_CENTER);
  _batt_volt_lbl->setGravity(Label::GRAVITY_CENTER);
  _batt_volt_lbl->setPos(UI_WIDTH - DISPLAY_PADDING - _batt_volt_lbl->getWidth(), DISPLAY_PADDING);
  _batt_volt_lbl->setTransparent(true);

  _batt_ico = new Image(1);
  _batt_volt_lbl->setBackImg(_batt_ico);
  _batt_ico->setWidth(_batt_volt_lbl->getWidth());
  _batt_ico->setHeight(_batt_volt_lbl->getHeight());
  _batt_ico->setSrc(ICO_BATTERY);
  _batt_ico->setTransparent(true);

  updateBattVoltage();
}

HomeContext::~HomeContext()
{
  delete _batt_ico;
  delete _wall_res;
}

bool HomeContext::loop()
{
  return true;
}

void HomeContext::update()
{
  if (millis() - _upd_timer > UPD_DISPLAY_INTERVAL_MS)
  {
    _upd_timer = millis();
    updateBattVoltage();
  }

  if (_input.isReleased(BtnID::BTN_OK))
  {
    openContext(new MenuContext());
    return;
  }

  if (_input.isReleased())  // клік миші
  {
    openContext(new MenuContext());
    return;
  }
}

void HomeContext::updateBattVoltage()
{
  float bat_voltage = 4.20f;
  String volt_str = String(bat_voltage);
  _batt_volt_lbl->setText(volt_str);

  getLayout()->drawForced();
}
