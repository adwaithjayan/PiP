#include <cassert>
#include <cmath>
#include <cstdio>
#include "face.h"

#include "options.h"
#include "strip.h"
using namespace pip;
int main() {
    assert(Strip::Parse("#FaC5b4") == 0xfac5b4 && Strip::Parse("#aaffgf") == Strip::Invalid);
    Rgb original{2, 3, 4};
    assert(Strip::Color(Strip::Follow, original, 400) == original);
    assert(Strip::Color(0, original, 100) == Rgb{});
    for (int t = 0; t < 7000; t += 20) {
        auto c = Strip::Color(Strip::Rainbow, original, t);
        assert(c.r <= 25 && c.g <= 25 && c.b <= 25 && c.r + c.g + c.b >= 25);
    }
    Stroke pads;
    assert(pads.Step(1000, true, true) == Stroke::Hug);
    assert(!pads.Step(1100, true, true) && pads.Suppress(1100));
    assert(!pads.Step(1300, false, true) && !pads.Step(1370, false, false));
    assert(pads.Suppress(1580) && !pads.Suppress(2300));
    assert(!pads.Step(3000, true, false) && pads.Step(3050, true, true) == Stroke::Hug);
    assert(!pads.Step(3100, false, false));
    assert(!pads.Step(5000, false, true) && pads.Step(5050, true, true) == Stroke::Hug);
    assert(!pads.Step(5150, false, false));
    assert(!pads.Step(7000, false, true) && pads.Step(7200, true, true) == -1);
    assert(!pads.Step(7410, false, false));
    assert(!pads.Step(8400, true, false) && pads.Step(8550, true, true) == 1);
    Frame a, b;
    a.Hug(0);
    b.Hug(450);
    assert(memcmp(a.bytes, b.bytes, sizeof(a.bytes)));
    puts("PASS light effects, swipes and two-pad hug");
}
