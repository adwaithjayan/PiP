// Generates a silent, scripted 12.8 second raw grayscale demo at 12.5 fps.
// See the board README for the exact ffmpeg command.
#include <cstdio>
#include "../face.h"
using namespace pip;
int main() {
    Frame f;
    Behavior pet(279);
    for (int i = 0; i < 160; ++i) {
        unsigned e = 0;
        if (i == 20 || i == 40)
            e = Tap;
        if (i == 60)
            e = Shake;
        if (i == 137)
            e = Hold;
        Phase phase = Phase::Pet;
        if (i >= 81 && i < 96)
            phase = Phase::Listening;
        if (i >= 96 && i < 105)
            phase = Phase::Connecting;
        if (i >= 105 && i < 132)
            phase = Phase::Speaking;
        constexpr int levels[] = {0, 1400, 9700, 7000, 500, 0, 0, 4400, 500, 0};
        auto pose =
            pet.Step(i * 80, e, phase, false, i < 120 ? Mood::Calm : Mood::Wink, levels[i % 10]);
        f.Face(pose, i * 80);
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 128; ++x)
                std::putchar((f.bytes[1 + x + y / 8 * 128] >> (y % 8)) & 1 ? 255 : 0);
    }
}
