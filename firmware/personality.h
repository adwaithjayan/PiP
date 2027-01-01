#pragma once
#include <atomic>
#include "face.h"
#include "sounds.h"

namespace pip {
// Session memory stays on the display task. USB only sees aggregate values.
struct PetStatus {
    std::atomic<bool> enabled{true}, soundPlay{false}, reset{false};
    std::atomic<int> energy{100}, bond{0};
    std::atomic<const char*> favorite{"None"}, mood{"Calm"}, routine{"Clock unset"};
};
inline PetStatus petStatus;

enum class Game { None, Tap, Stroke, Wink, Hug, Swipe, Tilt, Rhythm, Voice, Clap, Count };
enum class Act {
    Rest,
    Look,
    Invite,
    Sunrise,
    Moon,
    Bounce,
    Favorite,
    Yawn,
    Listen,
    Welcome,
    Relief
};

class Personality {
    static constexpr const char* activities[] = {"None",  "Taps",      "Strokes", "Winks",
                                                 "Hugs",  "Swipes",    "Motion",  "Rhythms",
                                                 "Voice", "Sound play"};
    static constexpr const char* names[] = {
        "Calm",      "Curious", "Wants to play", "Good morning", "Good night", "Playful",
        "Delighted", "Sleepy",  "Heard a sound", "Welcome back", "Reassured"};
    int weights_[int(Game::Count)]{};
    int energy_ = 100, bond_ = 0, direction_ = 1, turns_ = 0;
    Game favorite_ = Game::None;
    Act act_ = Act::Rest;
    int64_t last_ = 0, tick_ = -1, decay_ = -1, began_ = 0, lastShake_ = -20000, nextLook_ = 16000;
    int64_t lastPlay_ = -1, accentUntil_ = 0;
    int64_t dawn_ = -1, dusk_ = -1;
    bool invited_ = false, night_ = false, tired_ = false;
    const char* routine_ = "Clock unset";

