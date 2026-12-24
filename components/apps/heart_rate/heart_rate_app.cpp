#include "heart_rate_app.h"

#include <math.h>
#include <stdio.h>

#include "app_manager.h"
#include "board_pins.h"
#include "display_driver.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "heart_rate_icon.h"
#include "lvgl.h"
#include "max30102.h"

LV_FONT_DECLARE(lv_font_montserrat_24);

namespace emberpulse {
namespace {
constexpr uint32_t kBgCanvas = 0x000000;
constexpr uint32_t kCardBg = 0x1C1C1E;
constexpr uint32_t kCardBorder = 0x2C2C2E;
constexpr uint32_t kFooterText = 0x636366;

Max30102Sensor s_sensor;

float s_ir_dc = 0.0f;
float s_red_dc = 0.0f;
float s_ac_prev2 = 0.0f;
float s_ac_prev1 = 0.0f;
float s_env = 100.0f;
float s_ir_ac_min = 0.0f;
float s_ir_ac_max = 0.0f;
float s_red_ac_min = 0.0f;
float s_red_ac_max = 0.0f;
int64_t s_last_beat_us = 0;
float s_ibi_hist[4] = {};
int s_ibi_idx = 0;
int s_ibi_cnt = 0;
float s_bpm = 0.0f;
float s_spo2 = 0.0f;
bool s_finger = false;
int64_t s_last_ui_us = 0;

lv_obj_t *s_scr = nullptr;
lv_obj_t *s_status_lbl = nullptr;
lv_obj_t *s_bpm_lbl = nullptr;
lv_obj_t *s_spo2_lbl = nullptr;
lv_obj_t *s_chart = nullptr;
lv_chart_series_t *s_series = nullptr;

lv_obj_t *createCard(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h,
                     uint32_t bg_hex) {
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_pos(card, x, y);
    lv_obj_set_size(card, w, h);
    lv_obj_set_style_bg_color(card, lv_color_hex(bg_hex), LV_PART_MAIN);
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

void resetSignal() {
    s_ir_dc = 0.0f;
    s_red_dc = 0.0f;
    s_ac_prev2 = 0.0f;
    s_ac_prev1 = 0.0f;
    s_env = 100.0f;
    s_ir_ac_min = 0.0f;
    s_ir_ac_max = 0.0f;
    s_red_ac_min = 0.0f;
    s_red_ac_max = 0.0f;
    s_last_beat_us = 0;
    s_ibi_idx = 0;
    s_ibi_cnt = 0;
    s_bpm = 0.0f;
    s_spo2 = 0.0f;
}

void buildUi(bool sensor_ok) {
    LvglLock lock;

    s_scr = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(s_scr, lv_color_hex(kBgCanvas), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_clear_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *top = createCard(s_scr, 6, 6, 308, 32, sensor_ok ? kCardBg : 0x7F1D1D);
    createLabel(top, "Health  |  Vitals", 10, 8, 0xE2E8F0);
    s_status_lbl = createLabel(top, sensor_ok ? "PLACE FINGER" : "NO SENSOR!", 196, 8,
                               sensor_ok ? 0xFBBF24 : 0xFCA5A5);

    lv_obj_t *card_bpm = createCard(s_scr, 6, 44, 150, 66, kCardBg);
    createLabel(card_bpm, "HEART RATE", 12, 8, 0xFF375F);
    s_bpm_lbl = createLabel(card_bpm, "-- BPM", 12, 30, 0xFFFFFF);
    lv_obj_set_style_text_font(s_bpm_lbl, &lv_font_montserrat_24, LV_PART_MAIN);

    lv_obj_t *card_spo2 = createCard(s_scr, 164, 44, 150, 66, kCardBg);
    createLabel(card_spo2, "BLOOD OXYGEN", 12, 8, 0x64D2FF);
    s_spo2_lbl = createLabel(card_spo2, "--.- %", 12, 30, 0xFFFFFF);
    lv_obj_set_style_text_font(s_spo2_lbl, &lv_font_montserrat_24, LV_PART_MAIN);

    s_chart = lv_chart_create(s_scr);
    lv_obj_set_pos(s_chart, 6, 116);
    lv_obj_set_size(s_chart, 308, 96);
    lv_obj_set_style_bg_color(s_chart, lv_color_hex(kCardBg), LV_PART_MAIN);
    lv_obj_set_style_border_color(s_chart, lv_color_hex(kCardBorder), LV_PART_MAIN);
    lv_obj_set_style_border_width(s_chart, 1, LV_PART_MAIN);
    lv_obj_set_style_radius(s_chart, 14, LV_PART_MAIN);
    lv_obj_set_style_line_color(s_chart, lv_color_hex(kCardBorder), LV_PART_MAIN);
    lv_obj_set_style_line_width(s_chart, 2, LV_PART_ITEMS);
    lv_obj_set_style_size(s_chart, 0, LV_PART_INDICATOR);
    lv_chart_set_type(s_chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(s_chart, 80);
    lv_chart_set_range(s_chart, LV_CHART_AXIS_PRIMARY_Y, -100, 100);
    lv_chart_set_update_mode(s_chart, LV_CHART_UPDATE_MODE_SHIFT);
    s_series = lv_chart_add_series(s_chart, lv_color_hex(0xFF375F), LV_CHART_AXIS_PRIMARY_Y);
    for (int i = 0; i < 80; ++i) {
        lv_chart_set_next_value(s_chart, s_series, 0);
    }

    lv_obj_t *footer = lv_label_create(s_scr);
    lv_label_set_text(footer, "Rest finger gently  |  Hold BOOT to exit");
    lv_obj_set_width(footer, board::kLcdWidth);
    lv_obj_set_style_text_align(footer, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(footer, LV_ALIGN_BOTTOM_MID, 0, -4);
    lv_obj_set_style_text_color(footer, lv_color_hex(kFooterText), LV_PART_MAIN);

    lv_scr_load(s_scr);
}

void onEnter(AppManager &manager) {
    (void)manager;
    resetSignal();
    s_finger = false;
    s_last_ui_us = 0;
    const bool ok = s_sensor.init();
    buildUi(ok);
}

void onTick(AppManager &manager, InputEvent event) {
    if (event == InputEvent::Back) {
        s_sensor.shutdown();
        manager.exitActiveApp();
        return;
    }

    uint32_t reds[16];
    uint32_t irs[16];
    const int n = s_sensor.readSamples(reds, irs, 16);
    const int64_t now = esp_timer_get_time();

    for (int i = 0; i < n; ++i) {
        const uint32_t red = reds[i];
        const uint32_t ir = irs[i];

        if (ir < 40000) {
            if (s_finger) {
                s_finger = false;
                resetSignal();
            }
            LvglLock lock;
            lv_chart_set_next_value(s_chart, s_series, 0);
            continue;
        }

        if (!s_finger) {
            s_finger = true;
            s_ir_dc = static_cast<float>(ir);
            s_red_dc = static_cast<float>(red);
        }

        s_ir_dc = s_ir_dc * 0.95f + static_cast<float>(ir) * 0.05f;
        s_red_dc = s_red_dc * 0.95f + static_cast<float>(red) * 0.05f;

        const float ir_ac = static_cast<float>(ir) - s_ir_dc;
        const float red_ac = static_cast<float>(red) - s_red_dc;

        if (ir_ac < s_ir_ac_min) {
            s_ir_ac_min = ir_ac;
        }
        if (ir_ac > s_ir_ac_max) {
            s_ir_ac_max = ir_ac;
        }
        if (red_ac < s_red_ac_min) {
            s_red_ac_min = red_ac;
        }
        if (red_ac > s_red_ac_max) {
            s_red_ac_max = red_ac;
        }

        const float mag = fabsf(ir_ac);
        const float capped_mag = (mag > 1500.0f) ? 1500.0f : mag;
        s_env = (capped_mag > s_env) ? (s_env * 0.6f + capped_mag * 0.4f)
                                     : (s_env * 0.94f + 5.0f * 0.06f);
        if (s_env < 15.0f) {
            s_env = 15.0f;
        }

        int wave_val = static_cast<int>(-(ir_ac / s_env) * 80.0f);
        if (wave_val > 95) {
            wave_val = 95;
        } else if (wave_val < -95) {
            wave_val = -95;
        }

        {
            LvglLock lock;
            lv_chart_set_next_value(s_chart, s_series, wave_val);
        }

        const float sig = -ir_ac;
        if (s_ac_prev1 > s_ac_prev2 && s_ac_prev1 > sig && s_ac_prev1 > s_env * 0.22f) {
            if (s_last_beat_us != 0) {
                const float ibi_ms = static_cast<float>(now - s_last_beat_us) / 1000.0f;
                if (ibi_ms >= 350.0f && ibi_ms <= 1500.0f) {
                    s_ibi_hist[s_ibi_idx] = ibi_ms;
                    s_ibi_idx = (s_ibi_idx + 1) % 4;
                    if (s_ibi_cnt < 4) {
                        ++s_ibi_cnt;
                    }
                    float avg_ibi = 0.0f;
                    for (int k = 0; k < s_ibi_cnt; ++k) {
                        avg_ibi += s_ibi_hist[k];
                    }
                    avg_ibi /= static_cast<float>(s_ibi_cnt);
                    s_bpm = 60000.0f / avg_ibi;

                    const float ir_pp = s_ir_ac_max - s_ir_ac_min;
                    const float red_pp = s_red_ac_max - s_red_ac_min;
                    if (ir_pp > 10.0f && s_ir_dc > 1000.0f && s_red_dc > 1000.0f) {
                        const float ratio = (red_pp / s_red_dc) / (ir_pp / s_ir_dc);
                        float est = 110.0f - 25.0f * ratio;
                        if (est > 99.9f) {
                            est = 99.9f;
                        } else if (est < 85.0f) {
                            est = 85.0f;
                        }
                        s_spo2 = (s_spo2 < 1.0f) ? est : (s_spo2 * 0.7f + est * 0.3f);
                    }
                    s_ir_ac_min = 0.0f;
                    s_ir_ac_max = 0.0f;
                    s_red_ac_min = 0.0f;
                    s_red_ac_max = 0.0f;
                }
            }
            s_last_beat_us = now;
        }
        s_ac_prev2 = s_ac_prev1;
        s_ac_prev1 = sig;
    }

    if (now - s_last_ui_us > 250000LL) {
        s_last_ui_us = now;
        char bpm_buf[32];
        char spo2_buf[32];
        if (!s_sensor.isReady() || !s_finger) {
            snprintf(bpm_buf, sizeof(bpm_buf), "-- BPM");
            snprintf(spo2_buf, sizeof(spo2_buf), "--.- %%");
        } else {
            if (s_bpm > 30.0f) {
                snprintf(bpm_buf, sizeof(bpm_buf), "%.0f BPM", s_bpm);
            } else {
                snprintf(bpm_buf, sizeof(bpm_buf), "... BPM");
            }
            if (s_spo2 > 50.0f) {
                snprintf(spo2_buf, sizeof(spo2_buf), "%.1f %%", s_spo2);
            } else {
                snprintf(spo2_buf, sizeof(spo2_buf), "... %%");
            }
        }

        LvglLock lock;
        lv_label_set_text(s_bpm_lbl, bpm_buf);
        lv_label_set_text(s_spo2_lbl, spo2_buf);
        if (s_sensor.isReady()) {
            lv_label_set_text(s_status_lbl, s_finger ? "MEASURING" : "PLACE FINGER");
            lv_obj_set_style_text_color(s_status_lbl, lv_color_hex(s_finger ? 0x4ADE80 : 0xFBBF24),
                                        LV_PART_MAIN);
        }
    }

    vTaskDelay(pdMS_TO_TICKS(15));
}

void onExit() {
    s_sensor.shutdown();
    LvglLock lock;
    if (s_scr != nullptr && s_scr != lv_scr_act()) {
        lv_obj_del(s_scr);
    }
    s_scr = nullptr;
}

const AppDescriptor kDescriptor = {
    "HeartRate", &kHeartRateIcon, "MAX30102 heart rate & SpO2 self-check", onEnter, onTick, onExit,
};
}

const AppDescriptor *heartRateApp() { return &kDescriptor; }
}
