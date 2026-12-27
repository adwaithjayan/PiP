#pragma once

#include "../../device_state.h"
#include "behavior.h"

namespace pip {
// Keep values stable. They are also the stored lighting preference.
enum class LightMode : int { Mood = 0, Status = 1, Off = 2 };

inline LightMode ReadMode(int value) {
    return value == 2 ? LightMode::Off : value == 1 ? LightMode::Status : LightMode::Mood;
}

inline LightMode NextMode(LightMode mode) { return ReadMode((static_cast<int>(mode) + 1) % 3); }

struct Rgb {
    int r = 0, g = 0, b = 0;
    bool operator==(const Rgb& c) const { return r == c.r && g == c.g && b == c.b; }

    Rgb Scale(int level) const {
        return {(r * level + 50) / 100, (g * level + 50) / 100, (b * level + 50) / 100};
    }
};

// Time is monotonic in milliseconds. A smooth, integer brightness envelope
// keeps the colors visible even at the lowest point in a pulse.
inline Rgb Pulse(Rgb color, int64_t now, int period, int floor = 25) {
    int t = static_cast<int>((now % period) * 200 / period);
    if (t > 100)
        t = 200 - t;
    int smooth = t * t * (300 - 2 * t) / 10000;
    return color.Scale(floor + (100 - floor) * smooth / 100);
}

struct LightState {
    LightMode mode = LightMode::Mood;
    DeviceState state = kDeviceStateIdle;
    bool local = false;
    bool error = false;
    bool pairing = false;
    int64_t alarm_until = 0;
    bool timer = false;
};

// Only the pet task samples the display and audio state. Keep the light in
// sync with the current face, including the offline microphone check.
inline Rgb LightColor(int64_t now, const Pose& p, const LightState& s) {
    if (s.mode == LightMode::Off)
        return {};
    if (s.state == kDeviceStateUpgrading)
        return Pulse({12, 12, 12}, now, 1900);
    if (s.state == kDeviceStateFatalError)
        return {20, 0, 0};
    if (s.pairing)
        return Pulse({22, 7, 0}, now, 1700);
    if (p.dim || p.blank)
        return {};

    switch (p.phase) {
        case Phase::Listening:
            return {0, 3, 24};
        case Phase::Connecting:
            return Pulse({14, 0, 24}, now, 1200);
        case Phase::Speaking:
            return Rgb{0, 21, 24}.Scale(28 + 24 * std::clamp(p.mouth, 0, 3));
        case Phase::Pet:
            break;
    }

    if (now < s.alarm_until)
        return Pulse({24, 17, 0}, now, 1000, 12);
    if (s.error)
        return Pulse({20, 0, 0}, now, 2200);
    if (s.state == kDeviceStateWifiConfiguring)
        return Pulse({22, 7, 0}, now, 1700);
    if (!s.local) {
        if (s.state == kDeviceStateStarting || s.state == kDeviceStateActivating)
            return Pulse({14, 0, 24}, now, 1800);
        if (p.offline)
            return Pulse({20, 0, 0}, now, 2200);
    }
    if (s.timer)
        return Pulse({15, 11, 0}, now, 3600);
    if (s.mode == LightMode::Mood) {
        switch (p.mood) {
            case Mood::Love:
                return Pulse({24, 0, 7}, now, 1150, 45);
            case Mood::Happy:
            case Mood::Wink:
                return {18, 10, 0};
            case Mood::Dizzy:
            case Mood::Surprise:
                return Pulse({24, 3, 0}, now, 900);
            case Mood::Curious:
                return {5, 1, 12};
            default:
                break;
        }
    }
    return s.local ? Rgb{8, 2, 3} : Rgb{0, 7, 1};
}
}  // namespace pip
