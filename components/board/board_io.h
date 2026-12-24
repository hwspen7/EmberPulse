#pragma once

#include <stdint.h>

namespace emberpulse {
namespace board {
void initBoardIo();
bool ensureSensorI2c();
uint8_t readKeypadPort();
void setBuzzer(bool enabled);
}
}
