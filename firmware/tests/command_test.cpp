#include <cassert>
#include <cstdio>
#include "../command_keys.h"
#include "../mic_filter.h"
using namespace pip;
int main() {
    CommandKeys bank;
    VoiceKey draft;
    Signature a, b;
    a.frames = b.frames = 70;
    for (auto& row : b.bands)
        for (auto& v : row) v = 16;
    assert(bank.Identify(a) == -1);
    assert(bank.Consistent(0, draft, 0, a));
    draft.examples[0] = a;
    assert(!bank.Consistent(0, draft, 1, b));
    bank.keys[0] = {a, a, b};
    assert(bank.Identify(a) == 0 && bank.Identify(b) == -1);
    assert(!bank.Consistent(1, draft, 0, a));
    assert(bank.Consistent(1, draft, 0, b));
    bank.keys[1] = {b, b, b};
    assert(bank.Identify(b) == 1);
    bank.keys[2] = {a, a, a};
    assert(bank.Identify(a) == -1);
    int16_t silence[Segment::Take * 160]{};
    Segment seg;
    assert(!seg.Capture(silence, a));
    unsigned clipped = 0;
    MicFilter mic;
    assert(mic.Process(INT32_MAX, 250, true, clipped) == 32767 && clipped == 1);
    assert(mic.Process(INT32_MIN, 250, true, clipped) == -32768 && clipped == 2);
    puts(
        "PASS command enrollment, majority voting, ambiguous command and silence rejection, mic "
        "clipping");
}
