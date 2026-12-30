#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
#include "face.h"
#include "options.h"
#include "preferences.h"
#include "scenes.h"
using namespace pip;

int main() {
    Options pins;
    pins.values[17] = 44;
    assert(pins.Valid());
    pins.values[17] = 43;
    assert(!pins.Valid());
    pins.values[17] = 18;
    pins.values[11] = 44;
    assert(!pins.Valid());
    NetworkChoice choice{};
    assert(choice.Set("4162204322", "613233343536375c"));
    assert(std::string_view(choice.name) == "Ab C\"");
    assert(std::string_view(choice.key) == "a234567\\");
    assert(!choice.Set("00", "") && !choice.Set("41", "313233"));
    assert(!choice.Set("41", "bb1") && !choice.Set("41", "z123456789012345"));
    assert(!choice.Set("413131313131313131313131313131313131313131313131313131313131313131", ""));
    assert(choice.Set("42", ""));
    Switches s;
    assert(s.Valid() && s.onboard && !s.streaming);
    s.streaming = 2;
    assert(!s.Valid());
    Frame a, b;
    Pose dizzy{};
    dizzy.mood = Mood::Dizzy;
    a.Face(dizzy, 0);
    b.Face(dizzy, 100);
    assert(memcmp(a.bytes, b.bytes, sizeof(a.bytes)));
    a.Lost(70);
    b.Lost(600);
    assert(memcmp(a.bytes, b.bytes, sizeof(a.bytes)));
    b.Reset();
    Scenes::Weather(b, 70, Scenes::Offline, 0, false);
    assert(!memcmp(a.bytes, b.bytes, sizeof(a.bytes)));
    puts("PASS RX mapping, Wi-Fi validation, switches, offline weather and dizzy face");
}
