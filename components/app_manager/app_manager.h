#pragma once

#include <stddef.h>

#include "app_interface.h"
#include "display_driver.h"
#include "launcher_ui.h"

namespace emberpulse {
class AppManager {
  public:
    static constexpr size_t kMaxApps = 8;

    void init();
    bool registerApp(const AppDescriptor *app);
    void showLauncher();
    void tick(InputEvent event);
    void exitActiveApp();

  private:
    DisplayDriver display_;
    LauncherUi launcher_;
    const AppDescriptor *apps_[kMaxApps] = {};
    size_t app_count_ = 0;
    size_t active_index_ = 0;
    bool in_app_ = false;
};
}
