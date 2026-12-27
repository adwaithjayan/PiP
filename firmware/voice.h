#pragma once
#include "config.h"
#include "wake.h"
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
namespace pip {
class Voice {
  VoiceKey key_{}, draft_{};
  Segment input_;
  QueueHandle_t queue_ = nullptr;
  std::atomic<bool> active_{false};
  std::atomic<int> step_{0};
  std::atomic<bool> ready_{false};
  int64_t deadline_ = 0, quiet_ = 0;

public:
  void Init() {
    queue_ = xQueueCreate(16, 160 * sizeof(int16_t));
    ready_ = queue_ && LoadRecord("phrase1", key_) && key_.Valid();
  }
  void Offer(const int16_t *data, size_t count) {
    if (active_.load() && count == 160)
      xQueueSend(queue_, data, 0);
  }
  int Step() const { return step_.load(); }
  bool Ready() const { return ready_.load(); }
  bool Train(int64_t now) {
    if (!queue_)
      return false;
    input_.Reset();
    step_ = 1;
    quiet_ = now + 800;
    deadline_ = now + 45000;
    return true;
  }
  bool Clear() {
    ready_ = false;
    step_ = 0;
    input_.Reset();
    nvs_handle_t h;
    if (nvs_open("pip", NVS_READWRITE, &h) != ESP_OK)
      return false;
    auto result = nvs_erase_key(h, "phrase1");
    bool ok = (result == ESP_OK || result == ESP_ERR_NVS_NOT_FOUND) &&
              nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
  }
  // Invoked by the pet task, never from the audio callback.
  const char *Poll(int64_t now, bool idle, bool &matched) {
    if (!queue_)
      return nullptr;
    if (step_ && (now >= deadline_ || !idle)) {
      step_ = 0;
      return "TRAINING STOPPED";
    }
    bool run = (ready_ || step_) && idle && now >= quiet_;
    if (!run) {
      if (active_.exchange(false)) {
        xQueueReset(queue_);
        input_.Reset();
      }
      return nullptr;
    }
    active_ = true;
    int16_t block[160];
    Signature sig;
    for (int i = 0; i < 12 && xQueueReceive(queue_, block, 0); i++) {
      if (!input_.Feed(block, sig))
        continue;
      int step = step_.load();
      if (step) {
        quiet_ = now + 1000;
        if (step > 1 && VoiceKey::Distance(draft_.examples[0], sig) > 95)
          return "REPEAT MORE CLOSELY";
        draft_.examples[step - 1] = sig;
        if (step < 3) {
          step_ = step + 1;
          return "GOOD - PAUSE";
        }
        step_ = 0;
        if (!SaveRecord("phrase1", draft_))
          return "SAVE FAILED";
        key_ = draft_;
        ready_ = true;
        return "WAKE SAVED";
      }
      if (ready_ && key_.Match(sig, Active().wake)) {
        matched = true;
        quiet_ = now + 2500;
        return "I HEARD YOU";
      }
    }
    return nullptr;
  }
};
inline Voice &PersonalVoice() {
  static Voice detector;
  return detector;
}
} // namespace pip
