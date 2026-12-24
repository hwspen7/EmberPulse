#pragma once

#include <stddef.h>
#include <stdint.h>

#include "driver/adc.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"

namespace emberpulse {
struct KitchenSensorData {
    bool dht_ok = false;
    int dht_temp = 0;
    int dht_humi = 0;

    bool bmp_ok = false;
    bool bmp_base_set = false;
    float bmp_base_hpa = 0.0f;
    float bmp_temp = 0.0f;
    float bmp_press_hpa = 0.0f;
    float bmp_alt_m = 0.0f;

    int flame_pct = 0;
    int smoke_ppm = 0;
    int air_aqi = 0;

    bool flame = false;
    bool smoke = false;
    bool air_poor = false;
    bool human = false;
};

class KitchenSensors {
  public:
    void init();
    void setRgb(bool r, bool g, bool b);
    void calibrateCleanAir();
    void readAnalogAndRadar(KitchenSensorData &data);
    void readDht11(KitchenSensorData &data);
    void readBmp280(KitchenSensorData &data);

  private:
    float calcRs(int raw) const;
    bool bmpReadRegs(uint8_t reg, uint8_t *buf, size_t len);
    bool bmpWriteReg(uint8_t reg, uint8_t val);
    void initBmp280();
    int waitLevel(gpio_num_t pin, int expected, int timeout_us) const;
    int readAdc1Avg(adc1_channel_t ch) const;
    int readAdc2Avg(adc2_channel_t ch) const;

    uint8_t bmp_addr_ = 0;
    uint16_t dig_t1_ = 0;
    uint16_t dig_p1_ = 0;
    int16_t dig_t2_ = 0;
    int16_t dig_t3_ = 0;
    int16_t dig_p2_ = 0;
    int16_t dig_p3_ = 0;
    int16_t dig_p4_ = 0;
    int16_t dig_p5_ = 0;
    int16_t dig_p6_ = 0;
    int16_t dig_p7_ = 0;
    int16_t dig_p8_ = 0;
    int16_t dig_p9_ = 0;
    portMUX_TYPE dht_mux_ = portMUX_INITIALIZER_UNLOCKED;
    float r_clean_smoke_ = 0.0f;
    float r_clean_air_ = 0.0f;
};
}
