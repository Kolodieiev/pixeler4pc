#include "SplashContext.h"

#include "../WidgetCreator.h"
#include "context/home/HomeContext.h"
#include "manager/FileManager.h"
#include "manager/SettingsManager.h"
#include "manager/WiFiManager.h"

static constexpr char STR_INIT_SD[] = "Сховище Pixeler";

static constexpr uint16_t OFFSET_LBL_INFO = 0;
static constexpr uint16_t OFFSET_LBL_RESULT = 70;
static constexpr unsigned long SHOW_INIT_TIME = 1500;

SplashContext::SplashContext()
{
  _start_time = millis();

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  if (_fs.mount())
  {
    addLabel(OFFSET_LBL_INFO, 0, STR_SUCCESS, THEME_SUCCESS);
    const String bright = SettingsManager::get(STR_PREF_BRIGHT);
    const int value = atoi(bright.c_str());
    _display.setBrightness(value > 0 && value <= 255 ? value : 240);
  }
  else
  {
    addLabel(OFFSET_LBL_INFO, 0, STR_FAIL, THEME_ERROR);
  }

  addLabel(OFFSET_LBL_RESULT, 0, STR_INIT_SD, THEME_TEXT);
}

bool SplashContext::loop()
{
  return true;
}

void SplashContext::update()
{
  if (millis() - _start_time <= SHOW_INIT_TIME)
    return;

  if (_fs.isMounted() && SettingsManager::get(STR_PREF_WIFI_AUTOCONNECT, STR_WIFI_SUBDIR).equals(STR_VALUE_ONE))
  {
    const String last_ssid = SettingsManager::get(STR_PREF_WIFI_LAST_SSID, STR_WIFI_SUBDIR);
    if (!last_ssid.isEmpty() && _wifi.hasKnownSSID(last_ssid) && (!_wifi.enable() || !_wifi.tryConnectToKnown(last_ssid)))
      log_e("Не вдалося запустити автопідключення Wi-Fi");
  }

  openContext(new HomeContext());
}

void SplashContext::addLabel(uint16_t x_pos, uint16_t y_pos, const char* str, uint16_t color)
{
  EmptyLayout* layout = getLayout()->castTo<EmptyLayout>();

  Label* lbl = new Label(_widget_id);
  layout->addWidget(lbl);
  lbl->setText(str);
  lbl->setBackColor(COLOR_MAIN_BACK);
  lbl->setTextColor(color);
  lbl->setPos(x_pos, y_pos);
  lbl->initWidthToFit();

  ++_widget_id;
}
