#pragma once
#include <atomic>
#include <driver/i2s_std.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include "command_keys.h"
#include "config.h"
#include "mic_filter.h"
#include "sound_burst.h"

namespace pip {
// USB can choose a training slot. Only a physical Action press can create
// a receive channel. The worker owns the channel and the temporary PCM.
class LocalVoice {
    enum Result {
        Idle,
        Starting,
        Listening,
        Good,
        Quiet,
        Overload,
        Failed,
        Aborted,
        Heard,
        TimedOut
    };
    std::atomic<int> result_{Idle}, request_{-1};
    std::atomic<bool> stop_{false};
    std::atomic<bool> game_{false};
    CommandKeys bank_;
    Signature sample_;
    VoiceKey draft_;
    int64_t deadline_ = 0;
    static constexpr const char* names_[] = {"voice2clock", "voice2pet", "voice2met",
                                             "voice2timer"};

    static void Wipe(void* ptr, size_t bytes) {
        volatile uint8_t* p = static_cast<volatile uint8_t*>(ptr);
        while (bytes--) *p++ = 0;
    }
    Result Capture() {
        constexpr size_t samples = Segment::Take * 160;
        const bool listen = game_.load();
        // The sound game only consumes levels from the current 10 ms DMA block.
        auto pcm = listen ? nullptr
                          : static_cast<int16_t*>(
                                heap_caps_calloc(samples, sizeof(int16_t), MALLOC_CAP_SPIRAM));
        if (!listen && !pcm) return Failed;
        i2s_chan_handle_t rx = nullptr;
        i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
        channel.dma_desc_num = 4;
        channel.dma_frame_num = 160;
        i2s_std_config_t cfg{};
        cfg.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(16000);
        cfg.slot_cfg =
            I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO);
        cfg.gpio_cfg.mclk = I2S_GPIO_UNUSED;
        cfg.gpio_cfg.bclk = Pin(3);
        cfg.gpio_cfg.ws = Pin(2);
        cfg.gpio_cfg.din = Pin(4);
        cfg.gpio_cfg.dout = I2S_GPIO_UNUSED;
        Result outcome = Failed;
        if (i2s_new_channel(&channel, nullptr, &rx) == ESP_OK &&
            i2s_channel_init_std_mode(rx, &cfg) == ESP_OK && i2s_channel_enable(rx) == ESP_OK) {
            MicFilter filter;
            SoundBurst detector;
            int32_t words[320]{};
            unsigned clipped = 0;
            gpio_set_pull_mode(Pin(4), GPIO_PULLDOWN_ONLY);
            int block = -28;  // Allow the INMP441 to start before showing the listening cue.
            const int64_t end = esp_timer_get_time() + (listen ? 10000000 : 3000000);
            const int limit = listen ? 970 : Segment::Take;
            for (; block < limit && !stop_ && esp_timer_get_time() < end; ++block) {
                if (block == (listen ? 30 : 0)) result_ = Listening;
                size_t received = 0;
                if (i2s_channel_read(rx, words, sizeof(words), &received, 100) != ESP_OK ||
                    received != sizeof(words))
                    break;
                if (block < 0) continue;
                int level = 0;
                for (int i = 0; i < 160; ++i) {
                    int16_t sample = filter.Process(words[2 * i], Active().micGain, true, clipped);
                    if (listen)
                        level += std::abs(int(sample));
                    else
                        pcm[160 * block + i] = sample;
                }
                if (listen && detector.Step(level / 160)) {
                    outcome = Heard;
                    break;
                }
            }
            i2s_channel_disable(rx);
            Wipe(words, sizeof(words));
            if (listen) {
                if (outcome != Heard && (block == limit || esp_timer_get_time() >= end))
                    outcome = TimedOut;
            } else if (block == Segment::Take && !stop_) {
                Segment segment;
                outcome = clipped > samples / 100         ? Overload
                          : segment.Capture(pcm, sample_) ? Good
                                                          : Quiet;
                Wipe(&segment, sizeof(segment));
            }
        }
        if (rx) i2s_del_channel(rx);
        if (pcm) {
            Wipe(pcm, samples * sizeof(int16_t));
            heap_caps_free(pcm);
        }
        return stop_ ? Aborted : outcome;
    }
    void ResetDraft() {
        slot = -1;
        taken = 0;
        draft_ = VoiceKey{};
    }
    void Forget(int index) {
        nvs_handle_t h;
        bool ok = false;
        if (nvs_open("pip", NVS_READWRITE, &h) == ESP_OK) {
            auto rc = nvs_erase_key(h, names_[index]);
            ok = (rc == ESP_OK || rc == ESP_ERR_NVS_NOT_FOUND) && nvs_commit(h) == ESP_OK;
            nvs_close(h);
        }
        if (ok) {
            bank_.keys[index] = VoiceKey{};
            mask.fetch_and(~(1 << index));
        }
        status = ok ? "REMOVED" : "STORAGE ERROR";
    }
    int Accept() {
        int target = slot;
        if (target < 0) {
            int id = bank_.Identify(sample_);
            static const char* labels[] = {"CLOCK", "PET MODE", "WEATHER", "FIVE MINUTES"};
            status = id < 0 ? "TRY AGAIN" : labels[id];
            return id;
        }
        if (!bank_.Consistent(target, draft_, taken, sample_)) {
            status = "REPEAT OR CHANGE";
            return -1;
        }
        draft_.examples[taken] = sample_;
        if (++taken < 3)
            status = "PRESS ACTION AGAIN";
        else {
            bool ok = SaveRecord(names_[target], draft_);
            if (ok) {
                bank_.keys[target] = draft_;
                mask.fetch_or(1 << target);
            }
            ResetDraft();
            status = ok ? "SAVED" : "STORAGE FULL";
        }
        return -1;
    }

public:
    std::atomic<int> mask{0}, slot{-1}, taken{0};
    std::atomic<const char*> status{"IDLE"};
    void Init() {
        for (int i = 0; i < CommandKeys::Count; ++i)
            if (LoadRecord(names_[i], bank_.keys[i]) && bank_.keys[i].Valid())
                mask.fetch_or(1 << i);
            else
                bank_.keys[i] = VoiceKey{};
    }
    bool Busy() const { return result_ != Idle; }
    static constexpr int SoundDetected = -2;
    bool GameRunning() const { return game_ && Busy(); }
    bool ActiveMic() const { return result_ == Listening; }
    bool Enabled() const { return mask != 0 || slot >= 0; }
    bool Request(int action) {
        int empty = -1;
        if (action < 0 || action > 8 || (Busy() && action != 8)) return false;
        return request_.compare_exchange_strong(empty, action);
    }
    // Run only in the main task. New samples are published by result_.
    int Poll(int64_t now, bool blocked, bool pressed, bool startGame = false) {
        int req = request_.exchange(-1);
        if (req >= 0) {
            ResetDraft();
            if (req == 8) {
                stop_ = true;
                status = "CANCELLED";
            } else if (req >= 4)
                Forget(req - 4);
            else if (!blocked && !Busy()) {
                slot = req;
                deadline_ = now + 90000;
                status = "PRESS ACTION";
            } else
                status = "BUSY";
            pressed = startGame = false;
        }
        int state = result_.load();
        if (state != Idle) {
            if (blocked) stop_ = true;
            if (state == Starting || state == Listening) return -1;
            int id = -1;
            if (stop_ || state == Aborted)
                status = "CANCELLED";
            else if (state == Heard) {
                status = "SOUND DETECTED";
                id = SoundDetected;
            } else if (state == TimedOut)
                status = "MIC OFF";
            else if (state == Good)
                id = Accept();
            else
                status = state == Quiet      ? "SPEAK CLEARLY"
                         : state == Overload ? "LOWER MIC GAIN"
                                             : "CHECK MIC";
            sample_ = Signature{};
            result_ = Idle;
            game_ = false;
            return id;
        }
        if (slot >= 0 && now >= deadline_) {
            ResetDraft();
            status = "TIMED OUT";
            return -1;
        }
        if ((pressed && Enabled()) || (startGame && slot < 0)) {
            if (blocked) {
                status = "BUSY";
                return -1;
            }
            game_ = startGame;
            stop_ = false;
            result_ = Starting;
            deadline_ = now + 90000;
            status = startGame ? "SOUND PLAY" : "STARTING";
            auto run = [](void* p) {
                auto& voice = *static_cast<LocalVoice*>(p);
                auto result = voice.Capture();
                voice.result_ = result;
                vTaskDelete(nullptr);
            };
            if (xTaskCreate(run, "pip-sample", 12288, this, 3, nullptr) != pdPASS) result_ = Failed;
        }
        return -1;
    }
};
inline LocalVoice localVoice;
}  // namespace pip
