#pragma once
#include <driver/gpio.h>

constexpr gpio_num_t TALK_PIN = GPIO_NUM_1;
constexpr gpio_num_t MIC_WS = GPIO_NUM_2;
constexpr gpio_num_t MIC_SCK = GPIO_NUM_3;
constexpr gpio_num_t MIC_DATA = GPIO_NUM_4;
constexpr gpio_num_t AMP_DATA = GPIO_NUM_5;
constexpr gpio_num_t AMP_BCLK = GPIO_NUM_6;
constexpr gpio_num_t AMP_LRC = GPIO_NUM_7;
constexpr gpio_num_t I2C_SDA = GPIO_NUM_8;
constexpr gpio_num_t I2C_SCL = GPIO_NUM_9;
constexpr gpio_num_t VOL_UP = GPIO_NUM_10;
constexpr gpio_num_t VOL_DOWN = GPIO_NUM_11;
constexpr gpio_num_t PET_PAD = GPIO_NUM_12;

// The Waveshare Zero has a built-in WS2812. The second output is opt-in.
constexpr gpio_num_t STATUS_RGB = GPIO_NUM_21;
constexpr gpio_num_t CASE_RGB = GPIO_NUM_13;
