# M15: perf(vr): cache the native-frame settings on the config generation

> **Draft scaffold (code-empty):** This branch starts from `upstream/development` (`d6595e1a3`) and contains only this working plan, with no production code changes. Anyone can pick it up and commit on `perf/vr/native-frame-config-cache`. Remove this file before marking the PR ready for review (`.agents/**` is `export-ignore`).

- **Kind:** cache an object. **Saving:** 5 locked map lookups and ~7 string allocations per VR frame. **Risk:** low.
- **Prerequisites:** None.
- **Line numbers** were read at `12695a8f8`. Between that commit and `d6595e1a3`, only the Fleet Carrier fix (#355) and launcher and Linux fixes changed `src\`, so they still apply. Re-check each one before editing.
- **Rules:** `CONTRIBUTING.md`, `CODING_STANDARDS.md`, `AGENTS.md`, `GLOSSARY.md`. One fix per PR.
- **Output rule:** the rendered output stays bit-identical, unless this plan names the expected change.

## Specification

- **Goal:** Read the five native-frame settings only when the configuration changes, not every VR frame.
- **Evidence:**
  - Every native frame, `resolveTrim` (`native_frame.cpp:207-224`, called at `:491`) calls `getString` three times for `experimental.fov_trim_vertical`, `fov_trim_outer` and `fov_trim_nasal`. It also builds two `std::string` copies of the headset labels (`:211-212`), then compares all of them with the cached trim.
  - The same function calls `getBool("fix.weapon_stability")` (`:508`) and `getBool("fix.turbo_mode")` (`:519`).
  - Each `getString` takes the shared lock, does a map lookup and copies the value into a new `std::string` (`config.cpp:659-681`). Each `getBool` calls `getString` and lowercases the copy (`config.cpp:756-764`).
- **Safety (checked statically, 2026-12-09):** every path that can change a configuration answer moves `Config::generation()`.
  - `set()` bumps it (`config.cpp:794`). `setRuntimeOverride()` and `clearRuntimeOverride()` bump it (`:709`, `:720`). Every parse bumps it in `commit` (`:344`).
  - `switchProfile()` clears overrides without its own bump, but it always calls `parse(true)`, and every `fromDefaults` exit commits (`:379`, `:401`, `:417`), as does the success path (`:496`).
  - The one parse exit without a commit (`:389-391`, missing file, not `fromDefaults`) swaps an empty map into an empty map, so no answer changes.
  - `adoptSettingsPath()` keeps the values and only clears the file stamp. The next reload then parses and bumps.
  - `runtimeProfileAllowsKey` also depends on the active profile. Its only writer, `runtimeProfileSet` (`mode_watch.cpp:476`), is followed by `switchProfile()` two lines later (`:478`), which bumps.
- **Owners:** `src/d3d11/native_frame.cpp`. Pattern to copy: `flat_star_glow.cpp:256-258`.
- **Design:**
  - Keep `cachedGeneration`, `trimValues[3]`, `weaponStability` and `turboMode` in the native frame state.
  - Read `Config::generation()` first, then the values, as `config.h:69-72` requires. Re-read the five keys only when the generation differs.
  - Store the headset labels in fixed-size char arrays and compare them with `strcmp`, instead of building two `std::string` copies per frame.
  - The trim resolve itself still re-runs when the values or the labels change, as today.
  - Compare generations for inequality only. The counter wraps.
- **Why the output is unchanged:** each cached value is the value the getter would return, because every change to that value moves the generation first.
- **Risk:** a transient during a profile switch. Between `runtimeProfileSet` and the bump in `switchProfile`, a reader on another thread can cache under the old generation. That cache is replaced on the next frame, because the bump follows, and an uncached read in the same window would see the same mixed state.
- **Tests and validation:** A pure cache-policy case (same generation skips, a new generation re-reads, the generation wrapping past zero re-reads) in `tools/openxr_frame_test` or beside it. A `Config::set()` then read check where a rig already links `Config`. `Native Windows build` CI. VR flight: toggle `fix.turbo_mode` in the F8 menu and confirm the `turbo mode: on/off` log line still appears at once.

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
| M15 | **to be opened (this PR)** | `perf/vr/native-frame-config-cache` | `development` | None | 5 locked map lookups and ~7 string allocations per VR frame | low |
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
