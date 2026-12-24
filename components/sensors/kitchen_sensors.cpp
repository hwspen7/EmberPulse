#include "kitchen_sensors.h"

#include <math.h>

#include "board_io.h"
#include "board_pins.h"
#include "driver/i2c.h"
#include "freertos/task.h"
#include "rom/ets_sys.h"

namespace emberpulse {
float KitchenSensors::calcRs(int raw) const {
    float v = (raw / 4095.0f) * 3.1f;
    if (v < 0.05f) {
        v = 0.05f;
    }
    if (v > 4.90f) {
        v = 4.90f;
    }
    return (5.0f - v) / v;
}

bool KitchenSensors::bmpReadRegs(uint8_t reg, uint8_t *buf, size_t len) {
    return i2c_master_write_read_device(board::kI2cSensorPort, bmp_addr_, &reg, 1, buf, len,
                                        pdMS_TO_TICKS(50)) == ESP_OK;
}

bool KitchenSensors::bmpWriteReg(uint8_t reg, uint8_t val) {
    const uint8_t data[2] = {reg, val};
    return i2c_master_write_to_device(board::kI2cSensorPort, bmp_addr_, data, sizeof(data),
                                      pdMS_TO_TICKS(50)) == ESP_OK;
}

void KitchenSensors::initBmp280() {
    board::ensureSensorI2c();

    const uint8_t candidates[2] = {0x76, 0x77};
    bmp_addr_ = 0;
    for (uint8_t addr : candidates) {
        bmp_addr_ = addr;
        uint8_t chip_id = 0;
        if (bmpReadRegs(0xD0, &chip_id, 1) && (chip_id == 0x58 || chip_id == 0x60)) {
            uint8_t cal[24] = {};
            if (bmpReadRegs(0x88, cal, sizeof(cal))) {
                dig_t1_ = static_cast<uint16_t>((cal[1] << 8) | cal[0]);
                dig_t2_ = static_cast<int16_t>((cal[3] << 8) | cal[2]);
                dig_t3_ = static_cast<int16_t>((cal[5] << 8) | cal[4]);
                dig_p1_ = static_cast<uint16_t>((cal[7] << 8) | cal[6]);
                dig_p2_ = static_cast<int16_t>((cal[9] << 8) | cal[8]);
                dig_p3_ = static_cast<int16_t>((cal[11] << 8) | cal[10]);
                dig_p4_ = static_cast<int16_t>((cal[13] << 8) | cal[12]);
                dig_p5_ = static_cast<int16_t>((cal[15] << 8) | cal[14]);
                dig_p6_ = static_cast<int16_t>((cal[17] << 8) | cal[16]);
                dig_p7_ = static_cast<int16_t>((cal[19] << 8) | cal[18]);
                dig_p8_ = static_cast<int16_t>((cal[21] << 8) | cal[20]);
                dig_p9_ = static_cast<int16_t>((cal[23] << 8) | cal[22]);
                bmpWriteReg(0xF5, 0xA0);
                bmpWriteReg(0xF4, 0x27);
                return;
            }
        }
    }
    bmp_addr_ = 0;
}

int KitchenSensors::waitLevel(gpio_num_t pin, int expected, int timeout_us) const {
    int elapsed = 0;
    while (gpio_get_level(pin) == expected) {
        if (elapsed++ >= timeout_us) {
            return -1;
        }
        ets_delay_us(1);
    }
    return elapsed;
}

int KitchenSensors::readAdc1Avg(adc1_channel_t ch) const {
    int sum = 0;
    for (int i = 0; i < 4; ++i) {
        sum += adc1_get_raw(ch);
    }
    return sum / 4;
}

int KitchenSensors::readAdc2Avg(adc2_channel_t ch) const {
    int sum = 0;
    int ok = 0;
    for (int i = 0; i < 4; ++i) {
        int raw = 0;
        if (adc2_get_raw(ch, ADC_WIDTH_BIT_12, &raw) == ESP_OK) {
            sum += raw;
            ++ok;
        }
    }
    return ok > 0 ? (sum / ok) : 0;
}

void KitchenSensors::init() {
    adc1_config_width(ADC_WIDTH_BIT_12);
    adc1_config_channel_atten(board::kAdcFlameChannel, ADC_ATTEN_DB_11);
    adc1_config_channel_atten(board::kAdcAirChannel, ADC_ATTEN_DB_11);
    adc2_config_channel_atten(board::kAdcSmokeChannel, ADC_ATTEN_DB_11);

    gpio_config_t radar_in = {};
    radar_in.pin_bit_mask = (1ULL << board::kPinRadarPresence);
    radar_in.mode = GPIO_MODE_INPUT;
    radar_in.pull_down_en = GPIO_PULLDOWN_ENABLE;
    gpio_config(&radar_in);

    gpio_config_t rgb_out = {};
    rgb_out.pin_bit_mask =
        (1ULL << board::kPinRgbR) | (1ULL << board::kPinRgbG) | (1ULL << board::kPinRgbB);
    rgb_out.mode = GPIO_MODE_OUTPUT;
    gpio_config(&rgb_out);
    setRgb(false, false, false);

    gpio_set_direction(board::kPinDht11, GPIO_MODE_INPUT_OUTPUT_OD);
    gpio_set_pull_mode(board::kPinDht11, GPIO_PULLUP_ONLY);
    gpio_set_level(board::kPinDht11, 1);

    initBmp280();
}

void KitchenSensors::setRgb(bool r, bool g, bool b) {
    gpio_set_level(board::kPinRgbR, r ? 1 : 0);
    gpio_set_level(board::kPinRgbG, g ? 1 : 0);
    gpio_set_level(board::kPinRgbB, b ? 1 : 0);
}

void KitchenSensors::calibrateCleanAir() {
    int sum_smoke = 0;
    int sum_air = 0;
    for (int i = 0; i < 8; ++i) {
        sum_smoke += readAdc2Avg(board::kAdcSmokeChannel);
        sum_air += readAdc1Avg(board::kAdcAirChannel);
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    r_clean_smoke_ = calcRs(sum_smoke / 8);
    r_clean_air_ = calcRs(sum_air / 8);
}

void KitchenSensors::readAnalogAndRadar(KitchenSensorData &data) {
    const int raw_flame = readAdc1Avg(board::kAdcFlameChannel);
    const int raw_air = readAdc1Avg(board::kAdcAirChannel);
    const int raw_smoke = readAdc2Avg(board::kAdcSmokeChannel);

    if (r_clean_smoke_ <= 0.0f || r_clean_air_ <= 0.0f) {
        calibrateCleanAir();
    }

    int flame_pct = (4095 - raw_flame) * 100 / 4095;
    if (flame_pct < 0) {
        flame_pct = 0;
    } else if (flame_pct > 100) {
        flame_pct = 100;
    }
    data.flame_pct = flame_pct;

    const float ratio_smoke = r_clean_smoke_ / calcRs(raw_smoke);
    int ppm = static_cast<int>(10.0f * powf(ratio_smoke, 2.1f));
    if (ppm < 0) {
        ppm = 0;
    } else if (ppm > 1000) {
        ppm = 1000;
    }
    data.smoke_ppm = ppm;

    const float ratio_air = r_clean_air_ / calcRs(raw_air);
    int aqi = static_cast<int>(35.0f * powf(ratio_air, 2.4f));
    if (aqi < 0) {
        aqi = 0;
    } else if (aqi > 500) {
        aqi = 500;
    }
    data.air_aqi = aqi;

    data.flame = (data.flame_pct >= 25);
    data.smoke = (data.smoke_ppm >= 300);
    data.air_poor = (data.air_aqi >= 180);
    data.human = (gpio_get_level(board::kPinRadarPresence) == 1);
}

void KitchenSensors::readDht11(KitchenSensorData &data) {
    uint8_t raw[5] = {};
    gpio_set_direction(board::kPinDht11, GPIO_MODE_INPUT_OUTPUT_OD);
    gpio_set_pull_mode(board::kPinDht11, GPIO_PULLUP_ONLY);
    gpio_set_level(board::kPinDht11, 0);
    vTaskDelay(pdMS_TO_TICKS(20));

    taskENTER_CRITICAL(&dht_mux_);
    gpio_set_level(board::kPinDht11, 1);
    ets_delay_us(25);

    bool ok = true;
    if (waitLevel(board::kPinDht11, 1, 120) < 0 || waitLevel(board::kPinDht11, 0, 120) < 0 ||
        waitLevel(board::kPinDht11, 1, 120) < 0) {
        ok = false;
    }
    for (int i = 0; ok && i < 40; ++i) {
        if (waitLevel(board::kPinDht11, 0, 100) < 0) {
            ok = false;
            break;
        }
        const int high_us = waitLevel(board::kPinDht11, 1, 120);
        if (high_us < 0) {
            ok = false;
            break;
        }
        raw[i / 8] <<= 1;
        if (high_us > 40) {
            raw[i / 8] |= 1;
        }
    }
    taskEXIT_CRITICAL(&dht_mux_);

    const uint8_t checksum = static_cast<uint8_t>(raw[0] + raw[1] + raw[2] + raw[3]);
    if (ok && checksum == raw[4]) {
        data.dht_humi = raw[0];
        data.dht_temp = raw[2];
        data.dht_ok = true;
    }
}

void KitchenSensors::readBmp280(KitchenSensorData &data) {
    if (bmp_addr_ == 0) {
        data.bmp_ok = false;
        return;
    }
    uint8_t raw[6] = {};
    if (!bmpReadRegs(0xF7, raw, sizeof(raw))) {
        data.bmp_ok = false;
        return;
    }
    const int32_t adc_p =
        (static_cast<int32_t>(raw[0]) << 12) | (static_cast<int32_t>(raw[1]) << 4) | (raw[2] >> 4);
    const int32_t adc_t =
        (static_cast<int32_t>(raw[3]) << 12) | (static_cast<int32_t>(raw[4]) << 4) | (raw[5] >> 4);

    double var1 = (static_cast<double>(adc_t) / 16384.0 - static_cast<double>(dig_t1_) / 1024.0) *
                  static_cast<double>(dig_t2_);
    double var2 =
        ((static_cast<double>(adc_t) / 131072.0 - static_cast<double>(dig_t1_) / 8192.0) *
         (static_cast<double>(adc_t) / 131072.0 - static_cast<double>(dig_t1_) / 8192.0)) *
        static_cast<double>(dig_t3_);
    const double t_fine = var1 + var2;
    data.bmp_temp = static_cast<float>(t_fine / 5120.0);

    var1 = (t_fine / 2.0) - 64000.0;
    var2 = var1 * var1 * static_cast<double>(dig_p6_) / 32768.0;
    var2 = var2 + var1 * static_cast<double>(dig_p5_) * 2.0;
    var2 = (var2 / 4.0) + (static_cast<double>(dig_p4_) * 65536.0);
    var1 = (static_cast<double>(dig_p3_) * var1 * var1 / 524288.0 +
            static_cast<double>(dig_p2_) * var1) /
           524288.0;
    var1 = (1.0 + var1 / 32768.0) * static_cast<double>(dig_p1_);
    if (var1 == 0.0) {
        return;
    }

    double p = 1048576.0 - static_cast<double>(adc_p);
    p = (p - (var2 / 4096.0)) * 6250.0 / var1;
    var1 = static_cast<double>(dig_p9_) * p * p / 2147483648.0;
    var2 = p * static_cast<double>(dig_p8_) / 32768.0;
    p = p + (var1 + var2 + static_cast<double>(dig_p7_)) / 16.0;

    data.bmp_press_hpa = static_cast<float>(p / 100.0);
    data.bmp_alt_m =
        static_cast<float>(44330.0 * (1.0 - pow(data.bmp_press_hpa / 1013.25, 0.1903)));
    if (!data.bmp_base_set) {
        data.bmp_base_hpa = data.bmp_press_hpa;
        data.bmp_base_set = true;
    }
    data.bmp_ok = true;
}
}
