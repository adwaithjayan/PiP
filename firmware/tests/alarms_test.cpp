#include "../alarms.h"
#include <cassert>
#include <set>
#include <string>
#include "../scenes.h"
using namespace pip;
using Cmd = AlarmClock::Command;
constexpr int64_t Monday = 1704067200LL;  // 2024-01-01 UTC
static void Schedule() {
    AlarmClock clock;
    assert(clock.ActiveSlot() == -1 && clock.Snoozed() == -1);
    auto start = Monday + 90 * 60;
    Alarm a{1, 420, 1, 0};
    assert(a.Valid());
    clock.Set(0, a);
    clock.Step(0, 0, 330);
    assert(clock.ActiveSlot() == -1 && AlarmClock::LocalMinute(0, 330) == -1);
    assert(AlarmClock::LocalMinute(start, 330) == 420);
    clock.Step(100, start - 1, 330);
    assert(clock.ActiveSlot() == -1);
    clock.Step(1100, start, 330);
    assert(clock.ActiveSlot() == 0);
    clock.Step(1200, start, 330, Cmd::Snooze);
    assert(clock.ActiveSlot() == -1 && clock.Snoozed() == 0);
    assert(clock.Remaining(1200) == 300);
    clock.Step(301199, start + 299, 330);
    assert(clock.ActiveSlot() == -1);
    clock.Step(301200, start + 300, 330);
    assert(clock.ActiveSlot() == 0 && clock.Snoozed() == -1);
    clock.Step(301250, start + 300, 330, Cmd::Stop);
    assert(clock.ActiveSlot() == -1);
    clock.Step(401000, start, 330);
    assert(clock.ActiveSlot() == -1);
    clock.Step(402000, start + 86400, 330);
    assert(clock.ActiveSlot() == -1);
    clock.Step(403000, start + 7 * 86400, 330);
    assert(clock.ActiveSlot() == 0);
    clock.Step(463000, start + 7 * 86400 + 60, 330);
    assert(clock.ActiveSlot() == -1);
    clock.Step(500000, 0, 0, Cmd::Test2);
    assert(clock.ActiveSlot() == 1);
    clock.Step(500010, 0, 0, Cmd::Snooze);
    clock.Step(500030, 0, 0, Cmd::Cancel);
    assert(clock.Snoozed() == -1);
    clock.Step(800020, 0, 0);
    assert(clock.ActiveSlot() == -1);
    for (int zone : {-720, -300, 0, 330, 345, 840})
        for (int day = 0; day < 7; ++day) {
            AlarmClock edge;
            Alarm mid{1, 0, 1 << day, 0};
            edge.Set(1, mid);
            edge.Set(2, mid);
            auto t = Monday + day * 86400 - zone * 60;
            edge.Step(0, t - 1, zone);
            assert(edge.ActiveSlot() == -1);
            edge.Step(10, t, zone);
            assert(edge.ActiveSlot() == 1);
            edge.Step(11, t + 2, zone, Cmd::Stop);
            edge.Step(20, t + 59, zone);
            assert(edge.ActiveSlot() == -1);
        }
}
static void Limits() {
    Alarm a;
    a.days = 0;
    assert(!a.Valid());
    a.days = 128;
    assert(!a.Valid());
    a.days = 127;
    a.minute = 1440;
    assert(!a.Valid());
    a.minute = -1;
    assert(!a.Valid());
    a.minute = 1439;
    a.enabled = 2;
    assert(!a.Valid());
    a.enabled = 1;
    a.source = 3;
    assert(!a.Valid());
    a.source = 1;
    char out[160];
    assert(a.Path(1, out, sizeof(out)) && !strcmp(out, "/music/PIP/ALARMS/ALARM2.MP3"));
    assert(a.Path(2, out, sizeof(out), true) && !strcmp(out, "/music/PIP/ALARMS/ALARM3.WAV"));
    assert(!a.Path(3, out, sizeof(out)));
    a.source = 2;
    for (auto s : {"", "../music.mp3", "folder/../clip.wav", "tmp/../x.mp3", "/file.mp3",
                   "bad.wav/", "a/file.txt", "/../LUMI.WAV", "a/b/c.mp3", "../a.wav", "z/..wav"}) {
        strcpy(a.track.data(), s);
        assert(!a.Valid() && !a.Path(0, out, sizeof(out)));
    }
    strcpy(a.track.data(), "mix/A.MP3");
    assert(a.Path(0, out, sizeof(out)) && !strcmp(out, "/music/PIP/MUSIC/mix/A.MP3"));
    assert(!a.Path(0, out, 4));
    strcpy(a.track.data(), "/LUMI.WAV");
    assert(a.Path(0, out, sizeof(out)) && !strcmp(out, "/music/LUMI.WAV"));
    a.track.fill('A');
    assert(!a.Valid());
}
static void Frames() {
    Frame f;
    for (int code :
         {-4, -3, -2, -1, 0, 1, 2, 3, 45, 48, 55, 67, 73, 77, 82, 85, 86, 95, 99, 100, 101, 102}) {
        std::set<std::string> poses;
        for (int k = 0; k < 44; ++k) {
            f.Reset();
            auto ms = 9000000000LL + k * 110;
            if (code >= 100)
                Scenes::Bell(f, ms, code == 100 ? -1 : 2, 1439, code == 102);
            else
                Scenes::Weather(f, ms, code, -12, true);
            assert(f.bytes[0] == 0x40);
            std::string icon;
            for (int page = 0; page < 6; page++)
                icon.append(reinterpret_cast<char*>(f.bytes + page * 128 + 1), 63);
            poses.insert(icon);
        }
        assert(poses.size() >= 4);
    }
    f.Reset();
    Scenes::Weather(f, 900, 0, 25, false);
    auto night = f;
    f.Reset();
    Scenes::Weather(f, 900, 0, 25, true);
    assert(memcmp(f.bytes, night.bytes, sizeof(f.bytes)) != 0);
}
int main() {
    Schedule();
    Limits();
    Frames();
    puts(
        "PASS weekly alarms, all weekdays and offsets, snooze, timeout, SD selection and OLED "
        "motion");
}
