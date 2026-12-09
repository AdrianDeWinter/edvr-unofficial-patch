#pragma once

#include <memory>
#include "../../src/openxr/stereo_resource_lifetime.h"

namespace skybox_lifetime_test {

struct Texture { int pixel = 0; };
struct View { std::shared_ptr<Texture> texture; int color = 0; };
struct Transfer {
  std::shared_ptr<Texture> shared = std::make_shared<Texture>();
  std::shared_ptr<Texture> copy = std::make_shared<Texture>();
  int shutdownResult = 0;

  int shutdown() {
    if (shutdownResult != 0) return shutdownResult;
    shared.reset();
    copy.reset();
    return 0;
  }
};
using Resources = edvr::openxr::SkyboxResources<
    std::shared_ptr<Texture>, std::shared_ptr<View>, Transfer, int>;

inline Resources::Snapshot fillBank(Resources& resources, unsigned bank, int pixel) {
  Resources::Snapshot next{};
  for (unsigned face = 0; face < 6; ++face) {
    auto transfer = std::make_unique<Transfer>();
    transfer->copy->pixel = pixel;
    next[face].copy = transfer->copy;
    resources.bank(bank)[face] = std::move(transfer);
  }
  return next;
}

template<class Checks>
void run(Checks& checks) {
  Resources resources;
  resources.commit(fillBank(resources, 0, 17), 0);
  std::weak_ptr<Texture> retiredShared[6], retiredCopy[6];
  for (unsigned face = 0; face < 6; ++face) {
    retiredShared[face] = resources.bank(0)[face]->shared;
    retiredCopy[face] = resources.face(face).copy;
  }
  resources.commit(fillBank(resources, 1, 29), 1);
  for (unsigned face = 0; face < 6; ++face) {
    checks.expect(retiredShared[face].expired() && retiredCopy[face].expired(),
                  "commit releases each retired shared and private surface");
    // Drop the active transfer's reference too: publication must own its copy.
    resources.bank(1)[face]->shutdown();
    resources.bank(1)[face].reset();
    checks.expect(resources.face(face).copy && resources.face(face).copy->pixel == 29,
                  "published face survives transfer shutdown and destruction");
  }

  Resources retained;
  retained.commit(fillBank(retained, 0, 41), 0);
  auto* undrained = retained.bank(0)[4].get();
  undrained->shutdownResult = 258;  // A positive wait status is not success.
  retained.commit(fillBank(retained, 1, 53), 1);
  checks.expect(retained.bank(0)[4].get() == undrained && undrained->copy &&
                    retained.face(4).copy->pixel == 53,
                "failed retirement keeps the transfer and the replacement snapshot alive");
  undrained->shutdownResult = 0;
  retained.commit(fillBank(retained, 1, 67), 1);
  checks.expect(!retained.bank(0)[4], "later retirement retries a previously undrained transfer");

  Resources cached;
  auto snapshot = fillBank(cached, 0, 71);
  for (auto& face : snapshot) face.color = 2;
  cached.commit(std::move(snapshot), 0);
  unsigned creations = 0;
  const auto create = [&](const auto& texture, int color) {
    ++creations;
    return std::make_shared<View>(View{texture, color});
  };
  std::shared_ptr<View> originalViews[6];
  for (unsigned face = 0; face < 6; ++face) {
    originalViews[face] = cached.shaderView(face, create);
    checks.expect(cached.shaderView(face, create) == originalViews[face],
                  "repeated skybox sampling reuses each face view");
  }
  checks.expect(creations == 6, "six faces create exactly six views across repeated sampling");
  cached.commit(fillBank(cached, 1, 83), 1);
  for (unsigned face = 0; face < 6; ++face) {
    auto replacement = cached.shaderView(face, create);
    checks.expect(replacement != originalViews[face] && replacement->texture->pixel == 83 &&
                      replacement->color == 0 && originalViews[face]->texture->pixel == 71,
                  "new commit replaces views and color metadata while outstanding views stay valid");
  }
  checks.expect(creations == 12, "replacement creates exactly one new view per face");
  std::weak_ptr<View> clearedView = cached.shaderView(0, create);
  std::weak_ptr<Texture> clearedCopy = cached.face(0).copy;
  cached.clear();
  checks.expect(!cached.ready() && !cached.shaderView(0, create) &&
                    !cached.shaderView(6, create) && creations == 12 && clearedView.expired(),
                "clear discards publication and cached views without invoking creation");
  // Clear leaves transfers available for pending handoffs; their references
  // are retired separately from publication, just as shared shutdown does.
  for (auto& transfer : cached.bank(1)) {
    if (transfer) transfer->shutdown();
    transfer.reset();
  }
  checks.expect(clearedCopy.expired(), "cleared cache holds no hidden private texture reference");
  cached.commit(fillBank(cached, 0, 97), 0);
  unsigned attempts = 0;
  const auto retry = [&](const auto& texture, int color) -> std::shared_ptr<View> {
    if (++attempts == 1) return {};
    return std::make_shared<View>(View{texture, color});
  };
  checks.expect(!cached.shaderView(0, retry), "view creation failure returns no view");
  const auto recovered = cached.shaderView(0, retry);
  checks.expect(recovered && recovered->texture->pixel == 97 && attempts == 2 &&
                    cached.shaderView(0, retry) == recovered && attempts == 2,
                "failed view creation retries and then caches the successful view");

  edvr::openxr::NoticeIdlePolicy idle;
  bool expired = false;
  for (unsigned frame = 0; frame < 240; ++frame) expired |= idle.frame(false);
  checks.expect(!expired, "unused notices never request retirement");
  checks.expect(!idle.frame(true), "notice use starts its idle interval");
  for (unsigned frame = 0; frame < 119; ++frame) expired |= idle.frame(false);
  checks.expect(!expired, "notice survives the first 119 idle frames");
  checks.expect(idle.frame(false), "notice retires on the 120th idle frame");
  expired = false;
  for (unsigned frame = 0; frame < 240; ++frame) expired |= idle.frame(false);
  checks.expect(!expired, "an expired notice is not repeatedly retired");
  idle.frame(true);
  for (unsigned frame = 0; frame < 119; ++frame) idle.frame(false);
  idle.frame(true);
  for (unsigned frame = 0; frame < 119; ++frame) expired |= idle.frame(false);
  checks.expect(!expired && idle.frame(false), "notice use restarts the full idle interval");
  idle.frame(true);
  idle.reset();
  expired = false;
  for (unsigned frame = 0; frame < 240; ++frame) expired |= idle.frame(false);
  checks.expect(!expired, "shutdown resets the notice idle interval");
}

}  // namespace skybox_lifetime_test
