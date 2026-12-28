#pragma once
#include <esp_random.h>
#include <cJSON.h>
#include <atomic>
#include <memory>
#include <mutex>
#include "config.h"
#include "playback.h"
#include "playlist.h"

namespace pip {
class Streams {
public:
    enum class State { Stopped, Opening, Playing, Finished, Network, Link, Audio, Memory, Empty };
    static constexpr int First = Playlist::Limit;
    std::atomic<int> requested{-1};
    std::atomic<bool> voice{true}, paused{false};
    std::atomic<State> state{State::Stopped};
    bool Running() const {
        auto s = state.load();
        return s == State::Opening || s == State::Playing;
    }
    void Init() {
        for (int i = 0; i < Playlist::Limit; i++) {
            StreamTrack slot;
            if (LoadRecord(Key(i), slot) && !slot.title[StreamTrack::TitleLimit] &&
                !slot.url[StreamTrack::LinkLimit] && StreamTrack::Title(slot.title) &&
                StreamTrack::Link(slot.url))
                list_.slots[i] = slot;
        }
        int32_t v = 1;
        if (LoadRecord("streamVoice", v) && v >= 0 && v <= 7) {
            voice = v & 1;
            order_ = v / 2;
        }
    }
    const char* Preferences(int useVoice, int order) {
        if (useVoice < 0 || useVoice > 1 || order < 0 || order > 3)
            return "invalid music options";
        int32_t v = useVoice + order * 2;
        if (!SaveRecord("streamVoice", v))
            return "storage full";
        voice = useVoice;
        order_ = order;
        return "ok";
    }
    const char* Store(int i, const char* title, const char* url) {
        if (i < 0 || i >= Playlist::Limit)
            return "invalid slot";
        StreamTrack item;
        if (title && (!url || !item.Assign(title, url)))
            return "check title and HTTPS link";
        std::lock_guard guard(lock_);
        if (Running() || requested >= 0)
            return "stop streaming before editing";
        if (title) {
            if (!SaveRecord(Key(i), item))
                return "storage full";
        } else if (list_.Has(i)) {
            nvs_handle_t handle;
            if (nvs_open("pip", NVS_READWRITE, &handle) != ESP_OK)
                return "storage error";
            auto err = nvs_erase_key(handle, Key(i));
            bool ok =
                (err == ESP_OK || err == ESP_ERR_NVS_NOT_FOUND) && nvs_commit(handle) == ESP_OK;
            nvs_close(handle);
            if (!ok)
                return "could not remove track";
        }
        list_.slots[i] = item;
        state = State::Stopped;
        return "ok";
    }
    bool Available(int i) {
        std::lock_guard guard(lock_);
        return i == First ? list_.Find(-1, Order::All, 0, 0) >= 0 : list_.Has(i);
    }
    void Report(cJSON* root) {
        auto obj = cJSON_AddObjectToObject(root, "stream");
        cJSON_AddNumberToObject(obj, "state", int(state.load()));
        cJSON_AddNumberToObject(obj, "index", Running() ? index_.load() : -1);
        cJSON_AddNumberToObject(obj, "seconds", seconds_.load());
        cJSON_AddBoolToObject(obj, "paused", paused.load());
        cJSON_AddBoolToObject(obj, "voice", voice.load());
        cJSON_AddNumberToObject(obj, "order", order_.load());
        auto titles = cJSON_AddArrayToObject(obj, "titles");
        std::lock_guard guard(lock_);
        for (auto& item : list_.slots)
            cJSON_AddItemToArray(titles, cJSON_CreateString(item.title));
    }
    void Title(char* dest, size_t n) {
        std::lock_guard guard(lock_);
        int at = index_;
        snprintf(dest, n, "%s", list_.Has(at) ? list_.slots[at].title : "");
    }
    void Jump(int step) {
        if (Running()) {
            jump_ = step;
            paused = false;
        }
    }
    void Stop() {
        requested = -1;
        Jump(-2);
    }
    void Pause() {
        if (Running())
            paused = !paused;
    }
    void Start(int slot) {
        std::lock_guard guard(lock_);
        if (Running()) {
            if (list_.Has(slot))
                Jump(100 + slot);
            return;
        }
        if (slot == First)
            slot = list_.Find(-1, Order::All, 0, 0);
        if (!list_.Has(slot)) {
            state = State::Empty;
            return;
        }
        paused = false;
        jump_ = 0;
        seconds_ = 0;
        index_ = slot;
        state = State::Opening;
        if (xTaskCreate(
                [](void* p) {
                    auto self = static_cast<Streams*>(p);
                    State final = self->Run();
                    self->paused = false;
                    self->index_ = -1;
                    self->state = final;
                    vTaskDelete(nullptr);
                },
                "pip-stream", 14336, this, 3, nullptr) != pdPASS)
            state = State::Memory;
    }

private:
    Playlist list_;
    std::mutex lock_;
    std::atomic<int> index_{-1}, jump_{0}, seconds_{0}, order_{0};
    static const char* Key(int n) {
        constexpr const char* keys[] = {"song0", "song1", "song2", "song3", "song4", "song5"};
        return keys[n];
    }
    State Fetch(Http& http, const char* url) {
        http.SetTimeout(6500);
        http.SetHeader("Accept-Encoding", "identity");
        if (!http.Open("GET", url))
            return State::Network;
        if (jump_)
            return State::Stopped;
        auto status = http.GetStatusCode();
        if (!status)
            return State::Network;
        if (*status != 200)
            return State::Link;
        auto type = http.GetResponseHeader("content-type");
        if (type.find("text/") == 0 || type.find("application/json") == 0)
            return State::Link;
        StreamWindow source(http, jump_);
        if (!source.Allocated())
            return State::Memory;
        Playback output(paused, jump_);
        bool ok = output.Stream(source, seconds_, [this] { state = State::Playing; });
        return ok ? State::Finished : source.failed ? State::Network : State::Audio;
    }
    State Run() {
        int i = index_;
        while (i >= 0 && list_.Has(i)) {
            state = State::Opening;
            index_ = i;
            seconds_ = 0;
            State result = State::Stopped;
            if (!jump_) {
                auto http = Board::GetInstance().GetNetwork()->CreateHttp();
                if (!http)
                    return State::Memory;
                result = Fetch(*http, list_.slots[i].url);
                http->Close();
            }
            int cmd = jump_.exchange(0);
            if (cmd == -2)
                return State::Stopped;
            if (!cmd && result != State::Finished)
                return result;
            i = cmd >= 100 ? cmd - 100 : list_.Find(i, Order(order_.load()), cmd, esp_random());
        }
        return State::Finished;
    }
};
}  // namespace pip
