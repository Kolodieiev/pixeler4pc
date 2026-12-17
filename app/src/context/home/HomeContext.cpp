#include "HomeContext.h"

#include "../WidgetCreator.h"
#include "context/menu/MenuContext.h"
#include "manager/SettingsManager.h"
#include "manager/res/JpegLoader.h"
#include "manager/res/PngLoader.h"
#include "util/string_util.h"

HomeContext::HomeContext()
{
  setCpuFrequency(FREQ_MIN);

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  const String walpp_path = SettingsManager::get(STR_WALLPP_FILENAME);

  if (!walpp_path.isEmpty())
  {
    const bool png = endsWith(walpp_path.c_str(), STR_PNG_EXT) || endsWith(walpp_path.c_str(), STR_PNG_EXT_UPPER);
    if (png)
    {
      PngLoader loader;
      _wall_res = loader.load(walpp_path.c_str());
    }
    else if (endsWith(walpp_path.c_str(), STR_JPG_EXT) ||
             endsWith(walpp_path.c_str(), STR_JPEG_EXT) ||
             endsWith(walpp_path.c_str(), STR_JPG_EXT_UPPER) ||
             endsWith(walpp_path.c_str(), STR_JPEG_EXT_UPPER))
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
      wallpp_img->setTransparent(png);
      wallpp_img->setSrc(static_cast<const uint16_t*>(_wall_res->getData()));
    }
  }

  Label* hint = WidgetCreator::getStatusMsgLable(ID_MESSAGE_LBL, "Натисни Enter");
  hint->setTransparent(true);
  layout->addWidget(hint);
}

HomeContext::~HomeContext()
{
  delete _wall_res;
}

bool HomeContext::loop()
{
  return true;
}

void HomeContext::update()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    openContext(new MenuContext());
  }
}
