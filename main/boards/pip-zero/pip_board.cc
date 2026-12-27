#include <esp_random.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <wifi_manager.h>
#include <atomic>
#include <cstdio>
#include <mutex>
#include "application.h"
#include "assets/lang_config.h"
#include "button.h"
#include "codecs/no_audio_codec.h"
#include "display/display.h"
#include "peripherals.h"
#include "pixels.h"
#include "settings.h"
#include "wifi_board.h"

// Existing peak accumulator in this fork's AudioCodec::OutputData.
extern std::atomic<int> g_kendev_audio_peak;

namespace pip {
static int64_t Millis() { return esp_timer_get_time() / 1000; }

// Only a small snapshot crosses tasks. No screen writes from audio callbacks.
struct Message {
    Mood mood = Mood::Calm;
    char code[11]{};
    char hint[22]{};
    int64_t hint_until = 0;
    bool error = false;
    int64_t thinking_until = 0;
};

class PetDisplay final : public Display {
public:
    PetDisplay() {
        width_ = 128;
        height_ = 64;
    }
    bool IsMonochrome() const override { return true; }
    bool SetEmotion(const char* name) override {
        if (!name)
            return false;
        std::lock_guard guard(lock_);
        state_.mood = Emotion(name);
        return true;
    }
    void SetActivationCode(const std::string& code) override {
        std::lock_guard guard(lock_);
        if (!code.empty() && code.size() < sizeof(state_.code) &&
            code.find_first_not_of("0123456789") == std::string::npos) {
            std::snprintf(state_.code, sizeof(state_.code), "%s", code.c_str());
        }
    }
    void SetStatus(const char* status) override {
        std::lock_guard guard(lock_);
        state_.thinking_until = 0;
        state_.error = status && std::strcmp(status, Lang::Strings::ERROR) == 0;
        if (!status || std::strcmp(status, Lang::Strings::ACTIVATION) != 0)
            state_.code[0] = 0;
    }
    // The face occupies all 64 pixels; never log conversation text as a fallback.
    void SetChatMessage(const char* role, const char* content) override {
        if (role && content && *content && std::strcmp(role, "user") == 0) {
            std::lock_guard guard(lock_);
            state_.thinking_until = Millis() + 6000;
        }
    }
    void ShowNotification(const char* text, int duration_ms = 3000) override {
        if (!text || duration_ms > 5000)
            return;
        std::lock_guard guard(lock_);
        std::snprintf(state_.hint, sizeof(state_.hint), "%.21s", text);
        state_.hint_until = Millis() + duration_ms;
    }
    Message Snapshot() {
        std::lock_guard guard(lock_);
        return state_;
    }

private:
    std::recursive_mutex lock_;
    Message state_;
    bool Lock(int) override {
        lock_.lock();
        return true;
    }
    void Unlock() override { lock_.unlock(); }
};

class PipCodec final : public NoAudioCodecSimplex {
public:
    PipCodec()
        : NoAudioCodecSimplex(16000, 24000, AMP_BCLK, AMP_LRC, AMP_DATA, MIC_SCK, MIC_WS,
                              MIC_DATA) {
        output_volume_ = 30;  // A gentler first boot. Existing stored levels are respected.
    }
};

class PipBoard final : public WifiBoard {
public:
    PipBoard()
        : talk_(TALK_PIN, false, 2200),
          up_(VOL_UP),
          down_(VOL_DOWN, false, 1500, 300),
          pad_(PET_PAD, true, 1050, 350),
          brain_(esp_random()) {
        local_only_ = gpio_get_level(TALK_PIN) == 0;
        talk_.OnClick([this] { Post(Talk); });
        talk_.OnLongPress([this] { Post(Setup); });
        up_.OnClick([this] { Post(Up); });
        up_.OnLongPress([this] { Post(MicTest); });
        down_.OnClick([this] { Post(Down); });
        down_.OnLongPress([this] { Post(LightCycle); });
        down_.OnMultipleClick([this] { Post(MirrorToggle); }, 3);
        pad_.OnClick([this] { Post(Tap); });
        pad_.OnDoubleClick([this] { Post(Talk); });
        pad_.OnMultipleClick([this] { Post(Timer); }, 3);
        pad_.OnLongPress([this] { Post(Hold); });
    }
    AudioCodec* GetAudioCodec() override {
        static PipCodec codec;
        return &codec;
    }
    Display* GetDisplay() override { return &display_; }
    void SetNetworkEventCallback(NetworkEventCallback cb) override {
        WifiBoard::SetNetworkEventCallback([this, cb = std::move(cb)](NetworkEvent event,
                                                                      const std::string& data) {
            if (event == NetworkEvent::Connected)
                online_.store(true);
            if (event == NetworkEvent::Disconnected || event == NetworkEvent::WifiConfigModeEnter)
                online_.store(false);
            if (cb)
                cb(event, data);
        });
    }
    // Called after XiaoZhi sets up the buttons, audio service, event loop and display.
    void StartNetwork() override {
        if (xTaskCreate([](void* p) { static_cast<PipBoard*>(p)->Run(); }, "pip", 6144, this, 2,
                        nullptr) != pdPASS) {
            ESP_LOGE("Pip", "Cannot start the pet task");
        }
        if (local_only_) {
            ESP_LOGI("Pip", "Local pet boot; Wi-Fi and cloud activation skipped");
            return;
        }
        WifiBoard::StartNetwork();
    }

private:
    PetDisplay display_;
    Button talk_, up_, down_, pad_;
    Behavior brain_;
    Countdown timer_;
    MicCheck mic_;
    Frame frame_;
    Peripherals bus_;
    LightState lights_;
    Pixel onboard_, case_led_;
    bool mirror_ = false;
    bool local_only_ = false;
    std::atomic<bool> online_{false};
    std::atomic<unsigned> pending_{0};
    int64_t setup_until_ = 0, boot_ = 0;
    DeviceState previous_ = kDeviceStateUnknown;
    char ap_name_[22] = "Pip-....";
    char pass_[13]{};

