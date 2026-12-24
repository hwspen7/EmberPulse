#include "keypad.h"

#include "board_io.h"
#include "board_pins.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"

namespace emberpulse {
namespace {
const char *kTag = "Keypad";
constexpr int64_t kDebounceUs = 140000;
constexpr int64_t kBootShortMinUs = 30000;
constexpr int64_t kBootLongUs = 500000;
}

void Keypad::init() {
    gpio_config_t io = {};
    io.pin_bit_mask = (1ULL << board::kPinBootButton);
    io.mode = GPIO_MODE_INPUT;
    io.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&io);

    prev_keys_ = board::readKeypadPort() & 0xF0;
    boot_pressed_ = false;
    boot_long_fired_ = false;
    boot_press_us_ = 0;
    last_emit_us_ = 0;
    ESP_LOGI(kTag, "Keypad initialized (KEY0..KEY3 + BOOT)");
}

InputEvent Keypad::poll() {
    const int64_t now = esp_timer_get_time();

    const bool boot_down = (gpio_get_level(board::kPinBootButton) == 0);
    if (boot_down && !boot_pressed_) {
        boot_pressed_ = true;
        boot_long_fired_ = false;
        boot_press_us_ = now;
    } else if (boot_down && boot_pressed_ && !boot_long_fired_) {
        if ((now - boot_press_us_) >= kBootLongUs) {
            boot_long_fired_ = true;
            last_emit_us_ = now;
            ESP_LOGI(kTag, "Input -> Back");
            return InputEvent::Back;
        }
    } else if (!boot_down && boot_pressed_) {
        boot_pressed_ = false;
        if (!boot_long_fired_ && (now - boot_press_us_) >= kBootShortMinUs) {
            last_emit_us_ = now;
            ESP_LOGI(kTag, "Input -> Confirm");
            return InputEvent::Confirm;
        }
    }

    const uint8_t cur = board::readKeypadPort() & 0xF0;
    const uint8_t pressed_edge = static_cast<uint8_t>((prev_keys_ & (~cur)) & 0xF0);
    prev_keys_ = cur;

    if (pressed_edge != 0 && (now - last_emit_us_) >= kDebounceUs) {
        last_emit_us_ = now;
        if (pressed_edge & (1U << 7)) {
            ESP_LOGI(kTag, "Input -> Right (KEY0)");
            return InputEvent::Right;
        }
        if (pressed_edge & (1U << 6)) {
            ESP_LOGI(kTag, "Input -> Down (KEY1)");
            return InputEvent::Down;
        }
        if (pressed_edge & (1U << 5)) {
            ESP_LOGI(kTag, "Input -> Left (KEY2)");
            return InputEvent::Left;
        }
        if (pressed_edge & (1U << 4)) {
            ESP_LOGI(kTag, "Input -> Up (KEY3)");
            return InputEvent::Up;
        }
    }

    return InputEvent::None;
}
}
