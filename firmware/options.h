#pragma once
#include <algorithm>
#include <cstdint>
#include <string_view>
namespace pip {
// The same ordered list is used in the USB editor and in flash. Never
// silently reinterpret an earlier pin layout after a firmware update.
struct Options {
    static constexpr int Count = 28;
    int32_t values[Count] = {1,  2,  3,  4,  5, 6,   7, 8, 9, 10, 11, 12, 13, 14,
                             15, 16, 17, 18, 1, 100, 0, 0, 0, 0,  0,  0,  0,  0};
    enum Key { Pixels = 18, Brightness, Extra, Sd, TwoPads, Zone, Weather, Lat, Lon, StartPage };
    int operator[](int i) const { return values[i]; }
    bool Valid() const {
        uint32_t used = 0;
        for (int i = 0; i < 18; i++) {
            int pin = values[i];
            if (pin < 1 || pin > 18 || (used & (1u << pin)))
                return false;
            used |= 1u << pin;
        }
        // GPIO3 is a strap pin. Leave it on the mic clock. Exclude USB and flash pins.
        auto bounded = [&](int k, int low, int high) {
            return values[k] >= low && values[k] <= high;
        };
        return values[2] == 3 && bounded(Pixels, 1, 8) && bounded(Brightness, 5, 100) &&
               bounded(Extra, 0, 1) && bounded(Sd, 0, 1) && bounded(TwoPads, 0, 1) &&
               bounded(Zone, -720, 840) && bounded(Weather, 0, 1) && bounded(Lat, -9000, 9000) &&
               bounded(Lon, -18000, 18000) && bounded(StartPage, 0, 2);
    }
};

enum class Page { Pet, Clock, Weather };
enum class Intent {
    None,
    PetOnly,
    Face,
    Clock,
    Weather,
    PlaylistStart,
    Track1,
    Track2,
    Track3,
    Track4,
    Track5,
    Track6
};
inline Intent Command(std::string_view text, std::string_view name = "Lumi") {
    char buf[65]{};
    unsigned n = 0;
    bool space = false;
    for (unsigned char c : text) {
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        if (c == ' ' || c == '\t' || c == ',' || c == '.' || c == '!' || c == '?') {
            space = n > 0;
            continue;
        }
        if (((c < 'a' || c > 'z') && (c < '1' || c > '6')) || n >= 62)
            return Intent::None;
        if (space)
            buf[n++] = ' ';
        space = false;
        buf[n++] = c;
    }
    std::string_view s(buf, n);
    if (s.substr(0, 4) == "hey " && name.size() <= 16 && s.size() > 4 + name.size() &&
        s[4 + name.size()] == ' ') {
        for (size_t i = 0; i < name.size(); ++i) {
            char c = name[i];
            if (c >= 'A' && c <= 'Z')
                c += 'a' - 'A';
            if (s[i + 4] != c)
                return Intent::None;
        }
        s.remove_prefix(5 + name.size());
    }
    if (s.substr(0, 7) == "please ")
        s.remove_prefix(7);
    if (s.size() > 7 && s.substr(s.size() - 7) == " please")
        s.remove_suffix(7);
    if (s == "play my music" || s == "play music" || s == "play my playlist" ||
        s == "play some music" || s == "play a song" || s == "play a music")
        return Intent::PlaylistStart;
    if (s.substr(0, 11) == "play track ") {
        constexpr std::string_view nums[] = {"one", "two", "three", "four", "five", "six"};
        auto suffix = s.substr(11);
        for (int i = 0; i < 6; i++)
            if (suffix == nums[i] || (suffix.size() == 1 && suffix[0] == '1' + i))
                return Intent(int(Intent::Track1) + i);
    }
    if (s == "switch to pet mode" || s == "enter pet mode")
        return Intent::PetOnly;
    if (s == "show face" || s == "show your face" || s == "switch to face mode")
        return Intent::Face;
    if (s == "show clock" || s == "show the clock" || s == "switch to clock mode")
        return Intent::Clock;
    if (s == "show weather" || s == "show the weather" || s == "switch to weather mode")
        return Intent::Weather;
    return Intent::None;
}

// A single binary pad only tells us contact duration. With two separate pads,
// detect the order of rising edges and suppress the button library's later tap.
class Stroke {
public:
    int Step(int64_t now, bool a, bool b, int stroke = 350, int swipe = 370) {
        int event = 0;
        if (a && !left_) {
            since_ = now;
            if (now - right_at_ <= swipe && !bounced_)
                event = -1;
            left_at_ = now;
        }
        if (b && !right_ && !(a && !left_)) {
            if (now - left_at_ <= swipe && !bounced_)
                event = 1;
            right_at_ = now;
        }
        if (!a && left_ && !bounced_ && now - since_ >= stroke && now - since_ < 950)
            event = 2;
        if (event) {
            bounced_ = true;
            mute_to_ = now + 900;
            right_at_ = left_at_ = -1000;
        }
        if (!a && !b)
            bounced_ = false;
        left_ = a;
        right_ = b;
        return event;
    }
    bool Suppress(int64_t now) const { return now < mute_to_; }

private:
    bool left_ = false, right_ = false, bounced_ = false;
    int64_t left_at_ = -1000, right_at_ = -1000, since_ = 0, mute_to_ = 0;
};
}  // namespace pip
