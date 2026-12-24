#include "app_manager.h"
#include "board_io.h"
#include "display_driver.h"
#include "heart_rate_app.h"
#include "keypad.h"
#include "kitchen_guard_app.h"
#include "lvgl.h"
#include "nvs_flash.h"

namespace {
emberpulse::Keypad s_keypad;
emberpulse::AppManager s_app_manager;
}

extern "C" void app_main(void) {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    emberpulse::board::initBoardIo();
    s_keypad.init();
    s_app_manager.init();

    s_app_manager.registerApp(emberpulse::kitchenGuardApp());
    s_app_manager.registerApp(emberpulse::heartRateApp());
    s_app_manager.showLauncher();

    while (true) {
        {
            emberpulse::LvglLock lock;
            lv_task_handler();
        }
        const emberpulse::InputEvent event = s_keypad.poll();
        s_app_manager.tick(event);
    }
}
