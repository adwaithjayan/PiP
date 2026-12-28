#pragma once
#include <cstdlib>
#include <cstring>
#include "behavior.h"

namespace pip {
// Native SSD1306 page order. The first byte is the I2C data control byte.
class Frame {
public:
    uint8_t bytes[1025] = {0x40};
    void Reset() { std::memset(bytes + 1, 0, 1024); }
    void Dot(int x, int y, bool white = true) {
        if (unsigned(x) >= 128 || unsigned(y) >= 64)
            return;
        auto& b = bytes[1 + x + (y / 8) * 128];
        uint8_t mask = 1 << (y % 8);
        if (white)
            b |= mask;
        else
            b &= ~mask;
    }
    void Rect(int x, int y, int w, int h, bool white = true) {
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i)
                Dot(x + i, y + j, white);
    }
    void Disk(int x, int y, int r, bool white = true) {
        for (int j = -r; j <= r; ++j)
            for (int i = -r; i <= r; ++i)
                if (i * i + j * j <= r * r)
                    Dot(x + i, y + j, white);
    }
    void Stroke(int x, int y, int u, int v, int r = 0, bool white = true) {
        int n = std::max({1, std::abs(u - x), std::abs(v - y)});
        for (int i = 0; i <= n; ++i)
            Disk(x + (u - x) * i / n, y + (v - y) * i / n, r, white);
    }
    void Heart(int x, int y, int s) {
        Disk(x - s, y, s);
        Disk(x + s, y, s);
        for (int j = 0; j < 2 * s; ++j)
            Rect(x - 2 * s + j, y + j, 4 * s + 1 - 2 * j, 1);
    }
    void Star(int x, int y, int r) {
        Rect(x - r, y, 2 * r + 1, 1);
        Rect(x, y - r, 1, 2 * r + 1);
        Rect(x - 1, y - 1, 3, 3);
    }
    // Five columns, low bit at top. The setup screen uses only these glyphs.
    void Text(std::string_view s, int top, int scale = 1, int center = 64) {
        static constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-:/!?";
        static constexpr uint8_t letters[][5] = {
            {126, 9, 9, 9, 126},   {127, 73, 73, 73, 54},  {62, 65, 65, 65, 34},
            {127, 65, 65, 34, 28}, {127, 73, 73, 73, 65},  {127, 9, 9, 9, 1},
            {62, 65, 73, 73, 122}, {127, 8, 8, 8, 127},    {65, 65, 127, 65, 65},
            {32, 64, 65, 63, 1},   {127, 8, 20, 34, 65},   {127, 64, 64, 64, 64},
            {127, 2, 12, 2, 127},  {127, 2, 4, 8, 127},    {62, 65, 65, 65, 62},
            {127, 9, 9, 9, 6},     {62, 65, 81, 33, 94},   {127, 9, 25, 41, 70},
            {38, 73, 73, 73, 50},  {1, 1, 127, 1, 1},      {63, 64, 64, 64, 63},
            {31, 32, 64, 32, 31},  {127, 32, 24, 32, 127}, {99, 20, 8, 20, 99},
            {3, 4, 120, 4, 3},     {97, 81, 73, 69, 67},   {62, 81, 73, 69, 62},
            {0, 66, 127, 64, 0},   {98, 81, 73, 73, 70},   {34, 65, 73, 73, 54},
            {24, 20, 18, 127, 16}, {39, 69, 69, 69, 57},   {62, 73, 73, 73, 50},
            {1, 113, 9, 5, 3},     {54, 73, 73, 73, 54},   {38, 73, 73, 73, 62},
            {0, 96, 96, 0, 0},     {8, 8, 8, 8, 8},        {0, 54, 54, 0, 0},
            {32, 16, 8, 4, 2},     {0, 0, 95, 0, 0},       {2, 1, 81, 9, 6}};
        static_assert(sizeof(alphabet) - 1 == sizeof(letters) / sizeof(letters[0]));
        auto n = std::min<int>(s.size(), 128 / (6 * scale));
        int x = (2 * center - (6 * n - 1) * scale) / 2;
        for (int i = 0; i < n; ++i, x += 6 * scale) {
            char c = s[i];
            if (c >= 'a' && c <= 'z')
                c -= 'a' - 'A';
            auto p = c ? std::strchr(alphabet, c) : nullptr;
            if (!p)
                continue;
            for (int a = 0; a < 5; ++a)
                for (int b = 0; b < 7; ++b)
                    if (letters[p - alphabet][a] & (1 << b))
                        Rect(x + a * scale, top + b * scale, scale, scale);
        }
    }

