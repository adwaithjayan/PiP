#pragma once
#include <atomic>
#include "behavior.h"
#include "gesture_model.h"

namespace pip {
// A burst ends after a quiet gap. Two separate contacts make a learnable
// rhythm. Chords, holds and triples remain available to their normal controls.
struct TouchBurst {
    int pads[2]{}, length[2]{}, gap = 0, count = 0, down = 0;
    int64_t began = 0, pressed = 0, released = 0;
    Acceleration shift{};
    bool invalid = false, complete = false;
};

// Only the 5 ms pad sampler produces transitions. The display task consumes
// their timestamps without polling GPIO a second time or delaying buttons.
class TouchHistory {
    struct Edge {
        int64_t time;
        int mask;
    };
    static constexpr unsigned Size = 16;
    Edge queue_[Size]{};
    std::atomic<unsigned> in_{0}, out_{0};
    std::atomic<bool> lost_{false};
    int last_ = 0;
    TouchBurst burst_;
    Acceleration baseline_{};
    bool baselineValid_ = false;
    void Change(Edge e) {
        if (e.mask) {
            if (!burst_.down) {
                if (!burst_.count) burst_.began = e.time;
                if (burst_.count == 1) {
                    burst_.gap = int(e.time - burst_.released);
                    if (burst_.gap < 50 || burst_.gap > 520) burst_.invalid = true;
                }
                if (burst_.count >= 2)
                    burst_.invalid = true;
                else
                    burst_.pads[burst_.count] = e.mask;
                burst_.pressed = e.time;
            } else
                burst_.invalid = true;
            if (e.mask == 3) burst_.invalid = true;
        } else if (burst_.down) {
            int64_t held = e.time - burst_.pressed;
            if (held < 45 || held > 1000) burst_.invalid = true;
            if (burst_.count < 2) burst_.length[burst_.count] = int(std::min<int64_t>(held, 1001));
            burst_.count = std::min(3, burst_.count + 1);
            burst_.released = e.time;
        }
        burst_.down = e.mask;
    }

public:
    void Sample(int64_t now, int mask) {
        if (mask == last_) return;
        auto pos = in_.load(std::memory_order_relaxed), next = (pos + 1) % Size;
        if (next == out_.load(std::memory_order_acquire)) {
            lost_ = true;
            return;
        }
        queue_[pos] = {now, mask};
        last_ = mask;
        in_.store(next, std::memory_order_release);
    }
    TouchBurst Read(int64_t now, Acceleration a, bool imu, int swipe = 370) {
        if (burst_.complete) burst_ = {};
        auto pos = out_.load(std::memory_order_relaxed);
        while (pos != in_.load(std::memory_order_acquire)) {
            auto e = queue_[pos];
            if (e.time > now) break;
            if (!burst_.down && burst_.count && e.time - burst_.released > 520) burst_ = {};
            Change(e);
            pos = (pos + 1) % Size;
            out_.store(pos, std::memory_order_release);
        }
        if (lost_.exchange(false)) {
            burst_ = {};
            baselineValid_ = false;
        }
        if (!imu)
            baselineValid_ = false;
        else if (!burst_.down && !burst_.count) {
            baseline_ = a;
            baselineValid_ = a.NearGravity();
        } else if (baselineValid_ && a.NearGravity() && (burst_.down || burst_.released == now)) {
            auto d = a - baseline_;
            if (d.Peak() > burst_.shift.Peak()) burst_.shift = d;
        }
        if (!burst_.down && burst_.count && now - burst_.released >= std::max(530, swipe + 10))
            burst_.complete = true;
        return burst_;
    }
};

class RhythmWindow {
    int64_t started_ = -1;

public:
    using Input = TouchBurst;
    using Result = TiltWindow::Result;
    static constexpr const char* Wait = "GET READY";
    static constexpr const char* Ready = "TOUCH TWICE";
    static constexpr const char* Moving = "KEEP THE BEAT";
    static constexpr const char* Missing = "CHECK OLED";
    void Reset() { started_ = -1; }
    Result Step(int64_t now, const TouchBurst& b, MotionFeature& f) {
        if (started_ < 0) started_ = now;
        if (!b.down && !b.count) return Result::Ready;
        // Never finish a burst that began before teaching, a pause or media playback.
        if (b.began < started_) return Result::Waiting;
        if (!b.complete) return Result::Moving;
        if (b.invalid || b.count != 2) return Result::Rejected;
        int k = 0;
        auto put = [&](int value, int repeats) {
            for (int i = 0; i < repeats; ++i) f.v[k++] = int8_t(std::clamp(value, -96, 96));
        };
        // Relative weighting in the same 24-byte feature space as the tilt model.
        // The two classifiers have separate centroids and separate flash records.
        put((b.length[0] - 500) / 5, 5);
        put((b.length[1] - 500) / 5, 5);
        put((b.gap - 260) / 3, 4);
        for (int pad : b.pads) put(pad == 1 ? -96 : 96, 2);
        for (int axis : {b.shift.x, b.shift.y, b.shift.z}) put(axis / 52, 2);
        return Result::Complete;
    }
};

enum class TouchMood : int { None = -1, Giggle, Nuzzle, Drowse };
class Affection {
    int64_t lastTap_ = -10000, lastStroke_ = -10000, lastShake_ = -10000;
    int taps_ = 0;

public:
    TouchMood Step(int64_t now, unsigned event, const TouchBurst& b) {
        if (event & Shake) {
            lastShake_ = now;
            return TouchMood::None;
        }
        if (event & (Timer | Hold | DoubleTap | Hug | SwipeLeft | SwipeRight)) {
            taps_ = 0;
            return TouchMood::None;
        }
        if (event & Tap) {
            if (now - lastTap_ > 1250) taps_ = 0;
            lastTap_ = now;
            if (++taps_ == 3) {
                taps_ = 0;
                return TouchMood::Giggle;
            }
        }
        // Only an actual stroke counts here. A button, alarm or motion
        // reaction may also generate Cuddle later in the input pipeline.
        if ((event & Cuddle) && !b.down && b.count && now - b.released < 120) {
            taps_ = 0;
            bool soothe = now - lastShake_ < 10000 || now - lastStroke_ < 7000;
            lastStroke_ = now;
            lastShake_ = -10000;
            if (b.shift.Peak() >= 2000) return TouchMood::Drowse;
            if (soothe) return TouchMood::Nuzzle;
        }
        return TouchMood::None;
    }
};
}  // namespace pip
