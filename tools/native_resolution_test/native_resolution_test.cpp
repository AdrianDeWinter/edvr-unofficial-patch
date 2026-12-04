// The rig for the flat game's native resolution (src\common\native_resolution.h): the decision for each profile and
// awareness, and the mapping of Windows' awareness values. The VR profile must never be changed.
//
//   native_resolution_test.exe --self-test
#include <cstdio>
#include <cstring>

#include "native_resolution.h"

using namespace edvr::nativeres;

namespace {
unsigned g_checks = 0, g_failures = 0;

void check(bool ok, const char* label) {
    ++g_checks;
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", label);
    }
}

void decideCases() {
    const Awareness all[] = {Awareness::Unknown, Awareness::Unaware, Awareness::System, Awareness::PerMonitor};
    for (Awareness a : all) {
        check(decide(false, a) == Action::NotFlat, "not the flat profile: nothing, whatever the awareness");
    }
    check(decide(true, Awareness::System) == Action::AlreadyAware, "flat, system-aware: already aware");
    check(decide(true, Awareness::PerMonitor) == Action::AlreadyAware, "flat, per-monitor: already aware");
    check(decide(true, Awareness::Unaware) == Action::Set, "flat, unaware: set");
    check(decide(true, Awareness::Unknown) == Action::Set, "flat, unknown: set (the setter reports itself)");
}

void mappingCases() {
    check(awarenessFrom(0) == Awareness::Unaware, "0 is unaware");
    check(awarenessFrom(1) == Awareness::System, "1 is system");
    check(awarenessFrom(2) == Awareness::PerMonitor, "2 is per-monitor");
    check(awarenessFrom(-1) == Awareness::Unknown && awarenessFrom(3) == Awareness::Unknown, "-1 and 3 are unknown");
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2 || std::strcmp(argv[1], "--self-test") != 0) {
        std::printf("usage: native_resolution_test.exe --self-test\n");
        return 2;
    }
    decideCases();
    mappingCases();
    std::printf("[native_resolution_test] %u checks, %u failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
