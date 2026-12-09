# M5: perf(openxr): sample the shared eye surface directly in the stereo blit

> **Draft scaffold (code-empty):** This branch starts from `perf/openxr/shared-eye-transport` (M4) and contains only this working plan, with no production code changes. Anyone can pick it up and commit on `perf/openxr/eye-handoff-single-copy`. Remove this file before marking the PR ready for review (`.agents/**` is `export-ignore`).

- **Kind:** share scratch. **Saving:** up to ~117 MB more, and one copy per eye per frame. **Risk:** medium-high.
- **Prerequisites:** M4, plus a written audit.
- **Line numbers** were read at `12695a8f8`. Between that commit and `d6595e1a3`, only the Fleet Carrier fix (#355) and launcher and Linux fixes changed `src\`, so they still apply. Re-check each one before editing.
- **Rules:** `CONTRIBUTING.md`, `CODING_STANDARDS.md`, `AGENTS.md`, `GLOSSARY.md`. One fix per PR.
- **Output rule:** the rendered output stays bit-identical, unless this plan names the expected change.

## Specification

- **Base:** stacked on M4.
- **Goal:** The stereo blit samples the shared surface directly, which removes the consumer copy per eye and most private textures.
- **Pre-coding gate (required first):** Write down the `frameWithheld` and `previousPairValid` state machine (`native_runtime_host.h:1672, 2763-2777`). Prove that no producer copy can overwrite a surface that a withheld or replayed frame still needs. The partial frame case (eye 0 submitted, then the frame withheld) is the one to settle. If it cannot be proven, ship the fallback below instead.
- **Design:**
  - Create the shared surface TYPELESS (it is UNORM today), so an sRGB SRV is legal on it.
  - Hold the consumer key until blit submission. Replay frames re-sample the same surface.
  - Fallback: keep one private copy, made after the blit, for replay only. That saves ~117 MB with the same copy count.
- **Risk:** medium-high. The producer's next `AcquireSync(0)` (`shared_texture_transfer.cpp:~268`) blocks until the consumer releases.
- **Tests and validation:** State-machine cases in `tools/openxr_frame_test` and `tools/openxr_present_queue_test` for every withhold and replay path. `Native Windows build` CI. VR flights: hyperspace, station load, menu pause, alt-tab.

## Measuring

Each PR reports before-and-after numbers from the same scene. Use the `game vram:` line (`game_vram_hook.cpp:318`, "this process N MB") for memory. Use the `ED-UP GPU census` lines for GPU time. A PR that cannot show a change in either says so and gives the code-level argument instead.

Sizes are estimates. VR assumes 2700x2700 per eye (RGBA8 = 29 MB). Flat assumes 3840x2160 (RGBA8 = 33 MB). "[V]" marks a claim the reviewer re-read in code.

## Stack

This PR is one of 18 independent memory and per-frame work PRs, separate from the flat DLSS and frame generation stack (#360 to #368). All are based on `development` except M5 (on M4) and M18 (on M17).

| Slot | PR | Branch | Base | Prerequisites | Saving | Risk |
|---|---|---|---|---|---|---|
| M1 | to be opened | `perf/flat/release-idle-map-aa` | `development` | None | ~180 MB flat at 4K render | low |
| M2 | to be opened | `perf/ui/flat-menu-panel-box-copy` | `development` | None | 2-3 full-frame copies per frame while a panel shows | low-medium |
| M3 | to be opened | `perf/dx11/release-idle-probe-copies` | `development` | None | ~36 MB depth probe, ~36 MB visor census | low |
| M4 | to be opened | `perf/openxr/shared-eye-transport` | `development` | None | ~58 MB VR | low-medium |
| M5 | **to be opened (this PR)** | `perf/openxr/eye-handoff-single-copy` | `perf/openxr/shared-eye-transport` | M4, plus a written audit | up to ~117 MB more, and one copy per eye per frame | medium-high |
| M6 | to be opened | `perf/upscaler/shared-eye-dl-scratch` | `development` | None | ~87 MB VR | medium |
| M7 | to be opened | `perf/vr/lazy-skin-target-clear` | `development` | None | ~63 MB of clear per eye per frame without a skinned draw | low-medium |
| M8 | to be opened | `perf/ui/shared-smaa-weights` | `development` | None | 29 MB (eye size) to 81 MB (4508x4510 layer) | low |
| M9 | to be opened | `perf/ui/release-idle-layers` | `development` | None | ~30 MB glow, up to ~200 MB per eye of idle layers | medium |
| M10 | to be opened | `perf/openxr/skybox-and-notice-resources` | `development` | None | 12 skybox surfaces, ~23 MB notices, 6 views per frame | low |
| M11 | to be opened | `perf/vr/scope-lens-idle-release` | `development` | None | ~29 MB after the first scope use | low |
| M12 | to be opened | `docs/vr/skin-target-format` | `development` | None | none | none |
| M13 | to be opened | `perf/openxr/sample-producer-gpu-timing` | `development` | None | queries and a mutex on most eye copies | very low |
| M14 | to be opened | `perf/dx11/particle-cb-skip-unchanged` | `development` | None | one Map/Unmap per particle draw when the camera is unchanged | low |
| M15 | to be opened | `perf/vr/native-frame-config-cache` | `development` | None | 5 locked map lookups and ~7 string allocations per VR frame | low |
| M16 | to be opened | `perf/upscaler/fsr3-shared-eye-scratch` | `development` | None | ~55 MB VR with FSR3 at Quest 3 size | low-medium |
| M17 | to be opened | `perf/flat/concourse-cube-release-back` | `development` | None | 252 MB while in a station, flat | low |
| M18 | to be opened | `perf/flat/concourse-cube-frame-size` | `perf/flat/concourse-cube-release-back` | M17 | ~240 MB at 1080p, ~170 MB at 1440p, 0 at 4K (after M17) | low-medium |

## Checklist before marking ready

1. Open or link a tracking issue and reference `(#N)` or `Closes #N`.
2. Add a red-before-green pure-logic test where the change has a policy to test (idle counter, refcount, clamp). No source-text pins and no log-string checks.
3. Run the light gates: `tools/check_status_blocks.py` and `tools/check_agent_material.py`, each with `--self-test`.
4. On native Windows, run `build.bat --wait-lock` by absolute path. Otherwise rely on the `Native Windows build` workflow.
5. Report the `game vram:` line or `ED-UP GPU census` line before and after, from the same scene, in the PR description.
6. Report every check run, the commit SHA, and every skipped check with its reason.

## State-Machine Audit (Pre-Coding Gate)

Audit date: 2026-12-09. Baseline: M4
`0ccf51f38d316107e95882942aa1dfeec8bcc0f2`, merged as the second parent
of `3007be0db66191e84fe6d13c784a32bb4bc2f03b`. The original plan above is
unchanged. **Verdict: direct shared-surface replay is unsafe; implement the
explicit private-replay fallback.** This decision precedes production edits.

### State and transitions observed in the baseline

All capture, replay metadata and transport policy runs on the serialized XR
owner. Only producer copies execute in the synchronous producer executor.
`frameWithheld` and `frameDecisionReady` reset at the next `waitPoses`.
`capture` validates inputs first, and latches the provider decision at the
first pixel-bearing submit only. The provider's `latchSubmit` also caches its
decision for the entire frame. Thus a new marker between eye 0 and eye 1
does **not** change an already latched decision in that frame.

| Event | Withhold/current capture | Previous-pair validity and pixels |
|---|---|---|
| New pose wait | Clear incomplete boundary; reset decision and temporal eye mask | Retain the last successful pair unless independently invalidated |
| First accepted pixel-bearing eye | Latch decision once; a fresh eye publishes its own transport | Do not publish an incomplete pair as history |
| Withheld eye | Validate and skip treatment; no producer copy | Retain history |
| Both fresh eyes accepted | Receive both, compose, then finish XR frame | Successful pixel-bearing finish with resubmit enabled exchanges private pairs in M4 |
| Withheld complete pair | Compose history only if resubmit, validity, space and reference generation all match | Success retains history; no history yields zero layers |
| Empty/no-render/deferred discard | No scene composition; close the boundary empty | No fresh history promotion |
| ClearLastSubmittedFrame | Close incomplete boundary, invalidate treatments and timing | Invalidate history; loading override may take over |
| Resubmit setting edge or FOV-trim change | Re-evaluate next frame's inputs | Invalidate history |
| Origin reset/recentre/reference change | Invalidate frame geometry and treatments | Invalidate history; space/reference checks additionally reject stale replay |
| Compose/end failure or fatal service state | Stop admitting usable scene work | Invalidate history; retain a faulted transfer generation rather than silently reset it |
| STOPPING then READY | Drain boundary and stop session; restart resets origin | Restart invalidates history before accepting a new pair |

Sources: `NativeRuntimeHost::{waitPoses,capture,compose,sceneLayerAvailable,
sceneFinished,clearSubmitted,invalidateOrigin,publishFatalFailure,
prepareSessionRestart,pumpEvents,close}`, `FrameBoundary::{publish,finish,
clear,drain}`, and the provider's `latchSubmit` in `native_frame.cpp`.
`FrameBoundary::clear` closes incomplete frames without calling
`sceneFinished`; it does not promote or overwrite replay metadata.

Hyperspace and station-load markers reach the same latched withhold path;
loading/skybox frames use `composeBackground` and never publish a scene pair.
Menu pause with continued submits is an ordinary fresh/withheld frame. Pause
or alt-tab with no submits can leave one published eye pending. A later pose
wait closes it empty. A runtime `shouldRender=false` (including the real
answer learned at deferred finish) cannot call scene composition. Loss of
focus alone is not proof that history may be reused or discarded: restart,
origin and geometry checks still govern it.

### Counterexample: partial frame, then withhold

1. Pair A is successfully submitted. Replay metadata names A; suppose it
   points directly at the shared eye surfaces and their consumer keys are
   returned to 0 so production can continue.
2. Frame B submits eye 0 with a fresh decision. Its producer acquires key 0,
   writes B0 over A0, flushes and publishes key 1. Eye 1 never arrives (pause,
   alt-tab, interrupted load or early return).
3. The next pose wait clears B's boundary empty. History is still valid A.
   Frame C latches withhold and requests replay. Its supposed A pair is now
   B0/A1, with A's poses, crop and color metadata. The original A0 is lost.

The literal same-frame switch from fresh B0 to withheld B1 is unreachable
with the current once-per-frame latch. That restriction does not save replay:
the next-frame counterexample above is reachable. Even complete fresh pairs
would overwrite history before their XR finish has succeeded.

Keeping A's consumer keys locked cannot repair it. The owner synchronously
invokes producer work; `producerCopy` waits in `AcquireSync(0, timeoutMs)`.
If the owner retains key 1 while waiting for that callback, only the owner
can release it and cannot run until the callback returns. The finite 100 ms
wait prevents an infinite mutex wait but adds a deterministic stall/failure;
using an infinite wait would deadlock. No lease may span a new producer
callback, next pose wait or replay interval.

### Fallback invariants and lifetime proof

Use TYPELESS RGBA8/BGRA8 shared surfaces so the existing sRGB/UNORM SRV
interpretation samples the same bits. The live capture has no private pixel
allocation. A published direct eye moves through idle -> published key 1 ->
consumer-held key 1 -> flushed/released key 0. A timeout at consumer acquire
leaves publication pending for bounded retry/retirement. Terminal acquire,
release or device faults poison the common transport; they are not recovered
by resetting metadata.

The two consumer leases cover both-eye validation, draws (including right-eye
sampling in the left-eye pass), and the optional post-blit replay copies.
They are released on every compose exit, including a failure after only one
eye has been acquired. Release flushes the consumer context before returning
key 0. The producer is not invoked inside that interval. The deferred finish
job is FIFO before the next wait/submit and performs no producer work. The
producer's next key-0 acquire therefore has no CPU dependency on an owner
that is waiting for it; GPU mutex synchronization still orders its write
after the submitted consumer reads.

One consumer-private pair is copied only after a fresh stereo blit succeeds
and only when resubmit is enabled. Its validity is cleared before either
copy can overwrite old history, then promoted only after both copies and XR
frame completion succeed. Saved poses, origin, space, reference, placement,
zoom, bounds and color interpretation accompany that promotion. Withheld,
partial, no-render, failed and background frames never write replay pixels.
Repeated withheld frames sample private A even if B0 is pending in a shared
transport. Replay reads and future replay writes are ordered on the same
consumer immediate context.

At a new pose wait, pending partial/unused direct eyes are discarded by
consumer acquire/release without a producer callback or replay copy. Reset
must not hide a pending transfer. Resize/reformat is allowed only after that
retirement and the existing consumer drain; private replay remains independent
until replacement, with invalidation before replacement begins. On errors,
release acquired eyes and retain any timed-out pending publication for retry;
faults prevent reuse. Close drains stereo then retires published/held eyes
without invoking the producer. A terminal GPU fault keeps the existing
fail-closed generation-retention contract; only a new host generation can
recover, with history initially invalid.

### Resource accounting and remaining evidence

M4 owns two shared allocations and four private eye allocations (two current,
two previous). `EyeCapture::Eye::copy` aliases its transfer output; it is not
another allocation. This fallback removes the two current private allocations,
leaving two shared plus two replay allocations. At 2700x2700 RGBA8 that is
58,320,000 bytes (55.6 MiB) saved **relative to M4**, not an additional 117 MB.
The original estimate above must not be reported as a measured saving. The
fallback retains one consumer copy per fresh eye when replay is enabled,
moved after the blit; with replay disabled there is no consumer pixel copy.

Portable behavior tests must cover normal publication/blit/replay, partial
withhold, repeated withhold, pause/resume, resize retirement, faults, and
producer admission while a consumer lease is held. D3D11 typed views, GPU
ordering, MSVC compilation and the hyperspace/station/menu/alt-tab headset
flights remain native-validation requirements; CPU policy tests cannot prove
driver behavior or measured VRAM/frame-time changes.

### Implementation and validation evidence

`EyeFrameState` owns the portable latch/history policy used by the host.
`SharedTextureTransferState` retains the publishing owner through the read
lease; producer admission remains closed until release. Direct output mode
skips private allocation and the pre-blit copy. Copy-only callers, including
skyboxes, retain their UNORM shared transport. `EyeCapture::preserveReplay`
copies a complete direct pair after stereo composition, before either key is
released. The compose scope releases acquired keys on early failure too.
Unused direct publications are retired on the next pose wait and on empty
finishes. The timing collector now accepts post-blit copy phases and can
measure composition without manufacturing copy work on replay/disabled
resubmit frames; duplicate/missing required phases still invalidate a sample.

The API contracts were checked against Microsoft's
[shared Texture2D support](https://learn.microsoft.com/en-us/windows/win32/direct3d11/direct3d-11-1-features#extended-support-for-shared-texture2d-resources),
[typed shader views](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-createshaderresourceview),
and [key acquisition](https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgikeyedmutex-acquiresync).
TYPELESS sharing requires extended resource-sharing support; allocation/open
failure is propagated. Exact `S_OK` checks continue to distinguish the
positive `WAIT_TIMEOUT`/`WAIT_ABANDONED` constants from successful acquisition.
No unbounded mutex wait or producer callback is added to the consumer path.

On Linux with `/usr/bin/g++` 15.2.0, the new frame and lease tests were added
first. Their baseline compilations failed because the extracted frame policy
and lease operations did not yet exist. This is an API-level red result, not
a claim that an existing runtime assertion failed. After implementation the
portable frame rig passed 19 checks, the present queue rig passed 85 checks
(including its existing queue tests), and the shared transport rig passed its
9 existing state checks. All used `-std=c++20 -Wall -Wextra -Werror`; the frame
and shared rigs used `-DEDUP_PORTABLE_TEST`, and the queue rig used `-pthread`.

Behavior mutation checks then deliberately broke and restored the production
policy headers. All 19 executable mutants failed their assertions: incomplete
pair promotion, second-eye relatch, history loss at begin, stale eye mask,
invalid history, wrong space, wrong reference, disabled resubmit, no-render
copies, failed XR finish, failed preservation, withheld history loss,
producer admission under lease, foreign acquire, recursive acquire, foreign
release, stranded pending owner, erased terminal fault, and faulted reacquire.
The mutation harness restored both headers in a `finally` block and removed
its temporary executable directory. This supplies behavioral red evidence in
addition to the initial API-level red builds.

The four requested Python gates passed: `tools/check_status_blocks.py`, its
`--self-test`, `tools/check_agent_material.py`, and its `--self-test`.
Native-only fixtures additionally cover shared-resource identity and legal
sRGB/UNORM views for RGBA/BGRA, private replay pixel/metadata independence,
partial-frame discard, resize/resume, producer admission while leased, and
post-blit/absent-copy timing. They have **not run** here. Full MSVC/native
Windows validation, the GPU fixtures, headset flights and before/after VRAM
or GPU measurements remain required before ready/merge. No Wine, toolchain
wrapper or batch build was run, and the PR remains a draft.
