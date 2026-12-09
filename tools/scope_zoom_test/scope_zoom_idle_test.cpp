// Standalone runner for the same pure cases included by scope_zoom_test.
#include <cstdio>
#include <stdexcept>

#include "idle_cases.h"

int main() {
    unsigned checks = 0;
    try {
        scopeidlecases::run([&](bool ok, const char* why) {
            ++checks;
            if (!ok) throw std::runtime_error(why);
        });
    } catch (const std::exception& e) {
        std::fprintf(stderr, "scope_zoom_idle_test: FAIL: %s (after %u checks)\n", e.what(), checks);
        return 1;
    }
    std::printf("scope_zoom_idle_test: %u checks passed.\n", checks);
    return 0;
}
