#pragma once

#include <stddef.h>
#include <stdint.h>

namespace emberpulse {
class Max30102Sensor {
  public:
    bool init();
    void shutdown();
    bool isReady() const { return ready_; }
    int readSamples(uint32_t *red_buf, uint32_t *ir_buf, int max_n);

  private:
    bool writeReg(uint8_t reg, uint8_t val);
    bool readRegs(uint8_t reg, uint8_t *buf, size_t len);

    bool ready_ = false;
};
}
