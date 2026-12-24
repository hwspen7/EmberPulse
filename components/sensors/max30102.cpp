#include "max30102.h"

#include "board_io.h"
#include "board_pins.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace emberpulse {
namespace {
const char *kTag = "Max30102";
}

bool Max30102Sensor::writeReg(uint8_t reg, uint8_t val) {
    const uint8_t data[2] = {reg, val};
    return i2c_master_write_to_device(board::kI2cSensorPort, board::kMax30102Addr, data,
                                      sizeof(data), pdMS_TO_TICKS(50)) == ESP_OK;
}

bool Max30102Sensor::readRegs(uint8_t reg, uint8_t *buf, size_t len) {
    return i2c_master_write_read_device(board::kI2cSensorPort, board::kMax30102Addr, &reg, 1, buf,
                                        len, pdMS_TO_TICKS(50)) == ESP_OK;
}

bool Max30102Sensor::init() {
    board::ensureSensorI2c();

    uint8_t part_id = 0;
    if (!readRegs(0xFF, &part_id, 1) || part_id != 0x15) {
        ESP_LOGW(kTag, "MAX30102 not detected (part_id=0x%02X)", part_id);
        ready_ = false;
        return false;
    }
    ESP_LOGI(kTag, "MAX30102 detected (part_id=0x%02X)", part_id);

    writeReg(0x09, 0x40);
    vTaskDelay(pdMS_TO_TICKS(30));

    writeReg(0x04, 0x00);
    writeReg(0x05, 0x00);
    writeReg(0x06, 0x00);
    writeReg(0x08, 0x4F);
    writeReg(0x0A, 0x27);
    writeReg(0x0C, 0x3F);
    writeReg(0x0D, 0x3F);
    writeReg(0x09, 0x03);
    ready_ = true;
    return true;
}

void Max30102Sensor::shutdown() {
    if (ready_) {
        writeReg(0x09, 0x80);
    }
}

int Max30102Sensor::readSamples(uint32_t *red_buf, uint32_t *ir_buf, int max_n) {
    if (!ready_) {
        return 0;
    }
    uint8_t wr = 0;
    uint8_t rd = 0;
    if (!readRegs(0x04, &wr, 1) || !readRegs(0x06, &rd, 1)) {
        return 0;
    }
    int avail = (wr - rd) & 0x1F;
    if (avail <= 0) {
        return 0;
    }
    if (avail > max_n) {
        avail = max_n;
    }

    uint8_t raw[6];
    int count = 0;
    for (int i = 0; i < avail; ++i) {
        if (!readRegs(0x07, raw, sizeof(raw))) {
            break;
        }
        red_buf[count] = (static_cast<uint32_t>(raw[0] & 0x03) << 16) |
                         (static_cast<uint32_t>(raw[1]) << 8) | raw[2];
        ir_buf[count] = (static_cast<uint32_t>(raw[3] & 0x03) << 16) |
                        (static_cast<uint32_t>(raw[4]) << 8) | raw[5];
        ++count;
    }
    return count;
}
}