    void Remember(Game g) {
        // A new favorite must beat the current one. Ties keep the familiar choice.
        for (auto& w : weights_) w = w * 9 / 10;
        weights_[int(g)] += 16;
        Select();
    }
    void Select() {
        if (weights_[int(favorite_)] < 32) favorite_ = Game::None;
        for (int i = 1; i < int(Game::Count); ++i)
            if (weights_[i] >= 32 && weights_[i] > weights_[int(favorite_)]) favorite_ = Game(i);
    }
    void Advance(int64_t now, bool sleeping) {
        if (tick_ < 0) {
            tick_ = decay_ = last_ = now;
            nextLook_ = now + 16000;
        }
        int64_t seconds = (now - tick_) / 1000;
        if (seconds > 0) {
            tick_ += seconds * 1000;
            if (sleeping || now - last_ >= 3500)
                energy_ = std::min(
                    100, energy_ + int(std::min<int64_t>(seconds, 100)) * (sleeping ? 3 : 1));
            if (energy_ >= 60) tired_ = false;
        }
        // Bound catch-up work even after a long pause.
        int64_t n = (now - decay_) / 30000;
        decay_ += 30000 * n;
        for (int i = 0; i < std::min<int64_t>(n, 25); ++i) {
            bond_ = std::max(0, bond_ - 5);
            for (auto& w : weights_) w = w * 3 / 4;
        }
        Select();
        if (now - began_ >= 2450) act_ = Act::Rest;
    }
    int Start(int64_t now, Act act, Cue cue, bool silent = false) {
        act_ = act;
        began_ = now;
        direction_ = -direction_;
        return silent || night_ ? -1 : int(cue);
    }
    void Animate(Pose& pose, int t) const {
        if (act_ == Act::Rest) return;
        int hop = (t / 90) % 8;
        pose.blink = false;
        pose.glance = direction_ * (hop < 4 ? hop : 8 - hop);
        switch (act_) {
            case Act::Look:
            case Act::Invite:
                pose.glance = direction_ * (t < 650 ? -8 : t < 1500 ? 8 : 0);
                pose.mood =
                    t < 1500 ? Mood::Curious : (act_ == Act::Invite ? Mood::Wink : Mood::Happy);
                break;
            case Act::Yawn:
            case Act::Moon:
                pose.mood = t < 700 ? Mood::Surprise : Mood::Calm;
                pose.blink = t >= 700 && t < 2110;
                pose.mouth = t < 700 ? 2 : 0;
                break;
            case Act::Listen:
                pose.glance = direction_ * (t < 1000 ? 8 : 0);
                pose.mood = t < 510 ? Mood::Surprise : t < 1400 ? Mood::Curious : Mood::Happy;
                break;
            case Act::Sunrise:
                pose.blink = t < 320;
                pose.mood = t < 900 ? Mood::Curious : Mood::Happy;
                break;
            case Act::Relief:
                pose.blink = t < 600;
                pose.mood = t < 600 ? Mood::Calm : Mood::Love;
                break;
            default:
                pose.mood = t < 700 ? Mood::Wink : bond_ >= 45 ? Mood::Love : Mood::Happy;
                pose.mouth = 1 + hop % 3;
        }
    }

public:
    int Energy() const { return energy_; }
    int Bond() const { return bond_; }
    Game Favorite() const { return favorite_; }
    Act Action() const { return act_; }
    void Publish(const Pose& pose) {
        petStatus.energy = energy_;
        petStatus.bond = bond_;
        petStatus.favorite = activities[int(favorite_)];
        petStatus.routine = routine_;
        petStatus.mood = !petStatus.enabled  ? "Off"
                         : pose.dim          ? "Asleep"
                         : act_ != Act::Rest ? names[int(act_)]
                         : energy_ <= 25     ? "Tired"
                         : bond_ >= 45       ? "Affectionate"
                                             : "Calm";
    }
    // localMinute is absolute local minutes since epoch, or -1 before clock sync.
    // Never synthesize button events. Invitations cannot wake PiP or postpone a nap.
    int Step(int64_t now, int64_t localMinute, Game input, unsigned event, bool available,
             bool protectedAnimation, Pose& pose) {
        Advance(now, pose.dim);
        int hour = localMinute < 0 ? -1 : int(localMinute / 60 % 24);
        int64_t day = localMinute / 1440;
        night_ = hour >= 21 || (hour >= 0 && hour < 6);
        bool morning = hour >= 6 && hour < 11;
        routine_ = hour < 0 ? "Clock unset" : night_ ? "Night" : morning ? "Morning" : "Day";
        if (!available || pose.phase != Phase::Pet || pose.dim) {
            act_ = Act::Rest;
            accentUntil_ = 0;
            if (!pose.dim) last_ = now;
            nextLook_ = now + 14000;
            return -1;
        }
        int sound = -1;
        if (event || input != Game::None || protectedAnimation) {
            bool returning = lastPlay_ >= 0 && now - lastPlay_ >= 60000;
            last_ = now;
            nextLook_ = now + 14000;
            invited_ = false;
            act_ = Act::Rest;
            if (event) accentUntil_ = 0;
            if (event & Shake) lastShake_ = now;
            if (input != Game::None) {
                bool gentle = input == Game::Stroke || input == Game::Hug || input == Game::Swipe;
                bool soothe = gentle && now - lastShake_ < 10000;
                if (gentle) lastShake_ = -20000;
                lastPlay_ = now;
                Remember(input);
                bond_ = std::min(100, bond_ + (gentle ? 14 : 6));
                energy_ = std::max(0, energy_ - (gentle ? 5 : 9));
                ++turns_;
                // Preserve the learned face. Add a flourish when this becomes a favorite.
                if (protectedAnimation) {
                    if (input == favorite_) accentUntil_ = now + 1900;
                    if (night_) return -1;
                    if (soothe || (gentle && bond_ >= 40)) return int(Cue::Purr);
                    if (input == favorite_) return int(Cue::Bounce);
                    return -1;
                }
                if (input == Game::Clap)
                    sound = Start(now, Act::Listen, Cue::Curious);
                else if (soothe)
                    sound = Start(now, Act::Relief, Cue::Purr);
                else if (!tired_ && energy_ <= 25) {
                    tired_ = true;
                    sound = Start(now, Act::Yawn, Cue::Yawn);
                } else if (returning)
                    sound = Start(now, Act::Welcome, Cue::Wake);
                else if (input == favorite_ && turns_ % 3 == 0)
                    sound = Start(now, Act::Favorite, gentle ? Cue::Purr : Cue::Bounce);
                else if (bond_ >= 45 && energy_ > 25 && turns_ % 2 == 0)
                    sound = Start(now, Act::Bounce, Cue::Bounce);
            }
        } else if (act_ == Act::Rest && now - last_ >= 4000) {
            if (!tired_ && energy_ <= 25) {
                tired_ = true;
                sound = Start(now, Act::Yawn, Cue::Yawn);
            } else if (morning && day > dawn_) {
                dawn_ = day;
                sound = Start(now, Act::Sunrise, Cue::Wake);
            } else if (night_ && (hour < 6 ? day - 1 : day) > dusk_) {
                dusk_ = hour < 6 ? day - 1 : day;
                Start(now, Act::Moon, Cue::Yawn, true);
            } else if (!night_ && !invited_ && now - last_ >= 45000) {
                invited_ = true;
                nextLook_ = now + 25000;
                sound = Start(now, Act::Invite, Cue::Curious);
            } else if (!night_ && now >= nextLook_) {
                nextLook_ = now + 22000 + (turns_ % 4) * 1700;
                Start(now, Act::Look, Cue::Curious, true);
            }
        }
        if (act_ != Act::Rest) Animate(pose, int(now - began_));
        return sound;
    }
    void Draw(Frame& f, int64_t now) const {
        if (now < accentUntil_) {
            for (int d : {-1, 1}) f.Star(63 + 39 * d, 8, 2 + int((accentUntil_ - now) / 115) % 3);
        }
        if (act_ == Act::Rest) return;
        int t = int(now - began_);
        int wave = (t / 65) % 16;
        int rise = wave < 8 ? wave : 16 - wave;
        int x = direction_ > 0 ? 110 : 17;
        if (act_ == Act::Sunrise) {
            int y = 22 - std::min(10, t / 100);
            f.Disk(x, y, 5);
            for (int d : {-1, 1}) {
                f.Stroke(x + 7 * d, y, x + (9 + rise / 3) * d, y, 1);
                f.Stroke(x + 5 * d, y - 5, x + 8 * d, y - 8, 1);
            }
        } else if (act_ == Act::Moon || act_ == Act::Yawn) {
            f.Disk(x, 12, 8);
            f.Disk(x + 4, 9, 7, false);
            f.Star(127 - x, 10 + rise / 2, 3);
            if (t > 650) {
                int r = 4 + rise / 2;
                f.Disk(74, 46, r);
                f.Disk(74, 46, r - 2, false);
            }
        } else if (act_ == Act::Look || act_ == Act::Listen) {
            for (int j = 0; j < 3; j++) {
                int h = 2 + ((t / 90 + 3 * j) % 10);
                f.Stroke(x + j * 5 - 5, 16 - h, x + j * 5 - 5, 16 + h, 1);
            }
        } else if (act_ == Act::Invite) {
            // The pet asks for its current favorite game with a small visual hint.
            f.Disk(x, 53 - rise, 9);
            for (int j = -1; j <= 1; ++j) f.Disk(x + 4 * j, 50 - rise + std::abs(j), 1, false);
            f.Disk(x, 56 - rise, 3, false);
            if (favorite_ == Game::Stroke || favorite_ == Game::Hug || favorite_ == Game::Swipe)
                f.Heart(x, 10 + rise / 2, 4);
            else if (favorite_ == Game::Tilt)
                f.Stroke(x - 6, 10 + rise, x + 6, 18 - rise, 2);
            else if (favorite_ == Game::Rhythm || favorite_ == Game::Tap) {
                for (int d : {-1, 1}) f.Disk(x + d * 5, 13, 2 + ((t / 250) % 2 == (d > 0)));
            } else
                f.Star(x, 12, 3 + rise / 3);
        } else {
            for (int d : {-1, 1}) {
                int side = 63 + d * 49;
                if (act_ == Act::Relief || bond_ >= 45)
                    f.Heart(side, 34 - (t / 36) % 28, 3 + rise / 4);
                else
                    f.Star(side, 15 + rise, 3 + rise / 3);
                if (act_ == Act::Favorite) f.Star(side - d * 10, 8 + rise / 2, 3);
            }
        }
    }
};
}  // namespace pip