    void Post(unsigned bits) { pending_.fetch_or(bits); }
    static Phase GetPhase(DeviceState s) {
        switch (s) {
            case kDeviceStateConnecting:
                return Phase::Connecting;
            case kDeviceStateListening:
                return Phase::Listening;
            case kDeviceStateSpeaking:
            case kDeviceStateNotifying:
                return Phase::Speaking;
            default:
                return Phase::Pet;
        }
    }
    void Volume(int delta) {
        Application::GetInstance().Schedule([this, delta] {
            auto codec = GetAudioCodec();
            int v = std::clamp(codec->output_volume() + delta, 0, 100);
            codec->SetOutputVolume(v);
            char msg[22];
            std::snprintf(msg, sizeof(msg), "Volume %d", v);
            display_.ShowNotification(msg, 1500);
        });
    }
    void LightInput(unsigned event) {
        if (event & LightCycle) {
            lights_.mode = NextMode(lights_.mode);
            Settings("pip", true).SetInt("lights", static_cast<int>(lights_.mode));
            const char* label = lights_.mode == LightMode::Mood     ? "LED MOOD"
                                : lights_.mode == LightMode::Status ? "LED STATUS"
                                                                    : "LED OFF";
            display_.ShowNotification(label, 2000);
        }
        if (local_only_ && (event & MirrorToggle)) {
            if (mirror_)
                case_led_.Stop();
            else if (!case_led_.Start(CASE_RGB)) {
                display_.ShowNotification("CASE LED ERROR", 2000);
                return;
            }
            mirror_ = !mirror_;
            Settings("pip", true).SetBool("case_led", mirror_);
            display_.ShowNotification(mirror_ ? "CASE LED ON" : "CASE LED OFF", 2000);
        }
    }
    void Input(unsigned& event, DeviceState s, bool online, int64_t now) {
        auto& app = Application::GetInstance();
        LightInput(event);
        if (event & Up)
            Volume(10);
        if (event & Down)
            Volume(-10);
        auto mic_event = mic_.Update(now, local_only_, event & MicTest);
        if (mic_event != MicCheck::Change::None) {
            app.Schedule([mic_event] {
                Application::GetInstance().GetAudioService().EnableAudioTesting(
                    mic_event == MicCheck::Change::Record);
            });
        }
        if ((event & Setup) && !local_only_) {
            if (s == kDeviceStateIdle || s == kDeviceStateStarting) {
                app.Schedule([this] { EnterWifiConfigMode(); });
            }
        }
        if (s == kDeviceStateWifiConfiguring) {
            if (s != previous_ || (event & (Talk | Setup)))
                setup_until_ = now + 30000;
            if (event & (Tap | Hold | Shake | Timer))
                setup_until_ = 0;
            if (now < setup_until_ && !pass_[0]) {
                auto name = WifiManager::GetInstance().GetApSsid();
                wifi_config_t ap{};
                if (!name.empty() && esp_wifi_get_config(WIFI_IF_AP, &ap) == ESP_OK) {
                    std::snprintf(ap_name_, sizeof(ap_name_), "%s", name.c_str());
                    std::memcpy(pass_, ap.ap.password, sizeof(pass_) - 1);
                }
            }
        } else if (pass_[0]) {
            std::memset(pass_, 0, sizeof(pass_));
        }
        if (event & Talk) {
            if (online && (s == kDeviceStateIdle || s == kDeviceStateListening ||
                           s == kDeviceStateSpeaking)) {
                app.ToggleChatState();
            } else if (!online && s != kDeviceStateWifiConfiguring) {
                event |= Cuddle;
                display_.ShowNotification(local_only_ ? "PET ONLY" : "NO WI-FI", 1200);
            }
        }
        switch (timer_.Update(now, event & Timer)) {
            case Countdown::Change::Started:
                lights_.alarm_until = 0;
                display_.ShowNotification("5 MIN TIMER", 1200);
                break;
            case Countdown::Change::Cancelled:
                display_.ShowNotification("TIMER OFF", 1200);
                break;
            case Countdown::Change::Done:
                lights_.alarm_until = now + 5000;
                event |= Cuddle;
                display_.ShowNotification("TIME IS UP!", 5000);
                break;
            default:
                break;
        }
        // Keep gesture sounds out of any active voice stream.
        if (mic_.Current(now) == Phase::Pet && (event & (Tap | Shake | Cuddle)) &&
            (s == kDeviceStateIdle || local_only_ || s == kDeviceStateWifiConfiguring)) {
            app.Schedule([this, event] {
                auto& a = Application::GetInstance();
                if (local_only_ || a.GetDeviceState() == kDeviceStateIdle ||
                    a.GetDeviceState() == kDeviceStateWifiConfiguring)
                    a.PlaySound((event & Shake) ? Lang::Sounds::OGG_VIBRATION
                                                : Lang::Sounds::OGG_POPUP);
            });
        }
    }

