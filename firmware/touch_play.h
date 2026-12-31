#pragma once
#include "face.h"
#include "gesture_coach.h"
namespace pip {
class TouchPlay {
    int64_t began_ = 0;
    TouchMood reaction_ = TouchMood::None;
    static int Sway(int ms) {
        constexpr int offsets[] = {0, 2, 4, 5, 6, 5, 4, 2, 0, -2, -4, -5, -6, -5, -4, -2};
        return offsets[(ms / 65) % 16];
    }

public:
    void Start(int64_t now, TouchMood mood) {
        began_ = now;
        reaction_ = mood;
    }
    void Stop() { reaction_ = TouchMood::None; }
    void PoseAt(Pose& p, int64_t now) {
        if (reaction_ == TouchMood::None) return;
        int t = int(now - began_);
        if (p.phase != Phase::Pet || p.dim || t >= 2850) {
            Stop();
            return;
        }
        p.blink = false;
        if (reaction_ == TouchMood::Giggle) {
            p.mood = Mood::Happy;
            p.glance = Sway(2 * t);
            p.mouth = 1 + (t / 115) % 3;
        } else if (reaction_ == TouchMood::Nuzzle) {
            p.mood = Mood::Love;
            p.glance = Sway(t);
            p.blink = t % 1040 > 600;
        } else {
            p.mood = t < 450 ? Mood::Curious : t < 950 ? Mood::Surprise : Mood::Calm;
            p.mouth = t >= 450 && t < 950 ? 3 : 0;
            p.glance = 0;
            p.blink = t >= 950 && t < 2600;
        }
    }
    void Draw(Frame& f, int64_t now) const {
        if (reaction_ == TouchMood::None || now - began_ >= 2850) return;
        int t = int(now - began_);
        if (reaction_ == TouchMood::Giggle) {
            for (int side : {-1, 1}) {
                int y = 26 + Sway(2 * t + 120);
                int x = 63 + side * 49;
                for (int i = -1; i <= 1; ++i)
                    f.Stroke(x, y + i * 5, x + side * (5 + (t / 140) % 4), y + i * 9, 1);
                f.Star(64 + side * 33, 10, 2 + (t / 140) % 3);
            }
        } else if (reaction_ == TouchMood::Nuzzle) {
            for (int side : {-1, 1}) {
                int x = 63 + side * 42 + Sway(t);
                int y = 57 + Sway(t + 300) / 2;
                f.Disk(x, y, 9);
                for (int k = -1; k <= 1; ++k) f.Disk(x + 4 * k, y - 3 + std::abs(k), 1, false);
                f.Disk(x, y + 2, 3, false);
                int phase = (t + (side > 0 ? 390 : 0)) % 930;
                f.Heart(64 + side * (51 + phase / 190), 40 - phase / 32, 2 + phase / 410);
            }
        } else if (t > 850) {
            // An expanding sleep bubble and crescent. Leave actual nap and wake to Hold.
            int x = 85 + Sway(t) / 2, r = 7 + Sway(t + 150) / 2;
            f.Disk(x, 46, r);
            f.Disk(x, 46, r - 2, false);
            f.Dot(x - 2, 44);
            f.Disk(111, 14, 9);
            f.Disk(115, 10, 8, false);
            f.Star(15, 15 + Sway(t), 3);
            f.Star(28, 8, 2);
        }
    }
    static void Guide(Frame& f, int64_t now, int slot, int taken, const char* text,
                      const TouchBurst& b) {
        f.Reset();
        f.Text(RhythmCoach::Names[slot], 1);
        for (int k = 0; k < 2; ++k) {
            int x = 47 + 34 * k;
            bool touching = b.down && b.count == k;
            f.Disk(x, 25, 11);
            if (b.count <= k && !touching) {
                f.Disk(x, 25, 9, false);
                if (b.count == k) f.Disk(x, 25, 2 + (now / 150) % 3);
            }
        }
        for (int k = 0; k < 3; ++k) {
            f.Disk(48 + k * 16, 46, 3);
            if (k >= taken) f.Disk(48 + k * 16, 46, 2, false);
        }
        f.Text(text, 56);
    }
};
}  // namespace pip
