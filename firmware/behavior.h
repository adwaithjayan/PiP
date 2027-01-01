#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string_view>

namespace pip {
enum class Mood { Calm, Happy, Love, Sleep, Dizzy, Surprise, Sad, Grumpy, Curious, Wink };
enum class Phase { Pet, Connecting, Listening, Speaking };
enum Event : unsigned {
    Tap = 1,
    Shake = 2,
    Hold = 4,
    Talk = 8,
    Setup = 16,
    Up = 32,
    Down = 64,
    Cuddle = 128,
    Timer = 256,
    StartStream = 512,
    LightCycle = 1024,
    MirrorToggle = 2048,
    CyclePage = 1 << 12,
    Home = 1 << 13,
    ClockPage = 1 << 14,
    WeatherPage = 1 << 15,
    Offline = 1 << 16,
    Contact = 1 << 17,
    WinkTap = 1 << 18,
    Hug = 1 << 26,
    SwipeRight = 1 << 27,
    SwipeLeft = 1 << 30,
    Music = 1 << 19,
    DoubleTap = 1 << 20,
    TestDisplay = 1 << 21,
    TestLight = 1 << 22,
    TestSpeaker = 1 << 23,
    CheckCard = 1 << 24,
    MakeFolders = 1 << 25,
    SoundPlay = 1u << 31,
    GoOnline = 1 << 28,
    OpenWifi = 1 << 29
};

// At +/-4 g there are 8192 counts/g. Require two sudden changes, then ignore
// aftershocks. A held tilt and the initial gravity sample are not shakes.
class Motion {
public:
    bool Sample(int64_t ms, int x, int y, int z, int threshold = 9000) {
        int dx = x - px_, dy = y - py_, dz = z - pz_;
        px_ = x;
        py_ = y;
        pz_ = z;
        if (!ready_) {
            ready_ = true;
            return false;
        }
        int64_t d2 = int64_t(dx) * dx + int64_t(dy) * dy + int64_t(dz) * dz;
        change_ = std::max({std::abs(dx), std::abs(dy), std::abs(dz)});
        if (ms < allow_ || d2 < int64_t(threshold) * threshold)
            return false;
        if (ms - first_ > 430) {
            first_ = ms;
            return false;
        }
        first_ = -1000;
        allow_ = ms + 2600;
        return true;
    }

private:
    int change_ = 0;

public:
    int Change() const { return change_; }

private:
    int px_ = 0, py_ = 0, pz_ = 0;
    bool ready_ = false;
    int64_t first_ = -1000, allow_ = 0;
};

// A one-shot, monotonic timer that does not need a clock, Wi-Fi or an account.
class Countdown {
public:
    enum class Change { None, Started, Cancelled, Done };
    bool Start(int64_t now, int seconds) {
        if (end_ || seconds < 1 || seconds > 86400)
            return false;
        end_ = now + int64_t(seconds) * 1000;
        return true;
    }
    bool Cancel() {
        if (!end_)
            return false;
        end_ = 0;
        return true;
    }
    Change Update(int64_t now, bool toggle) {
        if (toggle) {
            if (end_) {
                end_ = 0;
                return Change::Cancelled;
            }
            end_ = now + 300000;
            return Change::Started;
        }
        if (end_ && now >= end_) {
            end_ = 0;
            return Change::Done;
        }
        return Change::None;
    }
    int Seconds(int64_t now) const { return end_ > now ? int((end_ - now + 999) / 1000) : 0; }

private:
    int64_t end_ = 0;
};

struct Pose {
    Mood mood = Mood::Calm;
    Phase phase = Phase::Pet;
    int glance = 0, mouth = 0;
    bool blink = false, dim = false, blank = false, offline = false;
};

class Behavior {
public:
    explicit Behavior(uint32_t seed = 1) : seed_(seed ? seed : 1) {}
    Pose Step(int64_t now, unsigned events, Phase phase, bool offline, Mood sentiment, int peak,
              int napSeconds = 90) {
        Pose pose;
        pose.phase = phase;
        pose.offline = offline;
        bool active = phase != Phase::Pet;
        const bool returning = sleeping_ || now - last_ > 60000;
        if (events || active || active_last_) {
            last_ = now;
            if (active || active_last_ || !(events & Hold))
                sleeping_ = false;
        }
        active_last_ = active;
        if (active) {
            until_ = 0;
            pose.mood = phase == Phase::Speaking ? sentiment : Mood::Curious;
            if (phase == Phase::Speaking) {
                int level = peak > 9000 ? 3 : peak > 3500 ? 2 : peak > 900 ? 1 : 0;
                mouth_ = std::max(level, mouth_ - 1);
                pose.mouth = mouth_;
            } else
                mouth_ = 0;
        } else {
            mouth_ = 0;
            if (events & Hold) {
                sleeping_ = !sleeping_;
                until_ = 0;
            } else if (events & Shake) {
                const bool repeated = now < calm_at_;
                calm_at_ = now + 10000;
                fond_until_ = 0;
                React(now, repeated ? Mood::Grumpy : Mood::Dizzy, repeated ? 2700 : 2100);
            } else if (events & Cuddle) {
                calm_at_ = 0;
                fond_until_ = now + 45000;
                React(now, Mood::Love, 2800);
            } else if (events & WinkTap) {
                React(now, Mood::Wink, 1800);
            } else if (events & Tap) {
                constexpr Mood greetings[] = {Mood::Happy, Mood::Love, Mood::Wink, Mood::Surprise};
                if (returning) {
                    calm_at_ = 0;
                    React(now, Mood::Happy, 2500);
                } else if (now < calm_at_)
                    React(now, Mood::Grumpy, 1500);
                else if (now < fond_until_)
                    React(now, Random() % 3 ? Mood::Love : Mood::Wink, 2300);
                else
                    React(now, greetings[pets_++ % 4], 1800);
            } else if (events & Talk)
                React(now, Mood::Curious, 1200);
            if (now - last_ >= int64_t(napSeconds) * 1000 && !sleeping_) {
                sleeping_ = true;
                last_ = now;
            }
            if (sleeping_) {
                pose.mood = Mood::Sleep;
                pose.dim = true;
                pose.blank = now - last_ >= 180000;
                return pose;
            }
            if (now >= next_mood_ && now >= until_) {
                constexpr Mood idle[] = {Mood::Wink, Mood::Curious, Mood::Happy, Mood::Surprise,
                                         Mood::Love};
                const auto mood = now < calm_at_ ? Mood::Grumpy
                                  : now < fond_until_
                                      ? Mood::Love
                                      : (now - last_ > 35000 ? Mood::Curious : idle[Random() % 5]);
                React(now, mood, 1300);
                next_mood_ = now + 8000 + Random() % 12000;
            }
            if (now < until_)
                pose.mood = mood_;
        }
        if (now >= next_glance_) {
            gaze_ = (int(Random() % 3) - 1) * 5;
            next_glance_ = now + 950 + Random() % 1800;
        }
        pose.glance = phase == Phase::Listening ? 0 : gaze_;
        if (now >= next_blink_) {
            shut_until_ = now + 115;
            next_blink_ = now + 2200 + Random() % 3200;
        }
        pose.blink = now < shut_until_;
        return pose;
    }

private:
    uint32_t Random() {
        seed_ ^= seed_ << 13;
        seed_ ^= seed_ >> 17;
        seed_ ^= seed_ << 5;
        return seed_;
    }
    void React(int64_t now, Mood mood, int duration) {
        mood_ = mood;
        until_ = now + duration;
    }
    uint32_t seed_;
    // The pet remembers recent play for a few seconds, entirely in RAM.
    int64_t calm_at_ = 0, fond_until_ = 0;
    unsigned pets_ = 0;
    bool sleeping_ = false, active_last_ = false;
    int64_t last_ = 0, until_ = 0, next_mood_ = 7500, next_glance_ = 1600, next_blink_ = 2600,
            shut_until_ = 0;
    Mood mood_ = Mood::Calm;
    int gaze_ = 0, mouth_ = 0;
};
}  // namespace pip
