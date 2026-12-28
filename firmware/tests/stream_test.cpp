#include <cassert>
#include <optional>
#include <string>
#include <vector>
#include "../options.h"
#include "../playlist.h"
#include "../stream_reader.h"

using namespace pip;
using Bytes = std::vector<uint8_t>;

struct Fragments {
    const Bytes& data;
    size_t part, advertised, pos = 0;
    size_t GetBodyLength() { return advertised; }
    std::optional<int> Read(char* out, size_t requested) {
        auto n = std::min({part, requested, data.size() - pos});
        if (!n)
            return 0;
        memcpy(out, data.data() + pos, n);
        pos += n;
        return int(n);
    }
};

static int Play(const Bytes& bytes, size_t part, size_t expected, int rate, int channels,
                int* err = nullptr) {
    Fragments network{bytes, part, expected};
    std::atomic<int> jump{0};
    StreamWindow window(network, jump);
    StreamReader reader(window);
    uint8_t frame[1920];
    if (!reader.Open())
        return -1;
    int n, decoded = 0;
    while ((n = reader.Next(frame)) > 0) {
        assert(reader.rate == rate && reader.channels == channels);
        assert(n <= int(sizeof(frame)));
        if (channels == 0)
            assert(frame[0] == 255 && frame[1] == 0xfb);
        decoded += n;
    }
    if (err)
        *err = window.failed;
    return n < 0 ? -1 : decoded;
}
static void Audio() {
    Bytes raw;
    for (int i = 0; i < 87; ++i) {
        raw.insert(raw.end(), {255, 0xfb, 0x90, 0});
        raw.resize(raw.size() + 413);
    }
    Bytes tagged = {'I', 'D', '3', 4, 0, 0, 0, 0, 1, 0};
    tagged.resize(138);
    tagged.insert(tagged.end(), raw.begin(), raw.end());
    tagged.insert(tagged.end(), {'T', 'A', 'G', 0});
    Bytes wave = {'R', 'I', 'F', 'F', 0xa4, 0x8c, 0,   0,   'W',  'A',  'V', 'E', 'f', 'm',
                  't', ' ', 16,  0,   0,    0,    1,   0,   2,    0,    192, 93,  0,   0,
                  0,   119, 1,   0,   4,    0,    16,  0,   'J',  'U',  'N', 'K', 1,   0,
                  0,   0,   42,  0,   'd',  'a',  't', 'a', 0x98, 0x8c, 0,   0};
    constexpr int length = 0x8c98;
    wave.resize(wave.size() + length);
    for (size_t part : {1, 3, 10, 97, 417, 4096, 24576}) {
        assert(Play(raw, part, 0, 44100, 0) == int(raw.size()));
        assert(Play(tagged, part, tagged.size(), 44100, 0) == int(raw.size()));
        assert(Play(wave, part, 0, 24000, 2) == length);
    }
    tagged[6] = 127;
    assert(Play(tagged, 11, 0, 44100, 0) < 0);
    int err = 0;
    raw.pop_back();
    assert(Play(raw, 7, raw.size() + 1, 44100, 0, &err) < 0 && err);
    wave.pop_back();
    assert(Play(wave, 64, 0, 24000, 2) < 0);
    wave[20] = 3;
    assert(Play(wave, 64, 0, 24000, 2) < 0);
    Bytes html(100, '<');
    assert(Play(html, 1, 0, 0, 0) < 0);
    Fragments net{raw, 47, raw.size()};
    std::atomic<int> stop{0};
    StreamWindow window(net, stop);
    uint8_t header[4];
    assert(window.Read(header, 4) == 4 && net.pos == 16384);
    stop = -2;
    assert(window.Read(header, 4) == -1);
}
static void Management() {
    Playlist songs;
    for (auto bad :
         {"", "https://", "http://files.example/a", "https://a.example/",
          "https://user:pw@a.example/file", "https://server/a.mp3", "https://a.example/x\r\nheader",
          "https://-a.example/file", "https://a.example:83/a.wav", "https://a.example/file url",
          "https://a.example/f#x"})
        assert(!StreamTrack::Link(bad));
    assert(!StreamTrack::Link("https://audio.example/" + std::string(385, 'a')));
    assert(!StreamTrack::Title("bad\nname") && !StreamTrack::Title(std::string(37, 'a')));
    assert(!songs.Has(-1) && !songs.Has(6) && songs.Find(-1, Order::All, 0, 1) == -1);
    assert(songs.slots[1].Assign("Rain", "https://audio.example/a%20b.mp3?version=2"));
    assert(songs.slots[4].Assign("Birds", "https://files.example/sound.wav"));
    assert(songs.Find(-1, Order::All, 0, 1) == 1);
    assert(songs.Find(1, Order::All, 0, 0) == 4 && songs.Find(4, Order::All, 0, 0) == -1);
    assert(songs.Find(4, Order::RepeatAll, 0, 0) == 1 && songs.Find(1, Order::All, -1, 0) == 4);
    assert(songs.Find(4, Order::RepeatOne, 0, 0) == 4 && songs.Find(1, Order::Shuffle, 0, 42) == 4);
    assert(Command("Hey Lumi, play music!") == Intent::PlaylistStart);
    assert(Command("Please play my playlist.") == Intent::PlaylistStart);
    assert(Command("Play some music") == Intent::PlaylistStart);
    assert(Command("Play track two, please") == Intent::Track2);
    assert(Command("Play track 6.") == Intent::Track6);
    assert(Command("Play track 7") == Intent::None);
    assert(Command("Do not play music") == Intent::None);
    assert(Command("Hey Moon play music", "Lumi") == Intent::None);
}
int main() {
    Management();
    Audio();
    puts(
        "PASS HTTPS playlist, voice commands, bounded buffering, chunked MP3 and WAV, stop and "
        "truncated audio");
}
