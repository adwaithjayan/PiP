#pragma once
#include <driver/usb_serial_jtag.h>
#include <driver/usb_serial_jtag_vfs.h>
#include <esp_heap_caps.h>
#include <esp_wifi.h>
#include <cJSON.h>
#include <sys/time.h>
#include <atomic>
#include "alarm_service.h"
#include "config.h"
#include "media.h"
#include "preferences.h"
#include "settings.h"
#include "streaming.h"
#include "strip.h"
#include "voice.h"

namespace pip {
enum Control : unsigned {
    CyclePage = 1 << 12,
    Home = 1 << 13,
    ClockPage = 1 << 14,
    WeatherPage = 1 << 15,
    Offline = 1 << 16,
    Train = 1 << 17,
    Forget = 1 << 18,
    Music = 1 << 19,
    PadTalk = 1 << 20,
    TestDisplay = 1 << 21,
    TestLight = 1 << 22,
    TestSpeaker = 1 << 23,
    CheckCard = 1 << 24,
    MakeFolders = 1 << 25,
    RecordTake = 1 << 26,
    CancelTeach = 1 << 27,
    GoOnline = 1 << 28,
    OpenWifi = 1 << 29
};
// The USB task takes peaks between polls. Audio and I2C stay in their owning tasks.
struct Readings {
    std::atomic<int> mic{-1}, delta{0}, touch{0}, oled{0}, card{0}, total{-1}, space{-1}, volume{0},
        light{0};
    std::atomic<unsigned> samples{0}, clipping{0};
    std::atomic<bool> caseReady{false};
    std::atomic<bool> imu{false}, online{false}, audioBusy{false};
    static void Peak(std::atomic<int>& field, int value) {
        int prev = field.load();
        while (value > prev && !field.compare_exchange_weak(prev, value)) {
        }
    }
};
inline Readings readings;
inline std::atomic<uint32_t> externalColor{Strip::Follow};
inline bool SetExternalColor(uint32_t color) {
    if (color >= Strip::Invalid || !readings.caseReady)
        return false;
    externalColor = color;
    return true;
}
class Usb {
public:
    Streams streams;
    std::atomic<bool> onboard{true}, streaming{false};
    AlarmService alarms;
    std::atomic<unsigned> actions{0};
    std::atomic<bool> local{false}, ready{false};
    std::atomic<int> cue{-1};
    void Start(bool offline, Card& card) {
        card_ = &card;
        card_->Init();
        alarms.Init();
        streams.Init();
        Switches prefs;
        if (LoadRecord("switches", prefs) && prefs.Valid()) {
            onboard = prefs.onboard;
            streaming = prefs.streaming;
        }
        local = offline;
        if (!usb_serial_jtag_is_driver_installed()) {
            usb_serial_jtag_driver_config_t cfg = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
            cfg.rx_buffer_size = 2048;
            cfg.tx_buffer_size = 4096;
            if (usb_serial_jtag_driver_install(&cfg) != ESP_OK)
                return;
        }
        usb_serial_jtag_vfs_use_driver();
        xTaskCreate([](void* p) { static_cast<Usb*>(p)->Loop(); }, "pip-usb", 12288, this, 2,
                    nullptr);
    }

private:
    std::mutex settings_lock_;
    Card* card_ = nullptr;
    int start_ = -1;
    bool changed_ = false;
    Listening listening_ = MicMode();
    Profile saved_{};
    void Reply(const char* result, int id, char* mobile = nullptr, size_t cap = 0) {
        auto root = cJSON_CreateObject();
        if (!root)
            return;
        cJSON_AddStringToObject(root, "result", result);
        cJSON_AddStringToObject(root, "device", "pip-s3-zero");
        cJSON_AddStringToObject(root, "version", "1.5.0-beta.3");
        cJSON_AddNumberToObject(root, "id", id);
        cJSON_AddNumberToObject(root, "schema", Profile::Schema);
        cJSON_AddBoolToObject(root, "local", local.load());
        cJSON_AddBoolToObject(root, "ready", ready.load());
        cJSON_AddBoolToObject(root, "pending", changed_);
        cJSON_AddBoolToObject(root, "trained", PersonalVoice().Ready());
        cJSON_AddNumberToObject(root, "step", PersonalVoice().Step());
        cJSON_AddNumberToObject(root, "frames", PersonalVoice().Frames());
        cJSON_AddStringToObject(root, "takeNote", PersonalVoice().Note());
        cJSON_AddBoolToObject(root, "onboard", onboard.load());
        cJSON_AddBoolToObject(root, "streaming", streaming.load());
        cJSON_AddBoolToObject(root, "manual", bool(listening_.manual));
        cJSON_AddBoolToObject(root, "manualActive", bool(MicMode().manual));
        cJSON_AddBoolToObject(root, "filter", bool(listening_.filter));
        cJSON_AddBoolToObject(
            root, "micPending",
            listening_.manual != MicMode().manual || listening_.filter != MicMode().filter);
        auto pins = cJSON_AddArrayToObject(root, "config");
        Profile cfg = changed_ ? saved_ : Active();
        if (!changed_)
            cfg.pins.values[Options::Extra] =
                Settings("pip").GetBool("case_led", cfg.pins[Options::Extra]);
        for (auto v : cfg.pins.values)
            cJSON_AddItemToArray(pins, cJSON_CreateNumber(v));
        auto profile = cJSON_AddObjectToObject(root, "profile");
        cJSON_AddStringToObject(profile, "name", cfg.name);
#define PIP_FIELD(key, initial, low, high) cJSON_AddNumberToObject(profile, #key, cfg.key);
#include "profile_fields.inc"
#undef PIP_FIELD
        if (mobile) {
            if (!cJSON_PrintPreallocated(root, mobile, cap, false))
                mobile[0] = 0;
            cJSON_Delete(root);
            return;
        }
        auto live = cJSON_AddObjectToObject(root, "live");
        cJSON_AddNumberToObject(live, "oled", readings.oled.load());
        cJSON_AddBoolToObject(live, "imu", readings.imu.load());
        cJSON_AddNumberToObject(live, "delta", readings.delta.exchange(0));
        cJSON_AddBoolToObject(live, "external", readings.caseReady.load());
        cJSON_AddNumberToObject(live, "strip", externalColor.load());
        cJSON_AddNumberToObject(live, "samples", readings.samples.exchange(0));
        cJSON_AddNumberToObject(live, "clipping", readings.clipping.exchange(0));
        cJSON_AddNumberToObject(live, "mic", readings.mic.exchange(-1));
        cJSON_AddNumberToObject(live, "touch", readings.touch.exchange(0));
        cJSON_AddNumberToObject(live, "volume", readings.volume.load());
        cJSON_AddNumberToObject(live, "light", readings.light.load());
        cJSON_AddNumberToObject(live, "card", readings.card.load());
        cJSON_AddNumberToObject(live, "total", readings.total.load());
        cJSON_AddNumberToObject(live, "free", readings.space.load());
        cJSON_AddBoolToObject(live, "sd", Config()[Options::Sd]);
        cJSON_AddBoolToObject(live, "busy", readings.audioBusy.load());
        cJSON_AddNumberToObject(live, "heap",
                                heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
        cJSON_AddNumberToObject(live, "psram", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
        wifi_ap_record_t ap{};
        if (readings.online && esp_wifi_sta_get_ap_info(&ap) == ESP_OK)
            cJSON_AddNumberToObject(live, "rssi", ap.rssi);
        card_->Report(root, start_);
        start_ = -1;
        alarms.Report(root);
        streams.Report(root);
        char line[4096] = "\n@PIP ";
        if (cJSON_PrintPreallocated(root, line + 6, sizeof(line) - 8, false)) {
            size_t size = strlen(line);
            line[size++] = '\n';
            usb_serial_jtag_write_bytes(line, size, pdMS_TO_TICKS(300));
        }
        cJSON_Delete(root);
    }
    static bool Integer(cJSON* v) {
        return cJSON_IsNumber(v) && double(v->valueint) == v->valuedouble;
    }
    const char* Save(cJSON* root, bool phone = false) {
        auto schema = cJSON_GetObjectItemCaseSensitive(root, "schema");
        if (!Integer(schema) || schema->valueint != Profile::Schema)
            return "unsupported settings schema";
        auto values = cJSON_GetObjectItemCaseSensitive(root, "config");
        if (!cJSON_IsArray(values) || cJSON_GetArraySize(values) != Options::Count)
            return "layout size";
        Profile c;
        for (int i = 0; i < Options::Count; i++) {
            auto v = cJSON_GetArrayItem(values, i);
            if (!Integer(v))
                return "integer required";
            c.pins.values[i] = v->valueint;
        }
        auto profile = cJSON_GetObjectItemCaseSensitive(root, "profile");
        auto name = cJSON_GetObjectItemCaseSensitive(profile, "name");
        if (!cJSON_IsString(name) || !Profile::Allowed(name->valuestring))
            return "invalid assistant name";
        std::strcpy(c.name, name->valuestring);
#define PIP_FIELD(key, initial, low, high)                        \
    {                                                             \
        auto v = cJSON_GetObjectItemCaseSensitive(profile, #key); \
        if (!Integer(v))                                          \
            return "missing " #key;                               \
        c.key = v->valueint;                                      \
    }
#include "profile_fields.inc"
#undef PIP_FIELD
        if (!c.Valid())
            return "unsafe pin map or calibration";
        if (phone) {
            auto old = changed_ ? saved_ : Active();
            for (int i = 0; i < 18; i++)
                if (c.pins[i] != old.pins[i])
                    return "pin changes need USB";
        }
        if (!SaveRecord("profile2", c))
            return "storage error";
        Settings("pip", true).SetBool("case_led", c.pins[Options::Extra]);
        saved_ = c;
        changed_ = true;
        return "saved";
    }
    const char* Handle(cJSON* root) {
        auto field = cJSON_GetObjectItemCaseSensitive(root, "cmd");
        if (!cJSON_IsString(field))
            return "bad request";
        std::string_view cmd = field->valuestring;
        if (cmd == "read")
            return "ok";
        if (cmd == "save")
            return Save(root);
        auto number = [&](const char* key) {
            auto field = cJSON_GetObjectItemCaseSensitive(root, key);
            return Integer(field) ? field->valueint : -1;
        };
        if (cmd == "strip") {
            auto color = cJSON_GetObjectItemCaseSensitive(root, "color");
            if (!cJSON_IsString(color))
                return "missing colour";
            return SetExternalColor(Strip::Parse(color->valuestring))
                       ? "ok"
                       : "enable the external LED strip first or check the colour";
        }
        if (cmd == "micMode") {
            Listening choice{number("manual"), number("filter")};
            if (!choice.Valid() || !SaveRecord("micMode", choice))
                return "could not save microphone mode";
            listening_ = choice;
            return "ok";
        }
        if (cmd == "wifi") {
            auto name = cJSON_GetObjectItemCaseSensitive(root, "ssidHex");
            auto key = cJSON_GetObjectItemCaseSensitive(root, "passHex");
            NetworkChoice choice{};
            if (!cJSON_IsString(name) || !cJSON_IsString(key) ||
                !choice.Set(name->valuestring, key->valuestring))
                return "check the Wi-Fi name and password length";
            return SaveRecord("nextWifi", choice) ? "ok" : "storage error";
        }
        if (cmd == "switches") {
            Switches prefs{number("onboard"), number("streaming")};
            if (!prefs.Valid() || !SaveRecord("switches", prefs))
                return "could not save switches";
            onboard = prefs.onboard;
            streaming = prefs.streaming;
            if (!streaming)
                streams.Stop();
            return "ok";
        }
        if (cmd == "streamSave") {
            auto title = cJSON_GetObjectItemCaseSensitive(root, "title");
            auto url = cJSON_GetObjectItemCaseSensitive(root, "url");
            if (!cJSON_IsString(title) || !cJSON_IsString(url))
                return "title and HTTPS link required";
            return streams.Store(number("slot"), title->valuestring, url->valuestring);
        }
        if (cmd == "streamErase")
            return streams.Store(number("slot"), nullptr, nullptr);
        if (cmd == "streamOptions")
            return streams.Preferences(number("voice"), number("order"));
        if (cmd == "streamStop") {
            streams.Stop();
            return "ok";
        }
        if (cmd == "streamPlay") {
            if (!streaming)
                return "enable Wi-Fi playback in My music";
            int slot = number("slot");
            if (local || !ready || PersonalVoice().Step() ||
                (readings.audioBusy && !streams.Running()))
                return "connect to Wi-Fi and wait for idle";
            if (!streams.Available(slot))
                return "empty track";
            streams.requested = slot;
            return "ok";
        }
        if (cmd == "streamPause" || cmd == "streamPrev" || cmd == "streamNext") {
            if (!streams.Running())
                return "start a stream first";
            if (cmd == "streamPause")
                streams.Pause();
            else
                streams.Jump(cmd == "streamNext" ? 1 : -1);
            return "ok";
        }
        using Request = AlarmClock::Command;
        if (cmd == "alarmSave") {
            Alarm a{number("enabled"), number("minute"), number("days"), number("source")};
            auto index = cJSON_GetObjectItemCaseSensitive(root, "index");
            bool keep = a.source == 2 && !index;
            if (a.source == 2 && !keep &&
                !card_->Lookup(number("index"), number("revision"), a.track))
                return "rescan the card and select the track again";
            return alarms.Save(number("slot"), a, keep);
        }
        if (cmd == "alarmTest") {
            int slot = number("slot");
            if (slot < 0 || slot >= AlarmClock::Count)
                return "invalid slot";
            if (readings.audioBusy || (!local && !ready))
                return "wait until PiP is idle";
            return alarms.Command(Request(int(Request::Test1) + slot));
        }
        if (cmd == "snooze")
            return alarms.Command(Request::Snooze);
        if (cmd == "dismiss")
            return alarms.Command(Request::Stop);
        if (cmd == "cancelSnooze")
            return alarms.Command(Request::Cancel);
        if (cmd == "sound") {
            SoundSettings cfg{number("order"), number("style"), number("gain"), number("custom")};
            if (!cfg.Valid())
                return "invalid sound settings";
            return card_->Save(cfg) ? "ok" : "storage error";
        }
        if (cmd == "list") {
            int first = number("start");
            if (first < 0 || first >= Library::Limit)
                return "invalid page";
            start_ = first;
            return "ok";
        }
        if (cmd == "cue") {
            int index = number("index");
            if (index < 0 || index >= int(Cue::Count))
                return "invalid sound";
            if (!local || !Active().effects || readings.audioBusy || card_->Busy())
                return "enable sounds and use idle pet-only mode";
            cue = index;
            return "ok";
        }
        if (cmd == "play") {
            if (!local || !Config()[Options::Sd])
                return "enable SD and use pet-only mode";
            bool playing = card_->Playing();
            if (!playing && (readings.audioBusy || card_->Busy()))
                return "audio or card in use";
            if (!card_->Select(number("index"), number("revision")))
                return "scan the card again";
            if (!playing)
                actions.fetch_or(Music);
            return "ok";
        }
        if (cmd == "pause" || cmd == "prev" || cmd == "next" || cmd == "stop") {
            if (!local || !card_->Playing())
                return "start a track first";
            if (cmd == "pause")
                card_->Pause();
            else
                card_->Jump(cmd == "prev" ? -1 : cmd == "next" ? 1 : -2);
            return "ok";
        }
        if (cmd == "sync") {
            auto v = cJSON_GetObjectItemCaseSensitive(root, "utc");
            if (!cJSON_IsNumber(v) || v->valuedouble < 1700000000 || v->valuedouble > 4102444800.)
                return "bad time";
            timeval tv{static_cast<time_t>(v->valuedouble), 0};
            return settimeofday(&tv, nullptr) == 0 ? "ok" : "clock error";
        }
        if (cmd == "record") {
            if (!PersonalVoice().Step() || PersonalVoice().Frames() >= 0)
                return "choose Teach and wait for the prompt";
            actions.fetch_or(RecordTake);
        } else if (cmd == "cancelTeach")
            actions.fetch_or(CancelTeach);
        else if (cmd == "online") {
            if (!local || changed_ || readings.audioBusy)
                return "stop playback and apply pending settings first";
            actions.fetch_or(GoOnline);
        } else if (cmd == "setup") {
            if (local || !ready || readings.audioBusy || PersonalVoice().Step())
                return "wait for online idle";
            actions.fetch_or(OpenWifi);
        } else if (cmd == "clock")
            actions.fetch_or(ClockPage);
        else if (cmd == "weather")
            actions.fetch_or(WeatherPage);
        else if (cmd == "face")
            actions.fetch_or(Home);
        else if (cmd == "pet")
            actions.fetch_or(Offline);
        else if (cmd == "train") {
            if (MicMode().manual)
                return "disable Talk only and restart before training";
            if (!ready || local)
                return "pair and wait for idle";
            actions.fetch_or(Train);
        } else if (cmd == "forget")
            actions.fetch_or(Forget);
        else if (cmd == "display")
            actions.fetch_or(TestDisplay);
        else if (cmd == "led")
            actions.fetch_or(TestLight);
        else if (cmd == "mic" || cmd == "speaker") {
            if (!local || readings.audioBusy)
                return "use idle pet-only mode for audio tests";
            actions.fetch_or(cmd == "mic" ? unsigned(MicTest) : unsigned(TestSpeaker));
        } else if (cmd == "check" || cmd == "prepare" || cmd == "music") {
            if (!local || !Config()[Options::Sd])
                return "enable SD and use pet-only mode";
            if (readings.audioBusy && !(cmd == "music" && readings.card == 1))
                return "audio or card in use";
            actions.fetch_or(cmd == "check" ? CheckCard : cmd == "prepare" ? MakeFolders : Music);
        } else
            return "unknown action";
        return "ok";
    }

public:
    // Only the password-protected setup AP can call this restricted endpoint.
    bool Mobile(const char* input, char* out, size_t cap) {
        std::lock_guard guard(settings_lock_);
        int depth = 0;
        for (auto p = input; *p; p++) {
            if (*p == '[' || *p == '{')
                depth++;
            if (*p == ']' || *p == '}')
                depth--;
            if (depth < 0 || depth > 3 || *p == 92)
                return false;
        }
        auto json = cJSON_ParseWithOpts(input, nullptr, true);
        auto field = cJSON_GetObjectItemCaseSensitive(json, "cmd");
        std::string_view cmd = cJSON_IsString(field) ? field->valuestring : "";
        const char* result = cmd == "read"   ? "ok"
                             : cmd == "save" ? Save(json, true)
                             : (cmd == "switches" || cmd == "micMode" || cmd == "strip")
                                 ? Handle(json)
                                 : "USB required";
        Reply(result, 0, out, cap);
        cJSON_Delete(json);
        return *out != 0;
    }

private:
    void Loop() {
        char line[1024];
        size_t used = 0;
        bool overflow = false;
        for (;;) {
            char bytes[64];
            int n = usb_serial_jtag_read_bytes(bytes, sizeof(bytes), pdMS_TO_TICKS(200));
            for (int i = 0; i < n; i++) {
                char c = bytes[i];
                if (c == '\r')
                    continue;
                if (c != '\n') {
                    if (used < sizeof(line) - 1)
                        line[used++] = c;
                    else
                        overflow = true;
                    continue;
                }
                line[used] = 0;
                if (!overflow && used > 5 && !memcmp(line, "@PIP ", 5)) {
                    int depth = 0;
                    bool safe = true;
                    for (size_t j = 5; j < used; j++) {
                        if (line[j] == '[' || line[j] == '{')
                            ++depth;
                        if (line[j] == ']' || line[j] == '}')
                            --depth;
                        if (depth > 3 || depth < 0 || line[j] == '\\' || line[j] == 0)
                            safe = false;
                    }
                    auto json = safe ? cJSON_ParseWithOpts(line + 5, nullptr, true) : nullptr;
                    auto id = cJSON_GetObjectItemCaseSensitive(json, "id");
                    if (Integer(id)) {
                        std::lock_guard guard(settings_lock_);
                        Reply(Handle(json), id->valueint);
                    }
                    cJSON_Delete(json);
                }
                used = 0;
                overflow = false;
            }
        }
    }
};
}  // namespace pip
