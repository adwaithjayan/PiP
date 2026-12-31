#pragma once
#include "face.h"
#include "gesture_coach.h"

namespace pip {
// Render inside the existing pet scene so the music player, clock and
// alarm overlays keep their own priority. Each reaction lasts 2.6 seconds.
class GesturePlay {
    int reaction_ = -1;
    int64_t began_ = 0, lastPlay_ = -60000;
    bool excited_ = false;
    static int Swing(int time) {
        constexpr int offsets[] = {0, 3, 6, 7, 8, 7, 6, 3, 0, -3, -6, -7, -8, -7, -6, -3};
        return offsets[(time / 50) % 16];
    }

public:
    void Start(int64_t now, int reaction) {
        excited_ = now - lastPlay_ < 18000;
        began_ = lastPlay_ = now;
        reaction_ = reaction;
    }
    void Stop() { reaction_ = -1; }
    void PoseAt(Pose& pose, int64_t now) {
        if (reaction_ < 0) return;
        if (now - began_ >= 2600 || pose.phase != Phase::Pet || pose.dim) {
            Stop();
            return;
        }
        int t = int(now - began_);
        pose.glance = 0;
        pose.blink = false;
        if (reaction_ == 0) {
            pose.mood = t < 850    ? Mood::Curious
                        : t < 1470 ? Mood::Surprise
                        : excited_ ? Mood::Happy
                                   : Mood::Wink;
            if (t > 1400) pose.glance = Swing(t);
        } else if (reaction_ == 1) {
            pose.mood = Mood::Happy;
            pose.glance = Swing(t);
            pose.mouth = ((t / 200) % 2) ? 2 : 0;
        } else {
            pose.mood = Mood::Love;
            pose.blink = t % 850 < 160;
        }
    }
    void Draw(Frame& f, int64_t now) const {
        if (reaction_ < 0 || now - began_ >= 2600) return;
        int t = int(now - began_);
        if (reaction_ == 0) {
            // Paws slide up over the eyes, peek once and spring apart.
            int lift = std::clamp(std::min(t, 1100 - t), 0, 300);
            for (int side : {-1, 1}) {
                int x = 63 + side * 27, y = 76 - 46 * lift / 300;
                if (side < 0 && t > 400 && t < 750) y += (175 - std::abs(575 - t)) / 8;
                if (lift > 0) {
                    f.Disk(x, y, 17, false);
                    f.Disk(x, y, 15);
                    f.Disk(x, y + 4, 7, false);
                    for (int k = -1; k <= 1; ++k)
                        f.Disk(x + 7 * k, y - 8 + 2 * std::abs(k), 2, false);
                } else {
                    f.Star(64 + side * 49, 22 + Swing(t + 200), 3 + (t / 170) % 3);
                    if (excited_) f.Star(64 + side * 36, 8, 2);
                }
            }
        } else if (reaction_ == 1) {
            for (int side : {-1, 1}) {
                int phase = (t + (side > 0 ? 430 : 0)) % 900;
                int x = 64 + side * 52 + Swing(phase) / 3, y = 53 - phase * 37 / 900;
                f.Disk(x, y, 3);
                f.Stroke(x + 3, y, x + 3, y - 11, 1);
                f.Stroke(x + 3, y - 11, x + 7, y - 8, 1);
                if (excited_) f.Star(64 + side * 27, 7, 2 + (phase / 130) % 3);
            }
        } else {
            if (excited_) f.Hug(t);
            int phase = t % 850;
            int y = 49 - phase * 30 / 850;
            int x = 63 + Swing(phase) / 2;
            f.Rect(53, 37, 21, 12, false);
            f.Stroke(60, 39, 64, 41, 1);
            f.Stroke(64, 41, 60, 43, 1);
            f.Heart(x, y, 2 + phase / 215);
            if (phase > 590)
                for (int side : {-1, 1}) f.Star(x + side * 15, y - 4, 2);
        }
    }
    static void Coach(Frame& f, int64_t now, int slot, int count, const char* text) {
        f.Reset();
        f.Text(GestureCoach::Names[slot], 1);
        // A miniature pet leans, then returns to its starting pose.
        int tilt = std::max(0, Swing(int(now % 2000) / 2));
        for (int side : {-1, 1}) {
            int x = 64 + side * 16, y = 25 + side * tilt;
            f.Stroke(x + tilt / 3, y - 4, x - tilt / 3, y + 4, 4);
        }
        f.Stroke(59, 31 - tilt / 3, 63, 34, 1);
        f.Stroke(63, 34, 69, 31 + tilt / 3, 1);
        for (int i = 0; i < 3; ++i) {
            int x = 48 + i * 16;
            f.Disk(x, 46, 3);
            if (i >= count) f.Disk(x, 46, 2, false);
        }
        f.Text(text, 56);
    }
};
}  // namespace pip
