#pragma once
#include "gesture_model.h"
#include "touch_patterns.h"
#include <atomic>

namespace pip {
// USB owns the request queue. Only the display task accesses the model,
// accelerometer and short-lived examples. No samples travel through Studio.
template <class Window>
class PatternCoach {
public:
    enum Action { Teach = 0, Forget = 3, Cancel = 6, Pause = 7, Resume = 8 };

    std::atomic<int> mask{0}, slot{-1}, takes{0}, lastMatch{-1};
    std::atomic<bool> paused{false};
    std::atomic<const char*> status{"IDLE"};

    void Init(const GestureModel& m) { Publish(m.Valid() ? m : GestureModel{}); }
    void Connected(int64_t now) { heartbeat_ = uint32_t(now); }
    bool Request(int req) {
        int empty = -1;
        if (req < Teach || req > Resume || (slot >= 0 && req != Cancel)) return false;
        return request_.compare_exchange_strong(empty, req);
    }
    bool Teaching() const { return slot >= 0; }
    template <typename Save>
    int Step(int64_t now, const typename Window::Input& a, bool sensor, bool busy, bool shake,
             Save save) {
        const int req = request_.exchange(-1);
        if (req >= 0) {
            End();
            lastMatch = -1;
            if (req == Cancel)
                status = "CANCELLED";
            else if (req >= Forget) {
                auto update = model_;
                if (req < Cancel)
                    update.classes[req - Forget] = {};
                else
                    update.paused = req == Pause;
                if (!update.Mask()) update.paused = 0;
                if (save(update)) {
                    Publish(update);
                    status = req == Pause ? "PAUSED" : req == Resume ? "ACTIVE" : "REMOVED";
                } else
                    status = "STORAGE ERROR";
            } else if (!sensor)
                status = Window::Missing;
            else if (busy || model_.paused)
                status = "UNAVAILABLE";
            else {
                slot = req;
                deadline_ = now + 90000;
                resume_ = now;
                status = Window::Wait;
            }
            return -1;
        }
        // A USB poll may land after this frame's timestamp was sampled.
        const int32_t idle = int32_t(uint32_t(now) - heartbeat_.load());
        if (!sensor || busy || (Teaching() && (now >= deadline_ || idle > 5000))) {
            if (Teaching()) {
                End();
                status = !sensor ? Window::Missing : busy ? "INTERRUPTED" : "TIMED OUT";
            }
            window_.Reset();
            return -1;
        }
        if (!Teaching() && (!model_.Mask() || model_.paused)) return -1;
        if (shake) {
            window_.Reset();
            resume_ = now + 1000;
            if (Teaching()) status = "MOVE GENTLY";
        }
        if (now < resume_) return -1;
        MotionFeature f;
        using R = typename Window::Result;
        auto step = window_.Step(now, a, f);
        if (!Teaching()) {
            if (step != R::Complete) return -1;
            int predicted = model_.Predict(f);
            if (predicted >= 0) {
                lastMatch = predicted;
                status = "MATCHED";
                resume_ = now + 1600;
            } else {
                lastMatch = -1;
                status = "NO MATCH";
            }
            return predicted;
        }
        if (step != R::Complete) {
            status = step == R::Ready      ? Window::Ready
                     : step == R::Moving   ? Window::Moving
                     : step == R::Rejected ? "TRY AGAIN"
                                           : Window::Wait;
            if (step == R::Rejected) resume_ = now + 1100;
            return -1;
        }
        auto update = model_;
        using F = GestureModel::Fit;
        const int target = slot;
        const auto fit = update.Learn(target, draft_, takes, f);
        resume_ = now + 1150;
        if (fit == F::Trained) {
            End();
            if (update.Valid() && save(update)) {
                Publish(update);
                status = "SAVED";
                return target;  // Celebrate only after flash confirms the new model.
            }
            status = "STORAGE ERROR";
        } else if (fit == F::Accepted) {
            ++takes;
            status = "GOOD";
            deadline_ = now + 90000;
        } else
            status = fit == F::Similar ? "TOO SIMILAR" : "REPEAT FIRST MOVE";
        return -1;
    }

private:
    GestureModel model_;
    Window window_;
    MotionFeature draft_[GestureModel::Examples]{};
    std::atomic<int> request_{-1};
    std::atomic<uint32_t> heartbeat_{0};
    int64_t deadline_ = 0, resume_ = 0;
    void End() {
        window_ = {};
        for (auto& f : draft_) f = {};
        slot = -1;
        takes = 0;
        resume_ = 0;
    }
    void Publish(const GestureModel& data) {
        model_ = data;
        mask = model_.Mask();
        paused = bool(model_.paused);
        lastMatch = -1;
    }
};
class GestureCoach : public PatternCoach<TiltWindow> {
public:
    static constexpr const char* Names[] = {"PEEKABOO", "DANCE", "KISS"};
};
class RhythmCoach : public PatternCoach<RhythmWindow> {
public:
    static constexpr const char* Names[] = {"GIGGLE", "NUZZLE", "DROWSE"};
};
inline GestureCoach gestureCoach;
inline RhythmCoach rhythmCoach;
inline std::atomic<bool> automaticTouch{true};
}  // namespace pip
