#include <button_gpio.h>
#include <iot_button.h>
#include <nvs_flash.h>
#include "network.h"
#include "touch.h"
#include "peripherals.h"
#include "pixels.h"
#include "scenes.h"
#include "gesture_play.h"
#include "touch_play.h"

namespace pip {
static int64_t Millis() {
    return esp_timer_get_time() / 1000;
}
class Pet {
    Usb usb_;
    Network wifi_;
    TouchPads pads_;
    TouchHistory touchHistory_;
    TouchBurst burst_;
    Affection affection_;
    TouchPlay touchPlay_;
    Personality life_;
    Game activity_ = Game::None;
    int64_t specialUntil_ = 0;

    TouchMood pendingMood_ = TouchMood::None;
    esp_timer_handle_t pad_timer_ = nullptr;
    int64_t contact_until_ = 0, swipe_until_ = 0;
    int direction_ = 0;
    void SamplePads() {
        const bool two = Config()[Options::TwoPads];
        const auto now = Millis();
        auto events = pads_.Step(now, gpio_get_level(Pin(12)), two && gpio_get_level(Pin(18)),
                                 Active().stroke, Active().swipe, two,
                                 rhythmCoach.Teaching() || gestureCoach.Teaching());
        touchHistory_.Sample(now, pads_.State());
        if (auto state = pads_.State()) readings.touch.fetch_or(state);
        if (events) usb_.actions.fetch_or(events);
    }
    void StartPads() {
        for (int index : {12, 18}) {
            if (index == 18 && !Config()[Options::TwoPads]) continue;
            gpio_reset_pin(Pin(index));
            gpio_set_direction(Pin(index), GPIO_MODE_INPUT);
            gpio_set_pull_mode(Pin(index), GPIO_PULLDOWN_ONLY);
        }
        esp_timer_create_args_t options{};
        options.callback = [](void* arg) { static_cast<Pet*>(arg)->SamplePads(); };
        options.arg = this;
        options.name = "pip-touch";
        options.skip_unhandled_events = true;
        if (esp_timer_create(&options, &pad_timer_) != ESP_OK ||
            esp_timer_start_periodic(pad_timer_, 5000) != ESP_OK)
            pad_timer_ = nullptr;  // Fall back to the display loop on allocation failure.
    }
    Forecast forecast_;
    Card card_;
    Page page_ = static_cast<Page>(Config()[Options::StartPage]);
    Alarm ringing_{};
    int ring_ = -1;
    Behavior brain_{esp_random()};
    GesturePlay play_;
    Frame frame_;
    Peripherals bus_;
    LightState lights_;
    Pixel onboard_, case_led_;
    bool mirror_ = false, online_ = false;
    bool timer_chime_ = false;
    int64_t boot_ = 0, display_test_ = 0, light_test_ = 0, face_until_ = 0, hug_until_ = 0,
            chime_at_ = 0, snooze_until_ = 0, hint_until_ = 0, lost_until_ = 0;
    char hint_[22]{};
    Card::State card_last_ = Card::State::Stopped;
    Streams::State last_stream_ = Streams::State::Stopped;
    void Note(const char* text, int duration = 1500) {
        snprintf(hint_, sizeof(hint_), "%s", text);
        hint_until_ = Millis() + duration;
    }
    void Volume(int delta) {
        int v = std::clamp(speaker.volume.load() + delta, 0, int(Active().volumeLimit));
        speaker.volume = v;
        SaveRecord("volume2", v);
        char label[22];
        snprintf(label, sizeof(label), "VOLUME %d", v);
        Note(label);
    }
    struct Binding {
        Pet* pet;
        unsigned bits;
    } bindings_[16]{};
    unsigned used_ = 0;
    void Button(int pin, int ms, unsigned tap, unsigned hold, unsigned twice = 0,
                unsigned thrice = 0) {
        button_config_t config{};
        config.long_press_time = ms;
        config.short_press_time = 240;
        button_gpio_config_t gpio{};
        gpio.gpio_num = Pin(pin);
        gpio.active_level = 0;
        button_handle_t button = nullptr;
        if (iot_button_new_gpio_device(&config, &gpio, &button) != ESP_OK) return;
        auto bind = [&](button_event_t evt, unsigned bits, button_event_args_t* args = nullptr) {
            if (!bits || used_ >= 16) return;
            auto& target = bindings_[used_++];
            target = {this, bits};
            iot_button_register_cb(
                button, evt, args,
                [](void*, void* p) {
                    auto& b = *static_cast<Binding*>(p);
                    b.pet->usb_.actions.fetch_or(b.bits);
                },
                &target);
        };
        bind(BUTTON_SINGLE_CLICK, tap);
        // Start setup on release. Otherwise a held Action button during
        // the setup reboot would be read as a request to disable Wi-Fi.
        bind(hold == Setup ? BUTTON_LONG_PRESS_UP : BUTTON_LONG_PRESS_START, hold);
        bind(BUTTON_DOUBLE_CLICK, twice);
        button_event_args_t args{};
        args.multiple_clicks.clicks = 3;
        bind(BUTTON_MULTIPLE_CLICK, thrice, &args);
    }
    void LightInput(unsigned event) {
        if (event & LightCycle) {
            externalColor = Strip::Follow;
            lights_.mode = NextMode(lights_.mode);
            SetSetting("lights", static_cast<int>(lights_.mode));
            const char* label = lights_.mode == LightMode::Mood     ? "LED MOOD"
                                : lights_.mode == LightMode::Status ? "LED STATUS"
                                                                    : "LED OFF";
            Note(label, 2000);
        }
        if (event & MirrorToggle) {
            if (mirror_)
                case_led_.Stop();
            else if (!case_led_.Start(Pin(13), Config()[Options::Pixels])) {
                Note("CASE LED ERROR", 2000);
                return;
            }
            mirror_ = !mirror_;
            readings.caseReady = mirror_;
            externalColor = Strip::Follow;
            SetSetting("case_led", mirror_, true);
            Note(mirror_ ? "CASE LED ON" : "CASE LED OFF", 2000);
        }
    }
    void Alarms(unsigned& event, int64_t now) {
        using Cmd = AlarmClock::Command;
        int before = ring_;
        Cmd touch = Cmd::None;
        if (before >= 0) {
            if (event & (Talk | Hold | DoubleTap))
                touch = Cmd::Stop;
            else if (event & Tap)
                touch = Cmd::Snooze;
        }
        bool snoozed = false;
        ring_ = usb_.alarms.Tick(now, touch, ringing_, before, snoozed);
        if (before >= 0 || ring_ >= 0) {
            event &= ~(Contact | WinkTap | Hug | SwipeRight | SwipeLeft | Talk | Hold | Tap |
                       Shake | Cuddle | Timer | DoubleTap | Music | CyclePage | TestSpeaker |
                       StartStream | MakeFolders | CheckCard);
        }
        if (ring_ != before) {
            if (before >= 0) card_.Silence();
            snooze_until_ = snoozed ? now + 2600 : 0;
            chime_at_ = now;
        }
        if (ring_ < 0) return;
        usb_.streams.Stop();
        if (card_.Playing()) card_.Jump(-2);

        if (now >= chime_at_ && !card_.Busy() && !usb_.streams.Running()) {
            card_.Ring(ring_, ringing_);
            chime_at_ = now + 1850;
        }
    }
    void MusicInput(unsigned& event, int64_t now) {
        auto& stream = usb_.streams;
        if (stream.Running() || card_.Playing()) {
            if (event & Tap) {
                if (stream.Running())
                    stream.Pause();
                else
                    card_.Pause();
            }
            int jump = (event & (Music | StartStream | Hold)) ? -2
                       : (event & CyclePage)                  ? 1
                       : (event & (Talk | DoubleTap))         ? -1
                                                              : 0;
            if (jump) {
                if (stream.Running())
                    stream.Jump(jump);
                else
                    card_.Jump(jump);
            }
            event &= ~(Tap | DoubleTap | Talk | Hold | CyclePage | StartStream | Music);
        }
        int target = stream.requested.exchange(-1);
        if (event & StartStream) target = Streams::First;
        if (target >= 0 && ring_ < 0) {
            if (!usb_.streaming)
                Note("ENABLE MUSIC");
            else if (!online_)
                lost_until_ = now + 2200;
            else if (time(nullptr) < 1700000000)
                Note("SYNC CLOCK FIRST");
            else if (!card_.Busy()) {
                page_ = Page::Pet;
                stream.Start(target);
            }
        }
        auto st = stream.state.load();
        if (st != last_stream_) {
            if (st == Streams::State::Network)
                lost_until_ = now + 2200;
            else if (st == Streams::State::Link)
                Note("CHECK MUSIC LINK");
            else if (st == Streams::State::Audio)
                Note("CHECK AUDIO FILE");
            else if (st == Streams::State::Memory)
                Note("LOW MEMORY");
            else if (st == Streams::State::Empty)
                Note("NO MUSIC");
            last_stream_ = st;
        }
        if ((event & (Music | CheckCard | MakeFolders)) && !stream.Running()) {
            if (!Config()[Options::Sd])
                Note("ENABLE SD FIRST");
            else
                card_.Toggle((event & MakeFolders) ? Card::Action::Prepare
                             : (event & CheckCard) ? Card::Action::Check
                                                   : Card::Action::Play);
        }
        auto status = card_.state.load();
        if (status == Card::State::Playing && card_last_ != status) page_ = Page::Pet;
        if (status != card_last_ && card_last_ != Card::State::Effect) {
            if (status == Card::State::Error) Note("CHECK SD CARD");
            if (status == Card::State::BadFile) Note("CHECK AUDIO FILE");
            if (status == Card::State::Ready) Note("SD READY");
            if (status == Card::State::Prepared) Note("FOLDERS READY");
            if (status == Card::State::FolderError) Note("CHECK SD FOLDERS");
            if (status == Card::State::Stopped) Note("MUSIC STOPPED");
            if (status == Card::State::Empty) Note("NO MUSIC");
        }
        card_last_ = status;
        readings.card = int(status);
        readings.total = card_.total.load();
        readings.space = card_.freeSpace.load();
    }
    void Gestures(unsigned& event, int64_t now) {
        const bool blocked = ring_ >= 0 || wifi_.setup || localVoice.Busy() ||
                             localVoice.slot >= 0 || card_.Playing() || usb_.streams.Running() ||
                             now < lights_.alarm_until || now < snooze_until_ ||
                             now < display_test_ || !bus_.Oled();
        const bool motionLesson = gestureCoach.Teaching(), lesson = rhythmCoach.Teaching();
        if (event || blocked || motionLesson || lesson) {
            play_.Stop();
            touchPlay_.Stop();
        }
        if (event) specialUntil_ = 0;
        if (!blocked && !motionLesson && !lesson && activity_ == Game::None) {
            if (event & Hug)
                activity_ = Game::Hug;
            else if (event & (SwipeLeft | SwipeRight))
                activity_ = Game::Swipe;
            else if (event & (Cuddle | DoubleTap))
                activity_ = Game::Stroke;
            else if (event & WinkTap)
                activity_ = Game::Wink;
            else if (event & Tap)
                activity_ = Game::Tap;
        }
        // Treat short pet chirps as part of a touch sequence, not music playback.
        const bool reserved =
            blocked || (event & (Timer | Hold | TestSpeaker | Talk | Music | CyclePage | ClockPage |
                                 WeatherPage | Home | StartStream));
        if (reserved || motionLesson || lesson || !automaticTouch) affection_ = {};
        auto reaction = reserved || motionLesson || lesson || !automaticTouch
                            ? TouchMood::None
                            : affection_.Step(now, event, burst_);
        int touch =
            rhythmCoach.Step(now, burst_, true, reserved || motionLesson, event & Shake,
                             [](const GestureModel& m) { return SaveRecord("rhythms4", m); });
        const bool touching = burst_.down || burst_.count;
        int motion = gestureCoach.Step(
            now, bus_.Sample(), bus_.Imu(),
            blocked || card_.Busy() || lesson || rhythmCoach.Teaching() ||
                (touching && !motionLesson),
            event & Shake, [](const GestureModel& m) { return SaveRecord("gestures3", m); });
        if (motionLesson || lesson || gestureCoach.Teaching() || rhythmCoach.Teaching())
            event &= ~Shake;
        // Give a possible learned rhythm first choice of animation. The normal
        // feedback for individual contacts still plays at its usual speed.
        if (reserved || lesson || motionLesson || !automaticTouch || burst_.count != 2 ||
            burst_.invalid || burst_.down)
            pendingMood_ = TouchMood::None;
        else if (!burst_.complete && rhythmCoach.mask && !rhythmCoach.paused &&
                 reaction != TouchMood::None) {
            pendingMood_ = reaction;
            reaction = TouchMood::None;
        } else if (burst_.complete && pendingMood_ != TouchMood::None) {
            reaction = pendingMood_;
            pendingMood_ = TouchMood::None;
        }
        if (touch >= 0 && !reserved) reaction = static_cast<TouchMood>(touch);
        if (reaction != TouchMood::None && !blocked && !rhythmCoach.Teaching() &&
            !gestureCoach.Teaching()) {
            play_.Stop();
            touchPlay_.Start(now, reaction);
            specialUntil_ = now + 2850;
            if (touch >= 0 && !lesson) activity_ = Game::Rhythm;
            event |= Cuddle;
            hint_until_ = 0;
        } else if (motion >= 0 && !blocked && !event) {
            touchPlay_.Stop();
            play_.Start(now, motion);
            specialUntil_ = now + 2600;
            if (!motionLesson) activity_ = Game::Tilt;
            event |= Cuddle;
            hint_until_ = 0;
        } else if (!blocked) {
            if (motionLesson && !gestureCoach.Teaching() && motion < 0)
                Note(gestureCoach.status.load(), 1500);
            if (lesson && !rhythmCoach.Teaching() && touch < 0)
                Note(rhythmCoach.status.load(), 1500);
        }
    }
    void Input(unsigned& event, int64_t now) {
        activity_ = Game::None;
        // This bit is generated only by the physical Action triple click.
        bool gameClick = event & SoundPlay;
        event &= ~SoundPlay;
        if (event & Up) Volume(5);
        if (event & Down) Volume(-5);
        if (event & TestDisplay) display_test_ = now + 3000;
        if (event & TestLight) light_test_ = now + 3000;
        LightInput(event);
        Alarms(event, now);
        if (ring_ >= 0) {
            localVoice.Poll(now, true, false);
            Gestures(event, now);
            return;
        }
        if (event & (Setup | Offline | OpenWifi | GoOnline)) {
            if (card_.Busy() || usb_.streams.Running() || localVoice.Busy())
                Note("STOP AUDIO FIRST");
            else {
                bool ap = (event & (OpenWifi | Setup)) && !wifi_.setup;
                bool ok;
                if (ap)
                    ok = SetSetting("setup2", 1, true);
                else if (event & (Setup | OpenWifi))
                    ok = true;  // Leave phone setup.
                else
                    ok = SetSetting("net2", bool(event & GoOnline), true);
                if (ok) {
                    vTaskDelay(pdMS_TO_TICKS(350));
                    esp_restart();
                } else
                    Note("STORAGE ERROR");
            }
        }
        // During a lesson the pads provide examples, not timer or nap commands.
        if (gestureCoach.Teaching() || rhythmCoach.Teaching()) {
            if (event & Talk) {
                if (rhythmCoach.Teaching())
                    rhythmCoach.Request(RhythmCoach::Cancel);
                else
                    gestureCoach.Request(GestureCoach::Cancel);
            }
            event &= ~(Talk | Hold | Tap | DoubleTap | Timer | WinkTap | Hug | SwipeRight |
                       SwipeLeft | Contact | Cuddle);
        }
        MusicInput(event, now);
        const bool game = localVoice.GameRunning();
        bool cancelGame = game && (gameClick ||
                                   (event & (Talk | Contact | Hold | CyclePage | Timer |
                                             TestDisplay | Home | ClockPage | WeatherPage)) ||
                                   !petStatus.enabled || !petStatus.soundPlay);
        if (game) event &= ~Talk;
        const bool startGame = gameClick && !localVoice.Busy() && petStatus.soundPlay &&
                               petStatus.enabled && !gestureCoach.Teaching() &&
                               !rhythmCoach.Teaching() && localVoice.slot < 0 &&
                               now >= display_test_;
        if (gameClick && !game && !startGame && !localVoice.Busy()) Note("SOUND PLAY OFF");
        const bool speak = (event & Talk) && localVoice.Enabled() && !wifi_.setup;
        if (speak) event &= ~Talk;
        bool capturing = localVoice.Busy();
        auto previous = localVoice.status.load();
        int command =
            localVoice.Poll(now,
                            cancelGame || wifi_.setup || card_.Busy() || usb_.streams.Running() ||
                                now < lights_.alarm_until || now < snooze_until_ || !bus_.Oled(),
                            speak, startGame);
        if (command == LocalVoice::SoundDetected) {
            activity_ = Game::Clap;
            hint_until_ = 0;
            event |= Cuddle;
        } else if (command >= 0) {
            if (command == 1) activity_ = Game::Voice;
            hint_until_ = 0;
            if (command == 0) event |= ClockPage;
            if (command == 1) event |= Home | Cuddle;
            if (command == 2) event |= WeatherPage;
            if (command == 3) {
                event &= ~Timer;
                if (usb_.alarms.Seconds(now))
                    Note("TIMER ALREADY ON");
                else
                    event |= Timer;
            }
        } else if (!localVoice.Busy() &&
                   (capturing || previous != localVoice.status.load() || speak))
            Note(localVoice.status.load(), 1800);
        Gestures(event, now);
        if (event & CyclePage) page_ = Page((int(page_) + 1) % 3);
        if (event & (Home | Hold)) page_ = Page::Pet;
        if (event & ClockPage) page_ = Page::Clock;
        if (event & WeatherPage) page_ = Page::Weather;
        if (event & (CyclePage | Home | ClockPage | WeatherPage)) face_until_ = 0;
        if (page_ == Page::Weather && online_ && now >= face_until_ && !usb_.streams.Running() &&
            !card_.Playing())
            forecast_.Refresh(now);
        if (event & (Talk | DoubleTap)) event |= Cuddle;
        if (event & (Contact | Tap | WinkTap | Cuddle | Hold | Shake)) {
            hug_until_ = (event & Hug) ? now + 2600 : 0;
            contact_until_ =
                (event & Contact) && !(event & (Tap | WinkTap | Cuddle)) ? now + 235 : 0;
            direction_ = event & SwipeLeft ? -1 : event & SwipeRight ? 1 : 0;
            swipe_until_ = now + 750;
        }
        if (event & (Cuddle | Tap | Shake | WinkTap | Contact)) face_until_ = now + 3100;
        if (event & TestSpeaker) usb_.cue = int(Cue::Smile);
        switch (usb_.alarms.UpdateTimer(now, event & Timer)) {
            case Countdown::Change::Started:
                Note("5 MIN TIMER");
                lights_.alarm_until = 0;
                break;
            case Countdown::Change::Cancelled:
                Note("TIMER OFF");
                break;
            case Countdown::Change::Done:
                lights_.alarm_until = now + 5000;
                timer_chime_ = true;
                usb_.streams.Stop();
                if (card_.Playing()) card_.Jump(-2);
                event |= Cuddle;
                break;
            default:
                break;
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
            if (code == Scenes::Offline || code == Scenes::Missing) return;
        }
        if (usb_.alarms.Seconds(now)) {
            int seconds = usb_.alarms.Seconds(now);
            snprintf(buf, sizeof(buf), "%d:%02d", seconds / 60, seconds % 60);
            frame_.Text(buf, 57);
        }
    }

