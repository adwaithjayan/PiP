#pragma once
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <atomic>
#include <memory>
#include <new>
#include "config.h"
#include "wake.h"
namespace pip {
class Voice {
    VoiceKey key_{}, draft_{};
    Segment input_;
    std::unique_ptr<int16_t[]> take_;
    std::atomic<int> frames_{-1};
    std::atomic<const char*> note_{""};
    int64_t stop_ = 0;
    QueueHandle_t queue_ = nullptr;
    std::atomic<bool> active_{false};
    std::atomic<int> step_{0};
    std::atomic<bool> ready_{false};
    int64_t deadline_ = 0, quiet_ = 0;

public:
    void Init() {
        queue_ = xQueueCreate(24, 160 * sizeof(int16_t));
        ready_ = queue_ && LoadRecord("phrase1", key_) && key_.Valid();
    }
    void Offer(const int16_t* data, size_t count) {
        if (active_.load() && count == 160)
            xQueueSend(queue_, data, 0);
    }
    int Step() const { return step_.load(); }
    bool Ready() const { return ready_.load(); }
    int Frames() const { return frames_; }
    const char* Note() const { return note_.load(); }
    void Cancel() {
        active_ = false;
        step_ = 0;
        frames_ = -1;
        take_.reset();
        input_.Reset();
        if (queue_)
            xQueueReset(queue_);
    }
    bool Record(int64_t now) {
        if (!step_ || frames_ >= 0)
            return false;
        if (!take_)
            take_.reset(new (std::nothrow) int16_t[Segment::Take * 160]());
        if (!take_) {
            note_ = "LOW MEMORY";
            return false;
        }
        input_.Reset();
        xQueueReset(queue_);
        frames_ = 0;
        quiet_ = now + 150;
        stop_ = now + 3700;
        deadline_ = now + 60000;
        note_ = "SPEAK NOW";
        return true;
    }
    bool Train(int64_t now) {
        if (!queue_)
            return false;
        Cancel();
        note_ = "TAP TO RECORD";
        step_ = 1;
        quiet_ = now + 800;
        deadline_ = now + 60000;
        return true;
    }
    bool Clear() {
        ready_ = false;
        Cancel();
        note_ = "";
        nvs_handle_t h;
        if (nvs_open("pip", NVS_READWRITE, &h) != ESP_OK)
            return false;
        auto result = nvs_erase_key(h, "phrase1");
        bool ok = (result == ESP_OK || result == ESP_ERR_NVS_NOT_FOUND) && nvs_commit(h) == ESP_OK;
        nvs_close(h);
        return ok;
    }
    // Invoked by the pet task, never from the audio callback.
    const char* Poll(int64_t now, bool idle, bool& matched) {
        if (!queue_)
            return nullptr;
        if (step_ && (now >= deadline_ || !idle)) {
            Cancel();
            note_ = "TRAINING STOPPED";
            return Note();
        }
        if (step_ && frames_ >= 0 && now >= stop_) {
            frames_ = -1;
            note_ = "NO MIC DATA - RETRY";
        }
        bool run = (step_ ? frames_ >= 0 : ready_.load()) && idle && now >= quiet_;
        if (!run) {
            if (active_.exchange(false)) {
                xQueueReset(queue_);
                input_.Reset();
            }
            return nullptr;
        }
        active_ = true;
        int16_t block[160];
        Signature sig;
        for (int i = 0; i < 12 && xQueueReceive(queue_, block, 0); i++) {
            int step = step_.load();
            if (step) {
                int at = frames_.load();
                if (at < 0 || at >= Segment::Take)
                    break;
                std::memcpy(take_.get() + 160 * at, block, sizeof(block));
                if (++frames_ < Segment::Take)
                    continue;
                active_ = false;
                frames_ = -1;
                bool ok = input_.Capture(take_.get(), sig);
                std::fill_n(take_.get(), Segment::Take * 160, 0);
                if (!ok) {
                    note_ = "SPEAK CLOSER - RETRY";
                    return Note();
                }
                if (step > 1 && VoiceKey::Distance(draft_.examples[0], sig) > 95) {
                    note_ = "REPEAT MORE CLOSELY";
                    return Note();
                }
                draft_.examples[step - 1] = sig;
                if (step < 3) {
                    step_ = step + 1;
                    note_ = "GOOD - TAP AGAIN";
                    return Note();
                }
                if (!SaveRecord("phrase1", draft_)) {
                    note_ = "SAVE FAILED";
                    return Note();
                }
                key_ = draft_;
                ready_ = true;
                Cancel();
                quiet_ = now + 1200;
                note_ = "WAKE SAVED";
                return Note();
            }
            if (!input_.Feed(block, sig))
                continue;
            if (ready_ && key_.Match(sig, Active().wake)) {
                matched = true;
                quiet_ = now + 2500;
                return "I HEARD YOU";
            }
        }
        return nullptr;
    }
};
inline Voice& PersonalVoice() {
    static Voice detector;
    return detector;
}
}  // namespace pip
