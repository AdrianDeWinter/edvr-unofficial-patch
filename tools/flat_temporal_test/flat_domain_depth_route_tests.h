#pragma once
#include "../../src/d3d11/flat_domain_depth_route.h"
#include <cstdio>

inline int flatDomainDepthRouteTests() {
    using namespace edvr;
    int failures=0;
    auto check=[&](bool pass,const char* message){if(!pass){std::printf("FAIL: flat depth route %s\n",message);++failures;}};
    FlatDomainDepthRoute<4> route;
    int unrelated=0,scene=0,another=0,fourth=0,overflow=0;
    route.noteUnknownMutation(50914);
    check(route.unknownMutation(50914) && route.count(50914)==0,
          "unknown mutation before any candidate is retained for H refusal");
    check(!route.unknownMutation(50915),"unknown mutation cannot bleed into another frame");
    FlatDomainDepthRoute<2> unknownBefore;
    unknownBefore.noteUnknownMutation(50915);unknownBefore.observe(&scene,50915);
    check(unknownBefore.selected(&scene,50915)>=0 && unknownBefore.unknownMutation(50915),
          "later scene selection still sees the pre-candidate unknown mutation");
    const auto first=route.observe(&unrelated,50915);
    check(first.slot>=0 && first.created,"q1 native-sized pass is retained provisionally");
    const auto actual=route.observe(&scene,50915);
    check(actual.slot>=0 && actual.slot!=first.slot && route.selected(&scene,50915)==actual.slot,
          "later scene DSV selects its own slot without inheriting first pass");
    const char* failuresBySlot[4]{};
    failuresBySlot[first.slot]="foreground-original-camera-unavailable";
    check(!failuresBySlot[route.selected(&scene,50915)],
          "unrelated q1 camera failure cannot poison selected H");
    failuresBySlot[actual.slot]="foreground-original-shader-unavailable";
    check(failuresBySlot[route.selected(&scene,50915)]==failuresBySlot[actual.slot],
          "unknown writer on selected scene remains a refusal");
    check(route.count(50915)==2 && route.selected(&unrelated,50916)<0,
          "H selection requires an observation in its own frame");
    route.observe(&another,50915);route.observe(&fourth,50915);
    route.pin(&scene);
    check(route.observe(&overflow,50915).slot<0 && route.overflowed(50915) &&
          route.selected(&overflow,50915)<0,"bounded overflow cannot fabricate a selected candidate");
    route.beginFrame(50916);
    const auto kept=route.observe(&scene,50916);
    check(kept.slot==actual.slot && !kept.created && !route.overflowed(50916),
          "consecutive selected DSV retains its history slot");
    const auto recycled=route.observe(&overflow,50916);
    check(recycled.slot>=0 && recycled.created && recycled.slot!=kept.slot,
          "an inactive candidate can be recycled without losing selected history");
    FlatDomainDepthRoute<2> pinned;
    pinned.observe(&unrelated,600);const auto oldScene=pinned.observe(&scene,600);
    pinned.pin(&scene);pinned.beginFrame(601);
    pinned.observe(&another,601);
    check(pinned.observe(&scene,601).slot==oldScene.slot,
          "an early unrelated DSV cannot evict the prior selected depth before it appears");

    // Issue #331: shared eviction policy (idle age > 120 frames, or size mismatch against active scene depth).
    check(flatDepthSlotEvictReason(200, 200, 3840, 2160, 2560, 1440) == FlatDepthEvictReason::None,
          "a slot touched in the current frame is never evicted even on size mismatch");
    check(flatDepthSlotEvictReason(220, 100, 2560, 1440, 2560, 1440) == FlatDepthEvictReason::None,
          "a slot at exactly 120 frames idle is retained (matches kSourceIdleFrames)");
    check(flatDepthSlotEvictReason(221, 100, 2560, 1440, 2560, 1440) == FlatDepthEvictReason::Idle,
          "a slot untouched past 120 frames is evicted as idle");
    check(flatDepthSlotEvictReason(101, 100, 3840, 2160, 2560, 1440) == FlatDepthEvictReason::SizeMismatch,
          "an untouched slot from an old supersampling resolution is evicted immediately as size-mismatch");
    check(flatDepthSlotEvictReason(101, 100, 3840, 2160, 0, 0) == FlatDepthEvictReason::None,
          "with no active scene size known, a recent slot is not evicted on size mismatch");

    {
        FlatDomainDepthRoute<4> ss;
        int d15 = 0, d10 = 0, d05 = 0, dNative = 0;
        const auto s15 = ss.observe(&d15, 10, 3840, 2160);
        ss.pin(&d15);
        // Frame 11: supersampling switches from 1.5x (3840x2160) to 1.0x (2560x1440).
        const auto s10 = ss.observe(&d10, 11, 2560, 1440);
        unsigned evicted = 0;
        FlatDepthEvictReason reason = FlatDepthEvictReason::None;
        const void* evictedDepth = nullptr;
        ss.evict(11, 2560, 1440, [&](const FlatDomainDepthRoute<4>::Evicted& ev) {
            ++evicted; reason = ev.reason; evictedDepth = ev.depth;
        });
        check(evicted == 1 && reason == FlatDepthEvictReason::SizeMismatch && evictedDepth == &d15 &&
                  ss.depth(s15.slot) == nullptr && ss.depth(s10.slot) == &d10,
              "SS switch evicts untouched old-resolution slot (even if pinned) and keeps active slot");
        // Frame 12: switch to 0.5x (1280x720) while a native-size (2560x1440) pass also touches dNative in frame 12.
        const auto s05 = ss.observe(&d05, 12, 1280, 720);
        const auto sNat = ss.observe(&dNative, 12, 2560, 1440);
        evicted = 0;
        ss.evict(12, 1280, 720, [&](const FlatDomainDepthRoute<4>::Evicted& ev) {
            ++evicted; evictedDepth = ev.depth;
        });
        check(evicted == 1 && evictedDepth == &d10 && ss.depth(s05.slot) == &d05 && ss.depth(sNat.slot) == &dNative,
              "active-frame native-size depth survives while untouched old SS depth is evicted");
        // Frame 13: dNative is no longer touched; size-mismatch evicts it while d05 stays.
        ss.observe(&d05, 13, 1280, 720);
        evicted = 0;
        ss.evict(13, 1280, 720, [&](const FlatDomainDepthRoute<4>::Evicted& ev) {
            ++evicted; evictedDepth = ev.depth; reason = ev.reason;
        });
        check(evicted == 1 && evictedDepth == &dNative && reason == FlatDepthEvictReason::SizeMismatch &&
                  ss.depth(sNat.slot) == nullptr && ss.depth(s05.slot) == &d05,
              "once native-size depth goes untouched it is evicted on size mismatch");
        // Idle eviction past 120 frames with no active scene (e.g. menu): frame 13 + 120 kept, 13 + 121 evicted.
        ss.pin(&d05);
        evicted = 0;
        ss.evict(133, 0, 0, [&](const FlatDomainDepthRoute<4>::Evicted&) { ++evicted; });
        check(evicted == 0 && ss.depth(s05.slot) == &d05, "pinned slot at 120 idle frames is still retained");
        ss.evict(134, 0, 0, [&](const FlatDomainDepthRoute<4>::Evicted& ev) {
            ++evicted; reason = ev.reason; evictedDepth = ev.depth;
        });
        check(evicted == 1 && reason == FlatDepthEvictReason::Idle && evictedDepth == &d05 && ss.depth(s05.slot) == nullptr,
              "pinned slot past 120 idle frames is evicted as idle");
    }

    if(!failures)std::puts("flat depth route: premature latch, selected unknown writer, cap, history and eviction PASS");
    return failures;
}
