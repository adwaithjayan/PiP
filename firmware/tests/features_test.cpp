#include "../options.h"
#include "../wake.h"
#include "../wave.h"
#include <cassert>
using namespace pip;

static void Layout() {
  Options c;
  assert(c.Valid());
  for (int pin : {0, 1, 3, 19, 20, 21, 32, 1000}) {
    c.values[11] = pin;
    assert(!c.Valid());
  }
  c.values[11] = 18;
  c.values[17] = 12;
  assert(c.Valid());
  std::swap(c.values[2], c.values[17]);
  assert(!c.Valid());
  c = Options{};
  c.values[Options::Lat] = 9001;
  assert(!c.Valid());
  c = Options{};
  c.values[Options::Pixels] = 9;
  assert(!c.Valid());
}
static void Gestures() {
  Stroke f;
  assert(f.Step(10, true, false) == 0);
  assert(f.Step(90, false, false) == 0);
  assert(f.Step(500, true, false) == 0);
  assert(f.Step(1000, false, false) == 2);
  assert(f.Suppress(1700) && !f.Suppress(2000));
  assert(f.Step(2000, true, false) == 0);
  assert(f.Step(2170, false, true) == 1);
  assert(f.Step(2240, false, false) == 0);
  assert(f.Step(4000, false, true) == 0);
  assert(f.Step(4100, true, true) == -1);
  assert(f.Step(4520, false, false) == 0);
  assert(f.Step(5000, true, false) == 0);
  assert(f.Step(6100, false, false) == 0);
  assert(Command("Hey Lumi, please switch to pet mode!") == Intent::PetOnly);
  assert(Command("Show your face.") == Intent::Face);
  assert(Command("Show the clock, please.") == Intent::Clock);
  assert(Command("Show weather") == Intent::Weather);
  assert(Command("Do not switch to pet mode.") == Intent::None);
  assert(Command("What is the weather?") == Intent::Weather);
}
static void Voice() {
  int16_t loud[160], silence[160]{};
  for (int i = 0; i < 160; ++i)
    loud[i] = int16_t(2000 * std::sin(i * 0.19));
  Segment input;
  Signature sig;
  for (int i = 0; i < 300; ++i)
    assert(!input.Feed(loud, sig));
  for (int i = 0; i < 50; ++i)
    assert(!input.Feed(silence, sig));
  for (int i = 0; i < 66; ++i)
    assert(!input.Feed(loud, sig));
  for (int i = 0; i < 23; ++i)
    assert(!input.Feed(silence, sig));
  assert(input.Feed(silence, sig) && sig.frames == 66);
  VoiceKey key{{sig, sig, sig}};
  assert(key.Valid() && key.Match(sig));
  sig.frames = 160;
  assert(!key.Match(sig));
  sig.frames = 66;
  for (auto &row : sig.bands)
    for (auto &bin : row)
      bin = 60;
  assert(!key.Match(sig));
}
static void Playback() {
  unsigned char data[48] = {
      'R', 'I', 'F', 'F', 40, 0, 0,  0, 'W', 'A', 'V', 'E', 'f', 'm',
      't', ' ', 16,  0,   0,  0, 1,  0, 1,   0,   192, 93,  0,   0,
      128, 187, 0,   0,   2,  0, 16, 0, 'd', 'a', 't', 'a', 4};
  Wave wav;
  auto open = [&] {
    FILE *file = tmpfile();
    assert(file && fwrite(data, 1, sizeof(data), file) == sizeof(data));
    bool ok = wav.Open(file);
    fclose(file);
    return ok;
  };
  assert(open() && wav.channels == 1 && wav.remaining == 4);
  data[22] = 2;
  data[32] = 4;
  data[28] = 0;
  data[29] = 119;
  data[30] = 1;
  assert(open() && wav.channels == 2);
  data[40] = 3;
  assert(!open());
  data[40] = 120;
  assert(!open());
  data[40] = 4;
  data[24] = 1;
  assert(!open());
  data[24] = 192;
  data[20] = 3;
  assert(!open());
}
int main() {
  Layout();
  Gestures();
  Voice();
  Playback();
  puts("PASS GPIO validation, gestures, commands, wake recovery and WAV "
       "parsing");
}
