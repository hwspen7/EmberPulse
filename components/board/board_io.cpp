#include "board_io.h"

#include "board_pins.h"
#include "driver/i2c.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace emberpulse {
namespace board {
namespace {
bool s_sensor_i2c_ready = false;
constexpr uint8_t kXl9555RegInput1 = 0x01;
constexpr uint8_t kXl9555RegOutput0 = 0x02;
constexpr uint8_t kXl9555RegOutput1 = 0x03;
constexpr uint8_t kXl9555RegConfig0 = 0x06;
constexpr uint8_t kXl9555RegConfig1 = 0x07;
constexpr uint8_t kXl9555BuzzerBit = 0x08;
}

void initBoardIo() {
    i2c_config_t conf = {};
    conf.mode = I2C_MODE_MASTER;
    conf.sda_io_num = kPinBoardSda;
    conf.scl_io_num = kPinBoardScl;
    conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    conf.master.clk_speed = kI2cClockHz;
    i2c_param_config(kI2cBoardPort, &conf);
    i2c_driver_install(kI2cBoardPort, conf.mode, 0, 0, 0);

    const uint8_t cfg1[2] = {kXl9555RegConfig1, 0xF3};
    i2c_master_write_to_device(kI2cBoardPort, kXl9555Addr, cfg1, sizeof(cfg1), pdMS_TO_TICKS(100));

    const uint8_t rst_low[2] = {kXl9555RegOutput1, 0x08};
    i2c_master_write_to_device(kI2cBoardPort, kXl9555Addr, rst_low, sizeof(rst_low),
                               pdMS_TO_TICKS(100));
    vTaskDelay(pdMS_TO_TICKS(50));

    const uint8_t rst_high[2] = {kXl9555RegOutput1, 0x0C};
    i2c_master_write_to_device(kI2cBoardPort, kXl9555Addr, rst_high, sizeof(rst_high),
                               pdMS_TO_TICKS(100));
    vTaskDelay(pdMS_TO_TICKS(120));

    uint8_t cfg0_val = 0xFF;
    uint8_t out0_val = 0xFF;
    i2c_master_write_read_device(kI2cBoardPort, kXl9555Addr, &kXl9555RegConfig0, 1, &cfg0_val, 1,
                                 pdMS_TO_TICKS(50));
    i2c_master_write_read_device(kI2cBoardPort, kXl9555Addr, &kXl9555RegOutput0, 1, &out0_val, 1,
                                 pdMS_TO_TICKS(50));

    const uint8_t set_out0[2] = {kXl9555RegOutput0,
                                 static_cast<uint8_t>(out0_val | kXl9555BuzzerBit)};
    const uint8_t set_cfg0[2] = {kXl9555RegConfig0,
                                 static_cast<uint8_t>(cfg0_val & ~kXl9555BuzzerBit)};
    i2c_master_write_to_device(kI2cBoardPort, kXl9555Addr, set_out0, sizeof(set_out0),
                               pdMS_TO_TICKS(50));
    i2c_master_write_to_device(kI2cBoardPort, kXl9555Addr, set_cfg0, sizeof(set_cfg0),
                               pdMS_TO_TICKS(50));

    ensureSensorI2c();
}

bool ensureSensorI2c() {
    if (s_sensor_i2c_ready) {
        return true;
    }
    i2c_config_t conf = {};
    conf.mode = I2C_MODE_MASTER;
    conf.sda_io_num = kPinSensorSda;
    conf.scl_io_num = kPinSensorScl;
    conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    conf.master.clk_speed = kI2cClockHz;
    i2c_param_config(kI2cSensorPort, &conf);
    const esp_err_t err = i2c_driver_install(kI2cSensorPort, conf.mode, 0, 0, 0);
    if (err == ESP_OK || err == ESP_ERR_INVALID_STATE) {
        s_sensor_i2c_ready = true;
    }
    return s_sensor_i2c_ready;
}

uint8_t readKeypadPort() {
    uint8_t val = 0xFF;
    if (i2c_master_write_read_device(kI2cBoardPort, kXl9555Addr, &kXl9555RegInput1, 1, &val, 1,
                                     pdMS_TO_TICKS(20)) != ESP_OK) {
        return 0xFF;
    }
    return val;
}

void setBuzzer(bool enabled) {
    uint8_t out0_val = 0xFF;
    if (i2c_master_write_read_device(kI2cBoardPort, kXl9555Addr, &kXl9555RegOutput0, 1, &out0_val,
                                     1, pdMS_TO_TICKS(30)) != ESP_OK) {
        return;
    }
    const uint8_t next = enabled ? static_cast<uint8_t>(out0_val & ~kXl9555BuzzerBit)
                                 : static_cast<uint8_t>(out0_val | kXl9555BuzzerBit);
    const uint8_t cmd[2] = {kXl9555RegOutput0, next};
    i2c_master_write_to_device(kI2cBoardPort, kXl9555Addr, cmd, sizeof(cmd), pdMS_TO_TICKS(30));
}
}
}
