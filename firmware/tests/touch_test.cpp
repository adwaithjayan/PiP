#include <cassert>
#include <cstdio>
#include "../touch.h"
using namespace pip;
int main() {
    TouchPads one;
    int64_t now = 0;
    auto sample = [&](int ms, int mask, bool two = false) {
        unsigned actions = 0;
        for (int i = 0; i < ms; i += 5, now += 5)
            actions |= one.Step(now, mask & 1, mask & 2, 350, 370, two);
        return actions;
    };
    assert(!sample(5, 1) && !sample(20, 0));  // Bounce.
    assert(sample(20, 1) == Contact && sample(255, 0) == Tap);
    assert(sample(420, 1) == Contact && sample(25, 0) == Cuddle);
    assert(sample(40, 1) == Contact && sample(280, 0) == Tap);  // No post-stroke dead time.
    assert(sample(1000, 1) == Contact && sample(40, 0) == Cuddle);
    assert(sample(1300, 1) == (Hold | Contact) && !sample(300, 0));
    auto pair = [&] {
        for (int i = 0; i < 2; i++) assert(sample(75, 1) == Contact && !sample(85, 0));
    };
    pair();
    assert(sample(240, 0) == DoubleTap);
    pair();
    assert(sample(50, 1) == Contact && sample(30, 0) == Timer);
    assert(!sample(450, 0));
    assert(sample(80, 2, true) == Contact && sample(410, 0, true) == WinkTap);
    assert(sample(95, 1, true) == Contact && !sample(45, 0, true));
    assert(sample(110, 2, true) == (Contact | SwipeRight | Cuddle) && !sample(35, 0, true));
    assert(sample(90, 2, true) == Contact &&
           sample(120, 3, true) == (Contact | SwipeLeft | Cuddle));
    assert(!sample(60, 0, true));
    assert(sample(1250, 3, true) == (Contact | Hug | Cuddle) && !sample(80, 0, true));
    assert(sample(60, 1, true) == Contact && sample(450, 0, true) == Tap);
    puts(
        "PASS 5 ms touch scans, bounce, brief taps, no dead time, double/triple, hold, wink, "
        "swipes and hug");
}
