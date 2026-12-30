#pragma once
#include <driver/i2s_std.h>
#include <atomic>
#include "config.h"

namespace pip {
// A single output-only MAX98357A bus. Keep both slots identical regardless
// of the amplifier's channel-select strap. No RX handle or input clocks.
class Speaker {
    i2s_chan_handle_t tx_ = nullptr;
    int16_t slots_[960]{};

public:
    std::atomic<int> volume{35}, peak{0};
    void Init() {
        int level = 35;
        if (!LoadRecord("volume2", level))
            level = 35;
        volume = std::clamp(level, 0, int(Active().volumeLimit));
        i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
        channel.auto_clear_after_cb = true;
        if (i2s_new_channel(&channel, &tx_, nullptr) != ESP_OK)
            return;
        i2s_std_config_t cfg{};
        cfg.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(24000);
        cfg.slot_cfg =
            I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
        cfg.gpio_cfg.mclk = I2S_GPIO_UNUSED;
        cfg.gpio_cfg.bclk = Pin(6);
        cfg.gpio_cfg.ws = Pin(7);
        cfg.gpio_cfg.dout = Pin(5);
        cfg.gpio_cfg.din = I2S_GPIO_UNUSED;
        if (i2s_channel_init_std_mode(tx_, &cfg) != ESP_OK || i2s_channel_enable(tx_) != ESP_OK) {
            i2s_del_channel(tx_);
            tx_ = nullptr;
        }
    }
    bool Write(const int16_t* data, size_t n, int gain) {
        if (!tx_ || n > 480)
            return false;
        int v = volume, max = 0;
        for (size_t i = 0; i < n; ++i) {
            max = std::max(max, std::abs(int(data[i])));
            slots_[2 * i] = slots_[2 * i + 1] = int64_t(data[i]) * v * v * gain / 1000000;
        }
        peak = max;
        size_t sent = 0;
        return i2s_channel_write(tx_, slots_, n * 4, &sent, 250) == ESP_OK && sent == n * 4;
    }
};
inline Speaker speaker;
}  // namespace pip
