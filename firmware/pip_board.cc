#include <esp_random.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <ssid_manager.h>
#include <wifi_manager.h>
#include <atomic>
#include <cstdio>
#include <mutex>
#include "application.h"
#include "assets/lang_config.h"
#include "button.h"
#include "codecs/no_audio_codec.h"
#include "display/display.h"
#include "mcp_server.h"
#include "media.h"
#include "peripherals.h"
#include "pixels.h"
#include "scenes.h"
#include "settings.h"
#include "usb.h"
#include "wifi_board.h"

// Existing peak accumulator in this fork's AudioCodec::OutputData.
extern std::atomic<int> g_kendev_audio_peak;

namespace pip {
extern "C" bool pip_manual_talk() { return MicMode().manual != 0; }
extern "C" bool pip_noise_filter() { return MicMode().filter != 0; }
static Usb* portal = nullptr;
extern "C" bool pip_mobile(const char* body, char* reply, size_t size) {
    return portal && portal->Mobile(body, reply, size);
}
static constexpr char Version[] = "PIP V1.5.0-BETA.4";
static int64_t Millis() { return esp_timer_get_time() / 1000; }

// Only a small snapshot crosses tasks. No screen writes from audio callbacks.
struct Message {
    Mood mood = Mood::Calm;
    char code[11]{};
    char hint[22]{};
    char scheduled[22]{};
    int64_t scheduled_until = 0;
    int64_t hint_until = 0;
    bool error = false;
    int64_t thinking_until = 0;
};

class PetDisplay final : public Display {
public:
    std::atomic<Intent> intent{Intent::None};
    AlarmService* schedule = nullptr;
    std::string Schedule(SpokenTime req) {
        std::lock_guard guard(lock_);
        if (!schedule || req.kind == SpokenTime::None)
            return "INVALID REQUEST";
        auto now = Millis();
        // The transcript and the server tool call can describe the same turn.
        if (req.kind == previous_.kind && req.value == previous_.value && now < repeat_until_)
            return state_.scheduled;
        auto result = schedule->Schedule(req, now);
        previous_ = req;
        repeat_until_ = now + 4500;
        state_.scheduled_until = now + 3200;
        std::snprintf(state_.scheduled, sizeof(state_.scheduled), "%.21s", result.c_str());
        return result;
    }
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
            auto command = SpokenTime::Parse(content, Active().name);
            if (command.kind != SpokenTime::None)
                Schedule(command);
            uint32_t color;
            auto request = Command(content, Active().name, &color);
            if (color != Strip::Invalid)
                SetExternalColor(color);
            if (request != Intent::None)
                intent.store(request);
            state_.thinking_until = Millis() + 6000;
        }
    }
    void ShowNotification(const char* text, int duration_ms = 3000) override {
        if (!text || duration_ms > 5000)
            return;
        std::lock_guard guard(lock_);
        if (std::string_view(text).find(Lang::Strings::VERSION) == 0)
            text = Version;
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
    SpokenTime previous_{};
    int64_t repeat_until_ = 0;
    bool Lock(int) override {
        lock_.lock();
        return true;
    }
    void Unlock() override { lock_.unlock(); }
};

class PipCodec final : public NoAudioCodecSimplex {
    MicFilter filter_;
    std::vector<int32_t> raw_;
    int64_t last_read_ = 0;
    int Read(int16_t* dest, int count) override {
        if (count <= 0 || count > 4096)
            return 0;
        raw_.resize(count);
        size_t bytes = 0;
        if (i2s_channel_read(rx_handle_, raw_.data(), count * sizeof(int32_t), &bytes, 200) !=
                ESP_OK ||
            bytes != count * sizeof(int32_t))
            return 0;
        int64_t now = Millis();
        if (now - last_read_ > 250)
            filter_.Reset();
        last_read_ = now;
        unsigned clipped = 0;
        int gain = Active().micGain;
        bool filter = MicMode().filter;
        for (int i = 0; i < count; i++)
            dest[i] = filter_.Process(raw_[i], gain, filter, clipped);
        readings.samples.fetch_add(count);
        readings.clipping.fetch_add(clipped);
        return count;
    }

public:
    bool InputData(std::vector<int16_t>& data) override {
        if (!AudioCodec::InputData(data))
            return false;
        int peak = 0;
        for (auto sample : data) {
            peak = std::max(peak, std::abs(int(sample)));
        }
        Readings::Peak(readings.mic, peak);
        PersonalVoice().Offer(data.data(), data.size());
        return true;
    }
    void Start() override {
        AudioCodec::Start();
        output_volume_ = std::clamp(output_volume_, 0, int(Active().volumeLimit));
        readings.volume = output_volume_;
    }
    void SetOutputVolume(int v) override {
        AudioCodec::SetOutputVolume(std::clamp(v, 0, int(Active().volumeLimit)));
        readings.volume = output_volume_;
    }
    PipCodec() : NoAudioCodecSimplex(16000, 24000, Pin(6), Pin(7), Pin(5), Pin(3), Pin(2), Pin(4)) {
        output_volume_ = 30;  // A gentler first boot. Existing stored levels are respected.
    }
};

