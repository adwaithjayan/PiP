#pragma once
#include <esp_ae_rate_cvt.h>
#include <esp_mp3_dec.h>
#include <atomic>
#include <vector>
#include "application.h"
#include "sounds.h"
#include "stream_reader.h"

namespace pip {
// All decoding, resampling and I2S writes run on the active audio worker.
class Playback {
    esp_ae_rate_cvt_handle_t cvt_ = nullptr;
    void* decoder_ = nullptr;
    std::vector<int16_t> pcm_, converted_, block_;
    std::vector<uint8_t> encoded_;
    int hz_ = 0;
    bool Output(int16_t* data, size_t count, int gain) {
        auto& service = Application::GetInstance().GetAudioService();
        auto* codec = Board::GetInstance().GetAudioCodec();
        while (count) {
            if (!Continue())
                return false;
            auto chunk = std::min<size_t>(480, count);
            block_.resize(chunk);
            for (size_t i = 0; i < chunk; ++i)
                block_[i] = int(data[i]) * gain / 100;
            service.KeepOutputAlive();
            codec->OutputData(block_);
            written += chunk;
            data += chunk;
            count -= chunk;
        }
        return true;
    }
    bool Convert(size_t count, int channels, int rate, int gain) {
        auto mono = Mono(pcm_.data(), count, channels);
        if (!mono || !AudioRate(rate) || (hz_ && hz_ != rate))
            return false;
        hz_ = rate;
        if (rate == 24000)
            return Output(pcm_.data(), mono, gain);
        if (!cvt_) {
            esp_ae_rate_cvt_cfg_t cfg{};
            cfg.src_rate = rate;
            cfg.dest_rate = 24000;
            cfg.channel = 1;
            cfg.bits_per_sample = 16;
            cfg.complexity = 2;
            cfg.perf_type = ESP_AE_RATE_CVT_PERF_TYPE_SPEED;
            if (esp_ae_rate_cvt_open(&cfg, &cvt_) != ESP_AE_ERR_OK || !cvt_)
                return false;
        }
        uint32_t out = 0;
        if (esp_ae_rate_cvt_get_max_out_sample_num(cvt_, mono, &out) != ESP_AE_ERR_OK || !out ||
            out > 4096)
            return false;
        converted_.resize(out);
        if (esp_ae_rate_cvt_process(cvt_, (esp_ae_sample_t)pcm_.data(), mono,
                                    (esp_ae_sample_t)converted_.data(), &out) != ESP_AE_ERR_OK ||
            out > converted_.size())
            return false;
        return Output(converted_.data(), out, gain);
    }
    bool online_ = false;
    bool Continue() {
        while (paused_ && jump_ == 0)
            vTaskDelay(pdMS_TO_TICKS(30));
        if (online_) {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() != kDeviceStateIdle || !app.GetAudioService().IsPlaybackIdle())
                return false;
        }
        return jump_ == 0;
    }
    std::atomic<bool>& paused_;
    std::atomic<int>& jump_;

public:
    uint32_t written = 0;
    Playback(std::atomic<bool>& paused, std::atomic<int>& jump)
        : pcm_(2304), paused_(paused), jump_(jump) {
        block_.reserve(480);
    }
    Playback(const Playback&) = delete;
    ~Playback() {
        if (cvt_)
            esp_ae_rate_cvt_close(cvt_);
        if (decoder_)
            esp_mp3_dec_close(decoder_);
    }
    bool Wav(FILE* f, int gain = 100, bool effect = false) {
        Wave wave;
        if (!wave.Open(f))
            return false;
        if (effect)
            wave.remaining = std::min<uint32_t>(wave.remaining, wave.rate * wave.channels * 2);
        while (wave.remaining && Continue()) {
            size_t bytes = std::min<uint32_t>(wave.remaining, 960 * wave.channels);
            if (fread(pcm_.data(), 1, bytes, f) != bytes ||
                !Convert(bytes / 2, wave.channels, wave.rate, gain))
                return false;
            wave.remaining -= bytes;
        }
        return written > 0;
    }

private:
    bool Decode(int bytes, int rate, esp_audio_dec_info_t& info) {
        esp_audio_dec_in_raw_t raw{};
        raw.buffer = encoded_.data();
        raw.len = bytes;
        esp_audio_dec_out_frame_t out{};
        out.buffer = reinterpret_cast<uint8_t*>(pcm_.data());
        out.len = pcm_.size() * sizeof(int16_t);
        auto result = esp_mp3_dec_decode(decoder_, &raw, &out, &info);
        if (result != ESP_AUDIO_ERR_OK || raw.consumed != raw.len || out.decoded_size > out.len ||
            (out.decoded_size & 1))
            return false;
        if (out.decoded_size && (info.bits_per_sample != 16 || info.sample_rate != uint32_t(rate) ||
                                 !Convert(out.decoded_size / 2, info.channel, rate, 100)))
            return false;
        return true;
    }

public:
    bool Mp3(FILE* f) {
        Mp3Frames frames;
        if (!frames.Open(f) || esp_mp3_dec_open(nullptr, 0, &decoder_) != ESP_AUDIO_ERR_OK ||
            !decoder_)
            return false;
        encoded_.resize(Mp3Frames::Capacity);
        esp_audio_dec_info_t info{};
        while (Continue()) {
            int bytes = frames.Next(f, encoded_.data());
            if (bytes <= 0)
                return bytes == 0 && written > 0;
            if (!Decode(bytes, frames.rate, info))
                return false;
        }
        return false;
    }
    template <class Source, class Started>
    bool Stream(Source& source, std::atomic<int>& seconds, Started started) {
        bool starting = true;
        online_ = true;
        StreamReader<Source> frames(source);
        if (!frames.Open())
            return false;
        if (!frames.channels &&
            (esp_mp3_dec_open(nullptr, 0, &decoder_) != ESP_AUDIO_ERR_OK || !decoder_))
            return false;
        encoded_.resize(StreamReader<Source>::Capacity);
        esp_audio_dec_info_t info{};
        while (Continue()) {
            int bytes = frames.Next(encoded_.data());
            if (bytes <= 0)
                return bytes == 0 && written > 0;
            if (frames.channels) {
                memcpy(pcm_.data(), encoded_.data(), bytes);
                if (!Convert(bytes / 2, frames.channels, frames.rate, 100))
                    return false;
            } else if (!Decode(bytes, frames.rate, info))
                return false;
            if (written && starting) {
                started();
                starting = false;
            }
            seconds = written / 24000;
        }
        return false;
    }
    void Effect(Cue cue, const SoundSettings& prefs) {
        Chirp synth;
        for (int i = 0; i < Chirp::Length(cue); i += 480) {
            int n = std::min(480, Chirp::Length(cue) - i);
            for (int j = 0; j < n; j++)
                pcm_[j] = synth.Sample(cue, i + j, prefs.style);
            if (!Output(pcm_.data(), n, prefs.gain))
                break;
        }
    }
};
}  // namespace pip
