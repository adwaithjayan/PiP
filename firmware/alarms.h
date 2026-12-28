#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include "library.h"

namespace pip {
// Weekly local time, Monday = bit 0. Track names only come from the card index.
struct Alarm {
    int32_t enabled = 0, minute = 420, days = 127, source = 0;
    Library::Name track{};
    bool Valid() const {
        if (enabled < 0 || enabled > 1 || minute < 0 || minute >= 1440 || days < 1 || days > 127 ||
            source < 0 || source > 2 || track.back() != 0)
            return false;
        if (source != 2)
            return !track[0];
        const char* path = track.data();
        if (!strcmp(path, "/LUMI.WAV"))
            return true;
        if (!Library::Audio(path))
            return false;
        auto split = track;
        auto slash = strchr(split.data(), '/');
        if (slash) {
            *slash = 0;
            if (!Library::Component(slash + 1))
                return false;
        }
        return Library::Component(split.data());
    }
    bool Path(int slot, char* out, size_t len, bool wav = false) const {
        if (!Valid() || !source || slot < 0 || slot >= 3)
            return false;
        int n;
        if (source == 1)
            n = snprintf(out, len, "/music/PIP/ALARMS/ALARM%d.%s", slot + 1, wav ? "WAV" : "MP3");
        else
            n = snprintf(out, len, track[0] == '/' ? "/music%s" : "/music/PIP/MUSIC/%s",
                         track.data());
        return n > 0 && size_t(n) < len;
    }
};
class AlarmClock {
public:
    static constexpr int Count = 3;
    // A separate one-time alarm uses the next local occurrence. Its absolute
    // deadline is persisted separately so the existing weekly bank stays compatible.
    static constexpr int Once = Count;
    static int64_t Next(int64_t utc, int zone, int localMinute) {
        int current = LocalMinute(utc, zone);
        if (current < 0 || localMinute < 0 || localMinute >= 1440)
            return 0;
        int delta = localMinute - current;
        if (delta <= 0)
            delta += 1440;
        return (utc / 60 + delta) * 60;
    }
    int64_t Deadline() const { return once_; }
    void Arm(int64_t deadline) {
        once_ = deadline;
        if (snoozed_ == Once)
            snoozed_ = -1;
    }
    using Bank = std::array<Alarm, Count>;
    enum class Command { None, Snooze, Stop, Cancel, Test1, Test2, Test3 };
    static bool ValidTime(int64_t utc) { return utc >= 1700000000LL && utc <= 4102444800LL; }
    static int LocalMinute(int64_t utc, int zone) {
        return ValidTime(utc) ? int((utc / 60 + zone) % 1440) : -1;
    }
    const Bank& Slots() const { return slots_; }
    int ActiveSlot() const { return active_; }
    int Snoozed() const { return snoozed_; }
    int Remaining(int64_t now) const {
        return snoozed_ < 0 ? 0 : int(std::max<int64_t>(0, wake_ - now + 999) / 1000);
    }
    void Set(int i, const Alarm& a) {
        if (i < 0 || i >= Count || !a.Valid())
            return;
        if (snoozed_ == i)
            snoozed_ = -1;
        if (active_ == i)
            active_ = -1;
        if (slots_[i].minute != a.minute)
            last_[i] = -1;
        slots_[i] = a;
    }
    // Use local wall time for schedules and monotonic time for ringing and snooze.
    // If several slots coincide, ring once and mark the entire minute as handled.
    void Step(int64_t now, int64_t utc, int zone, Command command = Command::None) {
        if (active_ >= 0) {
            if (command == Command::Snooze) {
                snoozed_ = active_;
                wake_ = now + 300000;
            }
            if (command == Command::Stop || command == Command::Snooze || now >= until_)
                active_ = -1;
        }
        if (command == Command::Cancel)
            snoozed_ = -1;
        int due = -1;
        if (ValidTime(utc)) {
            if (once_ > 0 && utc >= once_) {
                if (utc - once_ < 60)
                    due = Once;
                once_ = 0;
            }
            int64_t minutes = utc / 60 + zone;
            int day = int(minutes / 1440), weekday = (day + 3) % 7;  // 1970-01-01 was Thursday.
            for (int i = 0; i < Count; ++i) {
                const auto& slot = slots_[i];
                if (slot.enabled && slot.minute == minutes % 1440 && (slot.days & (1 << weekday)) &&
                    day > last_[i]) {
                    last_[i] = day;
                    if (due < 0)
                        due = i;
                }
            }
        }
        if (snoozed_ >= 0 && now >= wake_) {
            if (due < 0)
                due = snoozed_;
            snoozed_ = -1;
        }
        if (due < 0 && active_ < 0 && command >= Command::Test1 && command <= Command::Test3)
            due = int(command) - int(Command::Test1);
        if (due >= 0) {
            active_ = due;
            until_ = now + 60000;
            if (snoozed_ == due)
                snoozed_ = -1;
        }
    }

private:
    Bank slots_{};
    int64_t once_ = 0;
    std::array<int, Count> last_{{-1, -1, -1}};
    int active_ = -1, snoozed_ = -1;
    int64_t until_ = 0, wake_ = 0;
};
}  // namespace pip
