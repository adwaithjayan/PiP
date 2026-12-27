#pragma once
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace pip {
struct Library {
    static constexpr int Limit = 96, MaxName = 112, Page = 4;
    using Name = std::array<char, MaxName + 1>;
    Name tracks[Limit]{};
    int count = 0;
    bool truncated = false;
    static bool Mp3(const char* name) {
        const char* ext = std::strrchr(name, '.');
        return ext && !strcasecmp(ext, ".mp3");
    }
    static bool Audio(const char* name) {
        const char* ext = std::strrchr(name, '.');
        return ext && ext != name && (Mp3(name) || !strcasecmp(ext, ".wav"));
    }
    static bool Component(const char* part) {
        if (!part || !*part || *part == '.')
            return false;
        for (auto p = part; *p; ++p)
            if (static_cast<unsigned char>(*p) < 32 || std::strchr("/\\:\"", *p))
                return false;
        return true;
    }
    static void Printable(const char* src, char* out, size_t size) {
        if (!size)
            return;
        size_t i = 0;
        for (; src[i] && i + 1 < size; ++i) {
            unsigned char c = src[i];
            out[i] = c >= 32 && c < 127 ? c : '?';
        }
        out[i] = 0;
    }
    bool Path(int index, char* out, int size, const char* root = "/music") const {
        if (index < 0 || index >= count || size <= 0)
            return false;
        const char* name = tracks[index].data();
        int len = std::snprintf(out, size, *name == '/' ? "%s%s" : "%s/PIP/MUSIC/%s", root, name);
        return len > 0 && len < size;
    }
    // Only firmware-discovered names can enter the index. USB commands use numeric indices.
    void Scan(const char* root = "/music") {
        count = 0;
        truncated = false;
        int budget = 2048;
        Walk(root, "", budget);
        if (!budget)
            truncated = true;
        auto first = tracks, last = tracks + count;
        auto rank = [](const Name& item) { return !strcasecmp(item.data(), "START.WAV") ? 0 : 1; };
        std::sort(first, last, [&](const Name& a, const Name& b) {
            if (rank(a) != rank(b))
                return rank(a) < rank(b);
            return strcasecmp(a.data(), b.data()) < 0;
        });
        char legacy[192];
        std::snprintf(legacy, sizeof(legacy), "%s/LUMI.WAV", root);
        struct stat st{};
        if (stat(legacy, &st) == 0 && S_ISREG(st.st_mode)) {
            if (count < Limit)
                std::strcpy(tracks[count++].data(), "/LUMI.WAV");
            else
                truncated = true;
        }
    }

private:
    void Walk(const char* root, const char* folder, int& budget) {
        char dir[192];
        if (std::snprintf(dir, sizeof(dir), "%s/PIP/MUSIC/%s", root, folder) >= int(sizeof(dir)))
            return;
        // ESP-IDF accepts both /MUSIC and /MUSIC/ on most versions. Use the same spelling
        // everywhere.
        if (!*folder)
            dir[std::strlen(dir) - 1] = 0;
        DIR* d = opendir(dir);
        if (!d)
            return;
        while (budget > 0) {
            auto entry = readdir(d);
            if (!entry)
                break;
            --budget;
            const char* name = entry->d_name;
            if (!Component(name))
                continue;
            if (entry->d_type == DT_DIR) {
                if (!*folder && std::strlen(name) < MaxName)
                    Walk(root, name, budget);
                continue;
            }
            if ((entry->d_type != DT_REG && entry->d_type != DT_UNKNOWN) || !Audio(name))
                continue;
            if (count == Limit) {
                truncated = true;
                break;
            }
            auto& dst = tracks[count];
            int len =
                std::snprintf(dst.data(), dst.size(), "%s%s%s", folder, *folder ? "/" : "", name);
            if (len < 1 || len > MaxName) {
                truncated = true;
                continue;
            }
            ++count;
        }
        closedir(d);
    }
};
enum class Order { All, RepeatAll, RepeatOne, Shuffle };
inline int Advance(int current, int count, Order mode, int manual, uint32_t random) {
    if (count < 1 || current < 0 || current >= count)
        return -1;
    if (manual < 0)
        return (current + count - 1) % count;
    if (mode == Order::Shuffle && count > 1)
        return (current + 1 + int(random % uint32_t(count - 1))) % count;
    if (!manual && mode == Order::RepeatOne)
        return current;
    if (!manual && mode == Order::All && current + 1 == count)
        return -1;
    return (current + 1) % count;
}
}  // namespace pip
