#include "app_manager.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace emberpulse {
void AppManager::init() {
    app_count_ = 0;
    active_index_ = 0;
    in_app_ = false;
    display_.init();
    launcher_.init();
}

bool AppManager::registerApp(const AppDescriptor *app) {
    if (app == nullptr || app_count_ >= kMaxApps) {
        return false;
    }
    apps_[app_count_++] = app;
    return true;
}

void AppManager::showLauncher() {
    if (app_count_ == 0) {
        return;
    }
    const AppDescriptor *cur = apps_[active_index_];
    launcher_.showApp(cur->icon, cur->name);
}

void AppManager::tick(InputEvent event) {
    if (app_count_ == 0) {
        vTaskDelay(pdMS_TO_TICKS(20));
        return;
    }

    if (!in_app_) {
        if (event == InputEvent::Right) {
            active_index_ = (active_index_ + 1) % app_count_;
            showLauncher();
        } else if (event == InputEvent::Left) {
            active_index_ = (active_index_ + app_count_ - 1) % app_count_;
            showLauncher();
        } else if (event == InputEvent::Up || event == InputEvent::Confirm) {
            in_app_ = true;
            if (apps_[active_index_]->on_enter != nullptr) {
                apps_[active_index_]->on_enter(*this);
            }
            return;
        }
        vTaskDelay(pdMS_TO_TICKS(15));
        return;
    }

    if (apps_[active_index_]->on_tick != nullptr) {
        apps_[active_index_]->on_tick(*this, event);
    }
}

void AppManager::exitActiveApp() {
    if (!in_app_) {
        return;
    }
    in_app_ = false;
    if (apps_[active_index_]->on_exit != nullptr) {
        apps_[active_index_]->on_exit();
    }
    showLauncher();
}
}
