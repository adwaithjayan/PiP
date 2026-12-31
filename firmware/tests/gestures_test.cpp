#include "gesture_play.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
using namespace pip;

struct Board {
    GestureCoach coach;
    GestureModel saved;
    bool online = true, writable = true, present = true, busy = false;
    int64_t now = 0;
    int writes = 0;
    int Feed(Acceleration a = {0, 0, 8192}, bool shake = false) {
        now += 50;
        if (online) coach.Connected(now);
        return coach.Step(now, a, present, busy, shake, [&](const GestureModel& data) {
            if (!writable) return false;
            saved = data;
            ++writes;
            return true;
        });
    }
    void Rest(int frames = 48) {
        while (frames-- > 0) assert(Feed() == -1);
    }
    void Request(int id) {
        assert(coach.Request(id));
        assert(!coach.Request(id));
        assert(Feed() == -1);
    }
    // Simulate gravity rotating in a vertical plane. Each run has a different
    // duration, peak angle, sensor noise and directional error.
    int Move(float direction, int frames = 20, float degrees = 35, int noise = 50) {
        Rest();
        double heading = direction * 3.14159265 / 180;
        int matched = -1;
        auto jitter = [&](int phase) {
            return noise * ((int(now / 50) + phase) * 17 % 23 - 11) / 11;
        };
        for (int i = 1; i <= frames + 4; ++i) {
            double slope =
                i > frames ? 0 : std::sin(i * 3.14159265 / frames) * degrees * 3.14159265 / 180;
            int outcome = Feed({int(8192 * std::sin(slope) * std::cos(heading)) + jitter(2),
                                int(8192 * std::sin(slope) * std::sin(heading)) + jitter(5),
                                int(8192 * std::cos(slope)) + jitter(7)});
            if (outcome >= 0) {
                assert(matched == -1);
                matched = outcome;
            }
        }
        return matched;
    }
};

int main() {
    Board b;
    assert(!b.coach.Request(-1) && !b.coach.Request(9));
    assert(b.Move(0) == -1 && b.writes == 0);
    for (int n = 0; n < 3; ++n) {
        b.Request(n);
        assert(b.Move(90 * n) == -1 && b.coach.takes == 1);
        assert(b.Move(90 * n + 3, 16, 31) == -1 && b.coach.takes == 2);
        assert(b.Move(90 * n - 4, 24, 39) == n && !b.coach.Teaching());
        assert(b.writes == n + 1);
    }
    assert(b.saved.Valid() && b.saved.Mask() == 7);
    Board restarted;
    restarted.coach.Init(b.saved);
    int verified = 0;
    for (int n = 0; n < 3; ++n)
        for (int error : {-9, 0, 9})
            for (int frames : {12, 19, 28, 34})
                for (float angle : {25.f, 33.f, 45.f}) {
                    assert(restarted.Move(90 * n + error, frames, angle, 150) == n);
                    ++verified;
                }
    for (int other : {45, 135, 235, 270, 305}) assert(b.Move(other) == -1);
    assert(b.Move(0, 22, 7) == -1);   // small drift
    assert(b.Move(0, 4, 40) == -1);   // bump
    assert(b.Move(0, 68, 40) == -1);  // held tilt
    b.Rest();
    for (int i = 0; i < 50; ++i) assert(b.Feed({-32768, 32767, i}, true) == -1);
    b.Rest();
    b.Request(GestureCoach::Pause);
    assert(b.saved.paused && b.Move(0) == -1);
    b.Request(GestureCoach::Resume);
    assert(!b.saved.paused && b.Move(0) == 0);
    b.Request(0);
    assert(b.Move(90) == -1 && b.coach.takes == 0);  // conflicts with another class
    assert(b.Move(270) == -1 && b.coach.takes == 1);
    assert(b.Move(0) == -1 && b.coach.takes == 1);  // inconsistent
    b.Request(GestureCoach::Cancel);
    assert(b.Move(0) == 0);
    b.Request(0);
    b.online = false;
    b.coach.Connected(b.now + 56);
    b.Rest(1);
    assert(b.coach.Teaching());
    b.Rest(110);
    assert(!b.coach.Teaching());
    b.online = true;
    b.Request(1);
    b.present = false;
    b.Rest();
    assert(!b.coach.Teaching());
    b.present = true;
    b.Request(1);
    b.busy = true;
    b.Rest();
    assert(!b.coach.Teaching());
    b.busy = false;
    b.writable = false;
    b.Request(0);
    for (int i = 0; i < 3; ++i) assert(b.Move(270) == -1);
    assert(!b.coach.Teaching() && b.Move(0) == 0);
    b.Request(GestureCoach::Forget);
    assert(b.coach.mask == 7);
    b.writable = true;
    b.Request(GestureCoach::Forget);
    assert(b.saved.Mask() == 6 && b.Move(0) == -1 && b.Move(90) == 1);
    b.saved.schema = 2;
    b.coach.Init(b.saved);
    assert(!b.coach.mask && b.Move(90) == -1);
    // The same physical movement can be assigned to any animation.
    b.Request(2);
    assert(b.Move(0) == -1 && b.Move(0) == -1 && b.Move(0) == 2);
    assert(b.Move(0) == 2);
    GesturePlay play;
    Frame f;
    for (int i = 0; i < 3; ++i) {
        int64_t t = 180000000000LL + i * 5000;
        play.Start(t, i);
        std::set<std::string> frames;
        for (int j = 0; j < 2600; j += 50) {
            Pose p;
            play.PoseAt(p, t + j);
            f.Face(p, t + j);
            play.Draw(f, t + j);
            assert(f.bytes[0] == 0x40);
            frames.emplace(reinterpret_cast<const char*>(f.bytes + 1), 1024);
        }
        assert(frames.size() > 15);
        Pose p;
        play.PoseAt(p, t + 2600);
        assert(p.mood == Mood::Calm);
        GesturePlay::Coach(f, t, i, 2, "RETURN TO START");
    }
    printf(
        "PASS %d simulated gestures, rejection, hold, noise, reset, disconnection, interruption, "
        "storage errors, remapping and OLED reactions\n",
        verified);
}
