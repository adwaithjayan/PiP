#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "frames.h"

namespace pip {
struct Wave {
    int channels = 0, rate = 0;
    uint32_t remaining = 0;
    static uint32_t U32(const unsigned char* p) {
        return p[0] | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
    }
    // Require standard PCM, skip metadata chunks and never trust declared lengths.
    bool Open(FILE* f) {
        unsigned char b[16];
        channels = 0;
        if (fseek(f, 0, SEEK_END))
            return false;
        long total = ftell(f);
        rewind(f);
        if (total < 44 || fread(b, 1, 12, f) != 12 || memcmp(b, "RIFF", 4) ||
            memcmp(b + 8, "WAVE", 4))
            return false;
        for (int i = 0; i < 64 && fread(b, 1, 8, f) == 8; i++) {
            uint32_t n = U32(b + 4);
            long pos = ftell(f);
            if (pos < 0 || pos > total || n > uint32_t(total - pos))
                return false;
            if (!memcmp(b, "fmt ", 4)) {
                if (n < 16 || fread(b, 1, 16, f) != 16 || b[0] != 1 || b[1] || b[3] || b[2] < 1 ||
                    b[2] > 2 || !AudioRate(U32(b + 4)) || b[14] != 16 || b[15] ||
                    b[12] != 2 * b[2] || b[13])
                    return false;
                channels = b[2];
                rate = U32(b + 4);
                if (U32(b + 8) != uint32_t(rate * channels * 2))
                    return false;
            } else if (!memcmp(b, "data", 4) && channels) {
                remaining = n;
                return n && n % (2 * channels) == 0;
            }
            if ((n & 1) && n == uint32_t(total - pos))
                return false;
            if (fseek(f, pos + long(n) + (n & 1), SEEK_SET))
                return false;
        }
        return false;
    }
};
}  // namespace pip
