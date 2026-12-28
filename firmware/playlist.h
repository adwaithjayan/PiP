#pragma once
#include <string_view>
#include "library.h"

namespace pip {
struct StreamTrack {
    static constexpr int TitleLimit = 36, LinkLimit = 384;
    char title[TitleLimit + 1]{};
    char url[LinkLimit + 1]{};
    static bool Title(std::string_view s) {
        if (s.empty() || s.size() > TitleLimit || s.front() == ' ' || s.back() == ' ')
            return false;
        for (unsigned char c : s)
            if (c < 32 || c > 126 || strchr("\\\"{}[]", c))
                return false;
        return true;
    }
    static bool Link(std::string_view s) {
        if (s.size() > LinkLimit || s.substr(0, 8) != "https://")
            return false;
        auto end = s.find('/', 8);
        if (end == s.npos || end == 8 || end + 1 >= s.size())
            return false;
        auto host = s.substr(8, end - 8);
        if (host.size() > 253 || host.find('.') == host.npos)
            return false;
        int n = 0;
        char prev = 0;
        for (char c : host) {
            if (c == '.') {
                if (!n || prev == '-')
                    return false;
                n = 0;
            } else {
                if ((c == '-' && !n) ||
                    (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                       c == '-')) ||
                    ++n > 63)
                    return false;
            }
            prev = c;
        }
        if (!n || prev == '-')
            return false;
        for (auto c : s.substr(end))
            if ((unsigned char)c <= 32 || (unsigned char)c >= 127 || strchr("\\\"{}[]#<>", c))
                return false;
        return true;
    }
    bool Assign(std::string_view name, std::string_view link) {
        if (!Title(name) || !Link(link))
            return false;
        memcpy(title, name.data(), name.size());
        title[name.size()] = 0;
        memcpy(url, link.data(), link.size());
        url[link.size()] = 0;
        return true;
    }
};
struct Playlist {
    static constexpr int Limit = 6;
    StreamTrack slots[Limit]{};
    bool Has(int index) const { return index >= 0 && index < Limit && slots[index].title[0]; }
    int Find(int current, Order order, int manual, uint32_t random) const {
        int list[Limit], count = 0, at = -1;
        for (int i = 0; i < Limit; i++) {
            if (!Has(i))
                continue;
            if (i == current)
                at = count;
            list[count++] = i;
        }
        if (!count)
            return -1;
        if (at < 0)
            return list[0];
        int next = Advance(at, count, order, manual, random);
        return next < 0 ? -1 : list[next];
    }
};
}  // namespace pip
