#pragma once
#include <cstdio>
#include "face.h"

namespace pip {
// Draw directly into the 1-bit display buffer. No bitmaps or per-frame allocations.
class Scenes {
    static int Wave(int64_t tick) {
        constexpr int offsets[] = {0, 2, 4, 5, 6, 5, 4, 2, 0, -2, -4, -5, -6, -5, -4, -2};
        return offsets[tick % 16];
    }
    static void Smile(Frame& f, int x, int y, int64_t ms, bool sleepy = false) {
        for (int i : {-1, 1}) {
            int a = x + i * 8;
            if (sleepy || ms % 3700 < 160)
                f.Stroke(a - 2, y, a + 2, y, 1, false);
            else
                f.Stroke(a, y - 2, a, y + 1, 1, false);
            f.Rect(a + i * 3 - 1, y + 4, 3, 1, false);
        }
        f.Stroke(x - 3, y + 2, x, y + 4, 0, false);
        f.Stroke(x, y + 4, x + 3, y + 2, 0, false);
    }
    static void Moon(Frame& f, int x, int y, int64_t ms) {
        f.Disk(x, y, 18);
        f.Disk(x + 9, y - 6, 15, false);
        f.Stroke(x - 12, y - 2, x - 10, y, 1, false);
        f.Stroke(x - 10, y, x - 8, y - 2, 1, false);
        f.Star(x + 10, y - 4, 3 + Wave(ms / 140) / 4);
        f.Star(x + 20, y - 17, 2 + Wave(ms / 110 + 7) / 4);
        f.Star(x - 23, y + 9, 3);
    }
    static void Sun(Frame& f, int x, int y, int64_t ms, bool small) {
        constexpr int dx[] = {10, 9, 7, 4, 0, -4, -7, -9, -10, -9, -7, -4, 0, 4, 7, 9};
        int r = small ? 10 : 16;
        for (int i = 0; i < 16; i += 2) {
            int k = (i + int(ms / 330)) % 16;
            int length = r + 8 + Wave(ms / 115 + i) / 3;
            f.Stroke(x + dx[k] * (r + 4) / 10, y + dx[(k + 4) % 16] * (r + 4) / 10,
                     x + dx[k] * length / 10, y + dx[(k + 4) % 16] * length / 10, 1);
        }
        f.Disk(x, y, r);
        if (!small)
            Smile(f, x, y - 1, ms);
    }
    static void Cloud(Frame& f, int x, int y, int64_t ms, bool sleepy) {
        for (int d : {2, 0}) {
            f.Disk(x - 14, y, 10 + d, !d);
            f.Disk(x - 3, y - 6, 14 + d, !d);
            f.Disk(x + 13, y - 1, 11 + d, !d);
            f.Rect(x - 14, y - 6, 28, 17 + d, !d);
        }
        Smile(f, x, y - 2, ms, sleepy);
    }

public:
    static void Schedule(Frame& f, int64_t ms, const char* text) {
        // A moving clock face with a separate line for the confirmed result.
        f.Disk(64, 21, 17);
        f.Disk(64, 21, 15, false);
        for (int k = 0; k < 4; ++k)
            f.Disk(64 + 2 * Wave(k * 4), 21 - 2 * Wave(4 + k * 4), 1);
        f.Stroke(64, 21, 58, 16, 1);
        f.Stroke(64, 21, 64 + 2 * Wave(ms / 120), 21 - 2 * Wave(ms / 120 + 4), 1);
        f.Text(text, 49);
    }
    // Negative codes distinguish missing setup, offline, loading and failed requests.
    enum { Disabled = -4, Offline = -3, Loading = -2, Missing = -1 };
    static void Weather(Frame& f, int64_t ms, int code, int temp, bool day) {
        if (code == Offline || code == Missing) {
            f.Lost(ms);
            return;
        }
        int x = 33 + Wave(ms / 170) / 2, y = 26 + Wave(ms / 140) / 4;
        const bool storm = code >= 95,
                   snow = (code >= 71 && code <= 77) || (code >= 85 && code <= 86);
        const char* label = "";
        if (code == 0) {
            if (day)
                Sun(f, x, y + 1, ms, false);
            else
                Moon(f, x, y + 1, ms);
            label = day ? "SUNNY" : "CLEAR";
        } else if (code < 0) {
            Cloud(f, x, y + 3, ms, code != Loading);
            for (int k = 0; k < 3; k++)
                f.Disk(25 + k * 9, 49 - Wave(ms / 90 + 4 * k) / 2, 2);
            const char* top = code == Disabled  ? "SET CITY"
                              : code == Offline ? "WI-FI"
                              : code == Loading ? "GETTING"
                                                : "NO DATA";
            const char* bottom = code == Disabled  ? "IN STUDIO"
                                 : code == Offline ? "OFFLINE"
                                 : code == Loading ? "WEATHER"
                                                   : "RETRY LATER";
            f.Text(top, 19, 1, 94);
            f.Text(bottom, 33, 1, 94);
            return;
        } else {
            if (code <= 2) {
                if (day)
                    Sun(f, 44, 21, ms, true);
                else {
                    f.Disk(45, 14, 11);
                    f.Disk(50, 11, 9, false);
                    f.Star(21, 9, 2);
                }
            }
            if (code <= 3)
                y += 7;
            Cloud(f, x, y, ms, false);
            if (code <= 3) {
                label = code == 3 ? "OVERCAST" : "CLOUDY";
                int drift = int((ms / 110) % 17);
                f.Rect(9 + drift, 49, 18, 2);
                f.Rect(36 - drift, 53, 14, 1);
            } else if (code <= 48) {
                label = "FOG";
                for (int k = 0; k < 3; k++)
                    f.Rect(12 + Wave(ms / 110 + k * 5), 41 + 5 * k, 40, 2);
            } else {
                label = storm ? "STORM" : snow ? "SNOW" : "RAIN";
                for (int i = 0; i < 5; i++) {
                    if (storm && i == 2)
                        continue;
                    int fall = int((ms / (snow ? 110 : 43) + i * 5) % 14);
                    int px = x - 20 + 10 * i + (snow ? Wave(ms / 150 + i * 2) / 2 : -fall / 4);
                    int py = 39 + fall;
                    if (snow) {
                        f.Rect(px - 2, py, 5, 1);
                        f.Rect(px, py - 2, 1, 5);
                    } else
                        f.Stroke(px, py, px - 2, py + 3, 0);
                }
                if (storm && ms % 1650 < 1150) {
                    f.Stroke(x + 3, 36, x - 3, 44, 2);
                    f.Stroke(x - 3, 44, x + 3, 44, 1);
                    f.Stroke(x + 3, 44, x - 3, 53, 1);
                }
            }
        }
        char value[12];
        snprintf(value, sizeof(value), "%d", temp);
        int scale = temp >= -9 && temp < 100 ? 3 : 2;
        int center = temp <= -100 ? 85 : 87;
        f.Text(value, 14, scale, center);
        int edge = center + int(strlen(value)) * 3 * scale;
        f.Disk(edge + 3, 15, 2);
        f.Dot(edge + 3, 15, false);
        f.Text("C", 18, 2, edge + 12);
        f.Text(label, 42, 1, 95);
    }
    static void Bell(Frame& f, int64_t ms, int slot, int minute, bool snoozed = false) {
        if (snoozed) {
            Moon(f, 33, 26 + Wave(ms / 130) / 2, ms);
            f.Text("SNOOZED", 12, 1, 94);
            f.Text("5 MIN", 28, 2, 95);
            return;
        }
        // Shear each scan line about the crown. The clapper swings behind the shell.
        int tilt = Wave(ms / 55), x = 32, top = 6 + std::abs(tilt) / 3;
        f.Disk(x, top, 4);
        f.Disk(x, top, 2, false);
        f.Disk(x + Wave(ms / 55 + 13) * 2, top + 34, 5);
        for (int j = 0; j < 33; j++) {
            int w = j < 13 ? 0 : 13;
            if (j < 13)
                while ((w + 1) * (w + 1) + (13 - j) * (13 - j) <= 169)
                    ++w;
            if (j > 21)
                w += std::min(6, (j - 21) * 2 / 3);
            int cx = x + tilt * j / 18;
            f.Rect(cx - w, top + j, w * 2 + 1, 1, j != 28 && j != 29);
        }
        Smile(f, x + tilt, top + 17, ms);
        for (int d : {-1, 1}) {
            for (int i = 0; i < 2; i++) {
                int a = x + d * (20 + i * 5 + std::abs(tilt) / 3);
                f.Stroke(a, 12, a + d * 3, 18, 1);
                f.Stroke(a + d * 3, 18, a + d * 3, 23, 1);
            }
        }
        char value[18];
        if (slot < 0) {
            f.Text("TIMER", 10, 1, 95);
            f.Text("DONE", 25, 2, 95);
            f.Text("TIME IS UP!", 54);
        } else {
            if (slot == 3)
                snprintf(value, sizeof(value), "VOICE");
            else
                snprintf(value, sizeof(value), "ALARM %d", slot + 1);
            f.Text(value, 10, 1, 95);
            if (minute < 0)
                snprintf(value, sizeof(value), "--:--");
            else
                snprintf(value, sizeof(value), "%02d:%02d", minute / 60, minute % 60);
            f.Text(value, 25, 2, 95);
            f.Text("TAP 5M   TALK STOP", 54);
        }
    }
};
}  // namespace pip
