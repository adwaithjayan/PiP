#pragma once
#include "config.h"
#include "settings.h"
#include "voice.h"
#include <atomic>
#include <cJSON.h>
#include <cmath>
#include <driver/usb_serial_jtag.h>
#include <driver/usb_serial_jtag_vfs.h>
#include <sys/time.h>

namespace pip {
enum Control : unsigned {
  CyclePage = 1 << 12,
  Home = 1 << 13,
  ClockPage = 1 << 14,
  WeatherPage = 1 << 15,
  Offline = 1 << 16,
  Train = 1 << 17,
  Forget = 1 << 18,
  Music = 1 << 19,
  PadTalk = 1 << 20
};
class Usb {
public:
  std::atomic<unsigned> actions{0};
  std::atomic<bool> local{false}, ready{false};
  void Start(bool offline) {
    local = offline;
    if (!usb_serial_jtag_is_driver_installed()) {
      usb_serial_jtag_driver_config_t cfg =
          USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
      cfg.rx_buffer_size = 1024;
      cfg.tx_buffer_size = 1024;
      if (usb_serial_jtag_driver_install(&cfg) != ESP_OK)
        return;
    }
    usb_serial_jtag_vfs_use_driver();
    xTaskCreate([](void *p) { static_cast<Usb *>(p)->Loop(); }, "lumi-usb",
                6144, this, 2, nullptr);
  }

private:
  bool changed_ = false;
  Options saved_{};
  void Reply(const char *result) {
    cJSON *root = cJSON_CreateObject();
    if (!root)
      return;
    cJSON_AddStringToObject(root, "result", result);
    cJSON_AddStringToObject(root, "device", "lumi-s3-zero");
    cJSON_AddStringToObject(root, "version", "1.2.0-beta.1");
    cJSON_AddBoolToObject(root, "local", local.load());
    cJSON_AddBoolToObject(root, "ready", ready.load());
    cJSON_AddBoolToObject(root, "pending", changed_);
    cJSON_AddBoolToObject(root, "trained", PersonalVoice().Ready());
    cJSON_AddNumberToObject(root, "step", PersonalVoice().Step());
    auto pins = cJSON_AddArrayToObject(root, "config");
    Options cfg = changed_ ? saved_ : Config();
    cfg.values[Options::Extra] =
        Settings("pip").GetBool("case_led", cfg[Options::Extra]);
    for (auto v : cfg.values)
      cJSON_AddItemToArray(pins, cJSON_CreateNumber(v));
    char *str = cJSON_PrintUnformatted(root);
    if (str) {
      char line[512];
      int n = snprintf(line, sizeof(line), "\n@LUMI %s\n", str);
      if (n > 0 && n < int(sizeof(line)))
        usb_serial_jtag_write_bytes(line, n, pdMS_TO_TICKS(300));
      cJSON_free(str);
    }
    cJSON_Delete(root);
  }
  const char *Handle(cJSON *root) {
    auto field = cJSON_GetObjectItemCaseSensitive(root, "cmd");
    if (!cJSON_IsString(field))
      return "bad request";
    std::string_view cmd = field->valuestring;
    if (cmd == "read")
      return "ok";
    if (cmd == "save") {
      auto values = cJSON_GetObjectItemCaseSensitive(root, "config");
      if (!cJSON_IsArray(values) ||
          cJSON_GetArraySize(values) != Options::Count)
        return "layout size";
      Options c;
      for (int i = 0; i < Options::Count; i++) {
        auto v = cJSON_GetArrayItem(values, i);
        if (!cJSON_IsNumber(v) || double(v->valueint) != v->valuedouble)
          return "integer required";
        c.values[i] = v->valueint;
      }
      if (!c.Valid())
        return "unsafe pin map or value";
      if (!SaveRecord("layout1", c))
        return "storage error";
      Settings("pip", true).SetBool("case_led", c[Options::Extra]);
      saved_ = c;
      changed_ = true;
      return "saved";
    }
    if (cmd == "sync") {
      auto value = cJSON_GetObjectItemCaseSensitive(root, "utc");
      if (!cJSON_IsNumber(value) || value->valuedouble < 1700000000 ||
          value->valuedouble > 4102444800.)
        return "bad time";
      timeval tv{static_cast<time_t>(value->valuedouble), 0};
      return settimeofday(&tv, nullptr) == 0 ? "ok" : "clock error";
    }
    if (cmd == "clock")
      actions.fetch_or(ClockPage);
    else if (cmd == "weather")
      actions.fetch_or(WeatherPage);
    else if (cmd == "face")
      actions.fetch_or(Home);
    else if (cmd == "pet")
      actions.fetch_or(Offline);
    else if (cmd == "train") {
      if (!ready || local)
        return "pair and wait for idle";
      actions.fetch_or(Train);
    } else if (cmd == "forget")
      actions.fetch_or(Forget);
    else if (cmd == "music") {
      if (!local || !Config()[Options::Sd])
        return "enable SD and use pet-only mode";
      actions.fetch_or(Music);
    } else
      return "unknown action";
    return "ok";
  }
  void Loop() {
    char line[512];
    size_t used = 0;
    bool overflow = false;
    for (;;) {
      char bytes[64];
      int n =
          usb_serial_jtag_read_bytes(bytes, sizeof(bytes), pdMS_TO_TICKS(200));
      for (int i = 0; i < n; i++) {
        char c = bytes[i];
        if (c == '\r')
          continue;
        if (c != '\n') {
          if (used < sizeof(line) - 1)
            line[used++] = c;
          else
            overflow = true;
          continue;
        }
        line[used] = 0;
        if (!overflow && used > 6 && !memcmp(line, "@LUMI ", 6)) {
          auto json = cJSON_ParseWithOpts(line + 6, nullptr, true);
          if (json)
            Reply(Handle(json));
          cJSON_Delete(json);
        }
        used = 0;
        overflow = false;
      }
    }
  }
};
} // namespace pip
