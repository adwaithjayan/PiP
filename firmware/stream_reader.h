#pragma once
#include <atomic>
#include <memory>
#include "wave.h"

namespace pip {
// The network driver queues incoming chunks while the decoder feeds the speaker.
// This window covers startup jitter and never grows with the track length.
template <class Connection>
class StreamWindow {
    Connection& http_;
    std::atomic<int>& jump_;
    static constexpr size_t Size = 16384;
    std::unique_ptr<uint8_t[]> data_{new (std::nothrow) uint8_t[Size]};
    size_t pos_ = 0, used_ = 0, total_ = 0, expected_ = 0;

public:
    bool failed = false;
    StreamWindow(Connection& http, std::atomic<int>& jump)
        : http_(http), jump_(jump), expected_(http.GetBodyLength()) {}
    bool Allocated() const { return bool(data_); }
    int Read(uint8_t* out, size_t n) {
        if (jump_ || !data_)
            return -1;
        if (pos_ == used_) {
            // Prebuffer once. Subsequent refills consume the first available chunk.
            pos_ = used_ = 0;
            bool first = total_ == 0;
            do {
                if (jump_)
                    return -1;
                if (expected_ && total_ >= expected_)
                    break;
                auto r = http_.Read(reinterpret_cast<char*>(data_.get() + used_), Size - used_);
                if (!r || *r < 0 || size_t(*r) > Size - used_) {
                    failed = true;
                    return -1;
                }
                if (!*r) {
                    if (expected_ && total_ < expected_)
                        failed = true;
                    if (failed)
                        return -1;
                    break;
                }
                used_ += *r;
                total_ += *r;
            } while (first && used_ < Size);
        }
        auto take = std::min(n, used_ - pos_);
        memcpy(out, data_.get() + pos_, take);
        pos_ += take;
        return int(take);
    }
};

// A forward-only reader for streams with short or chunked network reads.
// Read returns positive bytes, zero at EOF and -1 on interruption or error.
template <class Source>
class StreamReader {
    Source& source_;
    uint8_t header_[10]{};
    size_t held_ = 0;
    uint32_t remaining_ = 0;
    int Read(uint8_t* dst, size_t n) {
        size_t used = 0;
        while (used < n) {
            int r = source_.Read(dst + used, n - used);
            if (r <= 0 || size_t(r) > n - used)
                return !r && !used ? 0 : -1;
            used += r;
        }
        return 1;
    }
    bool Skip(uint32_t bytes) {
        uint8_t buf[256];
        while (bytes) {
            uint32_t part = std::min<uint32_t>(bytes, sizeof(buf));
            if (Read(buf, part) != 1)
                return false;
            bytes -= part;
        }
        return true;
    }
    bool OpenWave() {
        uint8_t h[16];
        if (Read(h, 2) != 1 || memcmp(h, "VE", 2))
            return false;
        uint32_t budget = 1024 * 1024;
        for (int i = 0; i < 64; ++i) {
            if (Read(h, 8) != 1)
                return false;
            uint32_t bytes = Wave::U32(h + 4);
            if (!memcmp(h, "data", 4)) {
                remaining_ = bytes;
                return rate && bytes && bytes % (2 * channels) == 0;
            }
            if (bytes > budget)
                return false;
            budget -= bytes;
            if (!memcmp(h, "fmt ", 4)) {
                if (bytes < 16 || Read(h, 16) != 1 || h[0] != 1 || h[1] || h[3] || h[2] < 1 ||
                    h[2] > 2 || !AudioRate(Wave::U32(h + 4)) || h[12] != 2 * h[2] || h[13] ||
                    h[14] != 16 || h[15])
                    return false;
                channels = h[2];
                rate = Wave::U32(h + 4);
                if (Wave::U32(h + 8) != uint32_t(rate * channels * 2))
                    return false;
                bytes -= 16;
            }
            if (!Skip(bytes + (bytes & 1)))
                return false;
        }
        return false;
    }

public:
    static constexpr size_t Capacity = 1920;
    int rate = 0, channels = 0;
    explicit StreamReader(Source& source) : source_(source) {}
    bool Open() {
        if (Read(header_, sizeof(header_)) != 1)
            return false;
        if (!memcmp(header_, "RIFF", 4) && !memcmp(header_ + 8, "WA", 2))
            return OpenWave();
        if (!memcmp(header_, "ID3", 3)) {
            if (header_[3] < 2 || header_[3] > 4)
                return false;
            uint32_t skip = 0;
            for (int i = 6; i < 10; i++) {
                if (header_[i] & 0x80)
                    return false;
                skip = (skip << 7) | header_[i];
            }
            if (header_[3] == 4 && (header_[5] & 0x10))
                skip += 10;
            return skip <= 4 * 1024 * 1024 && Skip(skip);
        }
        held_ = sizeof(header_);
        return true;
    }
    // Pass a buffer of at least Capacity bytes. WAV chunks end on a sample boundary.
    int Next(uint8_t* dst) {
        if (channels) {
            if (!remaining_)
                return 0;
            uint32_t n = std::min<uint32_t>(remaining_, 960 * channels);
            if (Read(dst, n) != 1)
                return -1;
            remaining_ -= n;
            return int(n);
        }
        size_t got = held_;
        if (got) {
            memcpy(dst, header_, got);
            held_ = 0;
        } else {
            int r = Read(dst, 4);
            if (r != 1)
                return r;
            if (rate && (!memcmp(dst, "TAG", 3) || !memcmp(dst, "APET", 4)))
                return 0;
            got = 4;
        }
        int hz = 0, len = Mp3Frames::Size(dst, hz);
        if (!len || len < int(got) || (rate && rate != hz))
            return -1;
        rate = hz;
        return Read(dst + got, len - got) == 1 ? len : -1;
    }
};
}  // namespace pip
