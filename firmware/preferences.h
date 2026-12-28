#pragma once
#include <cstdint>
#include <cstring>
#include <string_view>

namespace pip {
// The hardware profile stays compatible with Beta 1. Switches apply immediately.
struct Switches {
    int32_t onboard = 1, streaming = 0;
    bool Valid() const {
        return (onboard == 0 || onboard == 1) && (streaming == 0 || streaming == 1);
    }
};

// The serial protocol only accepts unescaped JSON. Hex allows UTF-8 and punctuation
// without expanding the parser's input grammar. It does not encrypt the USB link.
struct NetworkChoice {
    char name[33]{}, key[64]{};
    static bool Decode(std::string_view s, char* out, size_t limit) {
        if (s.size() % 2 || s.size() / 2 >= limit)
            return false;
        auto nibble = [](char c) -> int {
            return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        };
        for (size_t i = 0; i < s.size(); i += 2) {
            int a = nibble(s[i]), b = nibble(s[i + 1]);
            if (a < 0 || b < 0 || a * 16 + b < 32 || a * 16 + b == 127)
                return false;
            out[i / 2] = char(a * 16 + b);
        }
        out[s.size() / 2] = 0;
        return true;
    }
    bool Set(std::string_view ssid, std::string_view password) {
        return !ssid.empty() && Decode(ssid, name, sizeof(name)) &&
               (password.empty() || password.size() >= 16) && Decode(password, key, sizeof(key));
    }
};
}  // namespace pip
