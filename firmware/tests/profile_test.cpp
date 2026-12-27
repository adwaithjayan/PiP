#include "../profile.h"
#include <cassert>
#include <cstdio>
#include <utility>
#include "../behavior.h"

using namespace pip;
int main() {
    Profile p;
    assert(p.Valid() && std::string_view(p.name) == "PiP");
    Options legacy;
    std::swap(legacy.values[0], legacy.values[9]);
    p = Profile::Upgrade(legacy);
    assert(p.Valid() && p.pins[0] == 10 && std::string_view(p.name) == "Lumi");
    legacy.values[0] = 19;
    assert(Profile::Upgrade(legacy).pins[0] == 1);
    assert(Profile::Allowed("Blue Bell") && !Profile::Allowed("") &&
           !Profile::Allowed("Blue  Bell"));
    assert(!Profile::Allowed("A name with more letters") && !Profile::Allowed("X9") &&
           !Profile::Allowed("PiP "));
    assert(Command("Hey Blue Bell, show the clock.", "Blue Bell") == Intent::Clock);
    assert(Command("Hey Lumi, show the clock.", "Blue Bell") == Intent::None);
    assert(Command("Switch to pet mode", "PiP") == Intent::PetOnly);
#define PIP_FIELD(key, initial, low, high) \
    p.key = low - 1;                       \
    assert(!p.Valid());                    \
    p.key = high + 1;                      \
    assert(!p.Valid());                    \
    p.key = initial;
#include "../profile_fields.inc"
#undef PIP_FIELD
    assert(p.Valid());
    p.micGain = 250;
    assert(p.Amplify(28000) == 32767 && p.Amplify(-16000) == -32768);
    Stroke touch;
    touch.Step(2000, true, false);
    assert(touch.Step(2450, false, false, 600) == 0);
    touch.Step(3000, true, false);
    assert(touch.Step(3650, false, false, 600) == 2);
    Motion m;
    assert(!m.Sample(1, 0, 0, 0, 4000));
    assert(!m.Sample(50, 5000, 0, 0, 4000));
    assert(m.Sample(150, 0, 0, 0, 4000) && m.Change() == 5000);
    Behavior b;
    assert(b.Step(16000, 0, Phase::Pet, false, Mood::Calm, 0, 15).dim);
    puts("PASS migration, assistant name, limits, gain and calibrated behavior");
}
