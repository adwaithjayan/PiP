#pragma once
#include <algorithm>
#include <cstdint>

namespace pip {
// INMP441 delivers left-aligned signed words. Reduce DC/rumble before the
// user gain and the only narrowing step, even at the minimum gain.
class MicFilter {
    float dc_ = 0;

public:
    void Reset() { dc_ = 0; }
    int16_t Process(int32_t raw, int gain, bool filter, unsigned& clipped) {
        float sample = raw * (1.f / 4096);
        if (filter) {
            // One pole high-pass at about 80 Hz for 16 kHz mono input.
            dc_ += 0.031f * (sample - dc_);
            sample -= dc_;
        }
        const int value = int(sample * (gain * .01f));
        if (value > 32767 || value < -32768)
            ++clipped;
        return static_cast<int16_t>(std::clamp(value, -32768, 32767));
    }
};
struct Listening {
    int32_t manual = 0, filter = 1;
    bool Valid() const { return (manual == 0 || manual == 1) && (filter == 0 || filter == 1); }
};
}  // namespace pip
