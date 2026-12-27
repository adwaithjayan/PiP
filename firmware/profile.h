#pragma once
#include <cstring>
#include "options.h"
namespace pip {
// One validated record protects against partial updates to settings that must agree.
struct Profile {
    static constexpr int Schema = 2;
    Options pins{};
    char name[17] = "PiP";
#define PIP_FIELD(key, initial, low, high) int32_t key = initial;
#include "profile_fields.inc"
#undef PIP_FIELD

    static bool Allowed(std::string_view s) {
        if (s.empty() || s.size() > 16 || s.front() == ' ' || s.back() == ' ')
            return false;
        for (char c : s)
            if ((c < 'A' || c > 'Z') && (c < 'a' || c > 'z') && c != ' ')
                return false;
        return s.find("  ") == std::string_view::npos;
    }
    bool Valid() const {
        if (!pins.Valid() || name[16] || !Allowed(name))
            return false;
#define PIP_FIELD(key, initial, low, high) \
    if (key < low || key > high)           \
        return false;
#include "profile_fields.inc"
#undef PIP_FIELD
        return true;
    }
    // Schema 1 stored just the layout. Its wake templates live in a separate NVS key.
    static Profile Upgrade(const Options& old) {
        Profile p;
        if (old.Valid()) {
            p.pins = old;
            std::strcpy(p.name, "Lumi");
        }
        return p;
    }
    int16_t Amplify(int16_t sample) const {
        return static_cast<int16_t>(std::clamp(int(sample) * int(micGain) / 100, -32768, 32767));
    }
};
}  // namespace pip
