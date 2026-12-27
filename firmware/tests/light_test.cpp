#include "../light.h"
#include <cassert>
#include <cstdio>

using namespace pip;
int main() {
    LightState l;
    Pose p;
    auto color = [&](int64_t time = 500) { return LightColor(time, p, l); };
    assert(ReadMode(-1) == LightMode::Mood && ReadMode(23) == LightMode::Mood);
    assert(NextMode(ReadMode(0)) == LightMode::Status);
    assert(NextMode(ReadMode(1)) == LightMode::Off);
    assert(NextMode(ReadMode(2)) == LightMode::Mood);

    auto ready = color();
    assert(ready.g > ready.r && ready.g > ready.b);
    p.offline = true;
    assert(color().r > 0 && color().b == 0 && color().g == 0);
    l.state = kDeviceStateStarting;
    l.local = true;
    auto pet = color();
    assert(pet.r > pet.g && pet.b > 0);
    p.mood = Mood::Love;
    assert(color().r > pet.r && color().b > pet.b);
    l.mode = LightMode::Status;
    assert(color() == pet);
    l.mode = LightMode::Mood;
    l.timer = true;
    assert(color().b == 0 && color().g > 0);
    l.timer = false;
    l.alarm_until = 5000;
    assert(color(500).r > color(0).r && color(5000).b > 0);
    p.phase = Phase::Listening;
    assert(color().b == 24 && color().r == 0);
    p.phase = Phase::Connecting;
    assert(color().b > 0 && color().r > 0 && color().g == 0);
    p.phase = Phase::Speaking;
    p.mouth = 0;
    auto quiet = color();
    p.mouth = 3;
    assert(quiet.g > 0 && color().g > quiet.g && color().b > quiet.b);
    p.phase = Phase::Pet;
    p.dim = true;
    assert(color() == Rgb{});
    l.state = kDeviceStateWifiConfiguring;
    l.pairing = true;
    assert(color().r > color().g && color().g > 0 && color().b == 0);
    l.pairing = false;
    assert(color() == Rgb{});
    l.local = false;
    l.state = kDeviceStateIdle;
    l.alarm_until = 0;
    l.error = true;
    p.dim = false;
    assert(color().r > 0 && color().g == 0 && color().b == 0);
    for (int s = kDeviceStateUnknown; s <= kDeviceStateFatalError; ++s) {
        l.state = static_cast<DeviceState>(s);
        for (int i = 0; i < 10000; ++i) {
            p.phase = static_cast<Phase>(i % 4);
            p.mood = static_cast<Mood>(i % 10);
            p.mouth = (i / 4) % 5;
            l.mode = ReadMode(i % 3);
            l.pairing = i % 9 == 0;
            l.error = i % 7 == 0;
            p.offline = i % 11 == 0;
            p.blank = i % 17 == 0;
            Rgb c = color(180000000000LL + i * 50);
            assert(c.r >= 0 && c.g >= 0 && c.b >= 0 && c.r <= 24 && c.g <= 24 && c.b <= 24);
            if (l.mode == LightMode::Off)
                assert(c == Rgb{});
        }
    }
    puts("PASS: light modes, priorities, nap, boot, timer, audio, brightness and uptime");
}
