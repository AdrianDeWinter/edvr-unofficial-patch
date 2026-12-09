#pragma once

#include "../../src/d3d11/ui_layer_idle.h"

namespace ui_layer_idle_test {

template <class Check>
void run(Check check) {
    edvr::UiLayerIdle layer;
    layer.touch(0);
    check(!layer.expired(0), "idle layer: a draw in frame zero keeps its target");
    check(!layer.expired(300), "idle layer: retain at the 300-frame boundary");
    check(layer.expired(301), "idle layer: release at the 301-frame boundary");

    layer.touch(301);
    check(!layer.expired(601) && layer.expired(602),
          "idle layer: reuse starts a full new retention interval");
    check(!layer.expired(300), "idle layer: an earlier clock value cannot expire a target");
    check(layer.expired(~uint64_t{0}), "idle layer: long inactivity cannot overflow the deadline");
    layer.touch(~uint64_t{0} - 100);
    check(!layer.expired(~uint64_t{0}), "idle layer: a late last-use frame cannot wrap the deadline");

    edvr::UiLayerIdle left, right, multiply, glass;
    left.touch(10);
    right.touch(20);
    multiply.touch(30);
    glass.touch(40);
    check(left.expired(311) && !right.expired(311) && !multiply.expired(311) && !glass.expired(311),
          "idle layer: eyes and layer kinds expire independently");

    edvr::UiLayerIdle hdrDepth;
    hdrDepth.touch(100);  // HUD depth use.
    hdrDepth.touch(390);  // Weapons depth use after the HUD stopped.
    check(!hdrDepth.expired(401), "idle layer: weapons keep the shared HDR depth alive after the HUD stops");
    hdrDepth.touch(680);  // Shield-ripple depth use after the weapons stopped.
    check(!hdrDepth.expired(691) && !hdrDepth.expired(980) && hdrDepth.expired(981),
          "idle layer: ripple keeps shared HDR depth alive until all producers stop");
}

}  // namespace ui_layer_idle_test

#ifdef EDUP_UI_LAYER_IDLE_TEST_MAIN
#include <cstdio>

int main() {
    unsigned checks = 0, failures = 0;
    ui_layer_idle_test::run([&](bool ok, const char* what) {
        ++checks;
        if (!ok) {
            ++failures;
            std::printf("FAIL: %s\n", what);
        }
    });
    std::printf("ui_layer_idle_test: %u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
#endif