    void Paint(const Pose& pose, const Message& msg, DeviceState s, int64_t now) {
        frame_.Reset();
        if (s == kDeviceStateWifiConfiguring && now < setup_until_) {
            frame_.Text(ap_name_, 1, 2);
            frame_.Text("WI-FI PASSWORD", 20);
            frame_.Text(pass_, 31);
            frame_.Text("192.168.4.1", 43);
            frame_.Text("TAP FOR PET", 55);
        } else if (s == kDeviceStateActivating && msg.code[0]) {
            frame_.Text("PAIR AT XIAOZHI.ME", 5);
            frame_.Text(msg.code, 23, 2);
            frame_.Text("ADD DEVICE", 49);
        } else if (s == kDeviceStateUpgrading) {
            frame_.Text("UPDATING", 12, 2);
            frame_.Text("KEEP POWER ON", 40);
        } else {
            frame_.Face(pose, now);
            const char* label = nullptr;
            char remaining[16]{};
            int seconds = timer_.Seconds(now);
            if (mic_.Current(now) == Phase::Listening)
                label = "MIC TEST - SPEAK";
            else if (mic_.Current(now) == Phase::Speaking)
                label = "PLAYBACK";
            else if (now - boot_ < 2000)
                label = local_only_ ? "PET ONLY" : "PIP";
            else if (s == kDeviceStateStarting && !local_only_ && now - boot_ < 8000)
                label = "JOINING WI-FI";
            else if (s == kDeviceStateActivating && !msg.error && now - boot_ < 18000)
                label = "LINKING";
            else if (now < msg.hint_until && pose.phase == Phase::Pet)
                label = msg.hint;
            else if (seconds && pose.phase == Phase::Pet) {
                std::snprintf(remaining, sizeof(remaining), "%d:%02d", seconds / 60, seconds % 60);
                label = remaining;
            } else if (msg.error && !pose.dim)
                label = "LINK LOST";
            if (label && !pose.dim) {
                frame_.Rect(0, 54, 128, 10, false);
                frame_.Text(label, 56);
            }
            bus_.Present(frame_, pose.dim, pose.blank);
            return;
        }
        bus_.Present(frame_, false, false);
    }
    void Run() {
        lights_.local = local_only_;
        lights_.mode = ReadMode(Settings("pip").GetInt("lights"));
        onboard_.Start(STATUS_RGB);
        mirror_ = Settings("pip").GetBool("case_led") && case_led_.Start(CASE_RGB);
        bus_.Init();
        boot_ = Millis();
        int64_t retry = boot_ + 12000;
        while (true) {
            TickType_t start = xTaskGetTickCount();
            int64_t now = Millis();
            if (now >= retry) {
                bus_.Probe();
                retry = now + 12000;
            }
            auto event = pending_.exchange(0);
            if (bus_.Shaken(now))
                event |= Shake;
            auto state = Application::GetInstance().GetDeviceState();
            bool online = online_.load();
            Input(event, state, online, now);
            auto msg = display_.Snapshot();
            auto phase = online ? GetPhase(state) : mic_.Current(now);
            if (phase == Phase::Listening && now < msg.thinking_until)
                phase = Phase::Connecting;
            auto pose = brain_.Step(now, event, phase, !online || msg.error, msg.mood,
                                    g_kendev_audio_peak.exchange(0));
            lights_.state = state;
            lights_.error = msg.error;
            lights_.pairing = (state == kDeviceStateWifiConfiguring && now < setup_until_) ||
                              (state == kDeviceStateActivating && msg.code[0]);
            lights_.timer = timer_.Seconds(now) > 0;
            auto color = LightColor(now, pose, lights_);
            onboard_.Show(color);
            if (mirror_)
                case_led_.Show(color);
            Paint(pose, msg, state, now);
            previous_ = state;
            vTaskDelayUntil(&start, pdMS_TO_TICKS(50));
        }
    }
};
}  // namespace pip

DECLARE_BOARD(pip::PipBoard);
