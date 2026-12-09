# M13: perf(openxr): sample producer GPU timing on 1 eye copy in 16

> **Draft scaffold (code-empty):** This branch starts from `upstream/development` (`d6595e1a3`) and contains only this working plan, with no production code changes. Anyone can pick it up and commit on `perf/openxr/sample-producer-gpu-timing`. Remove this file before marking the PR ready for review (`.agents/**` is `export-ignore`).

- **Kind:** skip a no-op. **Saving:** queries and a mutex on most eye copies. **Risk:** very low.
- **Prerequisites:** None.
- **Line numbers** were read at `12695a8f8`. Between that commit and `d6595e1a3`, only the Fleet Carrier fix (#355) and launcher and Linux fixes changed `src\`, so they still apply. Re-check each one before editing.
- **Rules:** `CONTRIBUTING.md`, `CODING_STANDARDS.md`, `AGENTS.md`, `GLOSSARY.md`. One fix per PR.
- **Output rule:** the rendered output stays bit-identical, unless this plan names the expected change.

## Specification

- **Goal:** Time 1 producer eye copy in N instead of every copy, and keep the 30 s timing line in every log.
- **Evidence:**
  - The host passes `&producerTiming` on every eye enqueue (`native_runtime_host.h:2373`).
  - Each copy takes a mutex, polls the slot ring, and brackets the `CopyResource` with a disjoint query and two timestamps (`producer_gpu_timing.cpp:15-57, 83-112`, `shared_texture_transfer.cpp:265-272`).
  - The results feed only trace lines: `native_producer_gpu,window=...` every 30 s (`producer_gpu_timing.cpp:77`) and a shutdown summary (`native_runtime_host.h:4224`). No pacing or present decision reads them.
  - `nativeTracePrintf` writes to the always-on `edvr_openxr_*.log` (`native_trace.h:140-150`). Gating the timer behind a switch would therefore remove the line from every user's log bundle. Sampling keeps it.
- **Owners:** `src/openxr/producer_gpu_timing.cpp` and `.h`, `src/openxr/shared_texture_transfer.cpp`.
- **Design:**
  - Add a copy counter in `ProducerGpuTiming`. `beginCopy` returns at once for copies that are not sampled, before it takes the mutex.
  - Keep `poll()` on every call, so pending slots still resolve and the window still closes on time.
  - Use 1 in 16, the rate the XeSS and temporal timers already use (`xess_engine.cpp:1065`).
  - Add the sample rate to the window line (`sample=1/16`), so readers know the count is sampled.
- **Non-goals:** Do not remove the timer or change the shutdown summary.
- **Tests and validation:** The sampling decision as a pure case in `tools/openxr_trace_test` or a new case beside it (counter wraps, first copy sampled). `Native Windows build` CI. VR flight: the `native_producer_gpu,window=` line still appears every 30 s with about 1/16 of the samples, and its p50 stays in the same range.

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
| M5 | to be opened | `perf/openxr/eye-handoff-single-copy` | `perf/openxr/shared-eye-transport` | M4, plus a written audit | up to ~117 MB more, and one copy per eye per frame | medium-high |
| M6 | to be opened | `perf/upscaler/shared-eye-dl-scratch` | `development` | None | ~87 MB VR | medium |
| M7 | to be opened | `perf/vr/lazy-skin-target-clear` | `development` | None | ~63 MB of clear per eye per frame without a skinned draw | low-medium |
| M8 | to be opened | `perf/ui/shared-smaa-weights` | `development` | None | 29 MB (eye size) to 81 MB (4508x4510 layer) | low |
| M9 | to be opened | `perf/ui/release-idle-layers` | `development` | None | ~30 MB glow, up to ~200 MB per eye of idle layers | medium |
| M10 | to be opened | `perf/openxr/skybox-and-notice-resources` | `development` | None | 12 skybox surfaces, ~23 MB notices, 6 views per frame | low |
| M11 | to be opened | `perf/vr/scope-lens-idle-release` | `development` | None | ~29 MB after the first scope use | low |
| M12 | to be opened | `docs/vr/skin-target-format` | `development` | None | none | none |
| M13 | **to be opened (this PR)** | `perf/openxr/sample-producer-gpu-timing` | `development` | None | queries and a mutex on most eye copies | very low |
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