    // A pulsing Wi-Fi fan and a blinking slash. No letters or missing-font glyphs.
    void Signal(int cx, int base, int64_t ms, bool broken) {
        const int phase = (ms / 260) % 4;
        Disk(cx, base, 2);
        for (int band = 1; band <= 3; ++band) {
            if (band > phase && phase != 0)
                continue;
            const int r = band * 6;
            for (int x = -r * 3 / 4; x <= r * 3 / 4; ++x)
                Disk(cx + x, base - r + (x * x * 3) / (5 * r), 1);
        }
        if (broken) {
            Stroke(cx - 13, base - 20, cx + 12, base + 2, 3, false);
            Stroke(cx - 13, base - 20, cx + 12, base + 2, 1);
        }
    }
    void Connecting(int64_t ms) {
        Reset();
        Signal(64, 34, ms, false);
        for (int i = 0; i < 3; ++i)
            Disk(54 + i * 10, 50, (ms / 200) % 3 == i ? 3 : 1);
    }
    void Lost(int64_t ms) {
        Reset();
        int shift = int((ms / 180) % 6);
        if (shift > 3)
            shift = 6 - shift;
        Signal(64, 23 + shift, ms, true);
        for (int d : {-1, 1}) {
            int x = 64 + d * 25;
            Stroke(x - 5 * d, 35, x + 5 * d, 39, 2);
            Disk(x, 43, 5);
            Disk(x - 1, 41, 1, false);
        }
        int drop = (ms / 90) % 13;
        Disk(96, 45 + drop, 2);
        Stroke(57, 55, 63, 51, 1);
        Stroke(63, 51, 70, 55, 1);
    }
    void Spiral(int cx, int cy, int phase, int d) {
        constexpr int wave[] = {0, 6, 11, 15, 16, 15, 11, 6, 0, -6, -11, -15, -16, -15, -11, -6};
        int x = cx, y = cy;
        for (int i = 1; i <= 32; ++i) {
            int a = (phase + i) % 16;
            int u = cx + d * (i + 2) * wave[a] / 45, v = cy + (i + 2) * wave[(a + 4) % 16] / 45;
            Stroke(x, y, u, v, 1);
            x = u;
            y = v;
        }
    }
    void Hug(int64_t elapsed) {
        // Three pairs of rising, pulsing hearts frame the regular love pose.
        for (int k = 0; k < 3; k++) {
            int t = int((elapsed + 430 * k) % 1300);
            for (int side : {-1, 1}) {
                int x = 64 + side * (48 + k * 4 + (t / 170) % 3);
                int y = 59 - 52 * t / 1300;
                Heart(x, y, 2 + (t / 215) % 2);
            }
        }
    }
    void Face(const Pose& pose, int64_t ms) {
        Reset();
        auto m = pose.mood;
        const int tick = int((ms / 80) % 14400);
        static constexpr int bob[] = {0, 0, 1, 1, 2, 2, 2, 1, 1, 0, 0, -1, -1, -2, -2, -2, -1, -1};
        int y = 31 + bob[(tick / 2) % 18], x = 63 + pose.glance;
        if (m == Mood::Dizzy) {
            int spin = (ms / 55) % 18;
            x += bob[(spin * 2) % 18] * 3;
            y += bob[(spin * 2 + 4) % 18];
            for (int i = 0; i < 3; i++) {
                int a = (spin + 6 * i) % 18;
                Star(64 + bob[a] * 21, 10 + bob[(a + 4) % 18] * 3, 2 + (spin + i) % 3);
            }
        }
        if (m == Mood::Happy)
            y -= std::abs(bob[tick % 18]) * 2;
        if (m == Mood::Sleep) {
            x += ((tick / 20) % 5) - 2;
            y += 6;
            for (int i = 0; i < 2; ++i) {
                int k = (tick / 3 + 8 * i) % 16, u = 96 + k, v = 24 - k, h = 4 + i * 2;
                Stroke(u, v, u + h, v);
                Stroke(u + h, v, u, v + h);
                Stroke(u, v + h, u + h, v + h);
            }
        }
        // A little two-leaf sprout. The tips sway opposite the head.
        int tip = 62 - bob[(tick + 5) % 18], stem = y - 17;
        Stroke(63, stem, tip, stem - 5, 1);
        Stroke(tip, stem - 5, tip + 6, stem - 9, 2);
        Stroke(tip - 1, stem - 4, tip - 6, stem - 6, 2);
        for (int sign : {-1, 1}) {
            int a = x + sign * 27;
            if (m == Mood::Dizzy) {
                Spiral(a, y + sign * bob[tick % 18], (ms / 50) % 16, sign);
            } else if (m == Mood::Sleep || pose.blink || (m == Mood::Wink && sign > 0)) {
                Stroke(a - 9, y, a - 5, y + 3, 1);
                Stroke(a - 5, y + 3, a + 5, y + 3, 1);
                Stroke(a + 5, y + 3, a + 9, y, 1);
            } else if (m == Mood::Love) {
                Heart(a, y - 4, 5);
            } else if (m == Mood::Happy) {
                Stroke(a - 9, y + 3, a - 4, y - 4, 2);
                Stroke(a - 4, y - 4, a + 4, y - 4, 2);
                Stroke(a + 4, y - 4, a + 9, y + 3, 2);
            } else {
                int r = m == Mood::Surprise ? 11 : 9;
                int h = m == Mood::Curious && sign < 0 ? 6 : 3;
                Stroke(a, y - h, a, y + h, r);
                if (m == Mood::Grumpy || m == Mood::Sad) {
                    int slope = (m == Mood::Grumpy ? sign : -sign);
                    for (int i = -10; i <= 10; ++i)
                        Rect(a + i, y - 17, 1, 14 - i * slope / 2, false);
                }
                Disk(a - 3, y + ((m == Mood::Grumpy || m == Mood::Sad) ? 2 : -4), 3, false);
                Disk(a + 3, y + 4, 1, false);
                if (m == Mood::Sad)
                    Disk(a + sign * 8, y + 14, 2);
            }
            if (m != Mood::Sleep && m != Mood::Dizzy)
                for (int i = 0; i < 3; ++i)
                    Stroke(a + sign * (10 + i * 4), y + 12, a + sign * (12 + i * 4), y + 9);
        }
        int v = y + 10;
        if (pose.mouth > 0) {
            int r = 2 + pose.mouth;
            Stroke(x - 3, v, x + 3, v, r);
            Stroke(x - 2, v - 1, x + 2, v - 1, r - 2, false);
        } else if (m == Mood::Surprise || pose.phase == Phase::Listening) {
            Disk(x, v, 4);
            Disk(x, v, 2, false);
        } else if (m == Mood::Dizzy) {
            v += bob[(tick * 2) % 18];
            for (int i = -9; i < 9; i += 6) {
                Stroke(x + i, v, x + i + 3, v - 3, 1);
                Stroke(x + i + 3, v - 3, x + i + 6, v, 1);
            }
        } else {
            int dy = (m == Mood::Grumpy || m == Mood::Sad) ? -3 : 3;
            Stroke(x - 7, v, x - 4, v + dy, 1);
            Stroke(x - 4, v + dy, x + 4, v + dy, 1);
            Stroke(x + 4, v + dy, x + 7, v, 1);
        }
        if (m == Mood::Love)
            Heart(106, 13 - (tick / 3) % 6, 2);
        if (m == Mood::Happy || m == Mood::Wink) {
            Star(14, 16, 2 + (tick / 3) % 3);
            Star(111, 11, 4 - (tick / 3) % 3);
        }
        if (pose.phase == Phase::Listening || pose.phase == Phase::Speaking) {
            for (int i = -4; i <= 4; ++i) {
                int h = pose.phase == Phase::Listening ? 3 + bob[(tick + 2 * i + 18) % 18]
                                                       : 1 + (pose.mouth * (5 - std::abs(i))) / 3;
                Rect(63 + i * 5, 57 - h, 3, h * 2 + 1);
            }
        } else if (pose.phase == Phase::Connecting) {
            for (int i = 0; i < 3; ++i)
                Disk(55 + i * 8, 56, (tick / 3) % 3 == i ? 3 : 1);
        }
        if (pose.offline && !pose.dim) {
            for (int i = 0; i < 3; ++i)
                Rect(4 + 3 * i, 60 - 2 * i, 2, 2 + 2 * i);
            Stroke(3, 54, 12, 62, 1, false);
            Stroke(3, 54, 12, 62);
        }
    }
};
}  // namespace pip
