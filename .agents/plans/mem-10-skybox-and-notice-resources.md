# M10: perf(openxr): free idle skybox and notice resources, cache their views

> **Draft scaffold (code-empty):** This branch starts from `upstream/development` (`d6595e1a3`) and contains only this working plan, with no production code changes. Anyone can pick it up and commit on `perf/openxr/skybox-and-notice-resources`. Remove this file before marking the PR ready for review (`.agents/**` is `export-ignore`).

- **Kind:** release, cache. **Saving:** 12 skybox surfaces, ~23 MB notices, 6 views per frame. **Risk:** low.
- **Prerequisites:** None.
- **Line numbers** were read at `12695a8f8`. Between that commit and `d6595e1a3`, only the Fleet Carrier fix (#355) and launcher and Linux fixes changed `src\`, so they still apply. Re-check each one before editing.
- **Rules:** `CONTRIBUTING.md`, `CODING_STANDARDS.md`, `AGENTS.md`, `GLOSSARY.md`. One fix per PR.
- **Output rule:** the rendered output stays bit-identical, unless this plan names the expected change.

## Specification

- **Goal:** Free skybox and notice resources that outlive their use, and stop per-frame view creation.
- **Evidence:**
  - `SkyboxCapture` keeps `sharedBanks_[2]` of 6 faces, each with a shared and a private texture (`skybox_capture.cpp:112-155`). The bank that is not active is never released after commit.
  - `renderSkybox` creates 6 SRVs per skybox-layer frame (`d3d11_stereo.cpp:~703`).
  - Two flat notice textures (`d3d11_stereo.cpp:~790`, ~11.7 MB each at 0.40 x eye width) are never released.
- **Owners:** `src/openxr/skybox_capture.cpp`, `src/openxr/d3d11_stereo.cpp`.
- **Design:** Release the previous bank's transfers after commit (`faces_` holds the new bank's private textures). Cache the 6 skybox SRVs in `SkyboxCapture`, as `EyeCapture::shaderView` does for eyes. Release the notice textures after N frames without `renderNotice`.
- **Non-goals:** One shared transport for all 6 faces is a further saving. Leave it for later unless it is trivial.
- **Tests and validation:** Extend `tools/openxr_skybox_test` with commit then release. `Native Windows build` CI. VR flight through a game load (skybox override) and a flat-profile notice.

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
| M10 | **to be opened (this PR)** | `perf/openxr/skybox-and-notice-resources` | `development` | None | 12 skybox surfaces, ~23 MB notices, 6 views per frame | low |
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
