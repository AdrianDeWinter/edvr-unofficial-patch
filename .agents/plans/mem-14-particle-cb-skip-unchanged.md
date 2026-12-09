# M14: perf(dx11): skip the particle billboard CB upload when unchanged

> **Draft scaffold (code-empty):** This branch starts from `upstream/development` (`d6595e1a3`) and contains only this working plan, with no production code changes. Anyone can pick it up and commit on `perf/dx11/particle-cb-skip-unchanged`. Remove this file before marking the PR ready for review (`.agents/**` is `export-ignore`).

- **Kind:** skip a no-op. **Saving:** one Map/Unmap per particle draw when the camera is unchanged. **Risk:** low.
- **Prerequisites:** None.
- **Line numbers** were read at `12695a8f8`. Between that commit and `d6595e1a3`, only the Fleet Carrier fix (#355) and launcher and Linux fixes changed `src\`, so they still apply. Re-check each one before editing.
- **Rules:** `CONTRIBUTING.md`, `CODING_STANDARDS.md`, `AGENTS.md`, `GLOSSARY.md`. One fix per PR.
- **Output rule:** the rendered output stays bit-identical, unless this plan names the expected change.

## Specification

- **Goal:** Skip the constant-buffer upload on a particle billboard draw when its 8 floats equal the last upload.
- **Evidence:**
  - Every engaged particle draw runs `solveCamera()`, then `Map(g_ourCb, WRITE_DISCARD)`, writes 8 floats and calls `Unmap` (`particle_fix.cpp:789-807`). WRITE_DISCARD makes the driver rename the buffer on every call.
  - The 8 floats are the solved camera (`g_cam[0..2]`), the `g_camOk` flag and the constant up vector `{0, 1, 0, 0}` (`:796-806`). The camera comes from rows 270-273 of the shadowed constant buffer `g_cur` (`:363-392`). Those rows are constant within an eye and frame, so consecutive draws upload the same bytes.
  - `g_ourCb` is written only here and released in `particleShutdown()` (`:979-981`).
  - `celestial_motion.cpp:425` already compares before it uploads.
- **Owners:** `src/d3d11/particle_fix.cpp`.
- **Design:**
  - Keep `g_lastUpload[8]` and `g_lastUploadValid`. Build the 8 floats into a local array. If `g_lastUploadValid` is set and the array is bit-equal to `g_lastUpload` (`memcmp`), skip `Map`, the writes and `Unmap`.
  - Otherwise upload, copy the array into `g_lastUpload` and set `g_lastUploadValid`.
  - Reset: clear `g_lastUploadValid` wherever `g_ourCb` is created or released. That is at the creation at `:784` and in `particleShutdown()` at `:979-981`. Also clear it on a failed `Map` (`:791-793`), because the buffer content is then unknown.
  - Compare bits, not float values. `memcmp` treats `-0.0` and `0.0` as different and NaN as equal to itself, so an upload is skipped only when the bytes are identical.
  - The shader swap after the upload (`VSGetShader`, `VSGetConstantBuffers`, `VSSetConstantBuffers`, `VSSetShader`, `:809-813`) stays per draw. The game may rebind slot 3 between draws.
- **Why the output is unchanged:** a skipped upload leaves the buffer with the same 32 bytes it would have received. Nothing else writes `g_ourCb`.
- **Non-goals:** Do not cache `solveCamera()`. It is about 50 float operations and needs a generation on `g_cur` that does not exist. Do not replace the `VSGet*` saves with binding shadow reads in this PR: the shadow has no slot for VS constant buffer 3, and its `Vs` entry holds no reference.
- **Tests and validation:**
  - A pure case for the upload decision in a small header (for example `particle_cb_upload.h`) with a test in an existing rig: first draw uploads, equal bytes skip, any changed float uploads, a reset forces an upload, `-0.0` against `0.0` uploads.
  - `Native Windows build` CI.
  - Flight with particles in view (engine trails, dust, station interior): particles look the same. Report the `particle billboard` applied count against the new upload count from the log, to show how many Maps were skipped.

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
| M14 | **to be opened (this PR)** | `perf/dx11/particle-cb-skip-unchanged` | `development` | None | one Map/Unmap per particle draw when the camera is unchanged | low |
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
