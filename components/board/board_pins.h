#pragma once

#include <stdint.h>

#include "driver/adc.h"
#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/uart.h"

namespace emberpulse {
namespace board {
static constexpr int kLcdWidth = 320;
static constexpr int kLcdHeight = 240;

static constexpr i2c_port_t kI2cSensorPort = I2C_NUM_0;
static constexpr gpio_num_t kPinSensorSda = GPIO_NUM_15;
static constexpr gpio_num_t kPinSensorScl = GPIO_NUM_17;
static constexpr uint32_t kI2cClockHz = 100000;
static constexpr uint8_t kMax30102Addr = 0x57;

static constexpr i2c_port_t kI2cBoardPort = I2C_NUM_1;
static constexpr gpio_num_t kPinBoardSda = GPIO_NUM_41;
static constexpr gpio_num_t kPinBoardScl = GPIO_NUM_42;
static constexpr uint8_t kXl9555Addr = 0x20;

static constexpr gpio_num_t kPinBootButton = GPIO_NUM_0;

static constexpr gpio_num_t kPinDht11 = GPIO_NUM_14;
static constexpr gpio_num_t kPinRadarPresence = GPIO_NUM_48;
static constexpr uart_port_t kUartRadarPort = UART_NUM_1;
static constexpr gpio_num_t kPinRadarUartRx = GPIO_NUM_16;
static constexpr int kRadarBaudRate = 115200;

static constexpr adc1_channel_t kAdcFlameChannel = ADC1_CHANNEL_2;
static constexpr adc1_channel_t kAdcAirChannel = ADC1_CHANNEL_8;
static constexpr adc2_channel_t kAdcSmokeChannel = ADC2_CHANNEL_7;

static constexpr gpio_num_t kPinRgbR = GPIO_NUM_13;
static constexpr gpio_num_t kPinRgbG = GPIO_NUM_10;
static constexpr gpio_num_t kPinRgbB = GPIO_NUM_8;
}
}
