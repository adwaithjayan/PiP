#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace pip {
// Short nonverbal pet sounds. A card can override any individual sound by name.
enum class Cue {
    Smile,
    Love,
    Wink,
    Surprise,
    Dizzy,
    Sleep,
    Wake,
    Timer,
    Curious,
    Purr,
    Bounce,
    Yawn,
    Count
};
inline constexpr const char* CueNames[] = {"HAPPY", "LOVE",  "WINK",    "WOW",  "DIZZY",  "SLEEP",
                                           "WAKE",  "TIMER", "CURIOUS", "PURR", "BOUNCE", "YAWN"};
static_assert(sizeof(CueNames) / sizeof(*CueNames) == int(Cue::Count));
struct SoundSettings {
    int32_t order = 0, style = 0, gain = 60, custom = 1;
    bool Valid() const {
        return order >= 0 && order <= 3 && style >= 0 && style <= 2 && gain >= 0 && gain <= 100 &&
               custom >= 0 && custom <= 1;
    }
};
class Chirp {
    float phase_ = 0;

public:
    static int Length(Cue cue) {
        constexpr int lengths[] = {180, 490, 110, 210, 410, 550, 270, 580, 220, 580, 285, 490};
        return lengths[int(cue)] * 24;
    }
    int16_t Sample(Cue cue, int i, int style) {
        const float t = float(i) / Length(cue);
        float pitch = 500, shape = 1;
        switch (cue) {
            case Cue::Smile:
                pitch = 490 + 670 * t;
                break;
            case Cue::Love:
                pitch = 230 + 30 * std::sin(20 * t);
                shape = 0.6f + 0.4f * std::sin(84 * t);
                break;
            case Cue::Wink:
                pitch = 1450 - 860 * t;
                break;
            case Cue::Surprise:
                pitch = 370 + 1220 * t * t;
                break;
            case Cue::Dizzy:
                pitch = 520 + 240 * std::sin(25 * t);
                break;
            case Cue::Sleep:
                pitch = 350 - 200 * t;
                break;
            case Cue::Wake:
                pitch = 270 + 810 * t;
                break;
            case Cue::Curious:
                pitch = 430 + 660 * t * t;
                shape = 0.55f;
                break;
            case Cue::Purr:
                pitch = 172 + 19 * std::sin(35 * t);
                shape = 0.43f + 0.27f * std::sin(97 * t);
                break;
            case Cue::Bounce:
                pitch = 650 + 310 * std::sin(13 * t);
                shape = 0.44f + 0.34f * std::sin(39 * t);
                break;
            case Cue::Yawn:
                pitch = 510 - 290 * t + 90 * std::sin(5 * t);
                shape = 0.6f;
                break;
            case Cue::Timer:
                pitch = 930;
                shape = 0.5f - 0.5f * std::cos(18.849556f * t);
                break;
            default:
                return 0;
        }
        phase_ += pitch * (style == 1 ? 1.25f : style == 2 ? 0.80f : 1.f) / 24000.f;
        if (phase_ >= 1.f) phase_ -= 1.f;
        float wave = style == 2 ? 4 * std::abs(phase_ - 0.5f) - 1 : std::sin(6.283185f * phase_);
        return int16_t(9200.f * wave * shape * std::sin(3.141593f * t));
    }
};
}  // namespace pip
