#pragma once

#include "lvgl.h"

namespace emberpulse {
class LauncherUi {
  public:
    void init();
    void showApp(const lv_img_dsc_t *icon, const char *name);

  private:
    void ensureScreen();

    lv_obj_t *screen_ = nullptr;
    lv_obj_t *icon_img_ = nullptr;
    lv_obj_t *name_label_ = nullptr;
    lv_style_t bg_style_ = {};
    lv_style_t title_style_ = {};
    bool styles_ready_ = false;
};
}
