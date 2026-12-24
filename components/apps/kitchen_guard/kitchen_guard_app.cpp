#include "kitchen_guard_app.h"

#include <stdio.h>

#include "app_manager.h"
#include "board_io.h"
#include "board_pins.h"
#include "display_driver.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "kitchen_guard_icon.h"
#include "kitchen_sensors.h"
#include "lvgl.h"
#include "rd03_radar.h"

LV_FONT_DECLARE(lv_font_montserrat_24);

namespace emberpulse {
namespace {
constexpr uint32_t kBgCanvas = 0x000000;
constexpr uint32_t kCardBg = 0x1C1C1E;
constexpr uint32_t kCardBorder = 0x2C2C2E;
constexpr uint32_t kMutedText = 0x8E8E93;
constexpr uint32_t kFooterText = 0x636366;

KitchenSensors s_sensors;
Rd03Radar s_radar;
KitchenSensorData s_data;

bool s_muted = false;
bool s_beep_state = false;
bool s_flash_state = false;
int64_t s_last_fast_us = 0;
int64_t s_last_dht_us = 0;
int64_t s_last_beep_us = 0;
int64_t s_last_flash_us = 0;
int64_t s_unattended_start_us = 0;

lv_obj_t *s_scr = nullptr;
lv_obj_t *s_banner = nullptr;
lv_obj_t *s_banner_lbl = nullptr;
lv_obj_t *s_mute_lbl = nullptr;
lv_obj_t *s_temp_val = nullptr;
lv_obj_t *s_humi_val = nullptr;
lv_obj_t *s_press_val = nullptr;
lv_obj_t *s_alt_val = nullptr;

lv_obj_t *s_card_flame = nullptr;
lv_obj_t *s_lbl_flame = nullptr;
lv_obj_t *s_bar_flame = nullptr;

lv_obj_t *s_card_smoke = nullptr;
lv_obj_t *s_lbl_smoke = nullptr;
lv_obj_t *s_bar_smoke = nullptr;

lv_obj_t *s_card_air = nullptr;
lv_obj_t *s_lbl_air = nullptr;
lv_obj_t *s_bar_air = nullptr;

lv_obj_t *s_card_radar = nullptr;
lv_obj_t *s_lbl_radar = nullptr;
lv_obj_t *s_lbl_timer = nullptr;

lv_obj_t *createCard(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h) {
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_pos(card, x, y);
    lv_obj_set_size(card, w, h);
    lv_obj_set_style_bg_color(card, lv_color_hex(kCardBg), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(card, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(card, lv_color_hex(kCardBorder), LV_PART_MAIN);
    lv_obj_set_style_radius(card, 14, LV_PART_MAIN);
    lv_obj_set_style_pad_all(card, 0, LV_PART_MAIN);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    return card;
}

lv_obj_t *createLabel(lv_obj_t *parent, const char *text, lv_coord_t x, lv_coord_t y,
                      uint32_t color_hex) {
    lv_obj_t *lbl = lv_label_create(parent);
    lv_label_set_text(lbl, text);
    lv_obj_set_pos(lbl, x, y);
    lv_obj_set_style_text_color(lbl, lv_color_hex(color_hex), LV_PART_MAIN);
    return lbl;
}

lv_obj_t *createCenteredLabel(lv_obj_t *parent, const char *text, lv_coord_t y,
                              uint32_t color_hex) {
    lv_obj_t *lbl = lv_label_create(parent);
    lv_label_set_text(lbl, text);
    lv_obj_set_width(lbl, LV_PCT(100));
    lv_obj_set_pos(lbl, 0, y);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(color_hex), LV_PART_MAIN);
    return lbl;
}

lv_obj_t *createProgressBar(lv_obj_t *parent, uint32_t c1, uint32_t c2) {
    lv_obj_t *bar = lv_bar_create(parent);
    lv_obj_set_size(bar, 50, 5);
    lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_bar_set_range(bar, 0, 100);
    lv_bar_set_value(bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar, lv_color_hex(kCardBorder), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, lv_color_hex(c1), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_color(bar, lv_color_hex(c2), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_dir(bar, LV_GRAD_DIR_HOR, LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar, 5, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 5, LV_PART_INDICATOR);
    return bar;
}

void buildUi() {
    LvglLock lock;

    s_scr = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(s_scr, lv_color_hex(kBgCanvas), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_clear_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);

    s_banner = createCard(s_scr, 6, 6, 308, 32);
    s_banner_lbl = lv_label_create(s_banner);
    lv_label_set_text(s_banner_lbl, "All Systems Safe");
    lv_obj_set_style_text_color(s_banner_lbl, lv_color_hex(0x30D158), LV_PART_MAIN);
    lv_obj_align(s_banner_lbl, LV_ALIGN_LEFT_MID, 12, 0);

    s_mute_lbl = lv_label_create(s_banner);
    lv_label_set_text(s_mute_lbl, "Audio On");
    lv_obj_set_style_text_color(s_mute_lbl, lv_color_hex(0x00F5D4), LV_PART_MAIN);
    lv_obj_align(s_mute_lbl, LV_ALIGN_RIGHT_MID, -12, 0);

    lv_obj_t *env_left = createCard(s_scr, 6, 44, 150, 76);
    createLabel(env_left, "CLIMATE", 10, 6, kMutedText);
    s_temp_val = createLabel(env_left, "T: --.- C", 10, 26, 0xFFFFFF);
    lv_obj_set_style_text_font(s_temp_val, &lv_font_montserrat_24, LV_PART_MAIN);
    s_humi_val = createLabel(env_left, "H: -- %", 10, 54, kMutedText);

    lv_obj_t *env_right = createCard(s_scr, 164, 44, 150, 76);
    createLabel(env_right, "BAROMETER", 10, 6, kMutedText);
    s_press_val = createLabel(env_right, "P: ----.- hPa", 10, 28, 0xFFFFFF);
    s_alt_val = createLabel(env_right, "Alt: --- m", 10, 52, kMutedText);

    s_card_flame = createCard(s_scr, 6, 126, 73, 86);
    createCenteredLabel(s_card_flame, "FLAME", 7, 0xFF9F1C);
    s_lbl_flame = createCenteredLabel(s_card_flame, "0 %", 32, 0xFFFFFF);
    s_bar_flame = createProgressBar(s_card_flame, 0xFF9F1C, 0xFF0055);

    s_card_smoke = createCard(s_scr, 84, 126, 73, 86);
    createCenteredLabel(s_card_smoke, "SMOKE", 7, 0xFF66B2);
    s_lbl_smoke = createCenteredLabel(s_card_smoke, "0ppm", 32, 0xFFFFFF);
    s_bar_smoke = createProgressBar(s_card_smoke, 0x00F5D4, 0xFF007F);

    s_card_air = createCard(s_scr, 162, 126, 73, 86);
    createCenteredLabel(s_card_air, "AIR", 7, 0x00F5D4);
    s_lbl_air = createCenteredLabel(s_card_air, "AQI 0", 32, 0xFFFFFF);
    s_bar_air = createProgressBar(s_card_air, 0x39FF14, 0xBF5AF2);

    s_card_radar = createCard(s_scr, 240, 126, 74, 86);
    createCenteredLabel(s_card_radar, "RADAR", 7, 0x60A5FA);
    s_lbl_radar = createCenteredLabel(s_card_radar, "EMPTY", 32, 0x94A3B8);
    s_lbl_timer = createCenteredLabel(s_card_radar, "IDLE", 58, 0x64D2FF);

    lv_obj_t *footer = lv_label_create(s_scr);
    lv_label_set_text(footer, "BOOT Mute  |  KEY1 Zero  |  Hold Exit");
    lv_obj_set_width(footer, board::kLcdWidth);
    lv_obj_set_style_text_align(footer, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(footer, LV_ALIGN_BOTTOM_MID, 0, -4);
    lv_obj_set_style_text_color(footer, lv_color_hex(kFooterText), LV_PART_MAIN);

    lv_scr_load(s_scr);
}

void updateUi(bool unattended_fire, int unattended_sec) {
    char buf[48];
    uint32_t banner_color = 0x30D158;
    const char *banner_txt = "All Systems Safe";

    if (s_data.smoke) {
        banner_color = 0xFF375F;
        banner_txt = "!! SMOKE ALERT !!";
    } else if (unattended_fire) {
        banner_color = 0xFF375F;
        banner_txt = "!! UNATTENDED FIRE !!";
    } else if (s_data.air_poor) {
        banner_color = 0xE879F9;
        banner_txt = "Air Quality Warning";
    } else if (s_data.flame) {
        banner_color = 0xFFD60A;
        banner_txt = "Active Cooking";
    }

    LvglLock lock;

    lv_label_set_text(s_banner_lbl, banner_txt);
    lv_obj_set_style_text_color(s_banner_lbl, lv_color_hex(banner_color), LV_PART_MAIN);
    lv_label_set_text(s_mute_lbl, s_muted ? "Muted" : "Audio On");
    lv_obj_set_style_text_color(s_mute_lbl, lv_color_hex(s_muted ? 0xFF66B2 : 0x00F5D4),
                                LV_PART_MAIN);

    if (s_data.bmp_ok) {
        snprintf(buf, sizeof(buf), "T: %.1f C", s_data.bmp_temp);
    } else if (s_data.dht_ok) {
        snprintf(buf, sizeof(buf), "T: %d C", s_data.dht_temp);
    } else {
        snprintf(buf, sizeof(buf), "T: --.- C");
    }
    lv_label_set_text(s_temp_val, buf);

    if (s_data.dht_ok) {
        snprintf(buf, sizeof(buf), "H: %d %%", s_data.dht_humi);
    } else {
        snprintf(buf, sizeof(buf), "H: -- %%");
    }
    lv_label_set_text(s_humi_val, buf);

    if (s_data.bmp_ok) {
        const float delta = s_data.bmp_press_hpa - s_data.bmp_base_hpa;
        snprintf(buf, sizeof(buf), "P: %.1f hPa", s_data.bmp_press_hpa);
        lv_label_set_text(s_press_val, buf);
        snprintf(buf, sizeof(buf), "%.0fm (%+.1f)", s_data.bmp_alt_m, delta);
        lv_label_set_text(s_alt_val, buf);
    } else {
        lv_label_set_text(s_press_val, "P: N/A");
        lv_label_set_text(s_alt_val, "Check IO15/17");
    }

    snprintf(buf, sizeof(buf), "%d %%", s_data.flame_pct);
    lv_label_set_text(s_lbl_flame, buf);
    lv_bar_set_value(s_bar_flame, s_data.flame_pct, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(s_card_flame, lv_color_hex(s_data.flame ? 0x3B0715 : kCardBg),
                              LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_flame, lv_color_hex(s_data.flame ? 0xFF5C8A : 0xFFD60A),
                                LV_PART_MAIN);

    int smoke_pct = s_data.smoke_ppm / 10;
    if (smoke_pct > 100) {
        smoke_pct = 100;
    }
    snprintf(buf, sizeof(buf), "%dppm", s_data.smoke_ppm);
    lv_label_set_text(s_lbl_smoke, buf);
    lv_bar_set_value(s_bar_smoke, smoke_pct, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(s_card_smoke, lv_color_hex(s_data.smoke ? 0x3B0715 : kCardBg),
                              LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_smoke, lv_color_hex(s_data.smoke ? 0xFF5C8A : 0xFFFFFF),
                                LV_PART_MAIN);

    int air_pct = s_data.air_aqi / 5;
    if (air_pct > 100) {
        air_pct = 100;
    }
    snprintf(buf, sizeof(buf), "AQI %d", s_data.air_aqi);
    lv_label_set_text(s_lbl_air, buf);
    lv_bar_set_value(s_bar_air, air_pct, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(s_card_air, lv_color_hex(s_data.air_poor ? 0x2E1065 : kCardBg),
                              LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_air, lv_color_hex(s_data.air_poor ? 0xF0ABFC : 0x00F5D4),
                                LV_PART_MAIN);

    lv_label_set_text(s_lbl_radar, s_data.human ? "HUMAN" : "EMPTY");
    lv_obj_set_style_text_color(s_lbl_radar, lv_color_hex(s_data.human ? 0x00F5D4 : 0x64748B),
                                LV_PART_MAIN);

    if (unattended_fire) {
        lv_label_set_text(s_lbl_timer, "ALARM!");
        lv_obj_set_style_text_color(s_lbl_timer, lv_color_hex(0xFF0055), LV_PART_MAIN);
    } else if (unattended_sec > 0) {
        snprintf(buf, sizeof(buf), "WARN %ds", 3 - unattended_sec);
        lv_label_set_text(s_lbl_timer, buf);
        lv_obj_set_style_text_color(s_lbl_timer, lv_color_hex(0xFFD60A), LV_PART_MAIN);
    } else {
        lv_label_set_text(s_lbl_timer, s_data.human ? s_radar.pollDistanceText(true) : "IDLE");
        lv_obj_set_style_text_color(s_lbl_timer, lv_color_hex(s_data.human ? 0x38BDF8 : 0x475569),
                                    LV_PART_MAIN);
    }
}

void onEnter(AppManager &manager) {
    (void)manager;
    s_muted = false;
    s_beep_state = false;
    s_flash_state = false;
    s_unattended_start_us = 0;
    s_last_fast_us = 0;
    s_last_dht_us = 0;
    s_data.bmp_base_set = false;
    s_sensors.init();
    s_radar.init();
    board::setBuzzer(false);
    buildUi();
}

void onTick(AppManager &manager, InputEvent event) {
    if (event == InputEvent::Back) {
        board::setBuzzer(false);
        s_sensors.setRgb(false, false, false);
        manager.exitActiveApp();
        return;
    }
    if (event == InputEvent::Down) {
        s_sensors.calibrateCleanAir();
    }
    if (event == InputEvent::Confirm || event == InputEvent::Right) {
        s_muted = !s_muted;
        if (s_muted) {
            s_beep_state = false;
            board::setBuzzer(false);
        }
    }

    const int64_t now = esp_timer_get_time();

    if (now - s_last_dht_us > 2500000LL || s_last_dht_us == 0) {
        s_last_dht_us = now;
        s_sensors.readDht11(s_data);
    }

    if (now - s_last_fast_us > 250000LL || s_last_fast_us == 0) {
        s_last_fast_us = now;
        s_sensors.readAnalogAndRadar(s_data);
        s_sensors.readBmp280(s_data);

        int unattended_sec = 0;
        if (s_data.flame && !s_data.human) {
            if (s_unattended_start_us == 0) {
                s_unattended_start_us = now;
            }
            unattended_sec = static_cast<int>((now - s_unattended_start_us) / 1000000LL);
        } else {
            s_unattended_start_us = 0;
        }
        const bool unattended_fire =
            (s_unattended_start_us != 0) && ((now - s_unattended_start_us) >= 3000000LL);
        updateUi(unattended_fire, unattended_sec);
    }

    const bool critical = s_data.smoke || ((s_unattended_start_us != 0) &&
                                           ((now - s_unattended_start_us) >= 3000000LL));
    const bool warning = s_data.air_poor;

    if (critical) {
        if (now - s_last_flash_us >= 200000LL) {
            s_last_flash_us = now;
            s_flash_state = !s_flash_state;
        }
        s_sensors.setRgb(s_flash_state, false, false);
    } else if (warning) {
        s_sensors.setRgb(true, false, true);
    } else if (s_data.flame) {
        s_sensors.setRgb(true, true, false);
    } else if (s_data.human) {
        s_sensors.setRgb(false, true, false);
    } else {
        s_sensors.setRgb(false, false, true);
    }

    if (!s_muted && (critical || warning)) {
        const int64_t interval_us = critical ? 200000LL : 800000LL;
        if (now - s_last_beep_us >= interval_us) {
            s_last_beep_us = now;
            s_beep_state = !s_beep_state;
            board::setBuzzer(s_beep_state);
        }
    } else if (s_beep_state) {
        s_beep_state = false;
        board::setBuzzer(false);
    }

    vTaskDelay(pdMS_TO_TICKS(20));
}

void onExit() {
    board::setBuzzer(false);
    s_sensors.setRgb(false, false, false);
    s_beep_state = false;
    LvglLock lock;
    if (s_scr != nullptr && s_scr != lv_scr_act()) {
        lv_obj_del(s_scr);
    }
    s_scr = nullptr;
}

const AppDescriptor kDescriptor = {
    "KitchenGuard", &kKitchenGuardIcon, "Kitchen hazard & environment monitor", onEnter, onTick,
    onExit,
};
}

const AppDescriptor *kitchenGuardApp() { return &kDescriptor; }
}
