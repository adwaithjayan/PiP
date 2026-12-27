#include <cassert>
#include <cstdio>
#include <set>
#include <string>
#include "../face.h"
using namespace pip;
int main() {
    Behavior pet(42);
    auto step = [&](int64_t t, unsigned e = 0) {
        return pet.Step(t, e, Phase::Pet, true, Mood::Calm, 0);
    };
    assert(step(0).offline);
    assert(step(100, Tap).mood == Mood::Happy);
    assert(step(2000, Tap).mood == Mood::Love);
    assert(step(4500, Tap).mood == Mood::Wink);
    assert(step(6500, Tap).mood == Mood::Surprise);
    assert(step(7000, Shake).mood == Mood::Dizzy);
    assert(step(8900).mood == Mood::Dizzy);
    assert(step(9300).mood != Mood::Dizzy);
    assert(step(10200, Hold).dim);
    assert(!step(12200, Hold).dim);
    assert(!step(102199).dim);
    assert(step(102200).dim);
    assert(!step(282199).blank);
    assert(step(282200).blank);
    auto awake = step(282300, Tap);
    assert(!awake.dim && !awake.blank && awake.mood == Mood::Happy);
    assert(step(283300, Hold).dim);
    auto active = pet.Step(285000, Shake, Phase::Listening, false, Mood::Sad, 5000);
    assert(active.phase == Phase::Listening && !active.offline && !active.dim &&
           active.mood == Mood::Curious);
    active = pet.Step(285300, Hold, Phase::Speaking, false, Emotion("loving"), 15500);
    assert(active.mouth == 3 && active.mood == Mood::Love && !active.dim);
    for (int i = 1; i <= 3; ++i) {
        active = pet.Step(285300 + 50 * i, 0, Phase::Speaking, false, Emotion("happy"), 0);
        assert(active.mouth == 3 - i);
    }
    assert(step(285500).offline && !step(285510).dim);
    assert(Emotion("angry") == Mood::Grumpy && Emotion("unexpected") == Mood::Calm);
    Motion imu;
    assert(!imu.Sample(1, 0, 0, 8192));
    assert(!imu.Sample(51, 0, 0, 8192));
    assert(!imu.Sample(101, 17000, 0, 8192));
    assert(!imu.Sample(651, 0, 0, 8192));
    assert(imu.Sample(701, 17000, 0, 8192));
    assert(!imu.Sample(751, -32768, 32767, 32767));
    assert(!imu.Sample(801, 32767, -32768, -32768));
    MicCheck mic;
    using M = MicCheck::Change;
    assert(mic.Update(5, false, true) == M::None && mic.Current(5) == Phase::Pet);
    assert(mic.Update(100, true, true) == M::Record);
    assert(mic.Update(3050, true, true) == M::None && mic.Current(3050) == Phase::Listening);
    assert(mic.Update(3100, true, false) == M::Play && mic.Current(3100) == Phase::Speaking);
    assert(mic.Update(3200, true, true) == M::None);
    assert(mic.Current(6300) == Phase::Pet);
    assert(mic.Update(6300, true, true) == M::Record);
    Countdown alarm;
    using C = Countdown::Change;
    assert(alarm.Update(2200, true) == C::Started && alarm.Seconds(2200) == 300);
    assert(alarm.Update(2300, true) == C::Cancelled && alarm.Seconds(2301) == 0);
    assert(alarm.Update(4000, true) == C::Started);
    assert(alarm.Seconds(303999) == 1 && alarm.Update(303999, false) == C::None);
    assert(alarm.Update(304000, false) == C::Done && alarm.Seconds(304000) == 0);
    assert(alarm.Update(304001, false) == C::None);
    std::set<std::string> frames;
    Frame f;
    static_assert(sizeof(f) == 1025);
    for (int i = 0; i < 10; ++i) {
        Pose p;
        p.mood = static_cast<Mood>(i);
        f.Face(p, 200);
        assert(f.bytes[0] == 0x40);
        frames.emplace(reinterpret_cast<const char*>(f.bytes + 1), 1024);
    }
    assert(frames.size() == 10);
    f.Reset();
    f.Dot(-1, 0);
    f.Dot(128, 64);
    f.Dot(127, 63);
    assert(f.bytes[1024] == 0x80 && f.bytes[0] == 0x40);
    f.Text("XIAOZHI.ME 123456", 60, 2);
    for (int i = 0; i < 2000; ++i) {
        int64_t t = 180000000000LL + i * 50;
        auto p = pet.Step(t, i % 97 == 0 ? unsigned(Tap) : 0, static_cast<Phase>((i / 100) % 4),
                          false, static_cast<Mood>((i / 10) % 10), i % 12000);
        f.Face(p, t);
        assert(f.bytes[0] == 0x40);
    }
    puts(
        "PASS: modes, gestures, offline fallback, motion filtering, mic check, countdown, ten "
        "faces, page "
        "layout and long uptime");
}
