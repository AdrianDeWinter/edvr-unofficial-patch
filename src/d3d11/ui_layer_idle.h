#pragma once

#include <cstdint>

namespace edvr {

// Present advances the clock after the frame's draws, as for the shield ripple.
// Keep a target through 300 boundaries after its last use; release at the next.
constexpr uint32_t kUiLayerIdleFrames = 300;

struct UiLayerIdle {
    uint64_t lastFrame = 0;

    void touch(uint64_t frame) { lastFrame = frame; }
    bool expired(uint64_t frame) const {
        return frame >= lastFrame && frame - lastFrame > kUiLayerIdleFrames;
    }
};

}  // namespace edvr
