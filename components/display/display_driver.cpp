#include "display_driver.h"

#include "board_pins.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "lvgl.h"
#include "lvgl_helpers.h"

namespace emberpulse {
namespace {
const char *kTag = "Display";
constexpr int kDrawBufPixels = board::kLcdWidth * board::kLcdHeight / 10;

lv_color_t s_draw_buf1[kDrawBufPixels];
lv_color_t s_draw_buf2[kDrawBufPixels];
SemaphoreHandle_t s_lvgl_mutex = nullptr;
esp_timer_handle_t s_tick_timer = nullptr;

IRAM_ATTR void lvglTickCallback(void *arg) {
    (void)arg;
    lv_tick_inc(1);
}

void initDisplayPort() {
    static lv_disp_draw_buf_t disp_buf;
    lv_disp_draw_buf_init(&disp_buf, s_draw_buf1, s_draw_buf2, kDrawBufPixels);

    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = board::kLcdWidth;
    disp_drv.ver_res = board::kLcdHeight;
    disp_drv.flush_cb = disp_driver_flush;
    disp_drv.draw_buf = &disp_buf;
    lv_disp_drv_register(&disp_drv);
}

void startTickTimer() {
    esp_timer_create_args_t args = {};
    args.callback = &lvglTickCallback;
    args.arg = nullptr;
    args.dispatch_method = ESP_TIMER_TASK;
    args.name = "lvgl_tick";
    args.skip_unhandled_events = false;

    esp_err_t err = esp_timer_create(&args, &s_tick_timer);
    if (err == ESP_OK) {
        err = esp_timer_start_periodic(s_tick_timer, 1000);
    }
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "Failed to start LVGL tick timer (%d)", static_cast<int>(err));
    }
}
}

LvglLock::LvglLock() {
    if (s_lvgl_mutex != nullptr) {
        xSemaphoreTake(s_lvgl_mutex, portMAX_DELAY);
    }
}

LvglLock::~LvglLock() {
    if (s_lvgl_mutex != nullptr) {
        xSemaphoreGive(s_lvgl_mutex);
    }
}

void DisplayDriver::init() {
    s_lvgl_mutex = xSemaphoreCreateMutex();
    lv_init();
    lvgl_driver_init();
    initDisplayPort();
    startTickTimer();
}
}
