#pragma once
#include <driver/gpio.h>
#include <nvs.h>
#include "profile.h"
#include "mic_filter.h"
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
inline const Listening& MicMode(){
    static const Listening active=[](){
        Listening p{};
        return LoadRecord("micMode",p)&&p.Valid()?p:Listening{};
    }();
    return active;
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
