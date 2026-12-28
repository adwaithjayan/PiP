#include <cassert>
#include <cmath>
#include <cstdio>
#include "face.h"
#include "mic_filter.h"
#include "options.h"
#include "strip.h"
using namespace pip;
int main() {
    auto request = [](std::string_view s) {
        uint32_t c = 0;
        auto cmd = Command(s, "PiP", &c);
        assert(cmd == Intent::None);
        return c;
    };
    assert(request("Hey PiP, set the external LED to purple.") == 0xa000ff);
    assert(request("Turn off the external LED") == 0);
    assert(request("Please make the external LEDs warm white") == 0xffb86c);
    assert(request("Change the LED strip colour to green!") == 0x00ff00);
    assert(request("External LED rainbow") == Strip::Rainbow);
    assert(request("Set strip to follow") == Strip::Follow);
    assert(request("Do not set the strip to red") == Strip::Invalid);
    assert(request("Someone said set the LED strip to red") == Strip::Invalid);
    assert(request("strip set to red and turn off music") == Strip::Invalid);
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
    MicFilter filter;
    unsigned clips = 0;
    assert(filter.Process(50000 * 4096, 50, false, clips) == 25000 && clips == 0);
    assert(filter.Process(-50000 * 4096, 50, false, clips) == -25000 && clips == 0);
    assert(filter.Process(INT32_MIN, 250, true, clips) == -32768 && clips == 1);
    assert(filter.Process(INT32_MAX, 250, true, clips) == 32767 && clips == 2);
    filter.Reset();
    for (int i = 0; i < 2000; i++)
        filter.Process(1200 * 4096, 100, true, clips);
    assert(std::abs(filter.Process(1200 * 4096, 100, true, clips)) <= 1);
    auto rms = [&](float freq) {
        filter.Reset();
        double e = 0;
        for (int i = 0; i < 16000; i++) {
            int y = filter.Process(int(40960000 * std::sin(i * 6.283185 * freq / 16000)), 100, true,
                                   clips);
            e += y * y;
        }
        return std::sqrt(e / 16000);
    };
    assert(rms(1000) > 6700 && rms(30) < 3000 && clips == 2);
    Listening cfg;
    assert(cfg.Valid() && cfg.filter && !cfg.manual);
    cfg.manual = 2;
    assert(!cfg.Valid());
    puts(
        "PASS external LED commands and limits, simultaneous tap / swipe separation, DC removal, "
        "gain before clipping and voice-band retention");
}
