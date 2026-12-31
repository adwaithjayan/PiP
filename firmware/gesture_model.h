#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace pip {
// The accelerometer runs at +/-4 g, 8192 counts/g. Only a short window
// relative to the current resting pose is retained in RAM.
struct Acceleration {
    int x, y, z;
    Acceleration operator-(Acceleration b) const { return {x - b.x, y - b.y, z - b.z}; }
    int Peak() const { return std::max({std::abs(x), std::abs(y), std::abs(z)}); }
    bool NearGravity() const {
        auto norm = int64_t(x) * x + int64_t(y) * y + int64_t(z) * z;
        return norm >= 5700LL * 5700 && norm <= 10800LL * 10800;
    }
};

struct MotionFeature {
    static constexpr int Steps = 8, Width = Steps * 3;
    int8_t v[Width]{};
    int Distance(const MotionFeature& b) const {
        int sum = 0;
        for (int i = 0; i < Width; ++i) {
            int delta = int(v[i]) - b.v[i];
            sum += delta * delta;
        }
        return sum / Steps;
    }
};

class TiltWindow {
    static constexpr int Capacity = 42;
    Acceleration base_{}, path_[Capacity]{};
    int stable_ = 0, count_ = 0, returning_ = 0, peak_ = 0;
    int64_t last_ = -1;

    void Extract(MotionFeature& out) const {
        // Linear resampling compensates for speed. Normalize amplitude but
        // preserve direction and the relative timing of all three axes.
        int span = count_ - returning_;
        constexpr int den = MotionFeature::Steps - 1;
        for (int t = 0; t <= den; ++t) {
            int i = t * span / den, part = t * span % den;
            auto a = path_[i], b = path_[i + 1];
            auto scale = [&](int u, int v) {
                return int8_t((u * (den - part) + v * part) * 96 / (den * peak_));
            };
            out.v[3 * t] = scale(a.x, b.x);
            out.v[3 * t + 1] = scale(a.y, b.y);
            out.v[3 * t + 2] = scale(a.z, b.z);
        }
    }

public:
    using Input = Acceleration;
    static constexpr const char* Wait = "HOLD STILL";
    static constexpr const char* Ready = "TILT NOW";
    static constexpr const char* Moving = "RETURN TO START";
    static constexpr const char* Missing = "NO MPU6050";
    enum class Result { Waiting, Ready, Moving, Rejected, Complete };
    void Reset() {
        stable_ = count_ = returning_ = peak_ = 0;
        last_ = -1;
    }
    Result Step(int64_t now, Acceleration a, MotionFeature& out) {
        if (last_ >= 0 && (now <= last_ || now - last_ > 135)) Reset();
        last_ = now;
        if (!a.NearGravity()) {
            bool moving = count_ > 0;
            Reset();
            return moving ? Result::Rejected : Result::Waiting;
        }
        if (stable_ < 8) {
            if (!stable_ || (a - base_).Peak() > 500) {
                stable_ = 0;
                base_ = a;
            }
            base_ = {(stable_ * base_.x + a.x) / (stable_ + 1),
                     (stable_ * base_.y + a.y) / (stable_ + 1),
                     (stable_ * base_.z + a.z) / (stable_ + 1)};
            ++stable_;
            return Result::Waiting;
        }
        auto d = a - base_;
        int distance = d.Peak();
        if (!count_ && distance < 1100) {
            if (distance < 500) {
                base_.x += d.x / 12;
                base_.y += d.y / 12;
                base_.z += d.z / 12;
            }
            return Result::Ready;
        }
        if (count_ >= Capacity || distance > 12000 ||
            (count_ && (d - path_[count_ - 1]).Peak() > 5000)) {
            Reset();
            return Result::Rejected;
        }
        path_[count_++] = d;
        peak_ = std::max(peak_, distance);
        returning_ = distance <= 875 ? returning_ + 1 : 0;
        if (returning_ < 3) return Result::Moving;
        const bool valid = count_ - returning_ >= 6 && peak_ >= 2300;
        if (valid) Extract(out);
        Reset();
        return valid ? Result::Complete : Result::Rejected;
    }
};

// Quantized nearest-centroid classifier. Each class is fitted independently
// from three labeled traces. Save only the center and acceptance radius.
struct GestureModel {
    static constexpr int Classes = 3, Examples = 3;
    struct Class {
        MotionFeature center{};
        uint16_t radius2 = 0;
    } classes[Classes]{};
    uint8_t schema = 1, paused = 0;

    int Mask() const {
        int mask = 0;
        for (int i = 0; i < Classes; ++i)
            if (classes[i].radius2) mask |= 1 << i;
        return mask;
    }
    bool Valid() const {
        if (schema != 1 || paused > 1) return false;
        for (const auto& c : classes) {
            if (!c.radius2) continue;
            if (c.radius2 < 24 * 24 || c.radius2 > 40 * 40) return false;
            int peak = 0;
            for (int x : c.center.v) peak = std::max(peak, std::abs(x));
            if (peak < 40 || peak > 96) return false;
        }
        return true;
    }
    int Predict(const MotionFeature& sample) const {
        if (paused) return -1;
        int best = 1000000, second = 1000000, id = -1;
        for (int i = 0; i < Classes; ++i) {
            if (!classes[i].radius2) continue;
            int d = classes[i].center.Distance(sample);
            if (d < best) {
                second = best;
                best = d;
                id = i;
            } else
                second = std::min(second, d);
        }
        return id >= 0 && best <= classes[id].radius2 && second > best * 2 + 150 ? id : -1;
    }
    enum class Fit { Accepted, Inconsistent, Similar, Trained };
    Fit Learn(int target, MotionFeature (&draft)[Examples], int n, const MotionFeature& sample) {
        if (target < 0 || target >= Classes || n < 0 || n >= Examples) return Fit::Inconsistent;
        for (int i = 0; i < Classes; ++i)
            if (i != target && classes[i].radius2 && sample.Distance(classes[i].center) < 52 * 52)
                return Fit::Similar;
        for (int i = 0; i < n; ++i)
            if (draft[i].Distance(sample) > 39 * 39) return Fit::Inconsistent;
        draft[n] = sample;
        if (n + 1 < Examples) return Fit::Accepted;
        Class fitted;
        for (int j = 0; j < MotionFeature::Width; ++j) {
            int sum = 0;
            for (const auto& f : draft) sum += f.v[j];
            fitted.center.v[j] = int8_t(sum / Examples);
        }
        int spread = 0;
        for (const auto& f : draft) spread = std::max(spread, fitted.center.Distance(f));
        fitted.radius2 = std::clamp(3 * spread + 200, 24 * 24, 40 * 40);
        classes[target] = fitted;
        return Fit::Trained;
    }
};
static_assert(sizeof(GestureModel) == 80);
}  // namespace pip
