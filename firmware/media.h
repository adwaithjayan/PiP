#pragma once
#include <driver/sdspi_host.h>
#include <driver/spi_master.h>
#include <esp_vfs_fat.h>
#include <cJSON.h>
#include <sdmmc_cmd.h>
#include <sys/stat.h>
#include <atomic>
#include <cerrno>
#include <cmath>
#include <ctime>
#include "application.h"
#include "config.h"
#include "wave.h"

namespace pip {
class Card {
public:
    enum class State { Stopped, Playing, Error, BadFile, Checking, Ready, Prepared, FolderError };
    enum class Action { Play, Check, Prepare };
    std::atomic<int> total{-1}, freeSpace{-1};
    bool Busy() const { return Playing() || state.load() == State::Checking; }
    std::atomic<State> state{State::Stopped};
    std::atomic<bool> stop{false};
    bool Playing() const { return state.load() == State::Playing; }
    void Toggle(Action action = Action::Play) {
        if (Busy()) {
            if (Playing() && action == Action::Play)
                stop = true;
            return;
        }
        stop = false;
        total = freeSpace = -1;
        request_ = action;
        state = action == Action::Play ? State::Playing : State::Checking;
        if (xTaskCreate(
                [](void* ptr) {
                    auto* card = static_cast<Card*>(ptr);
                    card->state = card->Stream();
                    vTaskDelete(nullptr);
                },
                "pip-sd", 6144, this, 3, nullptr) != pdPASS)
            state = State::Error;
    }

private:
    Action request_ = Action::Play;
    // Create short FAT names on explicit request only. Never format, truncate or overwrite.
    static bool Prepare() {
        for (auto path :
             {"/music/PIP", "/music/PIP/MUSIC", "/music/PIP/SOUNDS", "/music/PIP/ALARMS",
              "/music/PIP/THEMES", "/music/PIP/ANIM", "/music/PIP/CONFIG"}) {
            struct stat info{};
            if (stat(path, &info) == 0) {
                if (!S_ISDIR(info.st_mode))
                    return false;
            } else if (errno != ENOENT || mkdir(path, 0755) != 0)
                return false;
        }
        return true;
    }
    State Stream() {
        sdmmc_host_t host = SDSPI_HOST_DEFAULT();
        host.max_freq_khz = 10000;
        spi_bus_config_t bus{};
        bus.sclk_io_num = Pin(14);
        bus.mosi_io_num = Pin(15);
        bus.miso_io_num = Pin(16);
        bus.quadwp_io_num = -1;
        bus.quadhd_io_num = -1;
        auto id = static_cast<spi_host_device_t>(host.slot);
        if (spi_bus_initialize(id, &bus, SPI_DMA_CH_AUTO) != ESP_OK)
            return State::Error;
        sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
        slot.gpio_cs = Pin(17);
        slot.host_id = id;
        esp_vfs_fat_sdmmc_mount_config_t cfg{};
        cfg.format_if_mount_failed = false;
        cfg.max_files = 1;
        sdmmc_card_t* sd = nullptr;
        State out = State::Error;
        if (esp_vfs_fat_sdspi_mount("/music", &host, &slot, &cfg, &sd) == ESP_OK) {
            uint64_t bytes = 0, available = 0;
            if (esp_vfs_fat_info("/music", &bytes, &available) == ESP_OK) {
                total = bytes >> 20;
                freeSpace = available >> 20;
            }
            if (request_ == Action::Prepare)
                out = Prepare() ? State::Prepared : State::FolderError;
            else if (request_ == Action::Check)
                out = State::Ready;
            else {
                FILE* f = fopen("/music/PIP/MUSIC/START.WAV", "rb");
                if (!f)
                    f = fopen("/music/LUMI.WAV", "rb");  // Original Beta 1 card
                out = State::BadFile;
                Wave wav;
                if (f && wav.Open(f)) {
                    out = State::Stopped;
                    auto codec = Board::GetInstance().GetAudioCodec();
                    auto& service = Application::GetInstance().GetAudioService();
                    std::vector<int16_t> samples(960);
                    while (wav.remaining && !stop) {
                        size_t size = std::min<uint32_t>(wav.remaining, 960 * wav.channels);
                        samples.resize(size / 2);
                        if (fread(samples.data(), 1, size, f) != size) {
                            out = State::BadFile;
                            break;
                        }
                        wav.remaining -= size;
                        if (wav.channels == 2) {
                            for (size_t i = 0; i < size / 4; i++)
                                samples[i] = (int(samples[i * 2]) + samples[i * 2 + 1]) / 2;
                            samples.resize(size / 4);
                        }
                        service.KeepOutputAlive();
                        codec->OutputData(samples);
                    }
                }
                if (f)
                    fclose(f);
            }
            esp_vfs_fat_sdcard_unmount("/music", sd);
        }
        spi_bus_free(id);
        return out;
    }
};

class Forecast {
    std::atomic<int> degrees_{0}, code_{-1};
    std::atomic<bool> running_{false};
    int64_t next_ = 0;
    void Fetch() {
        auto http = Board::GetInstance().GetNetwork()->CreateHttp();
        if (!http)
            return;
        char url[188];
        snprintf(url, sizeof(url),
                 "https://api.open-meteo.com/v1/"
                 "forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,weather_code",
                 Config()[Options::Lat] / 100., Config()[Options::Lon] / 100.);
        http->SetTimeout(9000);
        if (!http->Open("GET", url))
            return;
        auto status = http->GetStatusCode();
        if (status && *status == 200) {
            char reply[2048];
            size_t used = 0;
            while (used < sizeof(reply) - 1) {
                auto n = http->Read(reply + used, sizeof(reply) - 1 - used);
                if (!n || *n <= 0)
                    break;
                used += *n;
            }
            reply[used] = 0;
            auto json = cJSON_Parse(reply);
            auto current = cJSON_GetObjectItemCaseSensitive(json, "current");
            auto t = cJSON_GetObjectItemCaseSensitive(current, "temperature_2m");
            auto c = cJSON_GetObjectItemCaseSensitive(current, "weather_code");
            if (cJSON_IsNumber(t) && cJSON_IsNumber(c) && t->valuedouble >= -100 &&
                t->valuedouble <= 80 && c->valueint >= 0 && c->valueint < 100) {
                degrees_ = int(std::round(t->valuedouble));
                code_ = c->valueint;
            }
            cJSON_Delete(json);
        }
        http->Close();
    }

public:
    void Refresh(int64_t now) {
        if (!Config()[Options::Weather] || now < next_ || running_)
            return;
        code_ = -1;
        next_ = now + 1800000;
        running_ = true;
        if (xTaskCreate(
                [](void* p) {
                    auto self = static_cast<Forecast*>(p);
                    self->Fetch();
                    self->running_ = false;
                    vTaskDelete(nullptr);
                },
                "pip-weather", 10240, this, 2, nullptr) != pdPASS)
            running_ = false;
    }
    int Temperature() const { return degrees_.load(); }
    const char* Condition() const {
        int code = code_.load();
        if (code < 0)
            return running_ ? "FETCHING" : "UNAVAILABLE";
        if (code == 0)
            return "CLEAR";
        if (code <= 3)
            return "CLOUDY";
        if (code <= 48)
            return "FOG";
        if (code >= 95)
            return "STORM";
        if ((code >= 71 && code <= 77) || code >= 85)
            return "SNOW";
        return "RAIN";
    }
    bool Valid() const { return code_.load() >= 0; }
};
}  // namespace pip
