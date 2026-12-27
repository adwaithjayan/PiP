#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
namespace pip {
inline bool AudioRate(unsigned hz) {
    switch (hz) {
        case 8000:
        case 11025:
        case 12000:
        case 16000:
        case 22050:
        case 24000:
        case 32000:
        case 44100:
        case 48000:
            return true;
        default:
            return false;
    }
}
inline size_t Mono(int16_t* samples, size_t count, int channels) {
    if (channels == 1)
        return count;
    if (channels != 2 || count % 2)
        return 0;
    for (size_t i = 0; i < count / 2; i++)
        samples[i] = (int(samples[2 * i]) + samples[2 * i + 1]) / 2;
    return count / 2;
}
// Feed one complete MPEG Layer III frame at a time, including the header.
// ID3 tags are skipped with a bounded seek, never allocated.
struct Mp3Frames {
    static constexpr size_t Capacity = 1536;
    int rate = 0;
    static int Size(const uint8_t* h, int& hz) {
        if (h[0] != 255 || (h[1] & 0xe6) != 0xe2)
            return 0;
        const int version = (h[1] >> 3) & 3, index = h[2] >> 4, sr = (h[2] >> 2) & 3;
        if (version == 1 || index == 0 || index == 15 || sr == 3)
            return 0;
        constexpr int rates[] = {44100, 48000, 32000};
        constexpr int m1[] = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320};
        constexpr int m2[] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160};
        hz = rates[sr] >> (version == 3 ? 0 : version == 2 ? 1 : 2);
        int len = (version == 3 ? 144000 * m1[index] : 72000 * m2[index]) / hz + ((h[2] >> 1) & 1);
        return len >= 24 && len <= int(Capacity) ? len : 0;
    }
    bool Open(FILE* f) {
        uint8_t h[10];
        if (fread(h, 1, 10, f) != 10)
            return false;
        if (memcmp(h, "ID3", 3))
            return fseek(f, 0, SEEK_SET) == 0;
        if (h[3] < 2 || h[3] > 4)
            return false;
        uint32_t bytes = 0;
        for (int i = 6; i < 10; ++i) {
            if (h[i] & 0x80)
                return false;
            bytes = (bytes << 7) | h[i];
        }
        if (h[3] == 4 && (h[5] & 0x10))
            bytes += 10;
        return fseek(f, bytes, SEEK_CUR) == 0;
    }
    // >0 for a frame, zero for end of file, -1 for malformed audio.
    int Next(FILE* f, uint8_t* dst) {
        size_t n = fread(dst, 1, 4, f);
        if (n == 0 && feof(f))
            return 0;
        if (n != 4)
            return -1;
        if (rate && (!memcmp(dst, "TAG", 3) || !memcmp(dst, "APET", 4)))
            return 0;
        int hz = 0, len = Size(dst, hz);
        if (!len || (rate && rate != hz))
            return -1;
        rate = hz;
        return fread(dst + 4, 1, len - 4, f) == size_t(len - 4) ? len : -1;
    }
};
}  // namespace pip
