# M18: perf(flat): size the concourse backdrop cube to the bake frame height

> **Draft scaffold (code-empty):** This branch starts from `perf/flat/concourse-cube-release-back` (M17) and contains only this working plan, with no production code changes. Anyone can pick it up and commit on `perf/flat/concourse-cube-frame-size`. Remove this file before marking the PR ready for review (`.agents/**` is `export-ignore`).

- **Kind:** size to need. **Saving:** ~240 MB at 1080p, ~170 MB at 1440p, 0 at 4K (after M17). **Risk:** low-medium.
- **Prerequisites:** M17.
- **Line numbers** were read at `12695a8f8`. Between that commit and `d6595e1a3`, only the Fleet Carrier fix (#355) and launcher and Linux fixes changed `src\`, so they still apply. Re-check each one before editing.
- **Rules:** `CONTRIBUTING.md`, `CODING_STANDARDS.md`, `AGENTS.md`, `GLOSSARY.md`. One fix per PR.
- **Output rule:** the rendered output stays bit-identical, unless this plan names the expected change.

## Specification

- **Goal:** Size the backdrop cube to the bake's frame height, up to the current 2048, instead of always 2048.
- **Evidence:**
  - Each bake frame has a 90-degree vertical field of view (`kBakeFovRad`, `concourse_cull_core.h:684`), and the capture keeps the middle 90 degrees across (`concourse_pane_shaders.h`, the `1.002` test). One bake frame is therefore one cube face at the frame's height. A cube of that size holds each captured pixel one to one at a face's centre.
  - The code already states the limit: the picture is "as sharp as the frames it was captured from, up to the cube's own size" (`concourse_cull_core.h:870-872`), and `bakeWouldBeSharper` clamps the frame height to the cube size (`:876-880`).
  - A 2048 cube filled from shorter frames has texels that no source pixel reaches. These stay empty and are filled from coarser mips. Hypothesis H42 in the doc names them as the white dots.
  - Every bake starts from an empty cube (M17's evidence), so a cube re-made at a new size loses nothing that a re-bake would have kept.
  - The size is baked into two shader texts (`concourse_pane_shaders.h:62` and `:83`), the two dispatches (`concourse_pane.cpp:3702`, `:4219`) and `bdMipCount` (`:1519-1523`).
- **Savings** (after M17, front pair only; before M17 add the back pair):

  | Bake frame height | Cube | Front pair | Saved against 2048 |
  |---|---|---|---|
  | 2160 and up (4K, VR eyes) | 2048 | 335 MB | 0 |
  | 1440 | 1440 | 166 MB | 169 MB |
  | 1080 | 1080 | 93 MB | 242 MB |
  | 960 (1440p with DLSS Quality) | 960 | 74 MB | 261 MB |

- **Owners:** `src/d3d11/concourse_pane.cpp`, `src/d3d11/concourse_pane_shaders.h`, `src/d3d11/concourse_cull_core.h`.
- **Design:**
  - `cc::backdropCubeSizeFor(frameHeight)`: the frame height, clamped to `[256, kBackdropCubeSize]`. Use the height `concoursePaneBakeWouldBeSharper` reads (`g_bakeFrameHeight`, `:3517-3524`).
  - Pass the cube size to both bake shaders in their constant buffers instead of in the shader text. Dispatch `ceil(size / 32)` groups and return early in the shader when `id.xy >= size`.
  - `bdMipCount` takes the size.
  - The back pair is made at the bake's size by M17's `ensureBackPair`. The front pair keeps its size until a publish with a different size: then make a new front pair, copy, build the mips, store the new SRVs, and release the old front. The windows keep showing the previous bake until the new one is ready, as today.
  - A lower render size does not re-bake (the existing rule), so the cube does not shrink until the next visit.
- **Image change:** none at 4K or in VR, where the cube stays 2048. Below that, the same pixels land in the cube and fewer texels stay empty, so the white dots of H42 can get fewer. The output is not bit-identical.
- **Non-goals:** No change to the bake's camera, directions or capture rule.
- **Tests and validation:**
  - A pure case for `backdropCubeSizeFor`: clamp below and above, an exact height passes through.
  - `Native Windows build` CI.
  - Flat flight at 1080p and at 1440p: compare the windows by eye and by screenshot against an M17 build at the same spot. Report the `game vram:` line in the concourse. Raise the render size in the station and check that the sharper re-bake makes a larger cube and the windows stay filled during it.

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
| M16 | to be opened | `perf/upscaler/fsr3-shared-eye-scratch` | `development` | None | ~55 MB VR with FSR3 at Quest 3 size | low-medium |
| M17 | to be opened | `perf/flat/concourse-cube-release-back` | `development` | None | 252 MB while in a station, flat | low |
| M18 | **to be opened (this PR)** | `perf/flat/concourse-cube-frame-size` | `perf/flat/concourse-cube-release-back` | M17 | ~240 MB at 1080p, ~170 MB at 1440p, 0 at 4K (after M17) | low-medium |

## Checklist before marking ready

1. Open or link a tracking issue and reference `(#N)` or `Closes #N`.
2. Add a red-before-green pure-logic test where the change has a policy to test (idle counter, refcount, clamp). No source-text pins and no log-string checks.
3. Run the light gates: `tools/check_status_blocks.py` and `tools/check_agent_material.py`, each with `--self-test`.
4. On native Windows, run `build.bat --wait-lock` by absolute path. Otherwise rely on the `Native Windows build` workflow.
5. Report the `game vram:` line or `ED-UP GPU census` line before and after, from the same scene, in the PR description.
6. Report every check run, the commit SHA, and every skipped check with its reason.
