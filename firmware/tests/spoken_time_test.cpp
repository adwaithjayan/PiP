#include "../spoken_time.h"
#include <cassert>
#include <cstdio>
#include "../alarms.h"
#include "../scenes.h"
using namespace pip;
using S = SpokenTime;

int main() {
    auto cmd = [](const char* s, S::Kind k, int value = 0) {
        auto v = S::Parse(s, "Lumi");
        assert(v.kind == k && v.value == value);
    };
    cmd("Hey Lumi, set a timer for ten minutes.", S::Timer, 600);
    cmd("Set a TWENTY-five minute timer!", S::Timer, 1500);
    cmd("Timer 45 seconds", S::Timer, 45);
    cmd("please start a timer for 2 hours", S::Timer, 7200);
    cmd("cancel the timer", S::CancelTimer);
    cmd("cancel my alarm", S::CancelAlarm);
    cmd("Set an alarm for 7:30 a.m.", S::Alarm, 450);
    cmd("Wake me up at seven thirty PM", S::Alarm, 1170);
    cmd("Set an alarm at 12 AM", S::Alarm, 0);
    cmd("Set an alarm for 12 p.m.", S::Alarm, 720);
    cmd("Alarm 23:59", S::Alarm, 1439);
    cmd("set alarm for 7am", S::Alarm, 420);
    cmd("Alarm midnight", S::Alarm, 0);
    for (auto s :
         {"Set alarm for 7", "set an alarm for 7:42", "set alarm for 12:75 pm", "alarm 24:00",
          "alarm 12pm tomorrow", "Don't cancel the timer", "cancel my alarms", "timer -1 minute",
          "timer 0 minutes", "timer 25 hours", "timer 1.5 minutes", "set alarm for 7 am every day",
          "timer 999999 seconds", "restart a timer for 5 minutes", "Someone said cancel my alarm",
          "set a timer for 2 minutes then play a song"})
        cmd(s, S::None);
    Countdown countdown;
    assert(!countdown.Start(10, -1));
    assert(countdown.Start(1000, 600));
    assert(!countdown.Start(2000, 100));
    assert(countdown.Seconds(2000) == 599);
    assert(countdown.Cancel() && !countdown.Cancel());
    assert(countdown.Start(8000, 1));
    assert(countdown.Update(9000, false) == Countdown::Change::Done);
    assert(countdown.Update(9010, false) == Countdown::Change::None);
    assert(countdown.Update(9100, true) == Countdown::Change::Started);
    assert(countdown.Seconds(9100) == 300);
    constexpr int64_t base = 1704067200;  // 00:00 UTC
    assert(!AlarmClock::Next(0, 330, 450));
    assert(AlarmClock::Next(base + 40, 330, 450) == base + 7200);
    assert(AlarmClock::Next(base + 40, 330, 330) == base + 86400);
    assert(AlarmClock::Next(base, -60, 0) == base + 3600);
    AlarmClock clock;
    Alarm weekly{1, 333, 127, 0};
    clock.Set(1, weekly);
    clock.Arm(base + 60);
    clock.Step(0, base, 330);
    assert(clock.Deadline() == base + 60 && clock.ActiveSlot() < 0);
    clock.Step(60000, base + 60, 330);
    assert(clock.Deadline() == 0 && clock.ActiveSlot() == AlarmClock::Once);
    clock.Step(61000, base + 61, 330, AlarmClock::Command::Snooze);
    assert(clock.Snoozed() == AlarmClock::Once);
    clock.Step(180000, base + 180, 330);
    assert(clock.ActiveSlot() == 1 && clock.Slots()[1].enabled);
    clock.Step(361000, base + 361, 330);
    assert(clock.ActiveSlot() == AlarmClock::Once);
    clock.Step(362000, base + 362, 330, AlarmClock::Command::Stop);
    clock.Step(86460000, base + 86460, 330);
    assert(clock.ActiveSlot() < 0);
    clock.Arm(base + 60);
    clock.Step(86461000, base + 86461, 330);
    assert(clock.ActiveSlot() < 0 && clock.Deadline() == 0);
    Frame f, g;
    for (int ms = 0; ms < 4800; ms += 50) {
        f.Rect(0, 0, 128, 64);
        f.Lost(ms);
        g.Reset();
        g.Lost(ms);
        assert(!memcmp(f.bytes, g.bytes, sizeof(f.bytes)));
        for (int y = 30; y <= 32; y++)
            for (int x = 0; x < 128; x++)
                assert(!(f.bytes[1 + x + 128 * (y / 8)] & (1 << (y % 8))));
        f.Connecting(ms);
        g.Reset();
        g.Connecting(ms);
        assert(!memcmp(f.bytes, g.bytes, sizeof(f.bytes)));
        Scenes::Schedule(f, ms, "ALARM 07:30");
    }
    puts(
        "PASS voice grammar, bounded countdown, next local alarm, snooze, weekly isolation and "
        "clean Wi-Fi frames");
}