class PipBoard final : public WifiBoard {
public:
    PipBoard()
        : talk_(Pin(1), false, 2200),
          up_(Pin(10)),
          down_(Pin(11), false, 1500, 300),
          pad_(Pin(12), true, 1050, 350),
          brain_(esp_random()) {
        // Device tools travel over the existing XiaoZhi session. Only the
        // pet task drives the RMT strip. No account endpoint or token is needed.
        McpServer::GetInstance().AddTool(
            "self.external_led.set_color",
            "Change only the external or case LED strip, keeping the onboard status light. Use a "
            "#RRGGBB colour or rainbow, pulse, off or follow. Follow restores the status light. "
            "Only use for an explicit lighting request.",
            PropertyList({Property("color", kPropertyTypeString)}),
            [](const PropertyList& args) -> ReturnValue {
                auto color = args["color"].value<std::string>();
                if (color.size() > 16)
                    return std::string("Use #RRGGBB or an effect");
                for (char& c : color)
                    if (c >= 'A' && c <= 'Z')
                        c += 'a' - 'A';
                auto value = Strip::Parse(color);
                if (value == Strip::Invalid)
                    return std::string("Use #RRGGBB or an effect");
                if (!SetExternalColor(value))
                    return std::string("Enable the strip in PiP Studio first");
                return true;
            });
        display_.schedule = &usb_.alarms;
        McpServer::GetInstance().AddTool(
            "self.clock.schedule",
            "Only for an explicit request to set or cancel a timer or a one-time alarm on PiP. "
            "Use command 'timer 600 seconds' (1 to 86400 seconds), 'alarm 07:30' (local 24-hour "
            "time, "
            "next occurrence within 24 hours), 'cancel timer' or 'cancel voice alarm'. "
            "Ask for clarification for ambiguous times. No dates or recurring alarms. "
            "Never cancel an existing item unless asked. Report the actual device response.",
            PropertyList({Property("command", kPropertyTypeString)}),
            [this](const PropertyList& args) -> ReturnValue {
                return display_.Schedule(SpokenTime::Parse(args["command"].value<std::string>()));
            });
        bool once = Settings("pip").GetBool("next_pet");
        if (once)
            Settings("pip", true).SetBool("next_pet", false);
        local_only_ = once || gpio_get_level(Pin(1)) == 0;
        if (Config()[Options::TwoPads]) {
            gpio_reset_pin(Pin(18));
            gpio_set_direction(Pin(18), GPIO_MODE_INPUT);
            gpio_set_pull_mode(Pin(18), GPIO_PULLDOWN_ONLY);
        }
        up_.OnDoubleClick([this] { Post(CyclePage); });
        down_.OnDoubleClick([this] { Post(Music); });
        talk_.OnClick([this] { Post(Talk); });
        talk_.OnLongPress([this] { Post(Setup); });
        up_.OnClick([this] { Post(Up); });
        up_.OnLongPress([this] { Post(MicTest); });
        down_.OnClick([this] { Post(Down); });
        down_.OnLongPress([this] { Post(LightCycle); });
        down_.OnMultipleClick([this] { Post(MirrorToggle); }, 3);
        pad_.OnClick([this] { Post(Tap); });
        pad_.OnDoubleClick([this] { Post(PadTalk); });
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
        portal = &usb_;
        PersonalVoice().Init();
        usb_.Start(local_only_, card_);
        if (xTaskCreate([](void* p) { static_cast<PipBoard*>(p)->Run(); }, "pip", 9216, this, 2,
                        nullptr) != pdPASS) {
            ESP_LOGE("PiP", "Cannot start the pet task");
        }
        if (local_only_) {
            ESP_LOGI("PiP", "Local pet boot; Wi-Fi and cloud activation skipped");
            return;
        }
        BeginWifi();
    }
    void BeginWifi() {
        // Commit the queued USB choice only before the station starts scanning.
        NetworkChoice target{};
        if (LoadRecord("nextWifi", target) && target.name[0] && !target.name[32] &&
            !target.key[63]) {
            auto& manager = SsidManager::GetInstance();
            manager.AddSsid(target.name, target.key);
            const auto& items = manager.GetSsidList();
            for (size_t i = 0; i < items.size(); ++i)
                if (items[i].ssid == target.name) {
                    if (i)
                        manager.SetDefaultSsid(i);
                    nvs_handle_t h;
                    if (nvs_open("pip", NVS_READWRITE, &h) == ESP_OK) {
                        nvs_erase_key(h, "nextWifi");
                        nvs_commit(h);
                        nvs_close(h);
                    }
                    break;
                }
        }
        WifiBoard::StartNetwork();
    }

private:
    PetDisplay display_;
    Usb usb_;
    Stroke stroke_;
    Forecast forecast_;
    Card card_;
    Page page_ = static_cast<Page>(Config()[Options::StartPage]);
    int64_t face_until_ = 0, scene_until_ = 0;
    Intent lamp_ = Intent::LampAuto;
    int64_t hug_until_ = 0, listen_until_ = 0;
    bool talk_after_stream_ = false;
    Alarm ringing_{};
    int ring_ = -1;
    int voice_song_ = -1;
    int64_t wait_until_ = 0;
    DeviceState last_chat_ = kDeviceStateUnknown;
    Streams::State last_stream_ = Streams::State::Stopped;
    int64_t chime_at_ = 0, snooze_until_ = 0;
    Card::State card_last_ = Card::State::Stopped;
    Button talk_, up_, down_, pad_;
    Behavior brain_;
    int64_t timer_sound_until_ = 0;
    MicCheck mic_;
    Frame frame_;
    Peripherals bus_;
    LightState lights_;
    Pixel onboard_, case_led_;
    bool mirror_ = false;
    bool local_only_ = false;
    std::atomic<bool> online_{false};
    std::atomic<unsigned> pending_{0};
    int64_t setup_until_ = 0, boot_ = 0, display_test_ = 0, light_test_ = 0;
    DeviceState previous_ = kDeviceStateUnknown;
    char ap_name_[22] = "PiP-....";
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
            int v = std::clamp(codec->output_volume() + delta, 0, int(Active().volumeLimit));
            codec->SetOutputVolume(v);
            char msg[22];
            std::snprintf(msg, sizeof(msg), "Volume %d", v);
            display_.ShowNotification(msg, 1500);
        });
    }
    void LightInput(unsigned event) {
        if (event & LightCycle) {
            externalColor = Strip::Follow;
            lamp_ = Intent::LampAuto;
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
            else if (!case_led_.Start(Pin(13), Config()[Options::Pixels])) {
                display_.ShowNotification("CASE LED ERROR", 2000);
                return;
            }
            mirror_ = !mirror_;
            readings.caseReady = mirror_;
            externalColor = Strip::Follow;
            Settings("pip", true).SetBool("case_led", mirror_);
            display_.ShowNotification(mirror_ ? "CASE LED ON" : "CASE LED OFF", 2000);
        }
    }
    void Alarms(unsigned& event, DeviceState state, int64_t now) {
        using Cmd = AlarmClock::Command;
        int before = ring_;
        Cmd touch = Cmd::None;
        if (before >= 0) {
            if (event & (Talk | Hold | PadTalk))
                touch = Cmd::Stop;
            else if (event & Tap)
                touch = Cmd::Snooze;
        }
        bool snoozed = false;
        ring_ = usb_.alarms.Tick(now, touch, ringing_, before, snoozed);
        if (before >= 0 || ring_ >= 0) {
            event &= ~(Talk | Hold | Tap | Shake | Cuddle | Timer | PadTalk | Music | CyclePage |
                       MicTest | TestSpeaker | Train | MakeFolders | CheckCard);
        }
        if (ring_ != before) {
            if (before >= 0)
                card_.Silence();
            snooze_until_ = snoozed ? now + 2600 : 0;
            chime_at_ = now;
        }
        if (ring_ < 0)
            return;
        usb_.streams.Stop();
        if (card_.Playing())
            card_.Jump(-2);
        if (now < chime_at_ || card_.Busy() || mic_.Current(now) != Phase::Pet ||
            !Application::GetInstance().GetAudioService().IsPlaybackIdle())
            return;
        if (local_only_)
            card_.Ring(ring_, ringing_);
        else if (state == kDeviceStateIdle && !PersonalVoice().Step()) {
            Application::GetInstance().Schedule([] {
                auto& app = Application::GetInstance();
                if (app.GetDeviceState() == kDeviceStateIdle &&
                    app.GetAudioService().IsPlaybackIdle())
                    app.PlaySound(Lang::Sounds::OGG_POPUP);
            });
        }
        chime_at_ = now + 1850;
    }
    void OnlineMusic(unsigned& event, DeviceState state, bool online, int64_t now, Intent intent) {
        using State = Streams::State;
        auto& stream = usb_.streams;
        auto& app = Application::GetInstance();
        if (local_only_)
            return;
        if (stream.Running() && (event & PadTalk)) {
            talk_after_stream_ = true;
            stream.Stop();
            event &= ~unsigned(PadTalk);
        }
        if (talk_after_stream_ && !stream.Running()) {
            talk_after_stream_ = false;
            if (online && state == kDeviceStateIdle && ring_ < 0)
                event |= Talk;
        }
        if (!usb_.streaming) {
            voice_song_ = -1;
            if (stream.Running())
                stream.Stop();
            if (event & Music)
                display_.ShowNotification("WI-FI MUSIC OFF");
            event &= ~unsigned(Music);
            return;
        }
        if (intent >= Intent::PlaylistStart && stream.voice && stream.Available(Streams::First)) {
            voice_song_ = intent == Intent::PlaylistStart ? Streams::First
                                                          : int(intent) - int(Intent::Track1);
            wait_until_ = now + 8000;
            last_chat_ = kDeviceStateUnknown;
        }
        if (!online || ring_ >= 0 || PersonalVoice().Step() ||
            (event & (unsigned(Offline) | Setup))) {
            voice_song_ = -1;
            stream.Stop();
        }
        if (voice_song_ >= 0) {
            if (now >= wait_until_) {
                voice_song_ = -1;
                display_.ShowNotification("TRY MUSIC BUTTON");
            } else if (state == kDeviceStateIdle && app.GetAudioService().IsPlaybackIdle()) {
                stream.requested = voice_song_;
                voice_song_ = -1;
            } else if (state != last_chat_) {
                // Close the current turn before opening the private audio URL.
                if (state == kDeviceStateListening)
                    app.EndConversationIfListening();
                else if (state == kDeviceStateSpeaking)
                    app.Schedule([] {
                        auto& a = Application::GetInstance();
                        if (a.GetDeviceState() == kDeviceStateSpeaking) {
                            a.AbortSpeaking(kAbortReasonNone);
                            a.GetAudioService().ResetDecoder();
                        }
                    });
            }
            last_chat_ = state;
        }
        if (stream.Running() && state != kDeviceStateIdle)
            stream.Stop();
        if (event & Music) {
            if (stream.Running())
                stream.Stop();
            else
                stream.requested = Streams::First;
            event &= ~Music;
        }
        int slot = stream.requested.exchange(-1);
        if (slot >= 0) {
            if (online && ring_ < 0 && state == kDeviceStateIdle && !PersonalVoice().Step() &&
                app.GetAudioService().IsPlaybackIdle()) {
                stream.Start(slot);
                page_ = Page::Pet;
            } else
                display_.ShowNotification("WAIT FOR ONLINE IDLE");
        }
        if (stream.Running() && (event & CyclePage)) {
            stream.Jump(1);
            event &= ~CyclePage;
        }
        auto status = stream.state.load();
        if (status != last_stream_) {
            const char* message = status == State::Network    ? "CHECK WI-FI OR TLS"
                                  : status == State::Link     ? "CHECK DIRECT URL"
                                  : status == State::Audio    ? "CHECK AUDIO FILE"
                                  : status == State::Memory   ? "LOW MEMORY"
                                  : status == State::Empty    ? "ADD A SONG IN STUDIO"
                                  : status == State::Finished ? "PLAYLIST FINISHED"
                                                              : nullptr;
            if (message)
                display_.ShowNotification(message);
            last_stream_ = status;
        }
    }
    void Controls(unsigned& event, DeviceState state, bool online, int64_t now) {
        auto& app = Application::GetInstance();
        bool idle = online && state == kDeviceStateIdle;
        usb_.ready = idle;
        event |= usb_.actions.exchange(0);
        Alarms(event, state, now);
        if (event & TestDisplay)
            display_test_ = now + 3000;
        if (event & TestLight)
            light_test_ = now + 3000;
        if ((event & TestSpeaker) && local_only_ && !card_.Busy() &&
            mic_.Current(now) == Phase::Pet)
            app.Schedule([] { Application::GetInstance().PlaySound(Lang::Sounds::OGG_POPUP); });
        auto intent = display_.intent.exchange(Intent::None);
        if (intent >= Intent::LampOff && intent <= Intent::LampPulse) {
            externalColor = Strip::Follow;
            lamp_ = intent;
        }
        if (intent == Intent::Weather || intent == Intent::Clock)
            scene_until_ = now + 20000;
        if (event & OpenWifi)
            event |= Setup;
        if (local_only_ && ((event & GoOnline) || (event & Setup))) {
            event &= ~unsigned(Setup);
            if (card_.Busy() || ring_ >= 0 || mic_.Current(now) != Phase::Pet || readings.audioBusy)
                display_.ShowNotification("STOP AUDIO FIRST");
            else {
                local_only_ = false;
                usb_.local = false;
                lights_.local = false;
                app.Schedule([this] { BeginWifi(); });
            }
        }
        OnlineMusic(event, state, online, now, intent);
        idle = idle && !usb_.streams.Running();
        switch (intent) {
            case Intent::PetOnly:
                event |= Offline;
                break;
            case Intent::Clock:
                event |= ClockPage;
                break;
            case Intent::Weather:
                event |= WeatherPage;
                break;
            case Intent::Face:
                event |= Home;
                break;
            default:
                break;
        }
        if ((event & Offline) && !local_only_ && state != kDeviceStateUpgrading) {
            Settings("pip", true).SetBool("next_pet", true);
            if (Settings("pip").GetBool("next_pet")) {
                vTaskDelay(pdMS_TO_TICKS(300));
                esp_restart();
            }
            display_.ShowNotification("PET BOOT FAILED");
        }
        if (card_.Playing() && (event & CyclePage)) {
            card_.Jump(1);
            event &= ~CyclePage;
        }
        if (event & CyclePage)
            page_ = static_cast<Page>((int(page_) + 1) % 3);
        if (event & Home)
            page_ = Page::Pet;
        if (event & ClockPage)
            page_ = Page::Clock;
        if (event & WeatherPage)
            page_ = Page::Weather;
        if (event & (CyclePage | Home | ClockPage | WeatherPage))
            face_until_ = 0;
        if (page_ == Page::Weather && online && (idle || now < scene_until_))
            forecast_.Refresh(now);
        if ((event & (Music | CheckCard | MakeFolders)) && local_only_ && Config()[Options::Sd] &&
            mic_.Current(now) == Phase::Pet &&
            (card_.Playing() || app.GetAudioService().IsPlaybackIdle()))
            card_.Toggle((event & MakeFolders) ? Card::Action::Prepare
                         : (event & CheckCard) ? Card::Action::Check
                                               : Card::Action::Play);
        auto status = card_.state.load();
        if (status == Card::State::Playing && card_last_ != status)
            page_ = Page::Pet;
        if (status != card_last_ && card_last_ != Card::State::Effect) {
            if (status == Card::State::Error)
                display_.ShowNotification("CHECK SD CARD");
            if (status == Card::State::BadFile)
                display_.ShowNotification("CHECK AUDIO FILE");
            if (status == Card::State::Ready)
                display_.ShowNotification("SD READY");
            if (status == Card::State::Prepared)
                display_.ShowNotification("FOLDERS READY");
            if (status == Card::State::FolderError)
                display_.ShowNotification("CHECK SD FOLDERS");
            if (status == Card::State::Stopped)
                display_.ShowNotification("MUSIC STOPPED");
            if (status == Card::State::Empty)
                display_.ShowNotification("NO MUSIC");
        }
        card_last_ = status;
        readings.card = int(status);
        readings.total = card_.total.load();
        readings.space = card_.freeSpace.load();
        if (card_.Busy())
            event &= ~MicTest;
        auto& voice = PersonalVoice();
        if ((event & Train) && idle && !voice.Train(now))
            display_.ShowNotification("MIC UNAVAILABLE");
        if (event & CancelTeach)
            voice.Cancel();
        if (voice.Step()) {
            if (event & (unsigned(RecordTake) | Tap))
                voice.Record(now);
            event &= ~(Tap | Hold | Timer | PadTalk | Talk | Shake);
        }
        if (event & Forget)
            display_.ShowNotification(voice.Clear() ? "VOICE REMOVED" : "STORAGE ERROR");
        bool matched = false;
        if (auto msg = voice.Poll(now, idle && !MicMode().manual, matched))
            display_.ShowNotification(msg, 1200);
        if (matched)
            app.Schedule([] {
                auto& a = Application::GetInstance();
                if (a.GetDeviceState() == kDeviceStateIdle)
                    a.WakeWordInvoke(std::string("Hey ") + Active().name);
            });
        bool left = gpio_get_level(Pin(12)),
             right = Config()[Options::TwoPads] && gpio_get_level(Pin(18));
        readings.touch.fetch_or(int(left) + 2 * int(right));
        int direction = stroke_.Step(now, left, right, Active().stroke, Active().swipe);
        if (stroke_.Suppress(now))
            event &= ~(Hold | Tap | PadTalk | Timer);
        if (event & PadTalk)
            event |= Talk;
        if (usb_.streams.Running()) {
            if (event & Tap)
                usb_.streams.Pause();
            if (event & Talk)
                usb_.streams.Jump(-1);
            event &= ~(Tap | Talk);
        }
        if (card_.Playing()) {
            if (event & Tap)
                card_.Pause();
            if (event & Talk)
                card_.Jump(-1);
            event &= ~(Tap | Talk);
        }
        if (direction && ring_ < 0 && !voice.Step() && !card_.Playing() &&
            !usb_.streams.Running()) {
            event |= Cuddle;
            if (direction == Stroke::Hug)
                hug_until_ = now + 2600;
        }
        if (event & (Cuddle | Tap | Shake))
            face_until_ = now + 2800;
    }
    void Input(unsigned& event, DeviceState s, bool online, int64_t now) {
        auto& app = Application::GetInstance();
        Controls(event, s, online, now);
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
                if (!MicMode().manual)
                    app.ToggleChatState();
                else if (s == kDeviceStateListening)
                    app.StopListening();
                else
                    app.StartListening();
            } else if (!online && s != kDeviceStateWifiConfiguring) {
                event |= Cuddle;
                if (local_only_)
                    display_.ShowNotification("PET ONLY", 1200);
                else
                    face_until_ = now + 2200;
            }
        }
        if (MicMode().manual && s == kDeviceStateListening) {
            if (!listen_until_)
                listen_until_ = now + 15000;
            if (now >= listen_until_) {
                app.StopListening();
                listen_until_ = now + 15000;
            }
        } else
            listen_until_ = 0;
        switch (usb_.alarms.UpdateTimer(now, event & Timer)) {
            case Countdown::Change::Started:
                lights_.alarm_until = timer_sound_until_ = 0;
                display_.ShowNotification("5 MIN TIMER", 1200);
                break;
            case Countdown::Change::Cancelled:
                display_.ShowNotification("TIMER OFF", 1200);
                break;
            case Countdown::Change::Done:
                lights_.alarm_until = now + 5000;
                if (!local_only_) {
                    timer_sound_until_ = now + 30000;
                    usb_.streams.Stop();
                }
                event |= Cuddle;
                display_.ShowNotification("TIME IS UP!", 5000);
                break;
            default:
                break;
        }
        // Defer the timer chime if it expires during a spoken reply.
        if (timer_sound_until_ > now && ring_ < 0 && !usb_.streams.Running() &&
            s == kDeviceStateIdle && app.GetAudioService().IsPlaybackIdle()) {
            timer_sound_until_ = 0;
            app.Schedule([] {
                auto& a = Application::GetInstance();
                if (a.GetDeviceState() == kDeviceStateIdle)
                    a.PlaySound(Lang::Sounds::OGG_POPUP);
            });
            return;
        }
        // Keep gesture sounds out of any active voice stream.
        if (ring_ < 0 && !local_only_ && !usb_.streams.Running() && Active().effects &&
            !card_.Busy() && mic_.Current(now) == Phase::Pet && (event & (Tap | Shake | Cuddle)) &&
            (s == kDeviceStateIdle || s == kDeviceStateWifiConfiguring)) {
            app.Schedule([event] {
                auto& a = Application::GetInstance();
                if (a.GetDeviceState() == kDeviceStateIdle ||
                    a.GetDeviceState() == kDeviceStateWifiConfiguring)
                    a.PlaySound((event & Shake) ? Lang::Sounds::OGG_VIBRATION
                                                : Lang::Sounds::OGG_POPUP);
            });
        }
    }

    void DrawPage(int64_t now) {
        char buf[32];
        auto utc = std::time(nullptr);
        bool valid = utc > 1700000000;
        auto local = utc + 60 * Config()[Options::Zone];
        tm t{};
        gmtime_r(&local, &t);
        if (page_ == Page::Clock) {
            frame_.Text(Active().name, 3);
            if (valid)
                strftime(buf, sizeof(buf), "%H:%M", &t);
            else
                snprintf(buf, sizeof(buf), "--:--");
            frame_.Text(buf, 16 + (t.tm_min % 3), 3);
            if (valid)
                strftime(buf, sizeof(buf), "%a %d %b", &t);
            else
                snprintf(buf, sizeof(buf), "SYNC BY USB OR WI-FI");
            frame_.Text(buf, 48);
        } else {
            int code = !Config()[Options::Weather] ? int(Scenes::Disabled)
                       : !online_                  ? int(Scenes::Offline)
                                                   : forecast_.Code();
            Scenes::Weather(frame_, now, code, forecast_.Temperature(), forecast_.Day());
            if (code == Scenes::Offline || code == Scenes::Missing)
                return;
        }
        if (usb_.alarms.Seconds(now)) {
            int seconds = usb_.alarms.Seconds(now);
            snprintf(buf, sizeof(buf), "%d:%02d", seconds / 60, seconds % 60);
            frame_.Text(buf, 57);
        }
    }
    void Paint(const Pose& pose, const Message& msg, DeviceState s, int64_t now) {
        frame_.Reset();
        if (ring_ >= 0 && s != kDeviceStateUpgrading) {
            Scenes::Bell(frame_, now, ring_,
                         AlarmClock::LocalMinute(time(nullptr), Config()[Options::Zone]));
        } else if (now < snooze_until_) {
            Scenes::Bell(frame_, now, 0, 0, true);
        } else if (now < lights_.alarm_until && s != kDeviceStateUpgrading) {
            Scenes::Bell(frame_, now, -1, 0);
        } else if (s == kDeviceStateWifiConfiguring && now < setup_until_) {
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
        } else if (now < display_test_) {
            frame_.Rect(0, 0, 128, 64);
            frame_.Rect(1, 1, 126, 62, false);
            for (int x = 4; x < 124; x += 8) {
                frame_.Rect(x, 5, 4, 12);
                frame_.Rect(x + 4, 47, 4, 12);
            }
            frame_.Text("PIP", 24, 2);
        } else if (PersonalVoice().Step()) {
            frame_.Text("TEACH WAKE PHRASE", 3);
            char label[22];
            const auto& voice = PersonalVoice();
            int n = voice.Frames();
            snprintf(label, sizeof(label), "%s %d/3", n >= 0 ? "REC" : "TAP", voice.Step());
            frame_.Text(label, 18, 2);
            if (n >= 0)
                frame_.Rect(4, 38, n * 120 / Segment::Take, 4);
            frame_.Text(voice.Note(), 49);
        } else if (now < msg.scheduled_until) {
            Scenes::Schedule(frame_, now, msg.scheduled);
        } else if (page_ != Page::Pet && !pose.dim && now >= face_until_ && now - boot_ >= 2000 &&
                   (now < scene_until_ || (pose.phase == Phase::Pet && now >= msg.hint_until))) {
            DrawPage(now);
        } else if (!local_only_ && !pose.dim && s != kDeviceStateWifiConfiguring &&
                   now - boot_ > 2500 && (!online_ || msg.error) && now >= face_until_ &&
                   (now - boot_) % 9000 < 3200) {
            frame_.Lost(now);
        } else if (s == kDeviceStateStarting && !local_only_ && !pose.dim && now - boot_ >= 2000 &&
                   now - boot_ < 8000 && now >= face_until_) {
            frame_.Connecting(now);
        } else {
            frame_.Face(pose, now);
            if (hug_until_ > now && pose.mood == Mood::Love && pose.phase == Phase::Pet)
                frame_.Hug(now + 2600 - hug_until_);
            const char* label = nullptr;
            char remaining[16]{};
            int seconds = usb_.alarms.Seconds(now);
            char title[22]{};
            if (usb_.streams.Running()) {
                usb_.streams.Title(title, sizeof(title));
                label = usb_.streams.paused                             ? "PAUSED"
                        : usb_.streams.state == Streams::State::Opening ? "BUFFERING"
                                                                        : title;
                for (int i = 0; i < 4; i++) {
                    int h = usb_.streams.paused ? 2 : 2 + int((now / 120 + i * 3) % 9);
                    frame_.Rect(3 + i * 3, 49 - h, 2, h);
                }
            } else if (card_.Playing()) {
                card_.Title(title, sizeof(title));
                label = card_.paused ? "PAUSED" : *title ? title : "SD PLAYBACK";
            } else if (mic_.Current(now) == Phase::Listening)
                label = "MIC TEST - SPEAK";
            else if (mic_.Current(now) == Phase::Speaking)
                label = "PLAYBACK";
            else if (now - boot_ < 2000)
                label = Version;
            else if (s == kDeviceStateActivating && !msg.error && now - boot_ < 18000)
                label = "LINKING";
            else if (now < msg.hint_until && pose.phase == Phase::Pet)
                label = msg.hint;
            else if (seconds && pose.phase == Phase::Pet) {
                std::snprintf(remaining, sizeof(remaining), "%d:%02d", seconds / 60, seconds % 60);
                label = remaining;
            }
            if (MicMode().manual && s == kDeviceStateListening)
                label = "TALK TO SEND";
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
        mirror_ = Settings("pip").GetBool("case_led", Config()[Options::Extra]) &&
                  case_led_.Start(Pin(13), Config()[Options::Pixels]);
        readings.caseReady = mirror_;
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
            if (card_.Playing() || usb_.streams.Running())
                phase = Phase::Speaking;
            if (event & Hold)
                page_ = Page::Pet;
            if (page_ != Page::Pet)
                event |= ClockPage;
            auto pose = brain_.Step(now, event, phase, !online || msg.error, msg.mood,
                                    g_kendev_audio_peak.exchange(0), Active().nap);
            if (phase == Phase::Pet && !pose.dim && pose.mood != Mood::Dizzy)
                pose.glance = std::clamp(pose.glance + bus_.Tilt(), -11, 11);
            int sound = usb_.cue.exchange(-1);
            if (ring_ < 0 && local_only_ && Active().effects && !card_.Busy() &&
                phase == Phase::Pet && !(event & TestSpeaker) &&
                Application::GetInstance().GetAudioService().IsPlaybackIdle()) {
                if (sound < 0 && (event & (Tap | Cuddle | Shake | Hold))) {
                    Cue cue = Cue::Smile;
                    if (lights_.alarm_until == now + 5000)
                        cue = Cue::Timer;
                    else if (event & Hold)
                        cue = pose.dim ? Cue::Sleep : Cue::Wake;
                    else if (pose.mood == Mood::Dizzy)
                        cue = Cue::Dizzy;
                    else if (pose.mood == Mood::Love)
                        cue = Cue::Love;
                    else if (pose.mood == Mood::Wink)
                        cue = Cue::Wink;
                    else if (pose.mood == Mood::Surprise)
                        cue = Cue::Surprise;
                    sound = int(cue);
                }
                if (sound >= 0)
                    card_.Toggle(Card::Action::Effect, Cue(sound));
            }
            readings.audioBusy = ring_ >= 0 || usb_.streams.Running() || card_.Busy() ||
                                 mic_.Current(now) != Phase::Pet ||
                                 !Application::GetInstance().GetAudioService().IsPlaybackIdle();
            readings.online = online;
            readings.oled = bus_.Oled();
            readings.imu = bus_.Imu();
            Readings::Peak(readings.delta, bus_.MotionDelta());
            readings.light = int(lights_.mode);
            lights_.state = state;
            lights_.error = msg.error;
            lights_.pairing = (state == kDeviceStateWifiConfiguring && now < setup_until_) ||
                              (state == kDeviceStateActivating && msg.code[0]);
            lights_.timer = usb_.alarms.Seconds(now) > 0;
            auto color = LightColor(now, pose, lights_);
            switch (lamp_) {
                case Intent::LampRed:
                    color = {25, 0, 0};
                    break;
                case Intent::LampGreen:
                    color = {0, 25, 0};
                    break;
                case Intent::LampBlue:
                    color = {0, 0, 25};
                    break;
                case Intent::LampPulse:
                    color = Pulse({0, 20, 22}, now, 1300);
                    break;
                case Intent::LampOff:
                    color = {};
                    break;
                default:
                    break;
            }
            if (ring_ >= 0 && state != kDeviceStateUpgrading && lights_.mode != LightMode::Off)
                color = Pulse({24, 17, 0}, now, 900, 14);
            else if (now < light_test_) {
                int ms = int(light_test_ - now);
                color = ms > 2000 ? Rgb{22, 0, 0} : ms > 1000 ? Rgb{0, 22, 0} : Rgb{0, 0, 22};
            }
            const int brightness = Config()[Options::Brightness];
            onboard_.Show(usb_.onboard ? color.Scale(brightness) : Rgb{});
            if (mirror_) {
                const bool priority =
                    ring_ >= 0 || state == kDeviceStateUpgrading || now < light_test_;
                auto output = priority ? color : Strip::Color(externalColor.load(), color, now);
                case_led_.Show(output.Scale(brightness));
            }
            Paint(pose, msg, state, now);
            previous_ = state;
            vTaskDelayUntil(&start, pdMS_TO_TICKS(50));
        }
    }
};
}  // namespace pip

DECLARE_BOARD(pip::PipBoard);
