#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
namespace pip {
// Experimental, speaker-dependent phrase spotting. A clip becomes a set
// of log spectral envelopes. Neither PCM nor a transcript is persisted.
struct Signature {
    static constexpr int Steps = 24, Bands = 14;
    int8_t bands[Steps][Bands]{};
    int frames = 0;
};
struct VoiceKey {
    Signature examples[3];
    bool Valid() const {
        for (const auto& s : examples)
            if (s.frames < 32 || s.frames > 175)
                return false;
        return true;
    }
    static int Distance(const Signature& a, const Signature& b) {
        if (a.frames * 5 < b.frames * 3 || b.frames * 5 < a.frames * 3)
            return 10000;
        constexpr int N = Signature::Steps, K = Signature::Bands;
        int row[N + 1]{};
        std::fill(row + 1, row + N + 1, 10000000);
        for (int i = 1; i <= N; i++) {
            int diag = row[0];
            row[0] = 10000000;
            for (int j = 1; j <= N; j++) {
                int prev = row[j];
                if (std::abs(i - j) > 4)
                    row[j] = 10000000;
                else {
                    int cost = 0;
                    for (int k = 0; k < K; k++) {
                        int d = a.bands[i - 1][k] - b.bands[j - 1][k];
                        cost += d * d;
                    }
                    row[j] = cost + std::min(diag, std::min(row[j], row[j - 1]) + 150);
                }
                diag = prev;
            }
        }
        return row[N] / (N * K);
    }
    bool Match(const Signature& s, int threshold = 65) const {
        int votes = 0;
        for (const auto& key : examples)
            if (Distance(key, s) < threshold)
                votes++;
        return votes >= 2;
    }
};

class Segment {
public:
    static constexpr int K = Signature::Bands;
    Segment() {
        for (int k = 0; k < K; k++) {
            float frequency =
                700 * (std::pow(10.f, (k + 1) * std::log10(1.f + 4750.f / 700) / K) - 1);
            coeff_[k] = 2 * std::cos(6.2831853f * frequency / 16000);
        }
    }
    void Reset() {
        n_ = silence_ = 0;
        lockout_ = false;
    }
    // Input is 10 ms of mono, 16 kHz PCM. End an utterance on a 240 ms pause.
    bool Feed(const int16_t* x, Signature& result, float gate = 0) {
        float energy = 0, mean = 0;
        for (int i = 0; i < 160; i++) {
            float v = x[i];
            energy += v * v;
            mean += v;
        }
        mean /= 160;
        float rms = std::sqrt(std::max(0.f, energy / 160 - mean * mean));
        bool voiced = rms > (gate > 0 ? gate : std::max(55.f, floor_ * 2.5f));
        if (n_ == 199) {
            Reset();
            lockout_ = true;
        }
        if (lockout_) {
            if (!voiced)
                lockout_ = false;
            return false;
        }
        if (n_ == 0 && !voiced) {
            floor_ = floor_ * 0.95f + 0.05f * rms;
            return false;
        }
        if (voiced)
            silence_ = 0;
        else
            ++silence_;
        if (silence_ >= 24) {
            int length = n_ - silence_ + 1;
            Reset();
            if (length < 32 || length > 175)
                return false;
            result.frames = length;
            for (int t = 0; t < Signature::Steps; t++) {
                int a = t * length / Signature::Steps, b = (t + 1) * length / Signature::Steps;
                for (int k = 0; k < K; k++) {
                    int total = 0;
                    for (int j = a; j < b; j++)
                        total += data_[j][k];
                    result.bands[t][k] = total / (b - a);
                }
            }
            return true;
        }
        float bands[K]{}, sum = 0;
        for (int k = 0; k < K; k++) {
            float u = 0, v = 0;
            for (int i = 0; i < 160; i++) {
                float w = float(x[i]) - mean + coeff_[k] * u - v;
                v = u;
                u = w;
            }
            bands[k] = std::log(std::max(1.f, u * u + v * v - u * v * coeff_[k]));
            sum += bands[k];
        }
        for (int k = 0; k < K; k++)
            data_[n_][k] = voiced ? int(std::clamp(9.f * (bands[k] - sum / K), -90.f, 90.f)) : 0;
        ++n_;
        return false;
    }

    // A button starts a bounded take. Estimate the noise from the quietest
    // quarter of the take instead of requiring a particular microphone level.
    static constexpr int Take = 210;
    bool Capture(const int16_t* pcm, Signature& result) {
        float levels[Take];
        for (int i = 0; i < Take; i++) {
            float sum = 0, power = 0;
            for (int j = 0; j < 160; j++) {
                float x = pcm[i * 160 + j];
                sum += x;
                power += x * x;
            }
            levels[i] = std::sqrt(std::max(0.f, power / 160 - (sum / 160) * (sum / 160)));
        }
        std::sort(levels, levels + Take);
        float noise = levels[Take / 4];
        float threshold = std::max({55.f, noise * 2.5f, levels[Take - 5] * 0.065f});
        if (levels[Take - 5] < threshold * 1.25f)
            return false;
        Reset();
        floor_ = std::clamp(noise, 10.f, 800.f);
        const int16_t pad[160]{};
        for (int i = 0; i < Take + 24; i++)
            if (Feed(i < Take ? pcm + i * 160 : pad, result, threshold))
                return true;
        Reset();
        return false;
    }

private:
    float coeff_[K]{}, floor_ = 20;
    int n_ = 0, silence_ = 0;
    bool lockout_ = false;
    int8_t data_[200][K]{};
};
}  // namespace pip
