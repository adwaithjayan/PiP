#pragma once
#include "light.h"
#include "strip_names.h"
namespace pip {
namespace Strip {
inline Rgb Color(uint32_t mode, Rgb normal, int64_t now) {
    if (mode == Follow || mode >= Invalid)
        return normal;
    if (mode == Breathing)
        return Pulse({0, 20, 22}, now, 1600);
    if (mode == Rainbow) {
        const int hue = (now / 40) % 150;
        int d = hue % 25;
        switch (hue / 25) {
            case 0:
                return {25, d, 0};
            case 1:
                return {25 - d, 25, 0};
            case 2:
                return {0, 25, d};
            case 3:
                return {0, 25 - d, 25};
            case 4:
                return {d, 0, 25};
            default:
                return {25, 0, 25 - d};
        }
    }
    // Match the existing 25/255 peak per channel before the configured dimmer.
    auto component = [mode](int shift) { return (int((mode >> shift) & 255) * 25 + 127) / 255; };
    return {component(16), component(8), component(0)};
}
}  // namespace Strip
}  // namespace pip
