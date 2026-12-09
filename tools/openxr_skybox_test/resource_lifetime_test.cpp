#include <cstdio>
#include <cstring>
#include "resource_lifetime_cases.h"

struct Checks {
  unsigned total = 0, failed = 0;
  void expect(bool condition, const char* message) {
    ++total;
    if (!condition) { ++failed; std::printf("FAIL: %s\n", message); }
  }
};

int main(int argc, char** argv) {
  if (argc != 2 || (std::strcmp(argv[1], "--self-test") != 0 &&
                    std::strcmp(argv[1], "--dry-run") != 0)) {
    std::puts("usage: --self-test | --dry-run");
    return 2;
  }
  if (std::strcmp(argv[1], "--dry-run") == 0) {
    std::puts("Would test skybox and notice resource lifetimes.");
    return 0;
  }
  Checks checks;
  skybox_lifetime_test::run(checks);
  std::printf("skybox resource lifetimes: %u checks, %u failures\n", checks.total, checks.failed);
  return checks.failed ? 1 : 0;
}
