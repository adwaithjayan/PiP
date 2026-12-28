#pragma once
#include <driver/sdspi_host.h>
#include <driver/spi_master.h>
#include <esp_random.h>
#include <esp_vfs_fat.h>
#include <cJSON.h>
#include <sdmmc_cmd.h>
#include <sys/stat.h>
#include <atomic>
#include <cerrno>
#include <cmath>
#include <ctime>
#include <memory>
#include <mutex>
#include "alarms.h"
#include "application.h"
#include "config.h"
#include "playback.h"

namespace pip {
class Card {
public:
    enum class State {
        Stopped,
        Playing,
        Error,
        BadFile,
        Checking,
        Ready,
        Prepared,
        FolderError,
        Empty,
        Effect
    };
    enum class Action { Play, Check, Prepare, Effect, Ring };
    std::atomic<int> total{-1}, freeSpace{-1}, requested{0};
    std::atomic<bool> paused{false};
    std::atomic<State> state{State::Stopped};
    bool Playing() const { return state.load() == State::Playing; }
    bool Busy() const {
        auto s = state.load();
        return s == State::Playing || s == State::Checking || s == State::Effect;
    }
    void Init() {
        SoundSettings cfg;
        if (LoadRecord("sound1", cfg) && cfg.Valid())
            prefs_ = cfg;
    }
    bool Save(const SoundSettings& cfg) {
        if (!cfg.Valid() || !SaveRecord("sound1", cfg))
            return false;
        std::lock_guard<std::mutex> guard(lock_);
        prefs_ = cfg;
        return true;
    }
    bool Lookup(int i, int revision, Library::Name& out) {
        std::lock_guard guard(lock_);
        if (!library_ || revision_ != revision || i < 0 || i >= library_->count)
            return false;
        out = library_->tracks[i];
        return true;
    }
    void Ring(int slot, const Alarm& alarm) {
        if (Busy())
            return;
        alarm_ = alarm;
        slot_ = slot;
        Toggle(Action::Ring);
    }
    void Silence() {
        if (state == State::Effect && request_ == Action::Ring)
            jump_ = -2;
    }
    bool Select(int i, int revision) {
        std::lock_guard<std::mutex> guard(lock_);
        if (!library_ || revision_ != revision || i < 0 || i >= library_->count)
            return false;
        if (Playing())
            Jump(SelectBase + i);
        else
            requested = i;
        return true;
    }
    void Jump(int delta) {
        if (Playing()) {
            jump_ = delta;
            paused = false;
        }
    }
    void Pause() {
        if (Playing())
            paused = !paused;
    }
    void Title(char* dest, size_t size) {
        std::lock_guard<std::mutex> guard(lock_);
        auto name = Name(at_);
        auto file = strrchr(name, '/');
        Library::Printable(file ? file + 1 : name, dest, size);
    }
    void Report(cJSON* root, int start) {
        auto player = cJSON_AddObjectToObject(root, "player");
        std::lock_guard<std::mutex> guard(lock_);
        int n = library_ ? library_->count : 0;
        int current = Playing() ? at_.load() : -1;
        char name[Library::MaxName + 1];
        Library::Printable(Name(current), name, sizeof(name));
        cJSON_AddNumberToObject(player, "order", prefs_.order);
        cJSON_AddNumberToObject(player, "style", prefs_.style);
        cJSON_AddNumberToObject(player, "gain", prefs_.gain);
        cJSON_AddNumberToObject(player, "custom", prefs_.custom);
        cJSON_AddNumberToObject(player, "index", current);
        cJSON_AddBoolToObject(player, "paused", Playing() && paused);
        cJSON_AddStringToObject(player, "title", name);
        cJSON_AddNumberToObject(player, "count", n);
        cJSON_AddBoolToObject(player, "truncated", library_ && library_->truncated);
        cJSON_AddNumberToObject(player, "revision", revision_);
        cJSON_AddBoolToObject(player, "effects", Active().effects);
        if (start >= 0) {
            cJSON_AddNumberToObject(player, "start", start);
            auto titles = cJSON_AddArrayToObject(player, "tracks");
            for (int i = start; i < n && i < start + Library::Page; i++) {
                Library::Printable(Name(i), name, sizeof(name));
                cJSON_AddItemToArray(titles, cJSON_CreateString(name));
            }
        }
    }
    void Toggle(Action action = Action::Play, Cue cue = Cue::Smile) {
        // Only called by the board event loop. One task owns SPI and offline output.
        if (Busy()) {
            if (action == Action::Play && Playing())
                Jump(-2);
            return;
        }
        previous_ = state;
        request_ = action;
        cue_ = cue;
        jump_ = 0;
        paused = false;
        at_ = -1;
        if (action == Action::Check || action == Action::Prepare)
            total = freeSpace = -1;
        state = action == Action::Play                                 ? State::Playing
                : (action == Action::Effect || action == Action::Ring) ? State::Effect
                                                                       : State::Checking;
        if (xTaskCreate(
                [](void* ptr) {
                    auto card = static_cast<Card*>(ptr);
                    State done = card->Work();
                    card->at_ = -1;
                    card->paused = false;
                    card->state = done;
                    vTaskDelete(nullptr);
                },
                "pip-audio", 12288, this, 3, nullptr) != pdPASS)
            state = (action == Action::Effect || action == Action::Ring) ? previous_ : State::Error;
    }

private:
    static constexpr int SelectBase = 100;
    std::mutex lock_;
    SoundSettings prefs_{};
    std::unique_ptr<Library> library_;
    int revision_ = 0;
    std::atomic<int> at_{-1}, jump_{0};
    Action request_ = Action::Play;
    Cue cue_ = Cue::Smile;
    Alarm alarm_{};
    int slot_ = 0;
    State previous_ = State::Stopped;
    const char* Name(int i) const {
        return library_ && i >= 0 && i < library_->count ? library_->tracks[i].data() : "";
    }
    SoundSettings Settings() {
        std::lock_guard<std::mutex> guard(lock_);
        return prefs_;
    }
    void Index(bool mounted) {
        std::unique_ptr<Library> fresh(mounted ? new (std::nothrow) Library : nullptr);
        if (fresh)
            fresh->Scan();
        std::lock_guard<std::mutex> guard(lock_);
        library_.swap(fresh);
        ++revision_;
    }
    bool Track(int i) {
        char path[160];
        if (!library_->Path(i, path, sizeof(path)))
            return false;
        FILE* f = fopen(path, "rb");
        if (!f)
            return false;
        Playback player(paused, jump_);
        bool ok = Library::Mp3(path) ? player.Mp3(f) : player.Wav(f);
        fclose(f);
        return ok;
    }
    State Music() {
        if (!library_ || !library_->count)
            Index(true);
        int i = requested.exchange(0);
        if (!library_)
            return State::Error;
        int count = library_->count;
        if (!count)
            return State::Empty;
        int failed = 0;
        while (i >= 0 && i < count) {
            at_ = i;
            bool ok = jump_ == 0 && Track(i);
            int cmd = jump_.exchange(0);
            if (cmd == -2)
                return State::Stopped;
            if (!ok && !cmd) {
                if (++failed >= count)
                    return State::BadFile;
                i = (i + 1) % count;
                if (!i && Settings().order == int(Order::All))
                    return State::BadFile;
                continue;
            }
            failed = 0;
            i = cmd >= SelectBase ? cmd - SelectBase
                                  : Advance(i, count, Order(Settings().order), cmd, esp_random());
        }
        return State::Stopped;
    }
    State Custom() {
        char path[64];
        std::snprintf(path, sizeof(path), "/music/PIP/SOUNDS/%s.WAV", CueNames[int(cue_)]);
        FILE* f = fopen(path, "rb");
        if (!f)
            return State::BadFile;
        Playback player(paused, jump_);
        bool ok = player.Wav(f, Settings().gain, true);
        fclose(f);
        return ok ? State::Effect : State::BadFile;
    }
    State AlarmFile() {
        char path[160];
        for (bool wav : {false, true}) {
            if (!alarm_.Path(slot_, path, sizeof(path), wav))
                break;
            auto f = fopen(path, "rb");
            if (f) {
                Playback player(paused, jump_);
                bool ok = Library::Mp3(path) ? player.Mp3(f) : player.Wav(f);
                fclose(f);
                if (ok)
                    return State::Effect;
            }
            if (alarm_.source != 1 || jump_)
                break;
        }
        return State::BadFile;
    }
    State Work() {
        if (request_ == Action::Ring) {
            if (!alarm_.source || !Config()[Options::Sd] || Stream() != State::Effect) {
                SoundSettings chime;
                chime.gain = 80;
                if (!jump_)
                    Playback(paused, jump_).Effect(Cue::Timer, chime);
            }
            return previous_;
        }
        if (request_ == Action::Effect) {
            auto cfg = Settings();
            if (cfg.gain && (!cfg.custom || !Config()[Options::Sd] || Stream() != State::Effect))
                Playback(paused, jump_).Effect(cue_, cfg);
            return previous_;
        }
        State result = Stream();
        if (result == State::Error) {
            total = freeSpace = -1;
            requested = 0;
            Index(false);
        }
        return result;
    }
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
        cfg.max_files = 4;
        sdmmc_card_t* sd = nullptr;
        State out = State::Error;
        if (esp_vfs_fat_sdspi_mount("/music", &host, &slot, &cfg, &sd) == ESP_OK) {
            if (request_ == Action::Effect)
                out = Custom();
            else if (request_ == Action::Ring)
                out = AlarmFile();
            else if (request_ == Action::Play)
                out = Music();
            else {
                out = request_ == Action::Prepare
                          ? (Prepare() ? State::Prepared : State::FolderError)
                          : State::Ready;
                Index(true);
                if (!library_)
                    out = State::Error;
                uint64_t bytes = 0, available = 0;
                if (esp_vfs_fat_info("/music", &bytes, &available) == ESP_OK) {
                    total = bytes >> 20;
                    freeSpace = available >> 20;
                }
            }
            esp_vfs_fat_sdcard_unmount("/music", sd);
        }
        spi_bus_free(id);
        return out;
    }
};

class Forecast {
    std::atomic<int> degrees_{0}, code_{-1};
    std::atomic<bool> running_{false}, day_{true};
    int64_t next_ = 0;
    void Fetch() {
        auto http = Board::GetInstance().GetNetwork()->CreateHttp();
        if (!http)
            return;
        char url[188];
        snprintf(url, sizeof(url),
                 "https://api.open-meteo.com/v1/"
                 "forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,weather_code,is_day",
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
                auto day = cJSON_GetObjectItemCaseSensitive(current, "is_day");
                day_ = !cJSON_IsNumber(day) || day->valueint != 0;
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
    bool Day() const { return day_; }
    int Code() const {
        int code = code_;
        return code < 0 && running_ ? -2 : code;
    }
};
}  // namespace pip
