#pragma once

#include <stdint.h>

namespace emberpulse {
enum class InputEvent {
    None = 0,
    Up,
    Down,
    Left,
    Right,
    Confirm,
    Back,
};

class Keypad {
  public:
    void init();
    InputEvent poll();

  private:
    uint8_t prev_keys_ = 0xF0;
    bool boot_pressed_ = false;
    bool boot_long_fired_ = false;
    int64_t boot_press_us_ = 0;
    int64_t last_emit_us_ = 0;
};
}
