#pragma once
#include <esp_log.h>
#include <led_strip.h>
#include "config.h"
#include "light.h"

namespace pip {
// A short WS2812 chain on one RMT channel. No timer callbacks, dynamic per-frame
// allocations or shared locks. A missing channel leaves the rest of Pip usable.
class Pixel {
public:
    bool Start(gpio_num_t pin, int count = 1) {
        if (handle_)
            return true;
        if (pin == GPIO_NUM_NC)
            return false;
        led_strip_config_t strip{};
        strip.strip_gpio_num = pin;
        strip.max_leds = count_ = std::clamp(count, 1, 8);
        if (pin == STATUS_RGB)
            strip.color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_RGB;
        else
            strip.color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB;
        strip.led_model = LED_MODEL_WS2812;
        led_strip_rmt_config_t rmt{};
        rmt.resolution_hz = 10000000;
        led_strip_handle_t handle = nullptr;
        auto err = led_strip_new_rmt_device(&strip, &rmt, &handle);
        if (err != ESP_OK) {
            ESP_LOGW("PiP", "RGB on GPIO%d unavailable: %s", int(pin), esp_err_to_name(err));
            return false;
        }
        handle_ = handle;
        pin_ = pin;
        valid_ = false;
        Show({});
        return handle_ != nullptr;
    }

    void Show(Rgb c) {
        if (!handle_ || (valid_ && c == last_))
            return;
        esp_err_t err = ESP_OK;
        for (int i = 0; i < count_ && err == ESP_OK; i++)
            err = led_strip_set_pixel(handle_, i, c.r, c.g, c.b);
        if (err == ESP_OK)
            err = led_strip_refresh(handle_);
        if (err != ESP_OK) {
            ESP_LOGW("PiP", "RGB on GPIO%d disabled: %s", int(pin_), esp_err_to_name(err));
            Stop();
            return;
        }
        last_ = c;
        valid_ = true;
    }

    void Stop() {
        if (!handle_)
            return;
        led_strip_clear(handle_);
        led_strip_del(handle_);
        handle_ = nullptr;
        gpio_reset_pin(pin_);
    }

private:
    led_strip_handle_t handle_ = nullptr;
    gpio_num_t pin_ = GPIO_NUM_NC;
    int count_ = 1;
    Rgb last_;
    bool valid_ = false;
};
}  // namespace pip