    void Paint(const Pose& pose, int64_t now) {
        frame_.Reset();
        if (ring_ >= 0)
            Scenes::Bell(frame_, now, ring_,
                         AlarmClock::LocalMinute(time(nullptr), Config()[Options::Zone]));
        else if (now < snooze_until_)
            Scenes::Bell(frame_, now, 0, 0, true);
        else if (now < lights_.alarm_until)
            Scenes::Bell(frame_, now, -1, 0);
        else if (localVoice.GameRunning()) {
            Pose listening;
            listening.mood = Mood::Curious;
            listening.glance = int((now / 280) % 3 - 1) * 4;
            frame_.Face(listening, now);
            frame_.Rect(0, 54, 128, 10, false);
            frame_.Text(localVoice.ActiveMic() ? "MIC ON  CLAP" : "MIC ON  WAIT", 56);
            for (int j = 0; j < 5; ++j) frame_.Rect(50 + 6 * j, 3, 3, 2 + (now / 100 + 2 * j) % 7);
        } else if (localVoice.Busy()) {
            frame_.Face(pose, now);
            frame_.Rect(0, 54, 128, 10, false);
            frame_.Text(localVoice.ActiveMic() ? "SPEAK NOW" : "GET READY", 56);
        } else if (wifi_.setup) {
            frame_.Text(wifi_.name, 1, 2);
            frame_.Text("WI-FI PASSWORD", 20);
            frame_.Text(wifi_.password, 31);
            frame_.Text("192.168.4.1", 43);
            frame_.Text("RESET TO EXIT", 55);
        } else if (rhythmCoach.Teaching()) {
            TouchPlay::Guide(frame_, now, rhythmCoach.slot, rhythmCoach.takes,
                             rhythmCoach.status.load(), burst_);
        } else if (gestureCoach.Teaching()) {
            GesturePlay::Coach(frame_, now, gestureCoach.slot, gestureCoach.takes,
                               gestureCoach.status.load());
        } else if (now < display_test_) {
            frame_.Rect(0, 0, 128, 64);
            frame_.Rect(1, 1, 126, 62, false);
            for (int x = 4; x < 124; x += 8) {
                frame_.Rect(x, 5, 4, 12);
                frame_.Rect(x + 4, 47, 4, 12);
            }
            frame_.Text("PIP", 24, 2);

        } else if (now < lost_until_)
            frame_.Lost(now);
        else if (page_ != Page::Pet && now >= face_until_ && now >= hint_until_ &&
                 now - boot_ > 1800)
            DrawPage(now);
        else {
            frame_.Face(pose, now);
            play_.Draw(frame_, now);
            touchPlay_.Draw(frame_, now);
            life_.Draw(frame_, now);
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

            } else if (now < hint_until_)
                label = hint_;
            else if (now - boot_ < 1800)
                label = "PIP V2.0 ALPHA 5";
            else if (seconds) {
                snprintf(remaining, sizeof(remaining), "%d:%02d", seconds / 60, seconds % 60);
                label = remaining;
            }
            if (label && !pose.dim) {
                frame_.Rect(0, 54, 128, 10, false);
                frame_.Text(label, 56);
            }
            bus_.Present(frame_, pose.dim, pose.blank);
            return;
        }
        bus_.Present(frame_, false, false);
    }

public:
    void Run() {
        gpio_reset_pin(Pin(1));
        gpio_set_direction(Pin(1), GPIO_MODE_INPUT);
        gpio_set_pull_mode(Pin(1), GPIO_PULLUP_ONLY);
        vTaskDelay(pdMS_TO_TICKS(35));
        bool held = !gpio_get_level(Pin(1));
        bool released = !held;
        speaker.Init();
        if (!wifi_.Begin(usb_, held)) Note("WI-FI ERROR", 3000);
        localVoice.Init();
        petStatus.enabled = GetSetting("petLife5", 1) == 1;
        petStatus.soundPlay = GetSetting("soundPlay5", 0) == 1;
        automaticTouch = GetSetting("autoTouch", 1) != 0;
        GestureModel rhythms;
        if (LoadRecord("rhythms4", rhythms)) rhythmCoach.Init(rhythms);
        GestureModel learned;
        if (LoadRecord("gestures3", learned)) gestureCoach.Init(learned);
        usb_.Start(!wifi_.Station(), wifi_.setup, card_);
        if (released) Button(1, 2000, Talk, Setup, StartStream, SoundPlay);
        Button(10, 1500, Up, StartStream, CyclePage);
        Button(11, 1500, Down, LightCycle, Music, MirrorToggle);
        StartPads();
        lights_.local = !wifi_.Station();
        lights_.pairing = wifi_.setup;
        lights_.mode = ReadMode(GetSetting("lights", 0));
        onboard_.Start(STATUS_RGB);
        mirror_ = GetSetting("case_led", Config()[Options::Extra]) &&
                  case_led_.Start(Pin(13), Config()[Options::Pixels]);
        readings.caseReady = mirror_;
        bus_.Init();
        boot_ = Millis();
        int64_t retry = boot_ + 12000;
        while (true) {
            auto start = xTaskGetTickCount();
            auto now = Millis();
            if (wifi_.setup && now - boot_ >= 300000 && ring_ < 0) esp_restart();
            if (!released && gpio_get_level(Pin(1))) {
                released = true;
                Button(1, 2000, Talk, Setup, StartStream, SoundPlay);
            }
            if (now >= retry) {
                bus_.Probe();
                retry = now + 12000;
            }
            bool up = wifi_.Poll(now);
            if (online_ && !up) {
                usb_.streams.Stop();
                lost_until_ = now + 2100;
            }
            online_ = up;
            readings.online = online_;
            usb_.ready = online_;
            if (!pad_timer_) SamplePads();
            auto event = usb_.actions.exchange(0);
            if (bus_.Shaken(now)) event |= Shake;
            now = Millis();
            burst_ = touchHistory_.Read(now, bus_.Sample(), bus_.Imu(), Active().swipe);
            Input(event, now);
            Phase phase = localVoice.Busy() ? Phase::Listening : Phase::Pet;
            if ((card_.Playing() && !card_.paused) ||
                (usb_.streams.Running() && !usb_.streams.paused))
                phase = usb_.streams.state == Streams::State::Opening ? Phase::Connecting
                                                                      : Phase::Speaking;
            auto pose = brain_.Step(now, event, phase, false, Mood::Happy, speaker.peak.exchange(0),
                                    Active().nap);
            if (phase == Phase::Pet && !pose.dim && pose.mood != Mood::Dizzy)
                pose.glance = std::clamp(pose.glance + bus_.Tilt(), -11, 11);
            if (phase == Phase::Pet && !pose.dim) {
                if (now < contact_until_) {
                    pose.mood = Mood::Curious;
                    pose.blink = false;
                    pose.glance = 0;
                } else if (direction_ && now < swipe_until_)
                    pose.glance = direction_ * int(750 - (swipe_until_ - now)) / 70;
            }
            if (petStatus.reset.exchange(false)) life_ = {};
            auto utc = std::time(nullptr);
            int64_t minute = utc > 1700000000 ? int64_t(utc) / 60 + Config()[Options::Zone] : -1;
            bool available = petStatus.enabled && bus_.Oled() && !wifi_.setup && !card_.Playing() &&
                             !usb_.streams.Running() && !localVoice.Busy() && localVoice.slot < 0 &&
                             !gestureCoach.Teaching() && !rhythmCoach.Teaching() && ring_ < 0 &&
                             now >= lights_.alarm_until && now >= snooze_until_ &&
                             now >= display_test_ && now >= lost_until_ && now >= hint_until_ &&
                             (page_ == Page::Pet || now < face_until_);
            int personalityCue = life_.Step(now, minute, activity_, event, available,
                                            now < specialUntil_ || now < hug_until_ ||
                                                (now < swipe_until_ && direction_) || burst_.down,
                                            pose);
            life_.Publish(pose);
            play_.PoseAt(pose, now);
            touchPlay_.PoseAt(pose, now);
            if (now >= lights_.alarm_until) timer_chime_ = false;
            int sound = usb_.cue.exchange(-1);
            if (sound < 0 && !(event & TestSpeaker)) sound = personalityCue;
            if (ring_ < 0 && !usb_.streams.Running() && !card_.Busy() && phase == Phase::Pet &&
                (Active().effects || (event & TestSpeaker) || timer_chime_)) {
                if (timer_chime_ ||
                    (sound < 0 && (event & (Tap | Cuddle | Shake | Hold | WinkTap)))) {
                    Cue cue = Cue::Smile;
                    if (timer_chime_) {
                        cue = Cue::Timer;
                        timer_chime_ = false;
                    } else if (event & Hold)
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
                if (sound >= 0) card_.Toggle(Card::Action::Effect, Cue(sound));
            }

            readings.audioBusy =
                ring_ >= 0 || localVoice.Busy() || usb_.streams.Running() || card_.Busy();
            readings.volume = speaker.volume.load();
            readings.oled = bus_.Oled();
            readings.imu = bus_.Imu();
            Readings::Peak(readings.delta, bus_.MotionDelta());
            readings.light = int(lights_.mode);
            lights_.timer = usb_.alarms.Seconds(now) > 0;
            lights_.error = wifi_.Station() && !online_ && now - boot_ > 12000 &&
                            lights_.mode == LightMode::Status;
            auto color = LightColor(now, pose, lights_);
            if (ring_ >= 0 && lights_.mode != LightMode::Off)
                color = Pulse({24, 17, 0}, now, 900, 14);
            else if (now < light_test_) {
                int ms = int(light_test_ - now);
                color = ms > 2000 ? Rgb{22, 0, 0} : ms > 1000 ? Rgb{0, 22, 0} : Rgb{0, 0, 22};
            }
            const int brightness = Config()[Options::Brightness];
            onboard_.Show(usb_.onboard ? color.Scale(brightness) : Rgb{});
            if (mirror_) {
                const bool priority = ring_ >= 0 || now < light_test_;
                auto output = priority ? color : Strip::Color(externalColor.load(), color, now);
                case_led_.Show(output.Scale(brightness));
            }

            Paint(pose, now);
            vTaskDelayUntil(&start, pdMS_TO_TICKS(50));
        }
    }
};
}  // namespace pip
extern "C" void app_main() {
    if (nvs_flash_init() != ESP_OK) {
        ESP_LOGE("PiP", "Cannot open device storage. Saved settings were left untouched.");
        return;
    }
    static pip::Pet pet;
    pet.Run();
}
