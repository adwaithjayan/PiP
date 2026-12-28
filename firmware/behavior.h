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
    MicTest = 512,
    LightCycle = 1024,
    MirrorToggle = 2048
};

inline Mood Emotion(std::string_view name) {
    if (name == "happy" || name == "laughing" || name == "funny" || name == "confident")
        return Mood::Happy;
    if (name == "loving" || name == "kiss" || name == "blush")
        return Mood::Love;
    if (name == "sad" || name == "crying" || name == "embarrassed")
        return Mood::Sad;
    if (name == "angry" || name == "annoyed")
        return Mood::Grumpy;
    if (name == "surprised" || name == "shocked" || name == "scared")
        return Mood::Surprise;
    if (name == "thinking" || name == "confused")
        return Mood::Curious;
    if (name == "winking" || name == "cool")
        return Mood::Wink;
    if (name == "sleepy" || name == "relaxed")
        return Mood::Sleep;
    return Mood::Calm;
}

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

// Only available when the user deliberately boots with networking disabled.
// Play back three seconds of speech using XiaoZhi's bounded test queue.
class MicCheck {
public:
    enum class Change { None, Record, Play };
    Change Update(int64_t now, bool local_only, bool start) {
        if (!local_only)
            return Change::None;
        if (record_end_ && now >= record_end_) {
            record_end_ = 0;
            play_end_ = now + 3200;
            return Change::Play;
        }
        if (start && !record_end_ && now >= play_end_) {
            record_end_ = now + 3000;
            return Change::Record;
        }
        return Change::None;
    }
    Phase Current(int64_t now) const {
        if (record_end_)
            return Phase::Listening;
        return now < play_end_ ? Phase::Speaking : Phase::Pet;
    }

private:
    int64_t record_end_ = 0, play_end_ = 0;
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
                React(now, Mood::Dizzy, 2100);
            } else if (events & Cuddle) {
                React(now, Mood::Love, 2800);
            } else if (events & Tap) {
                constexpr Mood greetings[] = {Mood::Happy, Mood::Love, Mood::Wink, Mood::Surprise};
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
                React(now, idle[Random() % 5], 1300);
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
    unsigned pets_ = 0;
    bool sleeping_ = false, active_last_ = false;
    int64_t last_ = 0, until_ = 0, next_mood_ = 7500, next_glance_ = 1600, next_blink_ = 2600,
            shut_until_ = 0;
    Mood mood_ = Mood::Calm;
    int gaze_ = 0, mouth_ = 0;
};
}  // namespace pip
