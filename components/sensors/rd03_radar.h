#pragma once

#include <stdint.h>

namespace emberpulse {
class Rd03Radar {
  public:
    void init();
    const char *pollDistanceText(bool human_present);

  private:
    int dist_cm_ = -1;
    int64_t last_rx_ms_ = 0;
    char line_buf_[64] = {};
    int line_len_ = 0;
    uint8_t bin_buf_[32] = {};
    int bin_len_ = 0;
    char out_text_[16] = "LOCK";
};
}
