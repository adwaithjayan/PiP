#pragma once
#include <cJSON.h>
#include <ctime>
#include <mutex>
#include <string>
#include "alarms.h"
#include "behavior.h"
#include "config.h"
#include "esp_timer.h"
#include "spoken_time.h"

namespace pip {
// USB stores the three slots separately from both calibration and audio settings.
// The board consumes commands once on its display tick.
class AlarmService {
    std::mutex lock_;
    AlarmClock clock_;
    Countdown timer_;
    using Cmd = AlarmClock::Command;
    Cmd pending_ = Cmd::None;

public:
    void Init() {
        std::lock_guard guard(lock_);
        int64_t when = 0;
        if (LoadRecord("voiceOnce", when) && AlarmClock::ValidTime(when) && when % 60 == 0)
            clock_.Arm(when);
        AlarmClock::Bank bank;
        if (LoadRecord("alarms1", bank))
            for (int i = 0; i < AlarmClock::Count; i++)
                clock_.Set(i, bank[i]);
    }
    int Seconds(int64_t now) {
        std::lock_guard guard(lock_);
        return timer_.Seconds(now);
    }
    Countdown::Change UpdateTimer(int64_t now, bool toggle) {
        std::lock_guard guard(lock_);
        return timer_.Update(now, toggle);
    }
    std::string Schedule(SpokenTime request, int64_t now) {
        std::lock_guard guard(lock_);
        char note[32];
        if (request.kind == SpokenTime::CancelTimer)
            return timer_.Cancel() ? "TIMER OFF" : "NO TIMER";
        if (request.kind == SpokenTime::Timer) {
            if (!timer_.Start(now, request.value))
                return "TIMER ALREADY SET";
            snprintf(note, sizeof(note), "TIMER %d:%02d", request.value / 60, request.value % 60);
            return note;
        }
        if (request.kind != SpokenTime::Alarm && request.kind != SpokenTime::CancelAlarm)
            return "CHECK TIME REQUEST";
        if (clock_.ActiveSlot() >= 0)
            return "STOP RING FIRST";
        int64_t when = 0;
        if (request.kind == SpokenTime::Alarm) {
            const auto utc = time(nullptr);
            when = AlarmClock::Next(utc, Config()[Options::Zone], request.value);
            if (!when)
                return "SYNC CLOCK FIRST";
            if (clock_.Deadline() == when)
                return "ALARM ALREADY SET";
            if (clock_.Deadline() || clock_.Snoozed() == AlarmClock::Once)
                return "CANCEL OLD ALARM";
        } else if (!clock_.Deadline() && clock_.Snoozed() != AlarmClock::Once)
            return "NO VOICE ALARM";
        if (!SaveRecord("voiceOnce", when))
            return "STORAGE ERROR";
        clock_.Arm(when);
        if (!when)
            return "VOICE ALARM OFF";
        snprintf(note, sizeof(note), "ALARM %02d:%02d", request.value / 60, request.value % 60);
        return note;
    }
    const char* Save(int slot, Alarm setting, bool keep) {
        if (slot < 0 || slot >= AlarmClock::Count)
            return "invalid slot";
        AlarmClock::Bank bank;
        {
            std::lock_guard guard(lock_);
            if (clock_.ActiveSlot() >= 0)
                return "stop the alarm first";
            bank = clock_.Slots();
        }
        if (keep)
            setting.track = bank[slot].track;
        if (!setting.Valid())
            return "invalid alarm";
        bank[slot] = setting;
        if (!SaveRecord("alarms1", bank))
            return "storage error";
        std::lock_guard guard(lock_);
        clock_.Set(slot, setting);
        return "ok";
    }
    const char* Command(Cmd cmd) {
        std::lock_guard guard(lock_);
        if (cmd >= Cmd::Test1 && clock_.ActiveSlot() >= 0)
            return "stop the alarm first";
        pending_ = cmd;
        return "ok";
    }
    int Tick(int64_t now, Cmd physical, Alarm& current, int previous, bool& snoozed) {
        std::lock_guard guard(lock_);
        auto deadline = clock_.Deadline();
        clock_.Step(now, time(nullptr), Config()[Options::Zone],
                    physical != Cmd::None ? physical : pending_);
        if (deadline && !clock_.Deadline())
            SaveRecord("voiceOnce", int64_t{0});
        pending_ = Cmd::None;
        int slot = clock_.ActiveSlot();
        snoozed = previous >= 0 && slot < 0 && clock_.Snoozed() == previous;
        if (slot >= 0 && slot != previous)
            current = slot == AlarmClock::Once ? Alarm{} : clock_.Slots()[slot];
        return slot;
    }
    void Report(cJSON* root) {
        int zone = Config()[Options::Zone];
        auto obj = cJSON_AddObjectToObject(root, "alarms");
        cJSON_AddNumberToObject(obj, "zone", zone);
        cJSON_AddNumberToObject(obj, "minute", AlarmClock::LocalMinute(time(nullptr), zone));
        std::lock_guard guard(lock_);
        cJSON_AddNumberToObject(obj, "once", AlarmClock::LocalMinute(clock_.Deadline(), zone));
        cJSON_AddNumberToObject(obj, "timer", timer_.Seconds(esp_timer_get_time() / 1000));
        cJSON_AddNumberToObject(obj, "ring", clock_.ActiveSlot());
        cJSON_AddNumberToObject(obj, "snoozed", clock_.Snoozed());
        cJSON_AddNumberToObject(obj, "remaining", clock_.Remaining(esp_timer_get_time() / 1000));
        auto slots = cJSON_AddArrayToObject(obj, "slots");
        for (const auto& slot : clock_.Slots()) {
            auto item = cJSON_CreateObject();
            cJSON_AddItemToArray(slots, item);
            cJSON_AddNumberToObject(item, "enabled", slot.enabled);
            cJSON_AddNumberToObject(item, "minute", slot.minute);
            cJSON_AddNumberToObject(item, "days", slot.days);
            cJSON_AddNumberToObject(item, "source", slot.source);
            char name[Library::MaxName + 1];
            Library::Printable(slot.track.data(), name, sizeof(name));
            cJSON_AddStringToObject(item, "track", name);
        }
    }
};
}  // namespace pip
