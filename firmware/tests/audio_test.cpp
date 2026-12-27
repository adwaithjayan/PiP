#include <cassert>
#include <filesystem>
#include <fstream>
#include <vector>
#include "../library.h"
#include "../sounds.h"
#include "../wave.h"

using namespace pip;
namespace fs = std::filesystem;

static void Files() {
    char tmp[] = "/tmp/pip-audio-XXXXXX";
    assert(mkdtemp(tmp));
    fs::path root(tmp), dir = root / "PIP" / "MUSIC";
    fs::create_directories(dir / "album" / "hidden");
    for (auto f : {"b.mp3", "A.wav", "START.WAV", ".tmp.mp3", "readme.txt", "album/item.Mp3",
                   "album/hidden/nested.wav", "bad:name.wav"})
        std::ofstream(dir / f).put('a');
    std::ofstream(root / "LUMI.WAV").put('b');
    Library library;
    library.Scan(tmp);
    assert(library.count == 5 && !library.truncated);
    char path[200];
    assert(!library.Path(-1, path, sizeof(path), tmp));
    assert(!library.Path(5, path, sizeof(path), tmp));
    assert(!library.Path(2, path, 12, tmp));
    for (int i = 0; i < library.count; ++i)
        assert(library.Path(i, path, sizeof(path), tmp) && fs::exists(path));
    assert(std::string(library.tracks[0].data()) == "START.WAV");
    assert(std::string(library.tracks[2].data()) == "album/item.Mp3");
    assert(std::string(library.tracks[4].data()) == "/LUMI.WAV");
    for (auto name : {"", ".", "..", "/tmp", "a/b", "\\escape", "bad\nname", "\"x"})
        assert(!Library::Component(name));
    Library::Printable("A\xFF\nBCD", path, 5);
    assert(std::string(path) == "A??B");
    std::ofstream(dir / (std::string(111, 'z') + ".mp3")).put('a');
    library.Scan(tmp);
    assert(library.truncated && library.count == 5);
    for (int i = 0; i < 110; i++)
        std::ofstream(dir / (std::to_string(i) + ".mp3")).put('a');
    library.Scan(tmp);
    assert(library.truncated && library.count == 96);
    fs::remove_all(root);
    library.Scan(tmp);
    assert(!library.truncated && !library.count);
}
static void Transport() {
    assert(Advance(0, 0, Order::All, 0, 0) == -1);
    assert(Advance(4, 5, Order::All, 0, 0) == -1);
    assert(Advance(4, 5, Order::RepeatAll, 0, 0) == 0);
    assert(Advance(0, 5, Order::All, -1, 0) == 4);
    assert(Advance(4, 5, Order::RepeatOne, 1, 0) == 0);
    assert(Advance(3, 5, Order::RepeatOne, 0, 0) == 3);
    for (int n = 2; n <= 96; n++)
        for (int i = 0; i < n; i++) {
            int next = Advance(i, n, Order::Shuffle, 0, UINT32_MAX);
            assert(next >= 0 && next < n && i != next);
        }
}
static void Frames() {
    int rate = 0;
    uint8_t h[] = {0xff, 0xfb, 0x90, 0};
    assert(Mp3Frames::Size(h, rate) == 417 && rate == 44100);
    for (int i = 0; i <= 255; i++)
        for (int j = 0; j <= 255; j++) {
            uint8_t header[] = {0xff, uint8_t(i), uint8_t(j), 0};
            int len = Mp3Frames::Size(header, rate);
            assert(len == 0 ||
                   (AudioRate(rate) && len >= 24 && size_t(len) <= Mp3Frames::Capacity));
        }
    std::vector<uint8_t> data = {'I', 'D', '3', 4, 0, 0, 0, 0, 0, 3, 'a', 'b', 'c'};
    data.insert(data.end(), h, h + 4);
    data.resize(13 + 417, 0);
    auto read = [&]() {
        FILE* f = tmpfile();
        assert(f && fwrite(data.data(), 1, data.size(), f) == data.size());
        rewind(f);
        Mp3Frames frames;
        uint8_t buf[Mp3Frames::Capacity];
        int bytes = frames.Open(f) ? frames.Next(f, buf) : -2;
        if (bytes > 0)
            assert(frames.Next(f, buf) == 0);
        fclose(f);
        return bytes;
    };
    assert(read() == 417);
    data.pop_back();
    assert(read() == -1);
    data[6] = 255;
    assert(read() == -2);
    int16_t pcm[] = {-32768, -32768, 32767, 32767, 100, -40};
    assert(!Mono(pcm, 5, 2));
    assert(Mono(pcm, 6, 2) == 3 && pcm[0] == -32768 && pcm[1] == 32767 && pcm[2] == 30);
}
static void Effects() {
    SoundSettings cfg;
    assert(cfg.Valid());
    cfg.order = 4;
    assert(!cfg.Valid());
    cfg.order = 3;
    cfg.custom = -1;
    assert(!cfg.Valid());
    cfg.custom = 0;
    cfg.gain = 101;
    assert(!cfg.Valid());
    cfg.gain = 60;
    cfg.style = 3;
    assert(!cfg.Valid());
    for (int c = 0; c < int(Cue::Count); c++)
        for (int style = 0; style < 3; style++) {
            Cue cue = Cue(c);
            Chirp synth;
            int peak = 0;
            for (int i = 0; i < Chirp::Length(cue); i++) {
                int value = std::abs(int(synth.Sample(cue, i, style)));
                peak = std::max(value, peak);
                if (!i)
                    assert(value == 0);
            }
            assert(peak > 1000 && peak <= 9201);
        }
}
int main() {
    Files();
    Transport();
    Frames();
    Effects();
    puts("PASS SD catalog, playback order, MP3 framing, stereo downmix and 24 pet sound variants");
}
