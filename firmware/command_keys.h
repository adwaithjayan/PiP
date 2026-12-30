#pragma once
#include "signature.h"

namespace pip {
// Speaker-dependent matching. Each command needs two agreeing examples,
// a distance below the rejection threshold and a lead over any runner-up.
struct CommandKeys {
    static constexpr int Count = 4;
    VoiceKey keys[Count]{};
    static int Score(const VoiceKey& key, const Signature& sample) {
        int scores[3]{};
        for (int i = 0; i < 3; ++i) scores[i] = VoiceKey::Distance(key.examples[i], sample);
        std::sort(scores, scores + 3);
        return scores[1];
    }
    int Identify(const Signature& sample) const {
        if (sample.frames < 32 || sample.frames > 175) return -1;
        int best = 10000, runner = 10000, id = -1;
        for (int i = 0; i < Count; ++i) {
            if (!keys[i].Valid()) continue;
            int score = Score(keys[i], sample);
            if (score < best) {
                runner = best;
                best = score;
                id = i;
            } else
                runner = std::min(runner, score);
        }
        return best < 65 && runner >= best + 15 ? id : -1;
    }
    bool Consistent(int slot, const VoiceKey& draft, int taken, const Signature& sample) const {
        if (slot < 0 || slot >= Count || taken < 0 || taken > 2 || sample.frames < 32 ||
            sample.frames > 175)
            return false;
        for (int i = 0; i < taken; ++i)
            if (VoiceKey::Distance(draft.examples[i], sample) >= 80) return false;
        for (int i = 0; i < Count; ++i)
            if (i != slot && keys[i].Valid() && Score(keys[i], sample) < 80) return false;
        return true;
    }
};
}  // namespace pip
