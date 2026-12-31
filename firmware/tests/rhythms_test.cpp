#include "touch_play.h"
#include "touch.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <string>
using namespace pip;

struct Board {
    RhythmCoach coach;
    GestureModel saved;
    TouchPads pads;
    TouchHistory history;
    TouchBurst burst;
    Affection pet;
    TouchMood mood = TouchMood::None;
    int writes = 0, match = -1, swipe = 370;
    unsigned event = 0, all = 0;
    int64_t now = 0;
    bool two = false, imu = false, busy = false, connected = true;
    // Five millisecond pad scans, twenty display updates per second.
    void Feed(int ms, int mask = 0, Acceleration a = {0, 0, 8192}) {
        for (int i = 0; i < ms; i += 5) {
            now += 5;
            event |= pads.Step(now, mask & 1, mask & 2, 350, swipe, two, coach.Teaching());
            history.Sample(now, pads.State());
            if (now % 50) continue;
            burst = history.Read(now, a, imu, swipe);
            if (connected) coach.Connected(now);
            auto r = pet.Step(now, event, burst);
            if (r != TouchMood::None) mood = r;
            all |= event;
            int result =
                coach.Step(now, burst, true, busy, event & Shake, [&](const GestureModel& m) {
                    saved = m;
                    ++writes;
                    return true;
                });
            if (result >= 0) {
                assert(match == -1);
                match = result;
            }
            event = 0;
        }
    }
    void Ready() {
        Feed(2000);
        match = -1;
        mood = TouchMood::None;
        all = 0;
    }
    void Request(int id) {
        assert(coach.Request(id));
        Feed(100);
    }
    int Rhythm(int first, int second, int gap = 200, int left = 1, int right = 1,
               bool rock = false) {
        Ready();
        Feed(first, left);
        Feed(gap);
        Feed(second, right, rock ? Acceleration{5000, 0, 6500} : Acceleration{0, 0, 8192});
        Feed(850);
        return match;
    }
};

int main() {
    Board b;
    const int first[] = {150, 700, 700}, second[] = {700, 150, 700};
    for (int slot = 0; slot < 3; ++slot) {
        b.Request(slot);
        assert(b.Rhythm(first[slot], second[slot]) == -1 && b.coach.takes == 1 && !b.all);
        assert(b.Rhythm(first[slot] - 35, second[slot] + 30, 180) == -1 && b.coach.takes == 2);
        assert(b.Rhythm(first[slot] + 30, second[slot] - 35, 225) == slot);
        assert(b.writes == slot + 1 && !b.coach.Teaching() && !b.all);
    }
    assert(b.saved.Valid() && b.saved.Mask() == 7);
    Board restored;
    restored.coach.Init(b.saved);
    int hits = 0;
    for (int slot = 0; slot < 3; ++slot)
        for (int delta : {-55, 0, 55})
            for (int delta2 : {-45, 0, 45})
                for (int gap : {150, 200, 250}) {
                    assert(restored.Rhythm(first[slot] + delta, second[slot] + delta2, gap) ==
                           slot);
                    ++hits;
                }
    assert(restored.Rhythm(150, 150) == -1);
    assert(restored.Rhythm(150, 700, 480) == -1);
    assert(restored.Rhythm(150, 700, 20) == -1);
    assert(restored.Rhythm(150, 700, 600) == -1);
    assert(restored.Rhythm(150, 1300) == -1 && (restored.all & Hold));
    restored.two = true;
    assert(restored.Rhythm(150, 700, 200, 2, 1) == -1);
    assert(restored.Rhythm(150, 700, 200, 3, 1) == -1 && (restored.all & Hug));
    restored.Ready();
    for (int i = 0; i < 3; ++i) {
        restored.Feed(110, 1);
        restored.Feed(100);
    }
    restored.Feed(900);
    assert(restored.match == -1 && (restored.all & Timer) && restored.mood == TouchMood::None);
    restored.Request(RhythmCoach::Pause);
    assert(restored.saved.paused && restored.Rhythm(150, 700) == -1);
    restored.Request(RhythmCoach::Resume);
    assert(restored.Rhythm(150, 700) == 0);
    restored.Request(RhythmCoach::Forget);
    assert(restored.saved.Mask() == 6 && restored.Rhythm(150, 700) == -1);

    // Optional second pad and motion sensor provide additional features.
    Board combo;
    combo.imu = combo.two = true;
    combo.swipe = 700;
    combo.Request(1);
    for (int i = 0; i < 3; ++i)
        assert(combo.Rhythm(700, 125, 210, 1, 2, true) == (i == 2 ? 1 : -1));
    assert(combo.Rhythm(700, 125, 210, 1, 2, true) == 1);
    assert(combo.Rhythm(700, 125, 210, 1, 2, false) == -1);
    assert(combo.Rhythm(700, 125, 210, 2, 1, true) == -1);
    combo.busy = true;
    assert(combo.Rhythm(700, 125, 210, 1, 2, true) == -1);
    combo.busy = false;
    combo.Request(0);
    assert(combo.Rhythm(700, 125, 210, 1, 2, true) == -1 && !combo.coach.takes);
    assert(std::string(combo.coach.status.load()) == "TOO SIMILAR");
    combo.Feed(300, 1);
    assert(combo.coach.Request(RhythmCoach::Cancel));
    combo.Feed(1800, 1);
    combo.Feed(900);
    assert(!combo.all && !combo.coach.Teaching() && combo.writes == 1);
    combo.Request(1);
    assert(combo.Rhythm(125, 150) == -1 && combo.coach.takes == 1);
    combo.connected = false;
    combo.Feed(5300);
    assert(!combo.coach.Teaching() && combo.writes == 1);
    assert(combo.Rhythm(700, 125, 210, 1, 2, true) == 1);

    Board a;
    a.Ready();
    for (int i = 0; i < 3; ++i) {
        a.Feed(100, 1);
        a.Feed(700);
    }
    assert(a.mood == TouchMood::Giggle && !(a.all & Timer));
    a.Ready();
    a.Feed(540, 1);
    a.Feed(950);
    assert(a.mood == TouchMood::None);
    a.Feed(500, 1);
    a.Feed(950);
    assert(a.mood == TouchMood::Nuzzle);
    a.Feed(11000);
    a.event = Shake;
    a.Feed(1000);
    a.Feed(500, 1);
    a.Feed(950);
    assert(a.mood == TouchMood::Nuzzle);
    a.imu = true;
    a.Ready();
    a.Feed(550, 1, {3200, 0, 7500});
    a.Feed(950);
    assert(a.mood == TouchMood::Drowse);
    TouchPlay play;
    Frame f;
    for (int i = 0; i < 3; ++i) {
        int64_t t = 180000000000LL + i * 5000;
        play.Start(t, TouchMood(i));
        std::set<std::string> frames;
        for (int j = 0; j < 2850; j += 50) {
            Pose p;
            play.PoseAt(p, t + j);
            f.Face(p, t + j);
            play.Draw(f, t + j);
            assert(f.bytes[0] == 0x40);
            frames.emplace(reinterpret_cast<const char*>(f.bytes + 1), 1024);
        }
        assert(frames.size() > 15);
        Pose p;
        play.PoseAt(p, t + 2850);
        assert(p.mood == Mood::Calm);
        TouchPlay::Guide(f, t, i, 2, "TOUCH TWICE", a.burst);
    }
    printf(
        "PASS %d touch variations, pad order, tilt, reserved controls, cancellation, timeout, "
        "pause, automatic reactions and OLED frames\n",
        hits);
}
