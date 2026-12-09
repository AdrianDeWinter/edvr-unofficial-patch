# Build 337337 retarget: HANDOVER (stopped early, usage limit)

## Handover

State: NOTHING under `src\` or `tools\` is edited. `git status --short` is empty (0 entries; `.agents\build-337337\` files do not show). Nothing committed, no build, no install.

Done:
- `.agents\build-337337\confirmed.py` (new): builds the confirmed 334925 -> 337337 map (map_all + map_extra_raw IDENTICAL/RELOC-ONLY/XREF-EXACT, resolver answers not flagged WRONG/UNRESOLVED, the brief's explicit overrides, minus the deny list). Writes `confirmed_map.json`: 477 moved addresses (170+46+34 map_all, 162+17+7 extras, 21+20 resolver).
- `map_extra_raw.json` / `map_extra.txt` / `extra_rvas_334925.txt`: I ran `build_diff.py map` (cache reused, 7 s) for the 230 extra 334925 addresses the old map_extra covered (mem_tick pins, profiler tables, rigs, comments) because map_all.json does not carry them.
- `retarget.py` ported and DRY-RUN clean: 2212 replacements in 172 files (0x-rva 1498, decimal 493, va-identifier 91, others). Log: `retarget_log.txt` (re-run `--dry-run` to refresh). NOT applied (no `retarget_applied.json`).
- `pins.py` and `verify_data.py` copied from build-334925, NOT yet ported (pins_baseline.json is the old 334473 one, stale).
- `tools\game_build_test` expect files: not regenerated. The rig skips expect files made for another known build (game_build_test.cpp:656), so leaving them is non-failing.
- game_signatures.inc: NOT regenerated. No checks run (no exit codes to report).

retarget.py design decisions (all in the script): excludes game_signatures.inc, expect_332841/334473.txt, archive_game_exe.py, installer/build_diff files; PE section constants moved per file (FILE_TOKENS: .text 0x4DB4A00 -> 0x4E62A00, 0x4DB6000 -> 0x4E64000, etc.); stamp 0x6ADA8048 -> 0x6B18149D, SizeOfImage 0x640C000 -> 0x64DC000 (and decimals); SHA, prefix, abbreviation; src\installer\probe.cpp SHA via SPECIAL_EDITS; build number 334925 -> 337337 only on lines that are not historical, not fixtures, and spell no deny-listed or unmapped address (37 such lines kept, see log REVIEW). EXTRA_DENY gained 0x100000, 0x111111, 0x123456, 0x1B8803 (coincidental numbers).

Next steps, in order:
1. Finish pins.py: run `python <scratchpad>\conv_pins.py` equivalent (scratchpad `conv_pins.py` rewrites the 334473 spec literals to 334925 using `.agents\build-334925\pins.py`), then repoint OLD_EXE/NEW_EXE to 334925/337337, load_map from `confirmed.build()` with left/denied entries as None, and add a LEFT status for denied pins (no anchoring onto a denied or unmapped function). Then `python .agents\build-337337\pins.py --mode pre --write-baseline` and `--save-pre`.
2. `python .agents\build-337337\retarget.py --apply`.
3. Regenerate the table: `python tools\hook_signatures.py generate --exe analysis\EliteDangerous64-337337.exe --rvas <new RVA list: confirmed new values for rvas_334925.txt entries> --out build\hook_signatures.json --emit-cpp src\common\game_signatures.inc`. OPEN CONSTRAINT: `hook_signatures.py audit` has a "known" rule (every game address in src must be a table address or inside a table unit). Deny-listed addresses left at 334925 will fail audit unless they stay in the table; the table cannot hold them on the 337337 exe. Expect audit to fail on the deny-listed tokens; report, do not hack AUDIT_NOT_ADDRESSES.
4. `pins.py --mode post`, `--apply-new`, port and run verify_data.py.
5. Manual: proxy.cpp kVerifiedBuilds (handled by decimal pass), `tools\build_diff.py` TARGET_SEED and `tools\build_diff_targets.json` (TARGET_SEED holds deny-listed 0x42B7040 and 0x431DC40, so a recapture would be wrong for them; read its docstring first), edup.ini has no build number (nothing to change).
6. Checks: `python tools\hook_signatures.py audit --src src`, `--self-test`, `python tools\build_diff.py --self-test`, `python tools\check_agent_material.py`, `python tools\edup_log.py --self-test`.

## Findings that change the plan
- Many exact-only addresses (native_on_foot_f*.h, srv_radar_anchor.cpp, stream_boost, F116 gate sites, TestBox 0x288C760, 0x1A8DF40 ...) are in neither map_all.json nor the table. They stay at 334925 while the identity moves to 337337 (kExpectedTimestamp etc.), so those hooks stand down on pin mismatch until re-derived.
- Extras left unconfirmed (CHANGED, NOT-FOUND, VTABLE-SEARCH, XREF-BRACKET): 0x42B7120, 0x42E2140, 0x42E2160, 0x42E2710, 0x42E27C0, 0x599FB0, 0x2D4AF40, vtables 0x4DB7000/0x4DB8000/0x4DBA000/0x4DBC000/0x4DBE000/0x4DDEFB0/0x530FFD0, 0x500001B.

## Left at 334925, needs re-derivation (deny list)
0x42B6BE0, every 0x42B7xxx (0x42B7040, 7045, 7049, 7075, 707C, 7098, 7463, 7468, 7488, 74D8, 74ED, 75AB, 7603, 7614, 773D, 7741, 7787, 77A5, 77B6, 7AF1, 7AF6, 7C0B, 7C17, 7C77, 7C7F, 7CB9), 0x42E2150, 0x42E2170, 0x431DC40, 0x431DD7D..0x431DE94 (0x431DE60, 6D, 72, 7C, 7F, 81, 88, 94), 0x3B91EE9, 0x3AF92A7 (galaxy_map_pointer.cpp), 0x19B3FD5, 0x19B4059, data 0x5EA0C78 (avatar_hooks_core.h), 0x5EA63E9 (cull_gate_probe.h, object_probe.cpp), 0x60211F8 (avatar_hooks_core.h), vtable 0x55956B0 (vehicle_rig.cpp). Files: kinematic_eval_hook.cpp/.h, kinematic_eval_probe.cpp/.h, object_record_writer_probe.cpp, carrier_door_occlusion_core.h, optimized_station_core.h, native_on_foot*.cpp/h. Exact file:line per token: `grep` the old values in `retarget_log.txt` is not possible (they are untouched); use `grep -n` on src for each token.
