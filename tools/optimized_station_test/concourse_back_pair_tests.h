#pragma once

#include "../../src/d3d11/concourse_cull_core.h"

template <class Check>
void concourseBackPairTests(Check check) {
    namespace cc = edvr::concourse;
    check(!cc::backdropBackPairMayRelease(false, false, false, false, false), "backdrop back pair: kept before publication even with no writer");
    check(!cc::backdropBackPairMayRelease(true, true, false, false, false), "backdrop back pair: kept while the flat bake is armed");
    check(!cc::backdropBackPairMayRelease(true, false, true, false, false), "backdrop back pair: kept while the bake is watched");
    check(!cc::backdropBackPairMayRelease(true, false, false, true, false), "backdrop back pair: kept while the VR bake holds the cube");
    check(!cc::backdropBackPairMayRelease(true, false, false, false, true), "backdrop back pair: kept while a pane capture is armed");
    check(cc::backdropBackPairMayRelease(true, false, false, false, false), "backdrop back pair: released after publication when every writer is idle");
}
