#pragma once

#include <cstdint>
#include <string_view>

namespace pip {
// Parse complete user turns only. Keep numbers and colons intact, unlike the
// simpler lighting/playlist grammar. Never infer AM/PM for a bare hour.
struct SpokenTime {
    enum Kind { None, Timer, Alarm, CancelTimer, CancelAlarm };
    Kind kind = None;
    int value = 0;  // timer seconds or local minute of day

    static int Number(std::string_view s) {
        constexpr std::string_view units[] = {
            "zero",     "one",     "two",     "three",     "four",     "five",    "six",
            "seven",    "eight",   "nine",    "ten",       "eleven",   "twelve",  "thirteen",
            "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen"};
        constexpr std::string_view tens[] = {"twenty", "thirty", "forty", "fifty", "sixty"};
        if (s.empty())
            return -1;
        if (s.front() >= '0' && s.front() <= '9') {
            if (s.size() > 5)
                return -1;
            int n = 0;
            for (char c : s) {
                if (c < '0' || c > '9')
                    return -1;
                n = n * 10 + c - '0';
            }
            return n;
        }
        for (int i = 0; i < 20; i++)
            if (s == units[i])
                return i;
        for (int i = 0; i < 5; i++) {
            auto word = tens[i];
            if (s == word)
                return (i + 2) * 10;
            if (s.size() > word.size() + 1 && s.substr(0, word.size()) == word &&
                s[word.size()] == ' ')
                for (int j = 1; j <= 9; j++)
                    if (s.substr(word.size() + 1) == units[j])
                        return (i + 2) * 10 + j;
        }
        return -1;
    }
    static SpokenTime Parse(std::string_view input, std::string_view name = "PiP") {
        char buffer[128];
        size_t n = 0;
        bool space = false;
        auto lower = [](char c) { return char(c >= 'A' && c <= 'Z' ? c + 32 : c); };
        while (!input.empty() && (input.back() == '.' || input.back() == '!' ||
                                  input.back() == '?' || input.back() == ' '))
            input.remove_suffix(1);
        char prev = 0;
        for (char c : input) {
            c = lower(c);
            if (c == '.' && (prev == 'a' || prev == 'p' || prev == 'm'))
                continue;
            if (c == ' ' || c == ',' || c == '-' || c == '\t') {
                if (c == '-' && (n == 0 || space || prev < 'a' || prev > 'z'))
                    return {};
                space = n > 0;
                continue;
            }
            if (n >= sizeof(buffer) - 2 ||
                (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != ':'))
                return {};
            if (space)
                buffer[n++] = ' ';
            buffer[n++] = prev = c;
            space = false;
        }
        std::string_view s(buffer, n);
        auto prefix = [&](std::string_view p) {
            if (s.substr(0, p.size()) != p)
                return false;
            s.remove_prefix(p.size());
            return true;
        };
        auto suffix = [&](std::string_view p) {
            if (s.size() < p.size() || s.substr(s.size() - p.size()) != p)
                return false;
            s.remove_suffix(p.size());
            return true;
        };
        if (prefix("hey ")) {
            if (s.size() <= name.size())
                return {};
            for (size_t i = 0; i < name.size(); i++)
                if (s[i] != lower(name[i]))
                    return {};
            s.remove_prefix(name.size());
            if (!prefix(" "))
                return {};
        }
        prefix("please ");
        suffix(" please");
        if (s == "cancel timer" || s == "cancel the timer" || s == "cancel my timer" ||
            s == "stop the timer")
            return {CancelTimer};
        if (s == "cancel alarm" || s == "cancel the alarm" || s == "cancel my alarm" ||
            s == "cancel voice alarm")
            return {CancelAlarm};
        if (prefix("set an alarm for ") || prefix("set alarm for ") || prefix("set an alarm at ") ||
            prefix("set alarm at ") || prefix("wake me up at ") || prefix("alarm ")) {
            if (s == "noon")
                return {Alarm, 720};
            if (s == "midnight")
                return {Alarm, 0};
            bool pm = suffix("pm") || suffix("p m");
            bool am = !pm && (suffix("am") || suffix("a m"));
            if (am || pm)
                suffix(" ");
            auto split = s.find_first_of(": ");
            auto h = s.substr(0, split);
            int hour = Number(h), minute = 0;
            if (split != s.npos) {
                auto mins = s.substr(split + 1);
                if (s[split] == ':' && mins.size() != 2)
                    return {};
                minute = Number(mins);
            }
            if (minute < 0 || minute >= 60 || hour < 0 || hour > 23)
                return {};
            if (am || pm) {
                if (!hour || hour > 12)
                    return {};
                hour = hour % 12 + (pm ? 12 : 0);
            } else if (split == s.npos || s[split] != ':' || h.size() != 2)
                return {};
            return {Alarm, hour * 60 + minute};
        }
        if (!(prefix("set a timer for ") || prefix("set timer for ") ||
              prefix("start a timer for ") || prefix("start timer for ") || prefix("timer for ") ||
              prefix("timer "))) {
            if (!(prefix("set a ") || prefix("start a ")) || !suffix(" timer"))
                return {};
        }
        int scale = 0;
        if (suffix(" minutes") || suffix(" minute"))
            scale = 60;
        else if (suffix(" seconds") || suffix(" second"))
            scale = 1;
        else if (suffix(" hours") || suffix(" hour"))
            scale = 3600;
        int count = Number(s);
        if (!scale || count <= 0 || count > 86400 / scale)
            return {};
        return {Timer, count * scale};
    }
};
}  // namespace pip
