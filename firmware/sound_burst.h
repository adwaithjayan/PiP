#pragma once
#include <algorithm>
#include <cstdint>
namespace pip {
// One average absolute level per 10 ms frame. No speech features or recordings.
// Learn the room floor for 300 ms, then require a short onset followed by quiet.
class SoundBurst {
    int floor_ = 0, frames_ = 0, high_ = 0, low_ = 0;
    bool armed_ = false;

public:
    bool Ready() const { return frames_ >= 30; }
    bool Step(int level) {
        if (!Ready()) {
            floor_ += (level - floor_) / (++frames_);
            return false;
        }
        int threshold = std::max(850, floor_ * 5);
        if (level > threshold) {
            if (armed_) ++high_;
            low_ = 0;
            if (high_ > 22) armed_ = false;
        } else if (level < threshold / 2) {
            if (++low_ >= 4) {
                bool found = armed_ && high_ >= 2 && high_ <= 22;
                armed_ = true;
                high_ = 0;
                floor_ += (level - floor_) / 16;
                return found;
            }
        } else
            low_ = 0;
        return false;
    }
};
}  // namespace pip
