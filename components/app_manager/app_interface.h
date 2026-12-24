#pragma once

#include "keypad.h"
#include "lvgl.h"

namespace emberpulse {
class AppManager;

struct AppDescriptor {
    const char *name;
    const lv_img_dsc_t *icon;
    const char *summary;
    void (*on_enter)(AppManager &manager);
    void (*on_tick)(AppManager &manager, InputEvent event);
    void (*on_exit)();
};
}
