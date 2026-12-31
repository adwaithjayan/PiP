#pragma once

#include <driver/i2c_master.h>
#include <esp_log.h>
#include "config.h"
#include "face.h"
#include "gesture_model.h"

namespace pip {
// Only the pet task touches I2C. Neither a slow OLED nor a missing sensor
// holds a lock required by the audio, Wi-Fi or button tasks.
class Peripherals {
public:
    void Init() {
        i2c_master_bus_config_t bus{};
        bus.i2c_port = 0;
        bus.clk_source = I2C_CLK_SRC_DEFAULT;
        bus.sda_io_num = Pin(8);
        bus.scl_io_num = Pin(9);
        bus.glitch_ignore_cnt = 7;
        bus.flags.enable_internal_pullup = 1;
        if (i2c_new_master_bus(&bus, &bus_) != ESP_OK) {
            ESP_LOGW("PiP", "I2C unavailable; continuing with audio and buttons");
            return;
        }
        Probe();
    }
    void Probe() {
        if (!bus_)
            return;
        if (!oled_) {
            const int opt = Active().address;
            oled_ = Attach(opt == 2 ? 0x3d : 0x3c, opt == 1 ? 0x3c : 0x3d);
            const bool flip = Active().flip;
            if (oled_) {
                // SSD1306 128 x 64, internal charge pump, horizontal addressing.
                const uint8_t init[] = {0,
                                        0xae,
                                        0xd5,
                                        0x80,
                                        0xa8,
                                        63,
                                        0xd3,
                                        0,
                                        0x40,
                                        0x8d,
                                        0x14,
                                        0x20,
                                        0,
                                        uint8_t(flip ? 0xa0 : 0xa1),
                                        uint8_t(flip ? 0xc0 : 0xc8),
                                        0xda,
                                        0x12,
                                        0x81,
                                        0x7f,
                                        0xd9,
                                        0xf1,
                                        0xdb,
                                        0x40,
                                        0xa4,
                                        0xa6,
                                        0x2e,
                                        0xaf};
                power_ = -1;
                if (!Write(oled_, init, sizeof(init)))
                    Drop(oled_);
            }
            if (!oled_)
                ESP_LOGW("PiP", "No SSD1306 at 0x3C or 0x3D");
        }
        if (!imu_) {
            imu_ = Attach(0x68, 0x69);
            if (!imu_)
                return;
            uint8_t id = 0;
            // Check WHO_AM_I before writing. Wake up, 21 Hz low pass, +/-4 g.
            if (!Read(0x75, &id, 1) || (id & 0xfe) != 0x68 || !Set(0x6b, 0x01) || !Set(0x1a, 4) ||
                !Set(0x1c, 8)) {
                Drop(imu_);
                return;
            }
            motion_ = Motion{};
            ESP_LOGI("PiP", "MPU6050 ready");
        }
    }
    bool Shaken(int64_t ms) {
        uint8_t raw[6];
        if (!imu_)
            return false;
        if (!Read(0x3b, raw, sizeof(raw))) {
            Drop(imu_);
            return false;
        }
        auto axis = [&](int k) { return static_cast<int16_t>((raw[k] << 8) | raw[k + 1]); };
        // Smooth small changes while allowing a deliberate tilt to guide the gaze.
        tilt_ = (2 * tilt_ + std::clamp(int(axis(0)) / 640, -9, 9) * 8) / 3;
        sample_ = {axis(0), axis(2), axis(4)};
        return motion_.Sample(ms, sample_.x, sample_.y, sample_.z, Active().shake);
    }
    Acceleration Sample() const { return imu_ ? sample_ : Acceleration{}; }
    int Tilt() const { return imu_ ? tilt_ / 8 : 0; }
    int Oled() const { return oled_ ? address_ : 0; }
    bool Imu() const { return imu_ != nullptr; }
    int MotionDelta() const { return imu_ ? motion_.Change() : 0; }
    void Present(const Frame& f, bool dim, bool blank) {
        if (!oled_)
            return;
        int power = blank ? 0 : dim ? 1 : 2;
        bool changed = power_ != power;
        if (changed) {
            const uint8_t mode[] = {0, static_cast<uint8_t>(blank ? 0xae : 0xaf), 0x81,
                                    static_cast<uint8_t>(dim ? 0x08 : Active().contrast)};
            if (!Write(oled_, mode, sizeof(mode))) {
                Drop(oled_);
                return;
            }
            power_ = power;
        }
        if (blank || (!changed && std::memcmp(last_.bytes, f.bytes, sizeof(f.bytes)) == 0))
            return;
        const uint8_t window[] = {0, 0x21, 0, 127, 0x22, 0, 7};
        if (!Write(oled_, window, sizeof(window)) || !Write(oled_, f.bytes, sizeof(f.bytes))) {
            Drop(oled_);
            return;
        }
        last_ = f;
    }

private:
    i2c_master_bus_handle_t bus_ = nullptr;
    i2c_master_dev_handle_t oled_ = nullptr, imu_ = nullptr;
    Frame last_;
    int tilt_ = 0;
    Motion motion_;
    Acceleration sample_{};
    int power_ = -1, address_ = 0;
    i2c_master_dev_handle_t Attach(uint8_t a, uint8_t b) {
        for (uint8_t addr : {a, b}) {
            if (i2c_master_probe(bus_, addr, 25) != ESP_OK)
                continue;
            i2c_device_config_t cfg{};
            cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
            cfg.device_address = addr;
            cfg.scl_speed_hz = 400000;
            i2c_master_dev_handle_t dev = nullptr;
            if (i2c_master_bus_add_device(bus_, &cfg, &dev) == ESP_OK) {
                ESP_LOGI("PiP", "Found I2C device at 0x%02x", addr);
                if (addr == 0x3c || addr == 0x3d)
                    address_ = addr;
                return dev;
            }
        }
        return nullptr;
    }
    static void Drop(i2c_master_dev_handle_t& dev) {
        i2c_master_bus_rm_device(dev);
        dev = nullptr;
    }
    static bool Write(i2c_master_dev_handle_t dev, const uint8_t* data, size_t size) {
        return i2c_master_transmit(dev, data, size, 65) == ESP_OK;
    }
    bool Set(uint8_t reg, uint8_t value) {
        uint8_t data[] = {reg, value};
        return Write(imu_, data, 2);
    }
    bool Read(uint8_t reg, uint8_t* data, size_t count) {
        return i2c_master_transmit_receive(imu_, &reg, 1, data, count, 20) == ESP_OK;
    }
};
}  // namespace pip
