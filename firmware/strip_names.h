#pragma once
#include <cstdint>
#include <string_view>

namespace pip {
namespace Strip {
constexpr uint32_t Follow = 0x1000000, Rainbow = Follow + 1, Breathing = Follow + 2,
                   Invalid = Follow + 3;
inline uint32_t Parse(std::string_view color) {
    struct Pair {
        std::string_view name;
        uint32_t value;
    };
    static constexpr Pair colors[] = {
        {"red", 0xff0000},    {"green", 0x00ff00},      {"blue", 0x0000ff},
        {"pink", 0xff237e},   {"purple", 0xa000ff},     {"violet", 0x8000ff},
        {"orange", 0xff4600}, {"amber", 0xff8000},      {"yellow", 0xffda00},
        {"white", 0xffffff},  {"warm white", 0xffb86c}, {"cyan", 0x00ffff},
        {"teal", 0x00ffb0},   {"magenta", 0xff00ff},    {"off", 0},
        {"on", Follow},       {"auto", Follow},         {"automatic", Follow},
        {"follow", Follow},   {"rainbow", Rainbow},     {"pulse", Breathing}};
    for (auto x : colors)
        if (color == x.name)
            return x.value;
    if (color.size() != 7 || color[0] != '#')
        return Invalid;
    uint32_t value = 0;
    for (char c : color.substr(1)) {
        if (c >= 'A' && c <= 'F')
            c += 'a' - 'A';
        if (c >= '0' && c <= '9')
            value = value * 16 + (c - '0');
        else if (c >= 'a' && c <= 'f')
            value = value * 16 + (c - 'a' + 10);
        else
            return Invalid;
    }
    return value;
}
inline uint32_t Request(std::string_view s) {
    for (std::string_view prefix :
         {"set the ", "set ", "change the ", "change ", "turn the ", "turn ", "make the ", "make "})
        if (s.substr(0, prefix.size()) == prefix) {
            s.remove_prefix(prefix.size());
            break;
        }
    for (std::string_view target :
         {"external led strip ", "external led ", "external leds ", "external light ",
          "external lights ", "led strip ", "case light ", "case led ", "strip "}) {
        if (s.substr(0, target.size()) != target)
            continue;
        s.remove_prefix(target.size());
        for (std::string_view p : {"color to ", "colour to ", "to "})
            if (s.substr(0, p.size()) == p) {
                s.remove_prefix(p.size());
                break;
            }
        return Parse(s);
    }
    if (s == "off the external led" || s == "off the strip")
        return 0;
    if (s == "on the external led" || s == "on the strip")
        return Follow;
    return Invalid;
}
}  // namespace Strip
}  // namespace pip
