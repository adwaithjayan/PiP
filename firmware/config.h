#pragma once
#include <driver/gpio.h>
#include <nvs.h>
#include "preferences.h"
#include "profile.h"

namespace pip {
template <class T>
inline bool LoadRecord(const char* key, T& record) {
    nvs_handle_t h;
    if (nvs_open("pip", NVS_READONLY, &h) != ESP_OK)
        return false;
    size_t len = sizeof(T);
    bool ok = nvs_get_blob(h, key, &record, &len) == ESP_OK && len == sizeof(T);
    nvs_close(h);
    return ok;
}
template <class T>
inline bool SaveRecord(const char* key, const T& record) {
    nvs_handle_t h;
    if (nvs_open("pip", NVS_READWRITE, &h) != ESP_OK)
        return false;
    bool ok = nvs_set_blob(h, key, &record, sizeof(T)) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}
inline int GetSetting(const char* key, int fallback) {
    nvs_handle_t h;
    if (nvs_open("pip", NVS_READONLY, &h) != ESP_OK)
        return fallback;
    int32_t v;
    uint8_t b;
    if (nvs_get_i32(h, key, &v) == ESP_OK)
        fallback = v;
    else if (nvs_get_u8(h, key, &b) == ESP_OK)
        fallback = b;
    nvs_close(h);
    return fallback;
}
inline bool SetSetting(const char* key, int value, bool flag = false) {
    nvs_handle_t h;
    if (nvs_open("pip", NVS_READWRITE, &h) != ESP_OK)
        return false;
    auto rc = flag ? nvs_set_u8(h, key, value) : nvs_set_i32(h, key, value);
    bool ok = rc == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}
inline bool HasNetwork(NetworkChoice* out = nullptr) {
    NetworkChoice wifi{};
    if (!LoadRecord("wifi2", wifi) || !wifi.name[0] || wifi.name[32] || wifi.key[63])
        return false;
    if (out)
        *out = wifi;
    return true;
}
inline const Profile& Active() {
    static const Profile active = [] {
        Profile p;
        if (LoadRecord("profile2", p) && p.Valid())
            return p;
        Options first;
        if (LoadRecord("layout1", first))
            return Profile::Upgrade(first);
        return Profile{};
    }();
    return active;
}
inline const Options& Config() { return Active().pins; }
inline gpio_num_t Pin(int label) { return static_cast<gpio_num_t>(Config()[label - 1]); }
constexpr gpio_num_t STATUS_RGB = GPIO_NUM_21;
}  // namespace pip
