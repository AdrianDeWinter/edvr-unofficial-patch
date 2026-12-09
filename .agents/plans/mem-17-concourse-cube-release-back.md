# M17: perf(flat): free the concourse cube's back pair between bakes

> **Draft scaffold (code-empty):** This branch starts from `upstream/development` (`d6595e1a3`) and contains only this working plan, with no production code changes. Anyone can pick it up and commit on `perf/flat/concourse-cube-release-back`. Remove this file before marking the PR ready for review (`.agents/**` is `export-ignore`).

- **Kind:** release when idle. **Saving:** 252 MB while in a station, flat. **Risk:** low.
- **Prerequisites:** None.
- **Line numbers** were read at `12695a8f8`. Between that commit and `d6595e1a3`, only the Fleet Carrier fix (#355) and launcher and Linux fixes changed `src\`, so they still apply. Re-check each one before editing.
- **Rules:** `CONTRIBUTING.md`, `CODING_STANDARDS.md`, `AGENTS.md`, `GLOSSARY.md`. One fix per PR.
- **Output rule:** the rendered output stays bit-identical, unless this plan names the expected change.

## Specification

- **Goal:** Free the concourse backdrop cube's back pair between bakes. The windows show only the front pair.
- **Evidence:**
  - The cube is four textures made in `makeBackdropResources` (`concourse_pane.cpp:1634-1760`) at `kBackdropCubeSize = 2048` (`concourse_cull_core.h:869`): colour back (RGBA16F, 1 mip, 201 MB), colour front (with mips, 268 MB), distance back (R16F, 50 MB), distance front (67 MB). That is 587 MB from a bake's prepare until "the station is left behind" (`:3478-3484`).
  - This is shipped, not a prototype: `diag.concourse_cull = auto` (`edup.ini:1664`) turns the cull and its bake on in the flat profile with `fix.optimized_stations`, which is on by default. It was merged to main on 2026-11-08 (`docs/concourse-cull-2026-11-05.md`, Status).
  - Only three paths write the back pair through its UAVs: the flat bake's compute (`:3651`), the VR bake's compute (`:4171`) and the F6 capture pass (`:2557`). Its only reader is `backdropPublishFront` (`:1527-1543`), which copies mip 0 into the front pair and builds the front mips. The display and probe passes bind only the front SRVs (`:2628`, `:2763`).
  - Every bake starts from an empty back pair: the prepare in `bakeTick` clears both UAVs (`:3486-3500`), and the VR bake arms the same prepare (`:4249-4255`). Only the F6 capture key adds onto the previous back content without a clear (`backdropTick`, `:3343-3400`).
  - The comment at `:474` ("about 230 MB") is stale.
- **Owners:** `src/d3d11/concourse_pane.cpp`.
- **Design:**
  - Split `makeBackdropResources` into a front part (front pair, SRVs, origin, sampler, shaders) and a back part (back pair and UAVs). The readiness check at `:1635-1637` covers only the front part.
  - `ensureBackPair(seedFromFront)`: makes the back pair if it is missing. The bake prepare (`:3486`) calls it with no seed, then clears as today. The F6 capture arm (`:3356`) calls it with the seed: if `g_bdCubeValid` is set, it copies front mip 0 of each slice into the back pair (the reverse of `backdropPublishFront`), else it clears. `backdropReset` (`:1545`) calls it with no seed, clears and publishes as today.
  - `releaseBackPair()`: in `bakeTick`, when the back pair exists and nothing can still write it. That is the same set of conditions as the release at `:3478`: `!g_bakeArmedNow`, `!g_bakeWatch`, `!vrBakeHoldsCube()`, and the backdrop phase is not `kArmed`. Release after the publish, never before.
  - `releaseBackdrop()` releases both parts, as today.
- **Why the output is unchanged:** the windows read only the front pair, and nothing touches it. A bake re-made back pair starts empty, as every bake does today. An F6 capture's back pair starts with the same bytes the old back pair held, because the last publish copied back mip 0 into front mip 0 unchanged.
- **Non-goals:** No change to the cube size (M18). No change to when the front pair is freed.
- **Tests and validation:**
  - A pure case for the release policy in `concourse_cull_core.h` beside its existing tests: the back pair is kept while armed, watched, VR-held or capture-armed, and released only after a publish.
  - `Native Windows build` CI.
  - Flat flight at a large station: a first ride bakes, the windows look as before, and the log shows the back pair released after `concourse bake: finished`. A second visit bakes again. Report the `game vram:` line in the concourse before and after the change.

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
| M17 | **to be opened (this PR)** | `perf/flat/concourse-cube-release-back` | `development` | None | 252 MB while in a station, flat | low |
| M18 | to be opened | `perf/flat/concourse-cube-frame-size` | `perf/flat/concourse-cube-release-back` | M17 | ~240 MB at 1080p, ~170 MB at 1440p, 0 at 4K (after M17) | low-medium |

## Checklist before marking ready

1. Open or link a tracking issue and reference `(#N)` or `Closes #N`.
2. Add a red-before-green pure-logic test where the change has a policy to test (idle counter, refcount, clamp). No source-text pins and no log-string checks.
3. Run the light gates: `tools/check_status_blocks.py` and `tools/check_agent_material.py`, each with `--self-test`.
4. On native Windows, run `build.bat --wait-lock` by absolute path. Otherwise rely on the `Native Windows build` workflow.
5. Report the `game vram:` line or `ED-UP GPU census` line before and after, from the same scene, in the PR description.
6. Report every check run, the commit SHA, and every skipped check with its reason.
