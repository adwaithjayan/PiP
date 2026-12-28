#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
#include "face.h"
#include "options.h"
#include "preferences.h"
#include "scenes.h"
#include "wake.h"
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
    assert(Command("Hey Lumi, can you show me the weather?") == Intent::Weather);
    assert(Command("What’s the time？") == Intent::Clock);
    assert(Command("Show me the clock.") == Intent::Clock);
    assert(Command("Please go to pet mode.") == Intent::PetOnly);
    assert(Command("Do not go to pet mode.") == Intent::None);
    assert(Command("I don't want red lights.") == Intent::None);
    assert(Command("Set lights to red.") == Intent::LampRed);
    assert(Command("Pulse the lights") == Intent::LampPulse);
    assert(Command("Turn off the lights") == Intent::LampOff);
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
    Segment seg;
    std::vector<int16_t> mic(Segment::Take * 160);
    Signature sig;
    assert(!seg.Capture(mic.data(), sig));
    for (int i = 0; i < int(mic.size()); i++)
        mic[i] = int16_t(10 * sin(0.45 * i));
    assert(!seg.Capture(mic.data(), sig));
    for (int i = 52 * 160; i < 124 * 160; i++)
        mic[i] += int16_t(160 * sin(i * 0.17));
    assert(seg.Capture(mic.data(), sig) && sig.frames == 72);
    VoiceKey key{{sig, sig, sig}};
    assert(key.Valid() && key.Match(sig));
    bool matched = false;
    for (int i = 0; i < Segment::Take; i++)
        if (seg.Feed(mic.data() + i * 160, sig))
            matched = key.Match(sig);
    assert(matched);
    puts(
        "PASS RX only on Touch B, credentials, opt-in streaming, English intents, OLED movement, "
        "quiet capture and silence rejection");
}
