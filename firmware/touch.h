#pragma once
#include "behavior.h"
#include "options.h"

namespace pip {
// One clock for both TTP223 inputs. Report contact immediately for visual
// feedback, defer only ambiguous single/double taps until the next tap window.
class TouchPads {
    struct Pad {
        bool last = false, stable = false;
        int64_t changed = 0;
        bool Sample(bool raw, int64_t now) {
            if (last != raw) {
                last = raw;
                changed = now;
            }
            if (now - changed >= 10) stable = raw;
            return stable;
        }
    } a_, b_;
    Stroke gesture_;
    int64_t down_ = 0, tap_due_ = 0, b_at_ = 0;
    bool left_ = false, right_ = false, consumed_ = false, b_pending_ = false;
    int taps_ = 0;

public:
    unsigned Step(int64_t now, bool left, bool right, int stroke, int swipe, bool two,
                  bool teaching = false) {
        bool a = a_.Sample(left, now), b = b_.Sample(two && right, now);
        // Discard pending tap timers and consume a contact held past cancellation.
        // The debounce state still feeds the touch classifier throughout the lesson.
        if (teaching) {
            gesture_ = {};
            taps_ = 0;
            b_pending_ = false;
            left_ = a;
            right_ = b;
            consumed_ = a || b;
            return 0;
        }
        unsigned event = 0;
        if (a && !left_) {
            down_ = now;
            event |= Contact;
        }
        if (b && !right_) {
            b_at_ = now;
            b_pending_ = true;
            event |= Contact;
        }
        int direction = gesture_.Step(now, a, b, stroke, swipe);
        if (direction && !consumed_) {
            event |= Cuddle;
            if (direction == Stroke::Hug)
                event |= Hug;
            else if (direction == 1 || direction == -1)
                event |= direction == 1 ? SwipeRight : SwipeLeft;
            consumed_ = true;
        }
        if (!consumed_ && a && now - down_ >= 1150) {
            event |= Hold;
            consumed_ = true;
        }
        if (consumed_) {
            taps_ = 0;
            b_pending_ = false;
            if (!a && !b) consumed_ = false;
        } else {
            if (!a && left_) {
                ++taps_;
                tap_due_ = std::max(now + 230, two ? down_ + swipe : now);
            }
            if (taps_ == 3 || (taps_ && !a && now >= tap_due_)) {
                event |= taps_ == 3 ? Timer : taps_ == 2 ? DoubleTap : Tap;
                taps_ = 0;
            }
            if (b_pending_ && !b && now - b_at_ >= swipe) {
                event |= WinkTap;
                b_pending_ = false;
            }
        }
        left_ = a;
        right_ = b;
        return event;
    }
    int State() const { return int(left_) + 2 * int(right_); }
};
}  // namespace pip
