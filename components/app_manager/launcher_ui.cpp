#include "launcher_ui.h"

#include "board_pins.h"
#include "display_driver.h"

LV_FONT_DECLARE(lv_font_montserrat_24);

namespace emberpulse {
void LauncherUi::init() {
    LvglLock lock;
    if (!styles_ready_) {
        lv_style_init(&bg_style_);
        lv_style_set_bg_color(&bg_style_, lv_color_hex(0x000000));
        lv_style_set_bg_opa(&bg_style_, LV_OPA_COVER);
        lv_style_set_radius(&bg_style_, 0);
        lv_style_set_border_width(&bg_style_, 0);

        lv_style_init(&title_style_);
        lv_style_set_text_opa(&title_style_, LV_OPA_COVER);
        lv_style_set_text_color(&title_style_, lv_color_white());
        lv_style_set_text_font(&title_style_, &lv_font_montserrat_24);
        styles_ready_ = true;
    }
    ensureScreen();
}

void LauncherUi::ensureScreen() {
    if (screen_ != nullptr && lv_scr_act() == screen_) {
        return;
    }
    if (screen_ != nullptr) {
        lv_obj_del(screen_);
        screen_ = nullptr;
    }

    screen_ = lv_obj_create(nullptr);
    lv_obj_add_style(screen_, &bg_style_, LV_STATE_DEFAULT);
    lv_obj_clear_flag(screen_, LV_OBJ_FLAG_SCROLLABLE);

    icon_img_ = lv_img_create(screen_);
    lv_obj_align(icon_img_, LV_ALIGN_CENTER, 0, -16);

    name_label_ = lv_label_create(screen_);
    lv_obj_add_style(name_label_, &title_style_, LV_STATE_DEFAULT);
    lv_obj_set_width(name_label_, board::kLcdWidth);
    lv_obj_set_style_text_align(name_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(name_label_, LV_ALIGN_BOTTOM_MID, 0, -24);

    lv_scr_load(screen_);
}

void LauncherUi::showApp(const lv_img_dsc_t *icon, const char *name) {
    LvglLock lock;
    ensureScreen();
    if (icon != nullptr) {
        lv_img_set_src(icon_img_, icon);
    }
    lv_label_set_text(name_label_, name != nullptr ? name : "");
    lv_obj_align(icon_img_, LV_ALIGN_CENTER, 0, -16);
    lv_obj_align(name_label_, LV_ALIGN_BOTTOM_MID, 0, -24);
}
}
