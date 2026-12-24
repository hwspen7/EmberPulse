#include "rd03_radar.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board_pins.h"
#include "driver/uart.h"
#include "esp_timer.h"

namespace emberpulse {
void Rd03Radar::init() {
    if (uart_is_driver_installed(board::kUartRadarPort)) {
        return;
    }
    uart_config_t cfg = {};
    cfg.baud_rate = board::kRadarBaudRate;
    cfg.data_bits = UART_DATA_8_BITS;
    cfg.parity = UART_PARITY_DISABLE;
    cfg.stop_bits = UART_STOP_BITS_1;
    cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    cfg.source_clk = UART_SCLK_APB;

    uart_driver_install(board::kUartRadarPort, 512, 0, 0, nullptr, 0);
    uart_param_config(board::kUartRadarPort, &cfg);
    uart_set_pin(board::kUartRadarPort, UART_PIN_NO_CHANGE, board::kPinRadarUartRx,
                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
}

const char *Rd03Radar::pollDistanceText(bool human_present) {
    init();

    uint8_t buf[128];
    const int64_t now_ms = esp_timer_get_time() / 1000;

    for (int iter = 0; iter < 8; ++iter) {
        const int n = uart_read_bytes(board::kUartRadarPort, buf, sizeof(buf), 0);
        if (n <= 0) {
            break;
        }
        for (int i = 0; i < n; ++i) {
            const uint8_t b = buf[i];

            if (b == '\r' || b == '\n') {
                if (line_len_ > 0) {
                    line_buf_[line_len_] = '\0';
                    const char *p = strstr(line_buf_, "Range ");
                    if (p != nullptr) {
                        const int cm = atoi(p + 6);
                        if (cm >= 0 && cm <= 1200) {
                            dist_cm_ = cm;
                            last_rx_ms_ = now_ms;
                        }
                    }
                    line_len_ = 0;
                }
            } else if (b >= 32 && b < 127) {
                if (line_len_ < static_cast<int>(sizeof(line_buf_)) - 1) {
                    line_buf_[line_len_++] = static_cast<char>(b);
                } else {
                    line_len_ = 0;
                }
            }

            if (bin_len_ < static_cast<int>(sizeof(bin_buf_))) {
                bin_buf_[bin_len_++] = b;
            } else {
                memmove(bin_buf_, bin_buf_ + 1, sizeof(bin_buf_) - 1);
                bin_buf_[sizeof(bin_buf_) - 1] = b;
            }

            if (bin_len_ >= 13 && bin_buf_[bin_len_ - 4] == 0xF8 &&
                bin_buf_[bin_len_ - 3] == 0xF7 && bin_buf_[bin_len_ - 2] == 0xF6 &&
                bin_buf_[bin_len_ - 1] == 0xF5) {
                for (int k = 0; k <= bin_len_ - 13; ++k) {
                    if (bin_buf_[k] == 0xF4 && bin_buf_[k + 1] == 0xF3 && bin_buf_[k + 2] == 0xF2 &&
                        bin_buf_[k + 3] == 0xF1) {
                        const uint16_t cm = static_cast<uint16_t>(bin_buf_[k + 7]) |
                                            static_cast<uint16_t>(bin_buf_[k + 8] << 8);
                        if (cm <= 1200) {
                            dist_cm_ = static_cast<int>(cm);
                            last_rx_ms_ = now_ms;
                        }
                        bin_len_ = 0;
                        break;
                    }
                }
            }
        }
    }

    if (!human_present) {
        return "SCAN";
    }
    if (dist_cm_ > 0 && (now_ms - last_rx_ms_) < 5000) {
        if (dist_cm_ < 100) {
            snprintf(out_text_, sizeof(out_text_), "%dcm", dist_cm_);
        } else {
            snprintf(out_text_, sizeof(out_text_), "%.2fm", dist_cm_ / 100.0f);
        }
        return out_text_;
    }
    return "LOCK";
}
}
