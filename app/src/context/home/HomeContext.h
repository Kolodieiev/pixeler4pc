#pragma once

#include "context/IContext.h"
#include "widget/text/Label.h"
#include "manager/res/BmpLoader.h"

using namespace pixeler;

class HomeContext : public IContext
{
public:
  HomeContext();
  virtual ~HomeContext() override;

protected:
  virtual bool loop() override;
  virtual void update() override;
private:
  enum WidgetId : uint8_t
  {
    ID_WALLPAPER = 1,
    ID_MESSAGE_LBL
  };

  ImageResource* _wall_res{nullptr};
};
