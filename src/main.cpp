// swos - ReXGlue Recompiled Project

#include <rex/app/title_app.h>

#include "generated/default/swos_init.h"

class SwosApp : public rex::app::TitleApp {
 public:
  SwosApp() : TitleApp("swos", kPPCImageConfig) {}
};

REX_TITLE_APP(SwosApp)
