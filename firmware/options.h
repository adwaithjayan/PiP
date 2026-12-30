#pragma once
#include <algorithm>
#include <cstdint>
#include <string_view>
#include "strip_names.h"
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
            // Only the second digital input may use the exposed UART RX pad.
            if (i == 17 && pin == 44)
                continue;
            if (pin < 1 || pin > 18 || (used & (1u << pin)))
                return false;
            used |= 1u << pin;
        }
        // GPIO3 is a strap pin. Keep it reserved. Exclude USB and flash pins.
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
// A single binary pad only tells us contact duration. With two separate pads,
// detect the order of rising edges and suppress the button library's later tap.
class Stroke {
public:
    static constexpr int Hug = 3;
    int Step(int64_t now, bool a, bool b, int stroke = 350, int swipe = 370) {
        int event = 0;
        // Both contacts within a scan of each other make one hug.
        if (a && b && !bounced_ &&
            ((!left_ && !right_) || (!left_ && now - right_at_ <= 70) ||
             (!right_ && now - left_at_ <= 70))) {
            event = Hug;
            bounced_ = true;
        }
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
        if (bounced_)
            mute_to_ = std::max(mute_to_, now + 450);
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
