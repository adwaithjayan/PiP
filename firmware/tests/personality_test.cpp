#include "personality.h"
#include "sound_burst.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <string>
using namespace pip;
constexpr int64_t Day = 24000LL * 1440;
struct Desk {
    Personality pet;
    int64_t minute = -1;
    Pose pose;
    bool busy = false;
    int Step(int64_t now, Game game = Game::None, unsigned event = 0, bool special = false) {
        pose = {};
        return pet.Step(now, minute, game, event, !busy, special, pose);
    }
};
void DayCycle() {
    Desk d;
    assert(d.Step(0) == -1 && d.Step(5000) == -1);
    assert(d.Step(16000) == -1 && d.pet.Action() == Act::Look);
    assert(d.Step(45000) == int(Cue::Curious) && d.pet.Action() == Act::Invite);
    assert(d.Step(45050) == -1);
    for (int ms = 50000; ms < 180000; ms += 500)
        assert(d.Step(ms) == -1 && d.pet.Action() != Act::Invite);
    d.minute = Day + 6 * 60;
    assert(d.Step(185000) == int(Cue::Wake) && d.pet.Action() == Act::Sunrise);
    assert(d.Step(189000) == -1 && d.pet.Action() != Act::Sunrise);
    d.minute = Day + 21 * 60;
    assert(d.Step(200000) == -1 && d.pet.Action() == Act::Moon);
    d.minute = Day + 1440;
    for (int i = 0; i < 100; ++i)
        assert(d.Step(205000 + i * 1000) == -1 && d.pet.Action() == Act::Rest);
    d.minute += 420;
    assert(d.Step(320000) == int(Cue::Wake));
    d.minute -= 1440;
    assert(d.Step(325000) == -1);
    Desk noClock;
    noClock.Step(0);
    noClock.busy = true;
    noClock.minute = Day + 480;
    noClock.Step(65000);
    assert(noClock.pet.Action() == Act::Rest);
    noClock.busy = false;
    assert(noClock.Step(65100) == -1);
    assert(noClock.Step(71000) == int(Cue::Wake));
    // Let the original nap machinery run through an attention request.
    Personality p;
    Behavior brain;
    int invites = 0;
    for (int now = 0; now <= 280000; now += 50) {
        Pose pose = brain.Step(now, 0, Phase::Pet, false, Mood::Calm, 0, 90);
        if (p.Step(now, -1, Game::None, 0, true, false, pose) >= 0) ++invites;
        if (now >= 90000) assert(pose.dim && p.Action() == Act::Rest);
        if (now >= 270000) assert(pose.blank);
    }
    assert(invites == 1);
}
void Learn() {
    Desk d;
    d.Step(0);
    for (int i = 1; i <= 3; ++i) {
        d.Step(900 * i, Game::Stroke, Cuddle);
        assert(d.pet.Bond() == 14 * i);
    }
    assert(d.pet.Action() == Act::Favorite && d.pet.Favorite() == Game::Stroke);
    assert(d.Step(3600, Game::Tap, Tap) == int(Cue::Bounce));
    assert(d.pet.Action() == Act::Bounce);
    for (int n = 5; n <= 9; n++) d.Step(n * 900, Game::Tap, Tap);
    assert(d.pet.Favorite() == Game::Tap);
    for (int n = 10; n <= 12; n++) d.Step(n * 900, Game::Tap, Tap);
    assert(d.pet.Energy() == 4 && d.pet.Bond() <= 100);
    d.Step(120000, Game::None, Contact);
    assert(d.pet.Energy() == 100);
    d.Step(120300, Game::Wink, WinkTap);
    assert(d.pet.Action() == Act::Welcome);
    d.Step(121000, Game::None, Shake);
    assert(d.Step(121900, Game::Stroke, Cuddle) == int(Cue::Purr) && d.pet.Action() == Act::Relief);
    d.Step(180000000000LL);
    assert(d.pet.Bond() == 0 && d.pet.Favorite() == Game::None);
    d.pet = {};
    assert(d.pet.Bond() == 0 && d.pet.Energy() == 100);
    Desk tired;
    for (int i = 1; i <= 9; i++) tired.Step(i * 700, Game::Tap, Tap);
    assert(tired.pet.Action() == Act::Yawn && !tired.pose.dim);
    tired.pose.dim = true;
    assert(tired.pet.Step(20000, -1, Game::None, 0, true, false, tired.pose) == -1);
    assert(tired.pet.Energy() >= 58 && tired.pet.Action() == Act::Rest);
    Desk safe;
    for (int i = 0; i < 3; ++i) {
        safe.Step(5000 * i, Game::Tilt, Cuddle, true);
        assert(safe.pose.mood == Mood::Calm && safe.pet.Action() == Act::Rest);
    }
    assert(safe.pet.Favorite() == Game::Tilt);
    int before = safe.pet.Bond();
    safe.busy = true;
    safe.Step(12000, Game::Tap, Tap);
    assert(safe.pet.Bond() == before && safe.pet.Action() == Act::Rest);
    safe.busy = false;
    assert(safe.Step(15000, Game::Clap, Cuddle) == int(Cue::Curious));
    assert(safe.pet.Action() == Act::Listen);
    safe.pose.phase = Phase::Speaking;
    assert(safe.pet.Step(15050, -1, Game::None, 0, true, false, safe.pose) == -1 &&
           safe.pet.Action() == Act::Rest);
}
void Sounds() {
    auto feed = [](SoundBurst& b, int frames, int level) {
        int hits = 0;
        for (int i = 0; i < frames; ++i)
            if (b.Step(level)) ++hits;
        return hits;
    };
    for (int floor : {0, 50, 200, 480}) {
        SoundBurst b;
        assert(!feed(b, 29, floor) && !b.Ready());
        assert(!feed(b, 60, floor) && b.Ready());
        assert(!feed(b, 1, 12000) && !feed(b, 20, floor));
        assert(!feed(b, 70, 9000) && !feed(b, 20, floor));
        assert(!feed(b, 8, 7000) && feed(b, 30, floor) == 1);
        assert(!feed(b, 300, floor));
    }
    assert(!petStatus.soundPlay && petStatus.enabled);
}
void Frames() {
    for (int n = 0; n < 6; n++) {
        Desk d;
        int64_t start = 180000000000LL;
        d.Step(start);
        start += 45000;
        if (n == 0) d.minute = Day + 400;
        if (n == 1) d.minute = Day + 1300;
        if (n == 2) start -= 28000;
        if (n == 4) d.Step(start - 100, Game::None, Shake);
        d.Step(start, n == 4 ? Game::Stroke : n == 5 ? Game::Clap : Game::None);
        assert(d.pet.Action() != Act::Rest);
        std::set<std::string> frames;
        for (int i = 1; i < 49; ++i) {
            auto now = start + i * 50;
            d.Step(now);
            Frame f;
            f.Reset();
            f.Face(d.pose, now);
            d.pet.Draw(f, now);
            frames.emplace(reinterpret_cast<const char*>(f.bytes + 1), 1024);
        }
        assert(frames.size() >= 12);
    }
}
int main() {
    DayCycle();
    Learn();
    Sounds();
    Frames();
    puts(
        "PASS session favorites, energy, soothing, idle and nap, routine, sound bursts, priority "
        "and OLED reactions");
}
