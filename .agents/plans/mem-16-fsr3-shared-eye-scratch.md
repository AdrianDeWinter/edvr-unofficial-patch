# M16: perf(upscaler): share FSR3 working surfaces between same-size slots

> **Draft scaffold (code-empty):** This branch starts from `upstream/development` (`d6595e1a3`) and contains only this working plan, with no production code changes. Anyone can pick it up and commit on `perf/upscaler/fsr3-shared-eye-scratch`. Remove this file before marking the PR ready for review (`.agents/**` is `export-ignore`).

- **Kind:** share scratch. **Saving:** ~55 MB VR with FSR3 at Quest 3 size. **Risk:** low-medium.
- **Prerequisites:** None.
- **Line numbers** were read at `12695a8f8`. Between that commit and `d6595e1a3`, only the Fleet Carrier fix (#355) and launcher and Linux fixes changed `src\`, so they still apply. Re-check each one before editing.
- **Rules:** `CONTRIBUTING.md`, `CODING_STANDARDS.md`, `AGENTS.md`, `GLOSSARY.md`. One fix per PR.
- **Output rule:** the rendered output stays bit-identical, unless this plan names the expected change.

## Specification

- **Goal:** Share FSR3's three caller-owned working surfaces between upscaler slots of the same render size, instead of one set per slot.
- **Evidence:**
  - Each slot's context makes its own dilated depth (R32_FLOAT), dilated motion (R16G16_FLOAT) and reconstructed previous nearest depth (R32_UINT) in `ensureContext` (`fsr3_engine.cpp:577-581`, fields at `:163-165`). That is 12 bytes per render pixel, about 55 MB per eye at Quest 3 size (`docs/fsr-upscaler-design-2026-09-16.md:588`). There are 3 slots (`dlaa.h:34`): two eyes and the VR world route.
  - The three surfaces are scratch for one dispatch, not history. `ffxFsr3UpscalerContextDispatch` registers them fresh on every call (`ffx_fsr3upscaler.cpp:881-886` in the fetched FSR 3.1.2 port). Prepare-inputs writes dilated depth and motion for the current frame, and the later passes of the same dispatch read them. No shader in the DX11 port reads a previous frame's dilated surface: the only "previous" reads are of the context's own luma and accumulation history.
  - The reconstructed previous nearest depth is cleared at the start of every dispatch (`ffx_fsr3upscaler.cpp:1059-1066`) and rebuilt from the current depth and motion (`ffx_fsr3upscaler_prepare_inputs.h:23-46`). The comment there keeps it only for FSR frame interpolation, which ED-UP does not run (`fsr3_engine.cpp:161-162`).
  - Each slot's dispatch is recorded in one synchronous `fsr3Evaluate` call on the caller's context (`temporal_pass.cpp:5157`, `flat_mono_resolve.cpp:1649`). The engine already assumes one thread through its globals `g_ctx`, `g_scratch` and `g_reasonBuf`. Two slots' sequences therefore cannot interleave, and D3D11 orders the second slot's writes after the first slot's reads.
- **Owners:** `src/d3d11/fsr3_engine.cpp`.
- **Design:**
  - Move the three surfaces out of `EyeCtx` into a small engine-owned pool keyed by render size `(w, h)` and format set, with a reference count of the valid contexts that use each entry.
  - `ensureContext` takes the entry for its `(w, h)` or makes one. The two eyes share one entry. The world route, at a different size, gets its own.
  - Share only between equal sizes. A larger surface would be correct for the normal passes, because every write and `Load` is bounded by `RenderSize()`, but the debug view (`dd.flags`, `fsr3_engine.cpp:940`) uses `SampleLevel` with normalized UVs (`ffx_fsr3upscaler_debug_view.h:65, 118`) and would read the wrong area.
  - `releaseEyeSurfaces` drops the reference, and the last reference releases the textures. `fsr3ReleaseFeatures` and `fsr3Shutdown` leave the pool empty.
  - Keep the bind-flag check (`:602-615`) and the per-slot `surfaceBytes` accounting (`:635`). Count a shared entry once in the log line.
- **Why the output is unchanged:** every pass that reads the surfaces runs in the same dispatch that wrote them, and the next slot's dispatch rewrites them before it reads them.
- **Non-goals:** No sharing across different sizes. No change to the context's internal history. M6 is the matching change for the DLSS and XeSS scratch and is independent.
- **Tests and validation:**
  - A pure case for the pool policy: equal sizes share, a different size gets its own entry, the last release frees, a release then re-create makes a new entry.
  - `Native Windows build` CI.
  - VR flight with FSR3 selected: both eyes look the same as before, with no smear or depth disocclusion error on head turns. Report the `ED-UP GPU census` line before and after.
  - Flat flight with FSR3, because the flat mono route uses the same engine.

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
| M13 | to be opened | `perf/openxr/sample-producer-gpu-timing` | `development` | None | queries and a mutex on most eye copies | very low |
| M14 | to be opened | `perf/dx11/particle-cb-skip-unchanged` | `development` | None | one Map/Unmap per particle draw when the camera is unchanged | low |
| M15 | to be opened | `perf/vr/native-frame-config-cache` | `development` | None | 5 locked map lookups and ~7 string allocations per VR frame | low |
| M16 | **to be opened (this PR)** | `perf/upscaler/fsr3-shared-eye-scratch` | `development` | None | ~55 MB VR with FSR3 at Quest 3 size | low-medium |
| M17 | to be opened | `perf/flat/concourse-cube-release-back` | `development` | None | 252 MB while in a station, flat | low |
| M18 | to be opened | `perf/flat/concourse-cube-frame-size` | `perf/flat/concourse-cube-release-back` | M17 | ~240 MB at 1080p, ~170 MB at 1440p, 0 at 4K (after M17) | low-medium |

## Checklist before marking ready

1. Open or link a tracking issue and reference `(#N)` or `Closes #N`.
2. Add a red-before-green pure-logic test where the change has a policy to test (idle counter, refcount, clamp). No source-text pins and no log-string checks.
3. Run the light gates: `tools/check_status_blocks.py` and `tools/check_agent_material.py`, each with `--self-test`.
4. On native Windows, run `build.bat --wait-lock` by absolute path. Otherwise rely on the `Native Windows build` workflow.
5. Report the `game vram:` line or `ED-UP GPU census` line before and after, from the same scene, in the PR description.
6. Report every check run, the commit SHA, and every skipped check with its reason.
