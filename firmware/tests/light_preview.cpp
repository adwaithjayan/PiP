// OLED pixels and simulated RGB glow at 12.5 fps, for the setup guide.
// The colored legend is outside the monochrome screen.
#include <cmath>
#include <cstdio>
#include <string_view>
#include "../face.h"
#include "../light.h"

using namespace pip;
static bool On(const Frame& f, int x, int y) {
    return x >= 0 && x < 128 && y >= 0 && y < 64 && ((f.bytes[1 + x + y / 8 * 128] >> (y % 8)) & 1);
}
static Rgb Glow(Rgb c, int x, int y) {
    int d = (x - 48) * (x - 48) + (y - 32) * (y - 32);
    double mix = 0.32 * std::exp(-d / 510.0) + 0.22 * std::exp(-d / 135.0);
    int peak = std::max({c.r, c.g, c.b});
    double brightness = std::sqrt(peak / 24.0);
    auto component = [&](int channel, int bg) {
        double value =
            255.0 * std::sqrt(double(channel) / std::max(peak, 1)) * (0.45 + 0.55 * brightness);
        if (d <= 110)
            return peak ? int(std::min(255.0, value + 32.0 * (1 - d / 110.0))) : 45;
        if (d <= 147)
            return 7;
        return std::min(255, bg + int(value * mix * brightness));
    };
    return {component(c.r, 16), component(c.g, 36), component(c.b, 32)};
}
int main() {
    Frame face, legend;
    Behavior brain(279);
    LightState light;
    for (int i = 0; i < 182; i++) {
        const int64_t t = i * 80;
        unsigned action = 0;
        if (i == 20 || i == 41)
            action = Tap;
        if (i == 62)
            action = Shake;
        if (i == 160)
            action = Hold;
        Phase phase = i < 84 || i >= 154 ? Phase::Pet
                      : i < 108          ? Phase::Listening
                      : i < 126          ? Phase::Connecting
                                         : Phase::Speaking;
        constexpr int levels[] = {0, 1400, 9700, 7000, 500, 0, 0, 4400, 500, 0};
        auto pose =
            brain.Step(t, action, phase, false, i < 144 ? Mood::Calm : Mood::Wink, levels[i % 10]);
        face.Face(pose, t);
        Rgb led = LightColor(t, pose, light);
        std::string_view name = "READY";
        if (pose.dim)
            name = "SLEEP";
        else if (phase == Phase::Listening)
            name = "LISTENING";
        else if (phase == Phase::Connecting)
            name = "THINKING";
        else if (phase == Phase::Speaking)
            name = "SPEAKING";
        else if (pose.mood == Mood::Happy)
            name = "HAPPY";
        else if (pose.mood == Mood::Love)
            name = "HEARTS";
        else if (pose.mood == Mood::Dizzy)
            name = "DIZZY";
        else if (pose.mood == Mood::Curious)
            name = "CURIOUS";
        else if (pose.mood == Mood::Surprise)
            name = "SURPRISE";
        else if (pose.mood == Mood::Wink)
            name = "WINK";
        legend.Reset();
        legend.Text(name, 0);
        legend.Text("RGB", 10);
        unsigned char row[512 * 3];
        for (int y = 0; y < 320; y++) {
            for (int x = 0; x < 512; x++) {
                Rgb color;
                if (y < 256) {
                    if (On(face, x / 4, y / 4))
                        color = pose.dim ? Rgb{118, 138, 124} : Rgb{247, 255, 237};
                } else {
                    color = Glow(led, x, y - 256);
                    if (x >= 83 && y >= 278 && y < 299 &&
                        On(legend, (x - 83) / 3 + int((128 - 6 * name.size() + 1) / 2),
                           (y - 278) / 3))
                        color = {223, 242, 218};
                    if (x >= 425 && x < 479 && y >= 278 && y < 299 &&
                        On(legend, (x - 425) / 3 + 55, 10 + (y - 278) / 3))
                        color = {135, 169, 152};
                }
                row[3 * x] = color.r;
                row[3 * x + 1] = color.g;
                row[3 * x + 2] = color.b;
            }
            std::fwrite(row, 1, sizeof(row), stdout);
        }
    }
}
